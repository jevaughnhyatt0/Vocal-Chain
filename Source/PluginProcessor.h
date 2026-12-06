#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "Presets.h"
#include "Dsp.h"
#include "PitchCorrector.h"

class VocalChainProcessor : public juce::AudioProcessor
{
public:
    VocalChainProcessor();
    ~VocalChainProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "VocalChain"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 4.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    juce::AudioProcessorValueTreeState apvts;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void updateChain (const Preset&);

    std::atomic<float>* presetParam = nullptr;
    std::atomic<float>* amountParam = nullptr;
    std::atomic<float>* inGainParam = nullptr;
    std::atomic<float>* outGainParam = nullptr;
    std::atomic<float>* keyParam = nullptr;
    std::atomic<float>* scaleParam = nullptr;

    double sr = 44100.0;
    int lastPreset = -1;
    float lastAmount = -1.f;
    float prevIn = 1.f, prevOut = 1.f;
    Preset cur;

    vc::PitchCorrector tuner;
    vc::StereoFilter hp, mud, mid, pres, air, lp;
    vc::Compressor comp;
    vc::DeEsser deEsser;
    vc::BitCrusher crusher;
    vc::Doubler doubler;
    vc::PingPongDelay delay;
    juce::Reverb reverb;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VocalChainProcessor)
};
