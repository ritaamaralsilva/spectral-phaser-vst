#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include "DSP/SpectralPhaser.h"
#include "DSP/ParametricEQ.h"
#include "DSP/OutputLimiter.h"
#include "DSP/HM2Drive.h"
#include "SpectrumFifo.h"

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
inline constexpr auto eqEnabled = "eqEnabled";
inline constexpr auto hm2Enabled = "hm2Enabled";
inline constexpr std::array<FloatParameter, 3> hm2Floats {{
    { "hm2Drive", "Distortion Drive", 0.0f, 1.0f, 0.65f, false, "" },
    { "hm2Low", "Distortion Low", 0.0f, 1.0f, 0.5f, false, "" },
    { "hm2High", "Distortion High", 0.0f, 1.0f, 0.5f, false, "" }
}};
inline constexpr std::array<float, ParametricEQ::bandCount> eqDefaults {
    60.0f, 120.0f, 250.0f, 500.0f, 1000.0f, 2500.0f, 6000.0f, 12000.0f
};
inline juce::String eqId(std::size_t band, const char* field)
{
    return "eq" + juce::String(static_cast<int>(band + 1)) + field;
}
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
    SpectrumFifo spectrumFifo;
    std::atomic<bool> spectrumEnabled { false };
    std::atomic<double> spectrumSampleRate { 44100.0 };
    std::array<std::array<std::atomic<float>, 3>, 2> liveBandFrequencies {};
    std::array<std::atomic<float>, 2> liveLfo {};
    std::array<std::atomic<float>, 2> inputPeaks {}, outputPeaks {};
    std::atomic<float> gainReduction {};

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
    SpectralPhaserDSP dsp;
    ParametricEQ eqDsp;
    OutputLimiter limiter;
    HM2Drive hm2;
    std::array<std::atomic<float>*, SpectralPhaserDSP::parameterCount> parameterValues {};
    std::atomic<float>* shapeValue = nullptr;
    std::atomic<float>* syncValue = nullptr;
    std::atomic<float>* eqEnabledValue = nullptr;
    std::atomic<float>* hm2EnabledValue = nullptr;
    std::array<std::atomic<float>*, 3> hm2Values {};
    std::array<std::array<std::atomic<float>*, 3>, ParametricEQ::bandCount> eqValues {};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SpectralPhaserAudioProcessor)
};
