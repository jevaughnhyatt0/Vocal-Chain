#include "PluginProcessor.h"
#include "PluginEditor.h"

using Coeffs = juce::dsp::IIR::Coefficients<float>;

juce::AudioProcessorValueTreeState::ParameterLayout VocalChainProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    layout.add (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { "preset", 1 }, "Preset", getPresetNames(), 0));

    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "amount", 1 }, "Amount",
        juce::NormalisableRange<float> (0.f, 1.f, 0.001f), 1.f));

    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "inGain", 1 }, "Input Gain",
        juce::NormalisableRange<float> (-24.f, 24.f, 0.1f), 0.f));

    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "outGain", 1 }, "Output Gain",
        juce::NormalisableRange<float> (-24.f, 24.f, 0.1f), 0.f));

    layout.add (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { "key", 1 }, "Key",
        juce::StringArray { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" }, 0));

    layout.add (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { "scale", 1 }, "Scale",
        juce::StringArray { "Chromatic", "Major", "Minor", "Minor Pentatonic", "Major Pentatonic" }, 0));

    return layout;
}

VocalChainProcessor::VocalChainProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createLayout())
{
    presetParam  = apvts.getRawParameterValue ("preset");
    amountParam  = apvts.getRawParameterValue ("amount");
    inGainParam  = apvts.getRawParameterValue ("inGain");
    outGainParam = apvts.getRawParameterValue ("outGain");
    keyParam     = apvts.getRawParameterValue ("key");
    scaleParam   = apvts.getRawParameterValue ("scale");
}

bool VocalChainProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    return layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo()
        && layouts.getMainInputChannelSet()  == layouts.getMainOutputChannelSet();
}

void VocalChainProcessor::prepareToPlay (double sampleRate, int)
{
    sr = sampleRate;

    for (auto* f : { &hp, &mud, &mid, &pres, &air, &lp })
        f->reset();

    tuner.prepare (sr);
    setLatencySamples (tuner.getLatencySamples());
    comp.prepare (sr);
    deEsser.prepare (sr);
    doubler.prepare (sr);
    delay.prepare (sr);
    reverb.setSampleRate (sr);
    reverb.reset();

    lastPreset = -1;   // force coefficient rebuild on the next block
    prevIn = prevOut = 1.f;
}

// NOTE: builds new filter coefficients (heap allocation). It only runs when the preset or
// Amount changes, which is fine for v1; move to a lock-free pending-coefficients swap later.
void VocalChainProcessor::updateChain (const Preset& p)
{
    const auto clampHz = [this] (float f) { return juce::jlimit (20.f, (float) (0.45 * sr), f); };
    const auto gain = [] (float db) { return juce::Decibels::decibelsToGain (db); };

    hp.setCoefficients  (Coeffs::makeHighPass  (sr, clampHz (p.hpHz)));
    mud.setCoefficients (Coeffs::makePeakFilter (sr, 300.f,  1.0f, gain (p.mudDb)));
    mid.setCoefficients (Coeffs::makePeakFilter (sr, 1500.f, 0.9f, gain (p.midDb)));
    pres.setCoefficients(Coeffs::makePeakFilter (sr, 4000.f, 0.8f, gain (p.presDb)));
    air.setCoefficients (Coeffs::makeHighShelf  (sr, 10000.f, 0.7f, gain (p.airDb)));
    lp.setCoefficients  (Coeffs::makeLowPass    (sr, clampHz (p.lpHz)));

    comp.set (p.compThreshDb, p.compRatio, p.compAttackMs, p.compReleaseMs, p.makeupDb);

    juce::Reverb::Parameters rp;
    rp.roomSize   = p.reverbSize;
    rp.damping    = p.reverbDamp;
    rp.wetLevel   = p.reverbMix * 0.35f;
    rp.dryLevel   = 1.0f;
    rp.width      = 1.0f;
    rp.freezeMode = 0.f;
    reverb.setParameters (rp);

    cur = p;
}

void VocalChainProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    if (buffer.getNumChannels() < 2 || n == 0) return;

    const int presetIdx = juce::jlimit (0, (int) getPresets().size() - 1, (int) presetParam->load());
    const float amount = amountParam->load();

    if (presetIdx != lastPreset || amount != lastAmount)
    {
        updateChain (lerpPreset (Preset {}, getPresets()[(size_t) presetIdx].p, amount));
        lastPreset = presetIdx;
        lastAmount = amount;
    }

    const float inG  = juce::Decibels::decibelsToGain (inGainParam->load());
    const float outG = juce::Decibels::decibelsToGain (outGainParam->load());

    buffer.applyGainRamp (0, n, prevIn, inG);
    prevIn = inG;

    float* l = buffer.getWritePointer (0);
    float* r = buffer.getWritePointer (1);

    // 0: clean up, then pitch correction (before dynamics/saturation so detection stays reliable)
    hp.process (l, r, n);
    tuner.setScale ((int) keyParam->load(), (int) scaleParam->load());
    tuner.process (l, r, n, cur.tuneStrength, cur.tuneSpeedMs);

    // 1-3: tone
    mud.process (l, r, n);
    mid.process (l, r, n);

    // 4-5: dynamics
    comp.process (l, r, n);
    deEsser.process (l, r, n, cur.deEss);

    // 6: colour
    vc::saturate (l, n, cur.satDrive, cur.satMix);
    vc::saturate (r, n, cur.satDrive, cur.satMix);
    crusher.process (l, 0, n, cur.crush);
    crusher.process (r, 1, n, cur.crush);

    // 7: tone shaping after colour
    pres.process (l, r, n);
    air.process (l, r, n);
    lp.process (l, r, n);

    // 8-10: width and space
    doubler.process (l, r, n, cur.doubleMix, cur.doubleDepthMs);
    delay.process (l, r, n, cur.delayMix, cur.delayMs, cur.delayFb);
    reverb.processStereo (l, r, n);

    buffer.applyGainRamp (0, n, prevOut, outG);
    prevOut = outG;
}

juce::AudioProcessorEditor* VocalChainProcessor::createEditor()
{
    return new VocalChainEditor (*this);
}

void VocalChainProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void VocalChainProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new VocalChainProcessor();
}
