#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <vector>
#include <cmath>

namespace vc
{
// Stereo pair of IIR filters sharing one set of coefficients.
struct StereoFilter
{
    std::array<juce::dsp::IIR::Filter<float>, 2> f;

    void setCoefficients (juce::dsp::IIR::Coefficients<float>::Ptr c)
    {
        for (auto& x : f) x.coefficients = c;
    }
    void reset() { for (auto& x : f) x.reset(); }

    void process (float* l, float* r, int n)
    {
        for (int i = 0; i < n; ++i)
        {
            l[i] = f[0].processSample (l[i]);
            r[i] = f[1].processSample (r[i]);
        }
    }
};

// Linear-interpolated read from a circular buffer, `delay` samples behind `wp`.
inline float readFrac (const std::vector<float>& b, int wp, float delay)
{
    const int size = (int) b.size();
    float pos = (float) wp - delay;
    while (pos < 0.f) pos += (float) size;
    const int i0 = (int) pos % size;
    const int i1 = (i0 + 1) % size;
    const float frac = pos - std::floor (pos);
    return b[(size_t) i0] + (b[(size_t) i1] - b[(size_t) i0]) * frac;
}

// Stereo-linked feed-forward compressor
class Compressor
{
public:
    void prepare (double sr) { sampleRate = (float) sr; env = 0.f; }

    void set (float threshDb, float ratioIn, float attackMs, float releaseMs, float makeupDb)
    {
        thresh  = threshDb;
        ratio   = juce::jmax (1.f, ratioIn);
        attCoef = std::exp (-1.f / (0.001f * juce::jmax (0.1f, attackMs)  * sampleRate));
        relCoef = std::exp (-1.f / (0.001f * juce::jmax (1.0f, releaseMs) * sampleRate));
        makeup  = juce::Decibels::decibelsToGain (makeupDb);
    }

    void process (float* l, float* r, int n)
    {
        for (int i = 0; i < n; ++i)
        {
            const float level = std::max (std::abs (l[i]), std::abs (r[i]));
            const float coef = level > env ? attCoef : relCoef;
            env = coef * env + (1.f - coef) * level;

            const float db   = juce::Decibels::gainToDecibels (env, -100.f);
            const float over = db - thresh;
            const float gr   = over > 0.f ? over * (1.f - 1.f / ratio) : 0.f;
            const float g    = juce::Decibels::decibelsToGain (-gr) * makeup;
            l[i] *= g;
            r[i] *= g;
        }
    }

private:
    float sampleRate = 44100.f, env = 0.f, thresh = 0.f, ratio = 1.f;
    float attCoef = 0.f, relCoef = 0.f, makeup = 1.f;
};

// Split-band de-esser: reduces only the part of the signal above ~6.5 kHz
class DeEsser
{
public:
    void prepare (double sr)
    {
        auto c = juce::dsp::IIR::Coefficients<float>::makeLowPass (sr, 6500.f);
        for (auto& x : lp) { x.coefficients = c; x.reset(); }
        env = 0.f;
        attCoef = std::exp (-1.f / (0.001f * (float) sr));
        relCoef = std::exp (-1.f / (0.05f  * (float) sr));
    }

