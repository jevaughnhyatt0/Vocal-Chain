#pragma once
#include "PluginProcessor.h"

class VocalChainEditor : public juce::AudioProcessorEditor
{
public:
    explicit VocalChainEditor (VocalChainProcessor&);
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    VocalChainProcessor& proc;

    juce::ComboBox presetBox, keyBox, scaleBox;
    juce::Slider amountKnob, inKnob, outKnob;
    juce::Label amountLabel, inLabel, outLabel;

    using SliderAttach = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ComboAttach  = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    // Declared last so they are destroyed before the components they point at
    std::unique_ptr<ComboAttach> presetAttach, keyAttach, scaleAttach;
    std::unique_ptr<SliderAttach> amountAttach, inAttach, outAttach;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VocalChainEditor)
};
