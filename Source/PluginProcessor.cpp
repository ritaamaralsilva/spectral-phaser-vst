#include "PluginProcessor.h"
#include "PluginEditor.h"

#include <algorithm>
#include <cmath>
#include <memory>

namespace
{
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
    return layout;
}

void SpectralPhaserAudioProcessor::prepareToPlay(double sampleRate, int) { dsp.prepare(sampleRate); }
void SpectralPhaserAudioProcessor::releaseResources() { dsp.reset(); }
void SpectralPhaserAudioProcessor::reset() { dsp.reset(); }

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
    dsp.process(buffer.getWritePointer(0), buffer.getWritePointer(1), buffer.getNumSamples(), values);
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
            parameters.replaceState(juce::ValueTree::fromXml(*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new SpectralPhaserAudioProcessor();
}
