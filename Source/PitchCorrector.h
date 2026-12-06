#pragma once
#include "Dsp.h"
#include <vector>
#include <cmath>

namespace vc
{
//==============================================================================
// YIN pitch detector. Runs on a 4x (or 8x at high sample rates) decimated mono signal,
// re-estimating the pitch every ~3 ms. f0 == 0 means "unvoiced / no pitch".
class PitchDetector
{
public:
    void prepare (double sampleRate)
    {
        decim   = sampleRate >= 88000.0 ? 8 : 4;
        srD     = (float) sampleRate / (float) decim;
        tauMin  = juce::jmax (2, (int) (srD / 800.f));      // highest pitch ~800 Hz
        tauMax  = (int) (srD / 70.f);                        // lowest pitch ~70 Hz
        win     = (int) (srD * 0.035f);
        needed  = tauMax + win;
        hop     = juce::jmax (32, (int) (sampleRate * 0.003));

        ring.assign ((size_t) needed, 0.f);
        frame.assign ((size_t) needed, 0.f);
        cmnd.assign ((size_t) tauMax + 2, 1.f);
        ringPos = 0; acc = 0.f; accCount = 0; sinceDetect = 0; f0 = 0.f; updated = false;
    }

    void push (float x)
    {
        acc += x;
        if (++accCount == decim)
        {
            ring[(size_t) ringPos] = acc / (float) decim;
            ringPos = (ringPos + 1) % needed;
            acc = 0.f; accCount = 0;
        }
        if (++sinceDetect >= hop)
        {
            sinceDetect = 0;
            detect();
            updated = true;
        }
    }

    bool consumeUpdate() { const bool u = updated; updated = false; return u; }
    float getF0() const { return f0; }

private:
    void detect()
    {
        for (int i = 0; i < needed; ++i)                   // oldest -> newest
            frame[(size_t) i] = ring[(size_t) ((ringPos + i) % needed)];

        // Energy gate
        float energy = 0.f;
        for (int j = 0; j < win; ++j)
        {
            const float v = frame[(size_t) (tauMax + j)];
            energy += v * v;
        }
        if (std::sqrt (energy / (float) win) < 0.003f) { f0 = 0.f; return; }

        // Difference function + cumulative mean normalisation
        cmnd[0] = 1.f;
        float running = 0.f;
        for (int tau = 1; tau <= tauMax; ++tau)
        {
            float d = 0.f;
            for (int j = 0; j < win; ++j)
            {
                const float a = frame[(size_t) (tauMax + j)];
                const float b = frame[(size_t) (tauMax + j - tau)];
                d += (a - b) * (a - b);
            }
            running += d;
            cmnd[(size_t) tau] = running > 1e-12f ? d * (float) tau / running : 1.f;
        }

        // First dip below threshold, then walk down to its local minimum
        int found = -1;
        for (int t = tauMin; t < tauMax; ++t)
        {
            if (cmnd[(size_t) t] < 0.2f)
            {
                while (t + 1 < tauMax && cmnd[(size_t) t + 1] < cmnd[(size_t) t]) ++t;
                found = t;
                break;
            }
        }
        if (found < 0) { f0 = 0.f; return; }

        // Parabolic interpolation for sub-sample accuracy
        float better = (float) found;
        if (found > 1 && found < tauMax - 1)
        {
            const float s0 = cmnd[(size_t) found - 1], s1 = cmnd[(size_t) found], s2 = cmnd[(size_t) found + 1];
            const float denom = s0 + s2 - 2.f * s1;
            if (std::abs (denom) > 1e-9f) better += 0.5f * (s0 - s2) / denom;
        }
        f0 = srD / better;
    }

    std::vector<float> ring, frame, cmnd;
    int decim = 4, tauMin = 2, tauMax = 100, win = 300, needed = 400, hop = 128;
    int ringPos = 0, accCount = 0, sinceDetect = 0;
    float srD = 11025.f, acc = 0.f, f0 = 0.f;
    bool updated = false;
};

//==============================================================================
// Dual-tap, cross-faded delay-line pitch shifter (stereo, shared ratio).
// When the correction is ~0 it fades to a fixed-delay dry path so the latency is constant.
class StereoPitchShifter
{
public:
    void prepare (double s)
    {
        sr = (float) s;
        L  = 0.03f * sr;                                   // 30 ms window
        buf[0].assign ((size_t) (s * 0.1) + 8, 0.f);
        buf[1] = buf[0];
        wp = 0; phase = 0.f; wet = 0.f;
    }

