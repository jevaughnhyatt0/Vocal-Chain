#pragma once
#include <juce_core/juce_core.h>
#include <array>

// All members MUST stay floats: lerpPreset() treats the struct as a float array.
// Default values = "neutral" (everything off). The Amount knob blends neutral -> preset.
struct Preset
{
    // Corrective / tone EQ
    float hpHz          = 20.f;
    float mudDb         = 0.f;     // 300 Hz peak
    float midDb         = 0.f;     // 1.5 kHz peak (nasal/forward)
    float presDb        = 0.f;     // 4 kHz peak
    float airDb         = 0.f;     // 10 kHz high shelf
    float lpHz          = 20000.f;
    // Compressor
    float compThreshDb  = 0.f;
    float compRatio     = 1.f;
    float compAttackMs  = 10.f;
    float compReleaseMs = 100.f;
    float makeupDb      = 0.f;
    // De-esser
    float deEss         = 0.f;     // 0..1
    // Saturation / bitcrush
    float satDrive      = 0.f;     // 0..1
    float satMix        = 0.f;     // 0..1
    float crush         = 0.f;     // 0..1
    // Doubler
    float doubleMix     = 0.f;
    float doubleDepthMs = 8.f;
    // Ping-pong delay
    float delayMix      = 0.f;
    float delayMs       = 300.f;
    float delayFb       = 0.3f;
    // Reverb
    float reverbMix     = 0.f;
    float reverbSize    = 0.5f;
    float reverbDamp    = 0.5f;
    // Pitch correction (key/scale are separate plugin parameters)
    float tuneStrength  = 0.f;     // 0..1, how far to snap toward the scale
    float tuneSpeedMs   = 50.f;    // retune time: 0-10 = hard "robot" tune, 100+ = natural
};

static_assert (sizeof (Preset) % sizeof (float) == 0, "Preset must contain only floats");

inline Preset lerpPreset (const Preset& a, const Preset& b, float t)
{
    constexpr size_t n = sizeof (Preset) / sizeof (float);
    Preset out;
    const auto* pa = reinterpret_cast<const float*> (&a);
    const auto* pb = reinterpret_cast<const float*> (&b);
    auto* po = reinterpret_cast<float*> (&out);
    for (size_t i = 0; i < n; ++i)
        po[i] = pa[i] + (pb[i] - pa[i]) * t;
    return out;
}

struct NamedPreset { const char* name; Preset p; };

