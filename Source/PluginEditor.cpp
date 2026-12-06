#include "PluginEditor.h"

VocalChainEditor::VocalChainEditor (VocalChainProcessor& p)
    : AudioProcessorEditor (&p), proc (p)
{
    presetBox.addItemList (getPresetNames(), 1);
    keyBox.addItemList (juce::StringArray { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" }, 1);
    scaleBox.addItemList (juce::StringArray { "Chromatic", "Major", "Minor", "Minor Pentatonic", "Major Pentatonic" }, 1);
    addAndMakeVisible (presetBox);
    addAndMakeVisible (keyBox);
    addAndMakeVisible (scaleBox);

    auto setup = [this] (juce::Slider& s, juce::Label& l, const juce::String& text)
    {
        s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        s.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 70, 20);
        addAndMakeVisible (s);

        l.setText (text, juce::dontSendNotification);
        l.setJustificationType (juce::Justification::centred);
        addAndMakeVisible (l);
    };

    setup (inKnob,     inLabel,     "Input");
    setup (amountKnob, amountLabel, "Amount");
    setup (outKnob,    outLabel,    "Output");

    presetAttach = std::make_unique<ComboAttach>  (proc.apvts, "preset",  presetBox);
    keyAttach    = std::make_unique<ComboAttach>  (proc.apvts, "key",     keyBox);
    scaleAttach  = std::make_unique<ComboAttach>  (proc.apvts, "scale",   scaleBox);
    amountAttach = std::make_unique<SliderAttach> (proc.apvts, "amount",  amountKnob);
    inAttach     = std::make_unique<SliderAttach> (proc.apvts, "inGain",  inKnob);
    outAttach    = std::make_unique<SliderAttach> (proc.apvts, "outGain", outKnob);

    setSize (460, 320);
}

void VocalChainEditor::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (0xff15151c));
    g.setColour (juce::Colours::white);
    g.setFont (juce::FontOptions (22.f, juce::Font::bold));
    g.drawText ("VocalChain", getLocalBounds().removeFromTop (44), juce::Justification::centred);
}

void VocalChainEditor::resized()
{
    auto area = getLocalBounds().reduced (20);
    area.removeFromTop (34);

    presetBox.setBounds (area.removeFromTop (30));
    area.removeFromTop (8);

    auto row = area.removeFromTop (28);
    keyBox.setBounds (row.removeFromLeft (row.getWidth() / 3 - 4));
    row.removeFromLeft (8);
    scaleBox.setBounds (row);
    area.removeFromTop (14);

    const int w = area.getWidth() / 3;
    auto place = [&] (juce::Label& l, juce::Slider& s)
    {
        auto col = area.removeFromLeft (w);
        l.setBounds (col.removeFromTop (20));
        s.setBounds (col);
    };
    place (inLabel, inKnob);
    place (amountLabel, amountKnob);
    place (outLabel, outKnob);
}
