#include "PluginProcessor.h"
#include "PluginEditor.h"

#include <algorithm>
#include <cmath>
#include <memory>

namespace
{
void publishPeak(std::atomic<float>& destination, float value)
{
    auto previous = destination.load(std::memory_order_relaxed);
    while (value > previous && !destination.compare_exchange_weak(previous, value, std::memory_order_relaxed)) {}
}

void measurePeaks(const juce::AudioBuffer<float>& buffer, std::array<std::atomic<float>, 2>& destination)
{
    for (int channel = 0; channel < 2; ++channel)
    {
        float peak = 0.0f;
        const auto* samples = buffer.getReadPointer(channel);
        for (int i = 0; i < buffer.getNumSamples(); ++i)
            if (std::isfinite(samples[i]))
                peak = std::max(peak, std::abs(samples[i]));
        publishPeak(destination[static_cast<std::size_t>(channel)], peak);
    }
}

juce::NormalisableRange<float> makeRange(const SpectralPhaserParameters::FloatParameter& parameter)
{
    if (!parameter.logarithmic)
        return { parameter.minimum, parameter.maximum };

    return {
        parameter.minimum, parameter.maximum,
        [](float start, float end, float proportion)
        {
            return start * std::pow(end / start, proportion);
        },
        [](float start, float end, float value)
        {
            return std::log(value / start) / std::log(end / start);
        }
    };
}
}

SpectralPhaserAudioProcessor::SpectralPhaserAudioProcessor()
    : AudioProcessor(BusesProperties()
                         .withInput("Input", juce::AudioChannelSet::stereo(), true)
                         .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      parameters(*this, nullptr, "PARAMETERS", createParameterLayout())
{
    static_assert(SpectralPhaserParameters::floats.size() == SpectralPhaserDSP::parameterCount);
    for (std::size_t i = 0; i < parameterValues.size(); ++i)
        parameterValues[i] = parameters.getRawParameterValue(SpectralPhaserParameters::floats[i].id);
    shapeValue = parameters.getRawParameterValue(SpectralPhaserParameters::shape);
    syncValue = parameters.getRawParameterValue(SpectralPhaserParameters::sync);
    eqEnabledValue = parameters.getRawParameterValue(SpectralPhaserParameters::eqEnabled);
    hm2EnabledValue = parameters.getRawParameterValue(SpectralPhaserParameters::hm2Enabled);
    for (std::size_t i = 0; i < hm2Values.size(); ++i)
        hm2Values[i] = parameters.getRawParameterValue(SpectralPhaserParameters::hm2Floats[i].id);
    constexpr std::array<const char*, 3> fields { "Frequency", "Gain", "Q" };
    for (std::size_t band = 0; band < eqValues.size(); ++band)
        for (std::size_t field = 0; field < fields.size(); ++field)
            eqValues[band][field] = parameters.getRawParameterValue(SpectralPhaserParameters::eqId(band, fields[field]));
}

juce::AudioProcessorValueTreeState::ParameterLayout SpectralPhaserAudioProcessor::createParameterLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    for (const auto& parameter : SpectralPhaserParameters::floats)
        layout.add(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID { parameter.id, 1 }, parameter.name,
            makeRange(parameter), parameter.initial));

    layout.add(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID { SpectralPhaserParameters::shape, 1 }, "Shape",
        juce::StringArray { "SINE", "TRI", "SQUARE", "RANDOM", "S&H" }, 0));
    layout.add(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID { SpectralPhaserParameters::sync, 1 }, "Sync", false));
    layout.add(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID { SpectralPhaserParameters::eqEnabled, 2 }, "8-band EQ Enabled", false));
    for (std::size_t band = 0; band < ParametricEQ::bandCount; ++band)
    {
        const auto name = "EQ " + juce::String(static_cast<int>(band + 1));
        const SpectralPhaserParameters::FloatParameter frequency {
            "", "", 20.0f, 20000.0f, SpectralPhaserParameters::eqDefaults[band], true, ""
        };
        layout.add(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID { SpectralPhaserParameters::eqId(band, "Frequency"), 2 },
            name + " Frequency", makeRange(frequency), frequency.initial));
        layout.add(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID { SpectralPhaserParameters::eqId(band, "Gain"), 2 },
            name + " Gain", juce::NormalisableRange<float> { -12.0f, 12.0f }, 0.0f));
        layout.add(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID { SpectralPhaserParameters::eqId(band, "Q"), 2 },
            name + " Q", juce::NormalisableRange<float> { 0.25f, 8.0f }, 1.0f));
    }
    layout.add(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID { SpectralPhaserParameters::hm2Enabled, 3 }, "Distortion Enabled", false));
    for (const auto& parameter : SpectralPhaserParameters::hm2Floats)
        layout.add(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID { parameter.id, 3 }, parameter.name, makeRange(parameter), parameter.initial));
    return layout;
}

void SpectralPhaserAudioProcessor::prepareToPlay(double sampleRate, int)
{
    dsp.prepare(sampleRate);
    eqDsp.prepare(sampleRate);
    limiter.prepare(sampleRate);
    setLatencySamples(limiter.getLatencySamples());
    hm2.prepare(sampleRate);
    spectrumSampleRate.store(sampleRate, std::memory_order_relaxed);
}
void SpectralPhaserAudioProcessor::releaseResources() { dsp.reset(); eqDsp.reset(); limiter.reset(); hm2.reset(); }
void SpectralPhaserAudioProcessor::reset() { dsp.reset(); eqDsp.reset(); limiter.reset(); hm2.reset(); }

