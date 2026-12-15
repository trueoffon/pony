#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <cmath>

const std::array<PresetSpec, 9> PonyBeatbreakerAudioProcessor::presets = {{
    { "01. Cloudsdale Bounce",      true,  0.35f, true,  0.30f, true,  0.35f, false, 0.20f, true,  0.35f, 0.25f },
    { "02. Night Half-Time Warp",    true,  0.65f, true,  0.25f, false, 0.20f, false, 0.15f, true,  0.40f, 0.30f },
    { "03. Stereo Ear-Flip Chop",    false, 0.20f, false, 0.20f, true,  0.55f, true,  0.45f, false, 0.25f, 0.45f },
    { "04. Discord Controlled Storm",true,  0.55f, true,  0.60f, true,  0.65f, true,  0.55f, true,  0.65f, 0.68f },
    { "05. Fat Pony Smash",          false, 0.25f, true,  0.35f, false, 0.20f, true,  0.35f, true,  0.75f, 0.40f },
    { "06. Twilight Groove Flow",    true,  0.25f, true,  0.25f, true,  0.25f, false, 0.15f, true,  0.35f, 0.20f },
    { "07. Pinkie Micro-Roll",       false, 0.20f, true,  0.30f, true,  0.45f, true,  0.65f, true,  0.40f, 0.55f },
    { "08. Celestia Velvet Half",    true,  0.50f, true,  0.20f, false, 0.15f, false, 0.10f, true,  0.35f, 0.30f },
    { "09. Nightmare Controlled Edge", true,  0.55f, true,  0.55f, true,  0.60f, true,  0.55f, true,  0.60f, 0.70f }
}};

PonyBeatbreakerAudioProcessor::PonyBeatbreakerAudioProcessor()
    : AudioProcessor(BusesProperties()
                     .withInput("Input", juce::AudioChannelSet::stereo(), true)
                     .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "PARAMS", createParameterLayout())
{
}

juce::AudioProcessorValueTreeState::ParameterLayout PonyBeatbreakerAudioProcessor::createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    params.push_back(std::make_unique<juce::AudioParameterBool>("pure_beat", "PURE BEAT", false));
    params.push_back(std::make_unique<juce::AudioParameterFloat>("organic_chaos", "Органика <-> Хаос",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.35f));

    params.push_back(std::make_unique<juce::AudioParameterBool>("warp_on", "TEMPO WARP ВКЛ", true));
    params.push_back(std::make_unique<juce::AudioParameterFloat>("warp_depth", "Warp Глубина",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.40f));

    params.push_back(std::make_unique<juce::AudioParameterBool>("pitch_on", "CHAOS PITCH ВКЛ", true));
    params.push_back(std::make_unique<juce::AudioParameterFloat>("pitch_amt", "Pitch Ступени",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.35f));

    params.push_back(std::make_unique<juce::AudioParameterBool>("earflip_on", "EAR FLIP ВКЛ", true));
    params.push_back(std::make_unique<juce::AudioParameterFloat>("earflip_spd", "Ear Flip Скорость",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.40f));

    params.push_back(std::make_unique<juce::AudioParameterBool>("stutter_on", "STUTTER & GATE ВКЛ", false));
    params.push_back(std::make_unique<juce::AudioParameterFloat>("stutter_chop", "Stutter Дроби",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.45f));

    params.push_back(std::make_unique<juce::AudioParameterBool>("fat_on", "SATURATION & FILTER ВКЛ", true));
    params.push_back(std::make_unique<juce::AudioParameterFloat>("fat_drive", "Fat Жир",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.40f));

    return { params.begin(), params.end() };
}

void PonyBeatbreakerAudioProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    currentSampleRate = sampleRate > 0.0 ? sampleRate : 44100.0;
    sampleCounter = 0;

    juce::dsp::ProcessSpec spec;
    spec.sampleRate = currentSampleRate;
    spec.maximumBlockSize = static_cast<juce::uint32>(juce::jmax(1, samplesPerBlock));
    spec.numChannels = 2;

    lowpass120.prepare(spec);
    lowpass120.setType(juce::dsp::LinkwitzRileyFilterType::lowpass);
    lowpass120.setCutoffFrequency(120.0f);

    highpass120.prepare(spec);
    highpass120.setType(juce::dsp::LinkwitzRileyFilterType::highpass);
    highpass120.setCutoffFrequency(120.0f);

    const int maxDelaySamples = static_cast<int>(currentSampleRate * 2.0) + 16;
    delayBufferL.assign(static_cast<size_t>(maxDelaySamples), 0.0f);
    delayBufferR.assign(static_cast<size_t>(maxDelaySamples), 0.0f);
    writePos = 0;
    loopReadPos = 0;
    loopLengthSamples = juce::jmax(64, static_cast<int>(currentSampleRate * 0.0625));

    const double smoothTime = 0.015; // 15 мс плавный переход без щелчков
    pureBeatSmooth.reset(currentSampleRate, smoothTime);
    warpSmooth.reset(currentSampleRate, smoothTime);
    pitchSmooth.reset(currentSampleRate, smoothTime);
    earFlipSmooth.reset(currentSampleRate, smoothTime);
    stutterSmooth.reset(currentSampleRate, smoothTime);
    fatSmooth.reset(currentSampleRate, smoothTime);
    chaosSmooth.reset(currentSampleRate, smoothTime);

    resetTransientState();
}

void PonyBeatbreakerAudioProcessor::releaseResources()
{
    std::fill(delayBufferL.begin(), delayBufferL.end(), 0.0f);
    std::fill(delayBufferR.begin(), delayBufferR.end(), 0.0f);
}

#ifndef JucePlugin_PreferredChannelConfigurations
bool PonyBeatbreakerAudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    if (layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo())
        return false;
    return layouts.getMainInputChannelSet() == juce::AudioChannelSet::stereo();
}
#endif

float PonyBeatbreakerAudioProcessor::nextRandomUnit() noexcept
{
    rngState ^= rngState << 13;
    rngState ^= rngState >> 17;
    rngState ^= rngState << 5;
    return static_cast<float>(rngState) / static_cast<float>(0xFFFFFFFFu);
}

void PonyBeatbreakerAudioProcessor::resetTransientState()
{
    writePos = 0;
    loopReadPos = 0;
    panPhase = 0.0f;
    pitchRatioCurrent = 1.0f;
    pitchRatioTarget = 1.0f;
    std::fill(delayBufferL.begin(), delayBufferL.end(), 0.0f);
    std::fill(delayBufferR.begin(), delayBufferR.end(), 0.0f);
    lowpass120.reset();
    highpass120.reset();
}

float PonyBeatbreakerAudioProcessor::softClipSample(float x, float ceiling) const noexcept
{
    if (ceiling <= 0.05f) ceiling = 0.96f;
    const float scaled = x / ceiling;
    if (scaled > 1.0f) return ceiling * (1.0f - std::exp(-(scaled - 1.0f) * 2.0f) * 0.25f);
    if (scaled < -1.0f) return -ceiling * (1.0f - std::exp(-(-scaled - 1.0f) * 2.0f) * 0.25f);
    return ceiling * std::tanh(scaled);
}

void PonyBeatbreakerAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int totalNumInputChannels = getTotalNumInputChannels();
    const int totalNumOutputChannels = getTotalNumOutputChannels();
    const int numSamples = buffer.getNumSamples();

    for (int i = totalNumInputChannels; i < totalNumOutputChannels; ++i)
        buffer.clear(i, 0, numSamples);

    if (totalNumInputChannels < 2 || totalNumOutputChannels < 2 || numSamples <= 0)
        return;

    const bool pureBeatFlag = apvts.getRawParameterValue("pure_beat")->load() > 0.5f;
    const float chaosRaw = apvts.getRawParameterValue("organic_chaos")->load();

    const bool warpOnFlag = apvts.getRawParameterValue("warp_on")->load() > 0.5f;
    const float warpDepthRaw = apvts.getRawParameterValue("warp_depth")->load();

    const bool pitchOnFlag = apvts.getRawParameterValue("pitch_on")->load() > 0.5f;
    const float pitchAmtRaw = apvts.getRawParameterValue("pitch_amt")->load();

    const bool earFlipOnFlag = apvts.getRawParameterValue("earflip_on")->load() > 0.5f;
    const float earFlipSpdRaw = apvts.getRawParameterValue("earflip_spd")->load();

    const bool stutterOnFlag = apvts.getRawParameterValue("stutter_on")->load() > 0.5f;
    const float stutterChopRaw = apvts.getRawParameterValue("stutter_chop")->load();

    const bool fatOnFlag = apvts.getRawParameterValue("fat_on")->load() > 0.5f;
    const float fatDriveRaw = apvts.getRawParameterValue("fat_drive")->load();

    // Противопоказание: при одновременном включении Warp + Stutter ограничиваем пиковый хаос до 0.70
    float effectiveChaos = chaosRaw;
    if (warpOnFlag && stutterOnFlag && effectiveChaos > 0.70f)
        effectiveChaos = 0.70f;

    pureBeatSmooth.setTargetValue(pureBeatFlag ? 1.0f : 0.0f);
    chaosSmooth.setTargetValue(effectiveChaos);
    warpSmooth.setTargetValue(warpOnFlag ? warpDepthRaw : 0.0f);
    pitchSmooth.setTargetValue(pitchOnFlag ? pitchAmtRaw : 0.0f);
    earFlipSmooth.setTargetValue(earFlipOnFlag ? earFlipSpdRaw : 0.0f);
    stutterSmooth.setTargetValue(stutterOnFlag ? stutterChopRaw : 0.0f);
    fatSmooth.setTargetValue(fatOnFlag ? fatDriveRaw : 0.0f);

    // Сохраняем чистый исходный сигнал для PURE BEAT
    juce::AudioBuffer<float> dryBuffer(2, numSamples);
    dryBuffer.copyFrom(0, 0, buffer, 0, 0, numSamples);
    dryBuffer.copyFrom(1, 0, buffer, 1, 0, numSamples);

    // Разделение на низ (<120 Гц, Bass Safe) и верх/середину (>=120 Гц)
    juce::AudioBuffer<float> lowBand(2, numSamples);
    juce::AudioBuffer<float> highBand(2, numSamples);
    lowBand.copyFrom(0, 0, buffer, 0, 0, numSamples);
    lowBand.copyFrom(1, 0, buffer, 1, 0, numSamples);
    highBand.copyFrom(0, 0, buffer, 0, 0, numSamples);
    highBand.copyFrom(1, 0, buffer, 1, 0, numSamples);

    juce::dsp::AudioBlock<float> lowBlock(lowBand);
    juce::dsp::AudioBlock<float> highBlock(highBand);
    lowpass120.process(juce::dsp::ProcessContextReplacing<float>(lowBlock));
    highpass120.process(juce::dsp::ProcessContextReplacing<float>(highBlock));

    // Синхронизация с BPM хоста (если доступно)
    double bpm = 120.0;
    if (auto* playHead = getPlayHead())
    {
        if (auto pos = playHead->getPosition())
        {
            if (pos->getBpm().hasValue() && *pos->getBpm() > 20.0)
                bpm = *pos->getBpm();
        }
    }

    const int samplesPer16th = juce::jmax(32, static_cast<int>((60.0 / bpm / 4.0) * currentSampleRate));
    const int delayCapacity = static_cast<int>(delayBufferL.size());

    // Ступени музыкального лада (отношения частот: унисон, малая терция, квинта, октава, полуоктава вниз)
    static const float scaleRatios[] = { 1.0f, 1.189207f, 1.498307f, 2.0f, 0.749154f };

    auto* highL = highBand.getWritePointer(0);
    auto* highR = highBand.getWritePointer(1);
    auto* lowL  = lowBand.getWritePointer(0);
    auto* lowR  = lowBand.getWritePointer(1);

    for (int i = 0; i < numSamples; ++i)
    {
        const float bypassMix = pureBeatSmooth.getNextValue();
        const float chaosVal  = chaosSmooth.getNextValue();
        const float warpVal   = warpSmooth.getNextValue();
        const float pitchVal  = pitchSmooth.getNextValue();
        const float earVal    = earFlipSmooth.getNextValue();
        const float stutVal   = stutterSmooth.getNextValue();
        const float fatVal    = fatSmooth.getNextValue();

        const uint64_t stepIndex = (sampleCounter / static_cast<uint64_t>(samplesPer16th)) % 16ULL;
        const bool isStepBoundary = ((sampleCounter % static_cast<uint64_t>(samplesPer16th)) == 0ULL);

        if (isStepBoundary)
        {
            // Обновление ступеней лада на границе шага
            if (pitchVal > 0.01f && nextRandomUnit() < (pitchVal * (0.20f + 0.65f * chaosVal)))
            {
                const int idx = static_cast<int>(nextRandomUnit() * 5.0f) % 5;
                pitchRatioTarget = scaleRatios[idx];
            }
            else
            {
                pitchRatioTarget = 1.0f;
            }

            // Обновление длины микро-петли для Stutter
            const int div = (chaosVal > 0.55f) ? 4 : 2;
            loopLengthSamples = juce::jmax(48, samplesPer16th / div);
            loopReadPos = (writePos - loopLengthSamples + delayCapacity) % delayCapacity;
        }

        pitchRatioCurrent += (pitchRatioTarget - pitchRatioCurrent) * 0.002f;

        // Запись в кольцевой буфер
        delayBufferL[static_cast<size_t>(writePos)] = highL[i];
        delayBufferR[static_cast<size_t>(writePos)] = highR[i];

        float outL = highL[i];
        float outR = highR[i];

        // 1. TEMPO WARP + CHAOS PITCH (через кольцевой буфер)
        if (warpVal > 0.005f || pitchVal > 0.005f)
        {
            const float warpFactor = 1.0f - warpVal * 0.25f * (0.3f + 0.7f * chaosVal);
            const float effectiveRate = pitchRatioCurrent * warpFactor;
            const int readIdx = (writePos - static_cast<int>(samplesPer16th * 0.5f * effectiveRate) + delayCapacity * 4) % delayCapacity;
            const float wetL = delayBufferL[static_cast<size_t>(readIdx)];
            const float wetR = delayBufferR[static_cast<size_t>(readIdx)];
            const float blend = juce::jlimit(0.0f, 1.0f, (warpVal + pitchVal) * 0.65f);
            outL = outL * (1.0f - blend) + wetL * blend;
            outR = outR * (1.0f - blend) + wetR * blend;
        }

        // 2. STUTTER & GATE (микро-петля с плавным краем без щелчков)
        if (stutVal > 0.005f)
        {
            const int posInLoop = (loopReadPos - (writePos - loopLengthSamples + delayCapacity) + delayCapacity) % delayCapacity;
            const float edgeFade = juce::jmin(1.0f, juce::jmin(static_cast<float>(posInLoop) / 32.0f,
                                                            static_cast<float>(loopLengthSamples - posInLoop) / 32.0f));
            const float rollL = delayBufferL[static_cast<size_t>(loopReadPos)] * edgeFade;
            const float rollR = delayBufferR[static_cast<size_t>(loopReadPos)] * edgeFade;

            loopReadPos = (loopReadPos + 1) % delayCapacity;
            if (posInLoop >= loopLengthSamples - 1)
                loopReadPos = (writePos - loopLengthSamples + delayCapacity) % delayCapacity;

            // На сильных долях (0, 4, 8, 12) сохраняем опору бита
            const float accentKeep = (stepIndex % 4ULL == 0ULL) ? 0.5f : 1.0f;
            const float mixStut = stutVal * (0.35f + 0.55f * chaosVal) * accentKeep;
            outL = outL * (1.0f - mixStut) + rollL * mixStut;
            outR = outR * (1.0f - mixStut) + rollR * mixStut;
        }

        // 3. SATURATION & FILTER (тёплый перегруз с сохранением атаки)
        if (fatVal > 0.005f)
        {
            const float drive = 1.0f + fatVal * 3.5f;
            outL = softClipSample(outL * drive, 0.95f);
            outR = softClipSample(outR * drive, 0.95f);
        }

        // 4. EAR FLIP (плавный Swing Pan только на верх/середину; низ < 120 Гц остаётся в центре)
        if (earVal > 0.005f)
        {
            const float panFreq = 0.5f + earVal * (3.0f + 4.0f * chaosVal);
            panPhase += static_cast<float>(2.0 * juce::MathConstants<double>::pi * panFreq / currentSampleRate);
            if (panPhase > juce::MathConstants<double>::twoPi)
                panPhase -= static_cast<float>(juce::MathConstants<double>::twoPi);

            const float panPos = std::sin(panPhase) * juce::jlimit(0.0f, 0.85f, earVal * (0.4f + 0.6f * chaosVal));
            const float gainL = std::cos((panPos + 1.0f) * 0.25f * juce::MathConstants<float>::pi);
            const float gainR = std::sin((panPos + 1.0f) * 0.25f * juce::MathConstants<float>::pi);

            const float mid = 0.5f * (outL + outR);
            const float side = 0.5f * (outL - outR);
            outL = mid * gainL * 1.41421356f + side;
            outR = mid * gainR * 1.41421356f - side;
        }

        // Bass Safe: низ ниже 120 Гц держим близко к центру
        const float bassCenterL = 0.85f * lowL[i] + 0.15f * lowR[i];
        const float bassCenterR = 0.85f * lowR[i] + 0.15f * lowL[i];

        float processedL = softClipSample(bassCenterL + outL, 0.96f);
        float processedR = softClipSample(bassCenterR + outR, 0.96f);

        // PURE BEAT (плавный байпас на чистый вход)
        buffer.setSample(0, i, processedL * (1.0f - bypassMix) + dryBuffer.getSample(0, i) * bypassMix);
        buffer.setSample(1, i, processedR * (1.0f - bypassMix) + dryBuffer.getSample(1, i) * bypassMix);

        writePos = (writePos + 1) % delayCapacity;
        ++sampleCounter;
    }

    warpActivePulse.store(warpOnFlag && !pureBeatFlag);
    pitchActivePulse.store(pitchOnFlag && !pureBeatFlag);
    earFlipActivePulse.store(earFlipOnFlag && !pureBeatFlag);
    stutterActivePulse.store(stutterOnFlag && !pureBeatFlag);
    fatActivePulse.store(fatOnFlag && !pureBeatFlag);
}

