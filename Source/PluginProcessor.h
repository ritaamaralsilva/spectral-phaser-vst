#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include "DSP/SpectralPhaser.h"

#include <array>

namespace SpectralPhaserParameters
{
struct FloatParameter
{
    const char* id;
    const char* name;
    float minimum;
    float maximum;
    float initial;
    bool logarithmic;
    const char* suffix;
};

inline constexpr std::array<FloatParameter, 17> floats {{
    { "rate", "Rate", 0.03f, 8.0f, 0.35f, true, " Hz" },
    { "depth", "Depth", 0.0f, 1.0f, 0.65f, false, "" },
    { "resonance", "Resonance", 0.0f, 1.0f, 0.42f, false, "" },
    { "feedback", "Feedback", 0.0f, 0.8f, 0.22f, false, "" },
    { "mix", "Mix", 0.0f, 1.0f, 0.58f, false, "" },
    { "output", "Output", 0.0f, 1.5f, 1.0f, false, "" },
    { "low", "Low", 0.0f, 1.0f, 0.58f, false, "" },
    { "high1", "High1", 0.0f, 1.0f, 0.74f, false, "" },
    { "high2", "High2", 0.0f, 1.0f, 0.70f, false, "" },
    { "lowFrequency", "Low Frequency", 30.0f, 500.0f, 87.0f, true, " Hz" },
    { "high1Frequency", "High1 Frequency", 300.0f, 5000.0f, 958.0f, true, " Hz" },
    { "high2Frequency", "High2 Frequency", 400.0f, 8000.0f, 1279.0f, true, " Hz" },
    { "sweep", "Sweep", 0.0f, 1.0f, 0.55f, false, "" },
    { "phase", "Phase", 0.0f, 1.0f, 0.15f, false, "" },
    { "stereoWidth", "Stereo Width", 0.0f, 1.0f, 0.20f, false, "" },
    { "lowRate", "Low Rate", 0.1f, 4.0f, 0.45f, true, "" },
    { "highRate", "High Rate", 0.1f, 4.0f, 1.3f, true, "" }
}};

inline constexpr auto shape = "shape";
inline constexpr auto sync = "sync";
}

class SpectralPhaserAudioProcessor final : public juce::AudioProcessor
{
public:
    SpectralPhaserAudioProcessor();
    ~SpectralPhaserAudioProcessor() override = default;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    void reset() override;
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    void processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages) override;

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

    juce::AudioProcessorValueTreeState parameters;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
    SpectralPhaserDSP dsp;
    std::array<std::atomic<float>*, SpectralPhaserDSP::parameterCount> parameterValues {};
    std::atomic<float>* shapeValue = nullptr;
    std::atomic<float>* syncValue = nullptr;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SpectralPhaserAudioProcessor)
};