bool SpectralPhaserAudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    return layouts.getMainInputChannelSet() == juce::AudioChannelSet::stereo()
        && layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void SpectralPhaserAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    for (int channel = getTotalNumInputChannels(); channel < getTotalNumOutputChannels(); ++channel)
        buffer.clear(channel, 0, buffer.getNumSamples());
    if (buffer.getNumChannels() < 2)
        return;

    const auto visualising = spectrumEnabled.load(std::memory_order_relaxed);
    if (visualising)
        measurePeaks(buffer, inputPeaks);
    SpectralPhaserDSP::Parameters values;
    for (std::size_t i = 0; i < parameterValues.size(); ++i)
        values.values[i] = static_cast<double>(parameterValues[i]->load(std::memory_order_relaxed));
    const auto shape = shapeValue->load(std::memory_order_relaxed);
    values.shape = std::isfinite(shape) ? static_cast<int>(std::round(std::clamp(shape, 0.0f, 4.0f))) : 0;
    values.sync = syncValue->load(std::memory_order_relaxed) >= 0.5f;
    if (values.sync)
        if (auto* playHead = getPlayHead())
            if (const auto position = playHead->getPosition())
                if (const auto bpm = position->getBpm())
                    values.bpm = *bpm;
    const HM2Drive::Parameters hm2Parameters {
        hm2EnabledValue->load(std::memory_order_relaxed) >= 0.5f,
        hm2Values[0]->load(std::memory_order_relaxed),
        hm2Values[1]->load(std::memory_order_relaxed),
        hm2Values[2]->load(std::memory_order_relaxed)
    };
    hm2.process(buffer.getWritePointer(0), buffer.getWritePointer(1), buffer.getNumSamples(), hm2Parameters);
    ParametricEQ::Parameters eqParameters;
    eqParameters.enabled = eqEnabledValue->load(std::memory_order_relaxed) >= 0.5f;
    for (std::size_t band = 0; band < eqValues.size(); ++band)
        eqParameters.bands[band] = {
            eqValues[band][0]->load(std::memory_order_relaxed),
            eqValues[band][1]->load(std::memory_order_relaxed),
            eqValues[band][2]->load(std::memory_order_relaxed)
        };
    eqDsp.process(buffer.getWritePointer(0), buffer.getWritePointer(1), buffer.getNumSamples(), eqParameters);
    dsp.process(buffer.getWritePointer(0), buffer.getWritePointer(1), buffer.getNumSamples(), values);
    limiter.process(buffer.getWritePointer(0), buffer.getWritePointer(1), buffer.getNumSamples());
    if (visualising)
    {
        measurePeaks(buffer, outputPeaks);
        publishPeak(gainReduction, 1.0f - limiter.getBlockGain());
        const auto& frequencies = dsp.getBandFrequencies();
        const auto& modulation = dsp.getAllPassModulation();
        for (std::size_t channel = 0; channel < frequencies.size(); ++channel)
        {
            liveLfo[channel].store(modulation[channel], std::memory_order_relaxed);
            for (std::size_t band = 0; band < frequencies[channel].size(); ++band)
                liveBandFrequencies[channel][band].store(frequencies[channel][band], std::memory_order_relaxed);
        }
        spectrumFifo.push(buffer.getReadPointer(0), buffer.getReadPointer(1), buffer.getNumSamples());
    }
}

juce::AudioProcessorEditor* SpectralPhaserAudioProcessor::createEditor()
{
    return new SpectralPhaserAudioProcessorEditor(*this);
}

bool SpectralPhaserAudioProcessor::hasEditor() const { return true; }
const juce::String SpectralPhaserAudioProcessor::getName() const { return JucePlugin_Name; }
bool SpectralPhaserAudioProcessor::acceptsMidi() const { return false; }
bool SpectralPhaserAudioProcessor::producesMidi() const { return false; }
bool SpectralPhaserAudioProcessor::isMidiEffect() const { return false; }
double SpectralPhaserAudioProcessor::getTailLengthSeconds() const { return 10.0; }
int SpectralPhaserAudioProcessor::getNumPrograms() { return 1; }
int SpectralPhaserAudioProcessor::getCurrentProgram() { return 0; }
void SpectralPhaserAudioProcessor::setCurrentProgram(int) {}
const juce::String SpectralPhaserAudioProcessor::getProgramName(int) { return {}; }
void SpectralPhaserAudioProcessor::changeProgramName(int, const juce::String&) {}

void SpectralPhaserAudioProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    if (const auto xml = parameters.copyState().createXml())
        copyXmlToBinary(*xml, destData);
}

void SpectralPhaserAudioProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    if (const auto xml = getXmlFromBinary(data, sizeInBytes))
        if (xml->hasTagName(parameters.state.getType()))
        {
            auto state = juce::ValueTree::fromXml(*xml);
            const auto ensureDefault = [this, &state](const juce::String& id)
            {
                if (!state.getChildWithProperty("id", id).isValid())
                {
                    const auto* parameter = parameters.getParameter(id);
                    juce::ValueTree child("PARAM");
                    child.setProperty("id", id, nullptr);
                    child.setProperty("value", parameter->convertFrom0to1(parameter->getDefaultValue()), nullptr);
                    state.appendChild(child, nullptr);
                }
            };
            ensureDefault(SpectralPhaserParameters::eqEnabled);
            ensureDefault(SpectralPhaserParameters::hm2Enabled);
            for (const auto& parameter : SpectralPhaserParameters::hm2Floats)
                ensureDefault(parameter.id);
            for (std::size_t band = 0; band < ParametricEQ::bandCount; ++band)
                for (const auto* field : { "Frequency", "Gain", "Q" })
                    ensureDefault(SpectralPhaserParameters::eqId(band, field));
            parameters.replaceState(state);
        }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new SpectralPhaserAudioProcessor();
}