juce::AudioProcessorEditor* PonyBeatbreakerAudioProcessor::createEditor()
{
    return new PonyBeatbreakerAudioProcessorEditor(*this);
}

bool PonyBeatbreakerAudioProcessor::hasEditor() const
{
    return true;
}

const juce::String PonyBeatbreakerAudioProcessor::getName() const
{
    return JucePlugin_Name;
}

bool PonyBeatbreakerAudioProcessor::acceptsMidi() const { return false; }
bool PonyBeatbreakerAudioProcessor::producesMidi() const { return false; }
bool PonyBeatbreakerAudioProcessor::isMidiEffect() const { return false; }
double PonyBeatbreakerAudioProcessor::getTailLengthSeconds() const { return 0.5; }

int PonyBeatbreakerAudioProcessor::getNumPrograms()
{
    return static_cast<int>(presets.size());
}

int PonyBeatbreakerAudioProcessor::getCurrentProgram()
{
    return 0;
}

void PonyBeatbreakerAudioProcessor::setCurrentProgram(int index)
{
    applyPreset(index);
}

const juce::String PonyBeatbreakerAudioProcessor::getProgramName(int index)
{
    if (index >= 0 && index < static_cast<int>(presets.size()))
        return presets[static_cast<size_t>(index)].name;
    return {};
}

