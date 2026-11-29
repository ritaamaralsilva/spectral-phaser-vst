#include "../Source/PluginProcessor.h"

#include <cmath>
#include <iostream>
#include <limits>
#include <vector>

namespace
{
bool check(bool condition, const char* message)
{
    if (!condition)
        std::cerr << "FAIL: " << message << '\n';
    return condition;
}

bool referenceTests()
{
    constexpr std::array<int, 10> points { 0, 1, 2, 127, 128, 1000, 4095, 8191, 16000, 32767 };
    // Samples captured from the original worklet, with 128-sample render quanta.
    constexpr double expected[4][2][10] = {
        { { 0.079677917, 0.085622981, 0.091519974, -0.444643289, -0.447199851, -0.241761416, -0.056880839, -0.223474979, -0.010139663, -0.854657710 },
          { 0.147097692, 0.144485489, 0.141824901, -0.222988605, -0.227997780, -0.029634535, 0.226166740, -0.149501324, -0.119219743, -0.043568578 } },
        { { 0.079677917, 0.085622981, 0.091519974, -0.444424599, -0.447001129, -0.230978847, -0.228413805, -1.0, -0.161643669, -0.178002521 },
          { 0.147097692, 0.144485489, 0.141824901, -0.222654730, -0.227658078, -0.023393728, -0.008543487, 1.0, 0.999882519, -0.128359839 } },
        { { 0.079607338, 0.085470982, 0.091275834, -0.439506948, -0.442207217, -0.231691480, 0.263694018, -0.448771954, -0.274962902, -1.0 },
          { 0.146967396, 0.144228950, 0.141446292, -0.219064713, -0.223974824, 0.020950980, 0.320365876, 0.005046765, 0.202532187, 0.146832153 } },
        { { 0.079775311, 0.085832603, 0.091856487, -0.447531879, -0.449827254, -0.166486859, 0.215977803, 0.178533033, 0.381899506, -0.147480071 },
          { 0.147277504, 0.144839317, 0.142346740, -0.226475224, -0.231532962, -0.093966879, -0.052770939, -0.232060552, -0.225744128, -0.290613234 } }
    };

    bool passed = true;
    for (int scenario = 0; scenario < 4; ++scenario)
    {
        SpectralPhaserDSP dsp;
        dsp.prepare(48000.0);
        SpectralPhaserDSP::Parameters p;
        for (auto& value : p.values)
            value = static_cast<double>(static_cast<float>(value));
        p.shape = scenario == 1 ? 1 : scenario == 2 ? 2 : 0;
        p.sync = scenario == 1;
        if (p.sync)
            p.bpm = 90.0;
        if (scenario == 2)
            p.values[SpectralPhaserDSP::mix] = 1.0;
        if (scenario == 3)
            p.values[SpectralPhaserDSP::mix] = 0.0;

        std::array<std::vector<float>, 2> audio { std::vector<float>(32768), std::vector<float>(32768) };
        for (int n = 0; n < 32768; ++n)
        {
            audio[0][static_cast<std::size_t>(n)] = static_cast<float>(0.28 * std::sin(n * 0.037) + 0.13 * std::cos(n * 0.011));
            audio[1][static_cast<std::size_t>(n)] = static_cast<float>(0.24 * std::cos(n * 0.021) - 0.07 * std::sin(n * 0.043));
        }
        for (int base = 0; base < 32768; base += 128)
        {
            if (base == 4096)
            {
                p.values[SpectralPhaserDSP::rate] = static_cast<double>(4.2f);
                p.values[SpectralPhaserDSP::depth] = static_cast<double>(0.95f);
                p.values[SpectralPhaserDSP::resonance] = static_cast<double>(0.9f);
                p.values[SpectralPhaserDSP::feedback] = static_cast<double>(0.8f);
            }
            if (base == 16384)
            {
                p.values[SpectralPhaserDSP::lowFrequency] = 340;
                p.values[SpectralPhaserDSP::high1Frequency] = 2300;
                p.values[SpectralPhaserDSP::high2Frequency] = 4900;
                p.values[SpectralPhaserDSP::phase] = static_cast<double>(0.7f);
                p.values[SpectralPhaserDSP::stereoWidth] = static_cast<double>(0.8f);
            }
            // Deliberately split quanta at non-multiples of four.
            dsp.process(audio[0].data() + base, audio[1].data() + base, 37, p);
            dsp.process(audio[0].data() + base + 37, audio[1].data() + base + 37, 91, p);
        }
        for (std::size_t channel = 0; channel < 2; ++channel)
            for (std::size_t i = 0; i < points.size(); ++i)
                if (std::abs(audio[channel][static_cast<std::size_t>(points[i])] - expected[scenario][channel][i]) > 0.0002)
                {
                    std::cerr << "Reference mismatch: scenario " << scenario << ", channel " << channel
                              << ", sample " << points[i] << ", actual "
                              << audio[channel][static_cast<std::size_t>(points[i])] << '\n';
                    passed = false;
                }
    }
    return passed;
}

bool robustnessTests()
{
    bool passed = true;
    for (int shape = 0; shape < 5; ++shape)
    {
        SpectralPhaserDSP dsp;
        dsp.prepare(44100.0);
        SpectralPhaserDSP::Parameters p;
        p.shape = shape;
        p.values[SpectralPhaserDSP::feedback] = 0.8;
        p.values[SpectralPhaserDSP::resonance] = 1.0;
        p.values[SpectralPhaserDSP::mix] = 1.0;
        std::array<float, 257> left {}, right {};
        left[0] = 1.0f;
        for (int block = 0; block < 500; ++block)
        {
            dsp.process(left.data(), right.data(), static_cast<int>(left.size()), p);
            for (std::size_t i = 0; i < left.size(); ++i)
            {
                passed &= check(std::isfinite(left[i]) && std::abs(left[i]) <= 1.0f, "finite, bounded output");
                passed &= check(right[i] == 0.0f, "no cross-channel feedback");
            }
            left.fill(0.0f);
            right.fill(0.0f);
        }
        left[0] = std::numeric_limits<float>::quiet_NaN();
        dsp.process(left.data(), right.data(), static_cast<int>(left.size()), p);
        passed &= check(std::isfinite(left[0]), "non-finite input is contained");
    }

    for (int shape : { 3, 4 })
    {
        SpectralPhaserDSP dsp;
        dsp.prepare(48000.0);
        SpectralPhaserDSP::Parameters p;
        p.shape = shape;
        p.values[SpectralPhaserDSP::rate] = 8.0;
        p.values[SpectralPhaserDSP::depth] = 1.0;
        p.values[SpectralPhaserDSP::sweep] = 1.0;
        p.values[SpectralPhaserDSP::stereoWidth] = 0.0;
        p.values[SpectralPhaserDSP::lowRate] = 4.0;
        p.values[SpectralPhaserDSP::highRate] = 4.0;
        std::array<float, 256> left {}, right {};
        double difference = 0.0;
        for (int block = 0; block < 400; ++block)
        {
            for (std::size_t i = 0; i < left.size(); ++i)
                left[i] = right[i] = static_cast<float>(0.1 * std::sin((block * 256.0 + static_cast<double>(i)) * 0.07));
            dsp.process(left.data(), right.data(), 256, p);
            if (block > 200)
                for (std::size_t i = 0; i < left.size(); ++i)
                    difference += std::abs(left[i] - right[i]);
        }
        passed &= check(difference > 0.01, "random LFO states are independent across channels");
    }
    return passed;
}

class TestPlayHead final : public juce::AudioPlayHead
{
public:
    explicit TestPlayHead(juce::Optional<double> tempo) : bpm(tempo) {}

    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo info;
        info.setBpm(bpm);
        return info;
    }

private:
    juce::Optional<double> bpm;
};

