#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"

class PonyBeatbreakerAudioProcessorEditor : public juce::AudioProcessorEditor,
                                            private juce::Timer
{
public:
    explicit PonyBeatbreakerAudioProcessorEditor(PonyBeatbreakerAudioProcessor&);
    ~PonyBeatbreakerAudioProcessorEditor() override = default;

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;

    PonyBeatbreakerAudioProcessor& audioProcessor;

    juce::Label titleLabel;
    juce::ComboBox presetBox;
    juce::TextButton pureBeatButton { "PURE BEAT" };

    juce::Slider chaosSlider;
    juce::Label chaosLabel;

    juce::TextButton warpToggle { "TEMPO WARP" };
    juce::Slider warpDepthSlider;

    juce::TextButton pitchToggle { "CHAOS PITCH" };
    juce::Slider pitchAmtSlider;

    juce::TextButton earFlipToggle { "EAR FLIP" };
    juce::Slider earFlipSpdSlider;

    juce::TextButton stutterToggle { "STUTTER & GATE" };
    juce::Slider stutterChopSlider;

    juce::TextButton fatToggle { "SATURATION & FILTER" };
    juce::Slider fatDriveSlider;

    using ButtonAttachment = juce::AudioProcessorValueTreeState::ButtonAttachment;
    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;

    std::unique_ptr<ButtonAttachment> pureBeatAtt;
    std::unique_ptr<SliderAttachment> chaosAtt;

    std::unique_ptr<ButtonAttachment> warpToggleAtt;
    std::unique_ptr<SliderAttachment> warpDepthAtt;

    std::unique_ptr<ButtonAttachment> pitchToggleAtt;
    std::unique_ptr<SliderAttachment> pitchAmtAtt;

    std::unique_ptr<ButtonAttachment> earFlipToggleAtt;
    std::unique_ptr<SliderAttachment> earFlipSpdAtt;

    std::unique_ptr<ButtonAttachment> stutterToggleAtt;
    std::unique_ptr<SliderAttachment> stutterChopAtt;

    std::unique_ptr<ButtonAttachment> fatToggleAtt;
    std::unique_ptr<SliderAttachment> fatDriveAtt;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PonyBeatbreakerAudioProcessorEditor)
};
