#include "PluginEditor.h"

PonyBeatbreakerAudioProcessorEditor::PonyBeatbreakerAudioProcessorEditor(PonyBeatbreakerAudioProcessor& p)
    : AudioProcessorEditor(&p), audioProcessor(p)
{
    setSize(760, 440);

    titleLabel.setText("PONY BEATBREAKER // VST3", juce::dontSendNotification);
    titleLabel.setFont(juce::Font(20.0f, juce::Font::bold));
    titleLabel.setColour(juce::Label::textColourId, juce::Colours::white);
    addAndMakeVisible(titleLabel);

    for (int i = 0; i < audioProcessor.getNumPrograms(); ++i)
        presetBox.addItem(audioProcessor.getProgramName(i), i + 1);

    presetBox.setSelectedId(1, juce::dontSendNotification);
    presetBox.onChange = [this]() {
        const int idx = presetBox.getSelectedId() - 1;
        if (idx >= 0)
            audioProcessor.setCurrentProgram(idx);
    };
    addAndMakeVisible(presetBox);

    pureBeatButton.setClickingTogglesState(true);
    pureBeatButton.setColour(juce::TextButton::buttonOnColourId, juce::Colour(0xffd9385a));
    addAndMakeVisible(pureBeatButton);

    chaosLabel.setText("Органика <-> Хаос", juce::dontSendNotification);
    chaosLabel.setColour(juce::Label::textColourId, juce::Colours::lightgrey);
    addAndMakeVisible(chaosLabel);

    chaosSlider.setSliderStyle(juce::Slider::LinearHorizontal);
    chaosSlider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 64, 22);
    addAndMakeVisible(chaosSlider);

    auto configureModule = [this](juce::TextButton& btn, juce::Slider& sld, const juce::String& suffix) {
        btn.setClickingTogglesState(true);
        btn.setColour(juce::TextButton::buttonOnColourId, juce::Colour(0xff27a879));
        addAndMakeVisible(btn);

        sld.setSliderStyle(juce::Slider::LinearHorizontal);
        sld.setTextBoxStyle(juce::Slider::TextBoxRight, false, 64, 22);
        sld.setTextValueSuffix(suffix);
        addAndMakeVisible(sld);
    };

    configureModule(warpToggle, warpDepthSlider, "");
    configureModule(pitchToggle, pitchAmtSlider, "");
    configureModule(earFlipToggle, earFlipSpdSlider, "");
    configureModule(stutterToggle, stutterChopSlider, "");
    configureModule(fatToggle, fatDriveSlider, "");

    auto& apvts = audioProcessor.apvts;
    pureBeatAtt = std::make_unique<ButtonAttachment>(apvts, "pure_beat", pureBeatButton);
    chaosAtt = std::make_unique<SliderAttachment>(apvts, "organic_chaos", chaosSlider);

    warpToggleAtt = std::make_unique<ButtonAttachment>(apvts, "warp_on", warpToggle);
    warpDepthAtt = std::make_unique<SliderAttachment>(apvts, "warp_depth", warpDepthSlider);

    pitchToggleAtt = std::make_unique<ButtonAttachment>(apvts, "pitch_on", pitchToggle);
    pitchAmtAtt = std::make_unique<SliderAttachment>(apvts, "pitch_amt", pitchAmtSlider);

    earFlipToggleAtt = std::make_unique<ButtonAttachment>(apvts, "earflip_on", earFlipToggle);
    earFlipSpdAtt = std::make_unique<SliderAttachment>(apvts, "earflip_spd", earFlipSpdSlider);

    stutterToggleAtt = std::make_unique<ButtonAttachment>(apvts, "stutter_on", stutterToggle);
    stutterChopAtt = std::make_unique<SliderAttachment>(apvts, "stutter_chop", stutterChopSlider);

    fatToggleAtt = std::make_unique<ButtonAttachment>(apvts, "fat_on", fatToggle);
    fatDriveAtt = std::make_unique<SliderAttachment>(apvts, "fat_drive", fatDriveSlider);

    startTimerHz(20);
}

void PonyBeatbreakerAudioProcessorEditor::timerCallback()
{
    repaint();
}

void PonyBeatbreakerAudioProcessorEditor::paint(juce::Graphics& g)
{
    g.fillAll(juce::Colour(0xff14121d));

    g.setColour(juce::Colour(0xff221e31));
    g.fillRoundedRectangle(14.0f, 14.0f, static_cast<float>(getWidth() - 28), static_cast<float>(getHeight() - 28), 12.0f);

    g.setColour(juce::Colour(0xff433961));
    g.drawRoundedRectangle(14.0f, 14.0f, static_cast<float>(getWidth() - 28), static_cast<float>(getHeight() - 28), 12.0f, 1.5f);

    g.setColour(juce::Colour(0xff9b8ec2));
    g.setFont(juce::Font(12.0f));
    g.drawText("Bass Safe (<120Hz Center)  |  Soft Ceiling Output",
               28, getHeight() - 36, getWidth() - 56, 20, juce::Justification::centredLeft);
}

void PonyBeatbreakerAudioProcessorEditor::resized()
{
    auto bounds = getLocalBounds().reduced(24);

    auto topRow = bounds.removeFromTop(38);
    titleLabel.setBounds(topRow.removeFromLeft(250));
    pureBeatButton.setBounds(topRow.removeFromRight(125));
    topRow.removeFromRight(10);
    presetBox.setBounds(topRow);

    bounds.removeFromTop(12);
    auto chaosRow = bounds.removeFromTop(30);
    chaosLabel.setBounds(chaosRow.removeFromLeft(155));
    chaosSlider.setBounds(chaosRow);

    bounds.removeFromTop(14);

    struct RowPair { juce::TextButton* btn; juce::Slider* sld; };
    RowPair rows[] = {
        { &warpToggle, &warpDepthSlider },
        { &pitchToggle, &pitchAmtSlider },
        { &earFlipToggle, &earFlipSpdSlider },
        { &stutterToggle, &stutterChopSlider },
        { &fatToggle, &fatDriveSlider }
    };

    for (auto& r : rows)
    {
        auto row = bounds.removeFromTop(42);
        r.btn->setBounds(row.removeFromLeft(195));
        row.removeFromLeft(12);
        r.sld->setBounds(row);
        bounds.removeFromTop(8);
    }
}