// UI labels are generic "style" names. Internal reference artist in the comment.
// Designators must stay in the same order as the struct members above.
inline const std::array<NamedPreset, 10>& getPresets()
{
    static const std::array<NamedPreset, 10> presets {{
        // Travis Scott
        { "Wide Dark Tuned", {
            .hpHz = 100.f, .mudDb = -2.f, .midDb = 0.f, .presDb = 1.f, .airDb = 2.f, .lpHz = 12000.f,
            .compThreshDb = -22.f, .compRatio = 4.f, .compAttackMs = 8.f, .compReleaseMs = 120.f, .makeupDb = 5.f,
            .deEss = 0.5f, .satDrive = 0.5f, .satMix = 0.4f, .crush = 0.f,
            .doubleMix = 0.5f, .doubleDepthMs = 12.f,
            .delayMix = 0.3f, .delayMs = 375.f, .delayFb = 0.45f,
            .reverbMix = 0.35f, .reverbSize = 0.85f, .reverbDamp = 0.7f,
            .tuneStrength = 1.0f, .tuneSpeedMs = 5.f } },
        // Drake
        { "Clean Smooth Upfront", {
            .hpHz = 90.f, .mudDb = -2.f, .midDb = 0.f, .presDb = 1.5f, .airDb = 3.f, .lpHz = 20000.f,
            .compThreshDb = -18.f, .compRatio = 3.f, .compAttackMs = 15.f, .compReleaseMs = 100.f, .makeupDb = 3.f,
            .deEss = 0.5f, .satDrive = 0.15f, .satMix = 0.2f, .crush = 0.f,
            .doubleMix = 0.15f, .doubleDepthMs = 8.f,
            .delayMix = 0.12f, .delayMs = 180.f, .delayFb = 0.2f,
            .reverbMix = 0.15f, .reverbSize = 0.4f, .reverbDamp = 0.5f,
            .tuneStrength = 0.35f, .tuneSpeedMs = 80.f } },
        // Kid LAROI
        { "Raw Emotive Pop", {
            .hpHz = 100.f, .mudDb = -1.5f, .midDb = 2.f, .presDb = 2.f, .airDb = 1.f, .lpHz = 20000.f,
            .compThreshDb = -20.f, .compRatio = 3.5f, .compAttackMs = 10.f, .compReleaseMs = 100.f, .makeupDb = 4.f,
            .deEss = 0.4f, .satDrive = 0.3f, .satMix = 0.3f, .crush = 0.f,
            .doubleMix = 0.2f, .doubleDepthMs = 8.f,
            .delayMix = 0.15f, .delayMs = 250.f, .delayFb = 0.25f,
            .reverbMix = 0.18f, .reverbSize = 0.5f, .reverbDamp = 0.5f,
            .tuneStrength = 0.3f, .tuneSpeedMs = 100.f } },
        // Jane Remover
        { "Crushed Glitch", {
            .hpHz = 150.f, .mudDb = -3.f, .midDb = 1.f, .presDb = 4.f, .airDb = 5.f, .lpHz = 20000.f,
            .compThreshDb = -26.f, .compRatio = 8.f, .compAttackMs = 3.f, .compReleaseMs = 60.f, .makeupDb = 8.f,
            .deEss = 0.3f, .satDrive = 0.9f, .satMix = 0.7f, .crush = 0.5f,
            .doubleMix = 0.5f, .doubleDepthMs = 18.f,
            .delayMix = 0.25f, .delayMs = 90.f, .delayFb = 0.5f,
            .reverbMix = 0.25f, .reverbSize = 0.6f, .reverbDamp = 0.3f,
            .tuneStrength = 1.0f, .tuneSpeedMs = 2.f } },
        // Lil Uzi Vert
        { "Bright Melodic", {
            .hpHz = 110.f, .mudDb = -2.f, .midDb = 1.f, .presDb = 3.f, .airDb = 4.f, .lpHz = 20000.f,
            .compThreshDb = -22.f, .compRatio = 4.f, .compAttackMs = 5.f, .compReleaseMs = 80.f, .makeupDb = 5.f,
            .deEss = 0.5f, .satDrive = 0.4f, .satMix = 0.35f, .crush = 0.f,
            .doubleMix = 0.4f, .doubleDepthMs = 10.f,
            .delayMix = 0.2f, .delayMs = 160.f, .delayFb = 0.3f,
            .reverbMix = 0.22f, .reverbSize = 0.5f, .reverbDamp = 0.4f,
            .tuneStrength = 0.8f, .tuneSpeedMs = 20.f } },
        // Playboi Carti
        { "Dry Gritty Rage", {
            .hpHz = 150.f, .mudDb = -3.f, .midDb = 2.f, .presDb = 3.f, .airDb = 2.f, .lpHz = 16000.f,
            .compThreshDb = -28.f, .compRatio = 8.f, .compAttackMs = 2.f, .compReleaseMs = 60.f, .makeupDb = 9.f,
            .deEss = 0.4f, .satDrive = 0.8f, .satMix = 0.6f, .crush = 0.15f,
            .doubleMix = 0.3f, .doubleDepthMs = 6.f,
            .delayMix = 0.12f, .delayMs = 120.f, .delayFb = 0.25f,
            .reverbMix = 0.05f, .reverbSize = 0.2f, .reverbDamp = 0.5f,
            .tuneStrength = 0.5f, .tuneSpeedMs = 40.f } },
        // Chris Brown
        { "Silky R&B Polish", {
            .hpHz = 90.f, .mudDb = -2.f, .midDb = -0.5f, .presDb = 1.5f, .airDb = 4.f, .lpHz = 20000.f,
            .compThreshDb = -20.f, .compRatio = 3.f, .compAttackMs = 20.f, .compReleaseMs = 140.f, .makeupDb = 4.f,
            .deEss = 0.6f, .satDrive = 0.15f, .satMix = 0.2f, .crush = 0.f,
            .doubleMix = 0.45f, .doubleDepthMs = 10.f,
            .delayMix = 0.18f, .delayMs = 300.f, .delayFb = 0.3f,
            .reverbMix = 0.25f, .reverbSize = 0.6f, .reverbDamp = 0.4f,
            .tuneStrength = 0.5f, .tuneSpeedMs = 60.f } },
        // Juice WRLD
        { "Warm Lo-Fi Emo", {
            .hpHz = 100.f, .mudDb = 0.f, .midDb = 1.f, .presDb = 0.f, .airDb = -2.f, .lpHz = 9000.f,
            .compThreshDb = -20.f, .compRatio = 3.5f, .compAttackMs = 12.f, .compReleaseMs = 120.f, .makeupDb = 4.f,
            .deEss = 0.3f, .satDrive = 0.6f, .satMix = 0.5f, .crush = 0.05f,
            .doubleMix = 0.3f, .doubleDepthMs = 10.f,
            .delayMix = 0.22f, .delayMs = 330.f, .delayFb = 0.4f,
            .reverbMix = 0.3f, .reverbSize = 0.65f, .reverbDamp = 0.65f,
            .tuneStrength = 0.6f, .tuneSpeedMs = 45.f } },
        // Don Toliver
        { "Nasal Spacey Tuned", {
            .hpHz = 110.f, .mudDb = -2.f, .midDb = 4.f, .presDb = 1.f, .airDb = 3.f, .lpHz = 15000.f,
            .compThreshDb = -22.f, .compRatio = 4.f, .compAttackMs = 8.f, .compReleaseMs = 100.f, .makeupDb = 5.f,
            .deEss = 0.5f, .satDrive = 0.35f, .satMix = 0.3f, .crush = 0.f,
            .doubleMix = 0.5f, .doubleDepthMs = 14.f,
            .delayMix = 0.3f, .delayMs = 400.f, .delayFb = 0.45f,
            .reverbMix = 0.4f, .reverbSize = 0.8f, .reverbDamp = 0.6f,
            .tuneStrength = 0.9f, .tuneSpeedMs = 12.f } },
        // Slayr (placeholder until reference tracks are provided)
        { "Hyper Bright", {
            .hpHz = 160.f, .mudDb = -3.f, .midDb = 0.f, .presDb = 4.f, .airDb = 6.f, .lpHz = 20000.f,
            .compThreshDb = -24.f, .compRatio = 6.f, .compAttackMs = 4.f, .compReleaseMs = 70.f, .makeupDb = 7.f,
            .deEss = 0.4f, .satDrive = 0.6f, .satMix = 0.5f, .crush = 0.3f,
            .doubleMix = 0.5f, .doubleDepthMs = 16.f,
            .delayMix = 0.2f, .delayMs = 140.f, .delayFb = 0.35f,
            .reverbMix = 0.3f, .reverbSize = 0.5f, .reverbDamp = 0.3f,
            .tuneStrength = 1.0f, .tuneSpeedMs = 3.f } },
    }};
    return presets;
}

inline juce::StringArray getPresetNames()
{
    juce::StringArray names;
    for (auto& p : getPresets())
        names.add (p.name);
    return names;
}