void PonyBeatbreakerAudioProcessor::changeProgramName(int, const juce::String&) {}

void PonyBeatbreakerAudioProcessor::applyPreset(int index)
{
    if (index < 0 || index >= static_cast<int>(presets.size()))
        return;

    const auto& p = presets[static_cast<size_t>(index)];
    resetTransientState();

    auto setBool = [this](const char* id, bool val) {
        if (auto* param = apvts.getParameter(id))
            param->setValueNotifyingHost(val ? 1.0f : 0.0f);
    };

    auto setFloat = [this](const char* id, float val) {
        if (auto* param = apvts.getParameter(id))
            param->setValueNotifyingHost(param->convertTo0to1(val));
    };

    setBool("warp_on", p.warpOn);
    setFloat("warp_depth", p.warpDepth);

    setBool("pitch_on", p.pitchOn);
    setFloat("pitch_amt", p.pitchAmount);

    setBool("earflip_on", p.earFlipOn);
    setFloat("earflip_spd", p.earFlipSpeed);

    setBool("stutter_on", p.stutterOn);
    setFloat("stutter_chop", p.stutterChop);

    setBool("fat_on", p.fatOn);
    setFloat("fat_drive", p.fatDrive);

    setFloat("organic_chaos", p.organicChaos);
}

void PonyBeatbreakerAudioProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml(state.createXml());
    copyXmlToBinary(*xml, destData);
}

void PonyBeatbreakerAudioProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xmlState(getXmlFromBinary(data, sizeInBytes));
    if (xmlState != nullptr && xmlState->hasTagName(apvts.state.getType()))
        apvts.replaceState(juce::ValueTree::fromXml(*xmlState));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new PonyBeatbreakerAudioProcessor();
}
