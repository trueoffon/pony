#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <vector>

struct PresetSpec
{
    const char* name;
    bool warpOn;
    float warpDepth;
    bool pitchOn;
    float pitchAmount;
    bool earFlipOn;
    float earFlipSpeed;
    bool stutterOn;
    float stutterChop;
    bool fatOn;
    float fatDrive;
    float organicChaos; // 0.0 = Органика, 1.0 = Хаос
};

class PonyBeatbreakerAudioProcessor : public juce::AudioProcessor
{
public:
    PonyBeatbreakerAudioProcessor();
    ~PonyBeatbreakerAudioProcessor() override = default;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;

   #ifndef JucePlugin_PreferredChannelConfigurations
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
   #endif

    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override;

    const juce::String getName() const override;

    bool acceptsMidi() const override;
    bool producesMidi() const override;
    bool isMidiEffect() const override;
    double getTailLengthSeconds() const override;

    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram(int index) override;
    const juce::String getProgramName(int index) override;
    void changeProgramName(int index, const juce::String& newName) override;

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;

    // Состояние активности модулей для индикации в интерфейсе
    std::atomic<bool> warpActivePulse { false };
    std::atomic<bool> pitchActivePulse { false };
    std::atomic<bool> earFlipActivePulse { false };
    std::atomic<bool> stutterActivePulse { false };
    std::atomic<bool> fatActivePulse { false };

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
    void applyPreset(int index);
    void resetTransientState();
    float softClipSample(float x, float ceiling = 0.96f) const noexcept;

    double currentSampleRate = 44100.0;
    uint64_t sampleCounter = 0;

    // Сглаживание параметров и байпаса
    juce::SmoothedValue<float> pureBeatSmooth;
    juce::SmoothedValue<float> warpSmooth;
    juce::SmoothedValue<float> pitchSmooth;
    juce::SmoothedValue<float> earFlipSmooth;
    juce::SmoothedValue<float> stutterSmooth;
    juce::SmoothedValue<float> fatSmooth;
    juce::SmoothedValue<float> chaosSmooth;

    // Кроссовер 120 Гц для Bass Safe (низ в центр, верх/середина в обработку)
    juce::dsp::LinkwitzRileyFilter<float> lowpass120;
    juce::dsp::LinkwitzRileyFilter<float> highpass120;

    // Кольцевой буфер для микро-петель / сбивок (Stutter & Warp)
    std::vector<float> delayBufferL;
    std::vector<float> delayBufferR;
    int writePos = 0;
    int loopLengthSamples = 1024;
    int loopReadPos = 0;

    // Состояние панорамирования и сатурации
    float panPhase = 0.0f;
    float pitchRatioCurrent = 1.0f;
    float pitchRatioTarget = 1.0f;
    uint32_t rngState = 0x5EED1234u;

    float nextRandomUnit() noexcept;

    static const std::array<PresetSpec, 9> presets;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PonyBeatbreakerAudioProcessor)
};