    int getLatencySamples() const { return (int) (L * 0.5f) + 2; }

    void tick (float& l, float& r, float ratio, float wetTarget)
    {
        buf[0][(size_t) wp] = l;
        buf[1][(size_t) wp] = r;

        phase += (1.f - ratio) / L;
        phase -= std::floor (phase);
        float p2 = phase + 0.5f;
        p2 -= std::floor (p2);

        const float s1 = std::sin (juce::MathConstants<float>::pi * phase);
        const float s2 = std::sin (juce::MathConstants<float>::pi * p2);
        const float w1 = s1 * s1, w2 = s2 * s2;            // w1 + w2 == 1
        const float d1 = phase * L + 2.f, d2 = p2 * L + 2.f;
        const float dryD = L * 0.5f + 2.f;

        float* io[2] = { &l, &r };
        for (int ch = 0; ch < 2; ++ch)
        {
            const float shifted = w1 * readFrac (buf[ch], wp, d1) + w2 * readFrac (buf[ch], wp, d2);
            const float dry = readFrac (buf[ch], wp, dryD);
            *io[ch] = dry + (shifted - dry) * wet;
        }

        wet += 0.003f * (wetTarget - wet);
        wp = (wp + 1) % (int) buf[0].size();
    }

private:
    std::vector<float> buf[2];
    int wp = 0;
    float sr = 44100.f, L = 1323.f, phase = 0.f, wet = 0.f;
};

//==============================================================================
// Detect -> snap to key/scale -> smooth correction -> shift.
class PitchCorrector
{
public:
    void prepare (double s)
    {
        sr = (float) s;
        detector.prepare (s);
        shifter.prepare (s);
        corr = targetCorr = 0.f;
        voiced = false;
    }

    int getLatencySamples() const { return shifter.getLatencySamples(); }

    void setScale (int keyIndex, int scaleIndex) { key = keyIndex; scale = scaleIndex; }

    // strength: 0..1 (how far to move toward the nearest scale note)
    // speedMs : retune time. ~0-10 ms = hard "robot" tune, 100+ ms = natural
    void process (float* l, float* r, int n, float strength, float speedMs)
    {
        const float coef = speedMs <= 0.5f ? 1.f : 1.f - std::exp (-1.f / (speedMs * 0.001f * sr));
        const float relaxCoef = 1.f - std::exp (-1.f / (0.04f * sr));

        for (int i = 0; i < n; ++i)
        {
            detector.push (0.5f * (l[i] + r[i]));

            if (detector.consumeUpdate())
            {
                const float f0 = detector.getF0();
                if (f0 > 0.f && strength > 0.001f)
                {
                    const float midi = 69.f + 12.f * std::log2 (f0 / 440.f);
                    targetCorr = strength * (snapToScale (midi) - midi);
                    voiced = true;
                }
                else
                {
                    voiced = false;
                }
            }

            corr += (voiced ? coef : relaxCoef) * ((voiced ? targetCorr : 0.f) - corr);

            const float ratio = std::exp2 (corr / 12.f);
            shifter.tick (l[i], r[i], ratio, std::abs (corr) > 0.03f ? 1.f : 0.f);
        }
    }

private:
    static int scaleMask (int scale)
    {
        auto make = [] (std::initializer_list<int> pcs) { int m = 0; for (int p : pcs) m |= (1 << p); return m; };
        switch (scale)
        {
            case 1:  return make ({ 0, 2, 4, 5, 7, 9, 11 });   // Major
            case 2:  return make ({ 0, 2, 3, 5, 7, 8, 10 });   // Minor
            case 3:  return make ({ 0, 3, 5, 7, 10 });         // Minor pentatonic
            case 4:  return make ({ 0, 2, 4, 7, 9 });          // Major pentatonic
            default: return 0xFFF;                             // Chromatic
        }
    }

    float snapToScale (float midi) const
    {
        const int mask = scaleMask (scale);
        const int base = (int) std::floor (midi);
        float best = midi, bestDist = 1e9f;
        for (int n = base - 3; n <= base + 4; ++n)
        {
            const int pc = (((n - key) % 12) + 12) % 12;
            if (mask & (1 << pc))
            {
                const float d = std::abs ((float) n - midi);
                if (d < bestDist) { bestDist = d; best = (float) n; }
            }
        }
        return best;
    }

    PitchDetector detector;
    StereoPitchShifter shifter;
    float sr = 44100.f, corr = 0.f, targetCorr = 0.f;
    int key = 0, scale = 0;
    bool voiced = false;
};
} // namespace vc
