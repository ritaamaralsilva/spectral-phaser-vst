#include "../Source/PluginProcessor.h"

#include <cmath>
#include <cstring>
#include <iostream>

namespace
{
bool check(bool condition, const char* message)
{
    if (!condition)
        std::cerr << "FAIL: " << message << '\n';
    return condition;
}
}

int main()
{
    juce::ScopedJuceInitialiser_GUI initialiseJuce;
    SpectralPhaserAudioProcessor processor;
    bool passed = true;

    auto layouts = processor.getBusesLayout();
    passed &= check(processor.isBusesLayoutSupported(layouts), "stereo layout is supported");
    layouts.inputBuses.set(0, juce::AudioChannelSet::mono());
    passed &= check(!processor.isBusesLayoutSupported(layouts), "mono input is rejected");

    processor.prepareToPlay(48000.0, 64);
    juce::AudioBuffer<float> audio(2, 64);
    for (int channel = 0; channel < audio.getNumChannels(); ++channel)
        for (int sample = 0; sample < audio.getNumSamples(); ++sample)
            audio.setSample(channel, sample,
                            (channel == 0 ? 1.0f : -1.0f) * static_cast<float>(sample) / 64.0f);

    juce::AudioBuffer<float> original;
    original.makeCopyOf(audio);
    juce::MidiBuffer midi;
    processor.processBlock(audio, midi);
    for (int channel = 0; channel < audio.getNumChannels(); ++channel)
        passed &= check(std::memcmp(audio.getReadPointer(channel), original.getReadPointer(channel),
                                    static_cast<std::size_t>(audio.getNumSamples()) * sizeof(float)) == 0,
                        "audio passes through unchanged");
    processor.releaseResources();

    auto* rate = processor.parameters.getParameter("rate");
    auto* shape = processor.parameters.getParameter("shape");
    auto* sync = processor.parameters.getParameter("sync");
    if (!check(rate != nullptr && shape != nullptr && sync != nullptr, "parameters exist"))
        return 1;

    rate->setValueNotifyingHost(rate->convertTo0to1(2.0f));
    shape->setValueNotifyingHost(shape->convertTo0to1(3.0f));
    sync->setValueNotifyingHost(1.0f);
    juce::MemoryBlock state;
    processor.getStateInformation(state);
    rate->setValueNotifyingHost(rate->convertTo0to1(0.35f));
    shape->setValueNotifyingHost(0.0f);
    sync->setValueNotifyingHost(0.0f);
    processor.setStateInformation(state.getData(), static_cast<int>(state.getSize()));
    passed &= check(std::abs(rate->convertFrom0to1(rate->getValue()) - 2.0f) < 0.0001f,
                    "rate is restored");
    passed &= check(std::abs(shape->convertFrom0to1(shape->getValue()) - 3.0f) < 0.0001f,
                    "shape is restored");
    passed &= check(sync->getValue() > 0.5f, "sync is restored");

    const char invalid[] = "not a plugin state";
    processor.setStateInformation(invalid, static_cast<int>(sizeof(invalid)));
    passed &= check(sync->getValue() > 0.5f, "invalid state leaves parameters unchanged");

    return passed ? 0 : 1;
}