    void process (float* l, float* r, int n, float amount)
    {
        if (amount <= 0.001f) return;
        const float ratio = 1.f + amount * 5.f;

        for (int i = 0; i < n; ++i)
        {
            const float lowL = lp[0].processSample (l[i]);
            const float lowR = lp[1].processSample (r[i]);
            const float hiL = l[i] - lowL;
            const float hiR = r[i] - lowR;

            const float level = std::max (std::abs (hiL), std::abs (hiR));
            const float coef = level > env ? attCoef : relCoef;
            env = coef * env + (1.f - coef) * level;

            const float over = juce::Decibels::gainToDecibels (env, -100.f) - (-28.f);
            const float gr = over > 0.f ? over * (1.f - 1.f / ratio) : 0.f;
            const float g = juce::Decibels::decibelsToGain (-gr);

            l[i] = lowL + hiL * g;
            r[i] = lowR + hiR * g;
        }
    }

private:
    std::array<juce::dsp::IIR::Filter<float>, 2> lp;
    float env = 0.f, attCoef = 0.f, relCoef = 0.f;
};

// tanh waveshaper with dry/wet mix
inline void saturate (float* d, int n, float drive, float mix)
{
    if (mix <= 0.001f) return;
    const float g = 1.f + drive * 8.f;
    const float norm = 1.f / std::tanh (g);
    for (int i = 0; i < n; ++i)
    {
        const float x = d[i];
        const float w = std::tanh (x * g) * norm;
        d[i] = x + (w - x) * mix;
    }
}

// Bit-depth reduction + sample-and-hold downsampling
class BitCrusher
{
public:
    void process (float* d, int ch, int n, float amount)
    {
        if (amount <= 0.001f) return;
        const float bits = 16.f - amount * 10.f;
        const float levels = std::pow (2.f, bits - 1.f);
        const int hold = 1 + (int) (amount * 3.f);

        for (int i = 0; i < n; ++i)
        {
            if (count[ch] <= 0)
            {
                held[ch] = std::round (d[i] * levels) / levels;
                count[ch] = hold;
            }
            --count[ch];
            d[i] = held[ch];
        }
    }

private:
    float held[2] {};
    int count[2] {};
};

// Two modulated short delays panned L/R: a cheap vocal "double" for width
class Doubler
{
public:
    void prepare (double s)
    {
        sr = (float) s;
        buf.assign ((size_t) (s * 0.1) + 4, 0.f);
        wp = 0; phaseA = 0.f; phaseB = 0.25f;
    }

    void process (float* l, float* r, int n, float mix, float depthMs)
    {
        const int size = (int) buf.size();
        for (int i = 0; i < n; ++i)
        {
            buf[(size_t) wp] = 0.5f * (l[i] + r[i]);

            phaseA += 0.40f / sr; if (phaseA >= 1.f) phaseA -= 1.f;
            phaseB += 0.53f / sr; if (phaseB >= 1.f) phaseB -= 1.f;
            const float a = std::sin (juce::MathConstants<float>::twoPi * phaseA);
            const float b = std::sin (juce::MathConstants<float>::twoPi * phaseB);

            const float dl = (14.f + depthMs * 0.5f * a) * 0.001f * sr;
            const float dr = (21.f + depthMs * 0.5f * b) * 0.001f * sr;

            l[i] += readFrac (buf, wp, dl) * mix * 0.7f;
            r[i] += readFrac (buf, wp, dr) * mix * 0.7f;
            wp = (wp + 1) % size;
        }
    }

private:
    std::vector<float> buf;
    int wp = 0;
    float sr = 44100.f, phaseA = 0.f, phaseB = 0.f;
};

// Ping-pong delay with a darkened feedback path and smoothed delay time
class PingPongDelay
{
public:
    void prepare (double s)
    {
        sr = (float) s;
        bl.assign ((size_t) (s * 2.5) + 4, 0.f);
        br = bl;
        wp = 0; cur = 0.3f * sr; lpL = lpR = 0.f;
    }

    void process (float* l, float* r, int n, float mix, float ms, float fb)
    {
        const int size = (int) bl.size();
        const float target = juce::jlimit (1.f, (float) size - 2.f, ms * 0.001f * sr);

        for (int i = 0; i < n; ++i)
        {
            cur += 0.0005f * (target - cur);
            const float dl = readFrac (bl, wp, cur);
            const float dr = readFrac (br, wp, cur);
            lpL += 0.5f * (dl - lpL);
            lpR += 0.5f * (dr - lpR);

            bl[(size_t) wp] = 0.5f * (l[i] + r[i]) + lpR * fb;
            br[(size_t) wp] = lpL * fb;

            l[i] += dl * mix;
            r[i] += dr * mix;
            wp = (wp + 1) % size;
        }
    }

private:
    std::vector<float> bl, br;
    int wp = 0;
    float sr = 44100.f, cur = 0.f, lpL = 0.f, lpR = 0.f;
};
} // namespace vc