bool integrationTests()
{
    bool passed = true;
    for (const auto hostBpm : { 90.0, 0.0 })
    {
        SpectralPhaserAudioProcessor processor;
        TestPlayHead playHead(hostBpm > 0.0 ? juce::Optional<double>(hostBpm) : juce::nullopt);
        processor.setPlayHead(&playHead);
        for (std::size_t i = 0; i < SpectralPhaserParameters::floats.size(); ++i)
        {
            const auto& spec = SpectralPhaserParameters::floats[i];
            auto* parameter = processor.parameters.getParameter(spec.id);
            if (!check(parameter != nullptr && parameter->isAutomatable(), "float parameter is automatable"))
                return false;
            parameter->setValueNotifyingHost(parameter->convertTo0to1(
                spec.minimum + (spec.maximum - spec.minimum) * 0.7f));
        }
        auto* syncParameter = processor.parameters.getParameter("sync");
        auto* shapeParameter = processor.parameters.getParameter("shape");
        if (!check(syncParameter != nullptr && shapeParameter != nullptr
                   && syncParameter->isAutomatable() && shapeParameter->isAutomatable(),
                   "choice and boolean parameters are automatable"))
            return false;
        syncParameter->setValueNotifyingHost(1.0f);
        shapeParameter->setValueNotifyingHost(shapeParameter->convertTo0to1(1.0f));

        SpectralPhaserDSP reference;
        reference.prepare(44100.0);
        SpectralPhaserDSP::Parameters p;
        for (std::size_t i = 0; i < p.values.size(); ++i)
            p.values[i] = processor.parameters.getRawParameterValue(SpectralPhaserParameters::floats[i].id)->load();
        p.sync = true;
        p.shape = 1;
        p.bpm = hostBpm > 0.0 ? hostBpm : 120.0;
        processor.prepareToPlay(44100.0, 73);
        juce::MidiBuffer midi;
        for (int block = 0; block < 200; ++block)
        {
            if (block == 100)
            {
                auto* rate = processor.parameters.getParameter("rate");
                rate->setValueNotifyingHost(rate->convertTo0to1(6.0f));
                p.values[SpectralPhaserDSP::rate] = processor.parameters.getRawParameterValue("rate")->load();
            }
            juce::AudioBuffer<float> buffer(2, 73);
            std::array<float, 73> left {}, right {};
            for (int i = 0; i < buffer.getNumSamples(); ++i)
            {
                left[static_cast<std::size_t>(i)] = static_cast<float>(0.2 * std::sin((block * 73 + i) * 0.02));
                right[static_cast<std::size_t>(i)] = static_cast<float>(0.1 * std::cos((block * 73 + i) * 0.04));
                buffer.setSample(0, i, left[static_cast<std::size_t>(i)]);
                buffer.setSample(1, i, right[static_cast<std::size_t>(i)]);
            }
            processor.processBlock(buffer, midi);
            reference.process(left.data(), right.data(), 73, p);
            for (int i = 0; i < buffer.getNumSamples(); ++i)
                passed &= check(std::abs(buffer.getSample(0, i) - left[static_cast<std::size_t>(i)]) < 1.0e-6f
                                && std::abs(buffer.getSample(1, i) - right[static_cast<std::size_t>(i)]) < 1.0e-6f,
                                "host parameters and tempo reach the DSP");
        }
        processor.releaseResources();
        processor.setPlayHead(nullptr);
    }

    SpectralPhaserDSP dryDsp;
    dryDsp.prepare(48000.0);
    SpectralPhaserDSP::Parameters p;
    p.values[SpectralPhaserDSP::mix] = 0.0;
    std::array<float, 256> left {}, right {};
    for (int block = 0; block < 400; ++block)
        dryDsp.process(left.data(), right.data(), 256, p);
    left[0] = 0.5f;
    dryDsp.process(left.data(), right.data(), 256, p);
    passed &= check(std::abs(left[0] - 0.5f) < 1.0e-6f && std::abs(left[1] + 0.0025f) < 1.0e-6f,
                    "dry mix retains the original DC blocker");
    return passed;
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
    audio.clear();
    audio.setSample(0, 0, 0.5f);
    juce::MidiBuffer midi;
    processor.processBlock(audio, midi);
    passed &= check(std::abs(audio.getSample(0, 0) - 0.5f) > 0.01f, "effect processes audio");
    passed &= check(audio.getMagnitude(1, 0, audio.getNumSamples()) < 1.0e-8f, "processor keeps channels independent");
    const auto firstSample = audio.getSample(0, 0);
    processor.reset();
    audio.clear();
    audio.setSample(0, 0, 0.5f);
    processor.processBlock(audio, midi);
    passed &= check(std::abs(audio.getSample(0, 0) - firstSample) < 1.0e-7f, "reset clears the DSP state");
    processor.releaseResources();
    passed &= referenceTests();
    passed &= robustnessTests();
    passed &= integrationTests();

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
