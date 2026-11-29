#include "../Source/PluginProcessor.h"
#include "../Source/PluginEditor.h"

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

bool parametricEQTests()
{
    bool passed = true;
    ParametricEQ eq;
    eq.prepare(48000.0);
    ParametricEQ::Parameters p;
    std::array<float, 256> left {}, right {};
    for (std::size_t i = 0; i < left.size(); ++i)
        left[i] = right[i] = static_cast<float>(std::sin(static_cast<double>(i) * 0.1) * 0.02);
    const auto original = left;
    eq.process(left.data(), right.data(), 256, p);
    passed &= check(left == original && right == original, "disabled EQ is bit-exact bypass");
    p.enabled = true;
    for (int block = 0; block < 40; ++block)
    {
        left = original;
        right = original;
        eq.process(left.data(), right.data(), 256, p);
        for (std::size_t i = 0; i < left.size(); ++i)
            passed &= check(std::abs(left[i] - original[i]) < 1.0e-6f
                            && std::abs(right[i] - original[i]) < 1.0e-6f,
                            "neutral EQ is transparent");
    }
    for (const auto gain : { -12.0, 12.0 })
    {
        eq.reset();
        p.enabled = true;
        p.bands[0] = { 1000.0, gain, 1.0 };
        double inputEnergy = 0.0, outputEnergy = 0.0;
        for (int block = 0; block < 250; ++block)
        {
            for (std::size_t i = 0; i < left.size(); ++i)
            {
                const auto n = static_cast<double>(block * 256) + static_cast<double>(i);
                left[i] = static_cast<float>(0.02 * std::sin(2.0 * 3.14159265358979323846 * 1000.0 * n / 48000.0));
                right[i] = 0.0f;
                if (block >= 150) inputEnergy += left[i] * left[i];
            }
            eq.process(left.data(), right.data(), 256, p);
            if (block >= 150)
                for (std::size_t i = 0; i < left.size(); ++i)
                {
                    outputEnergy += left[i] * left[i];
                    passed &= check(std::abs(right[i]) < 1.0e-8f, "EQ channels are independent");
                }
        }
        const auto ratio = std::sqrt(outputEnergy / inputEnergy);
        const auto expected = std::pow(10.0, gain / 20.0);
        passed &= check(std::abs(ratio - expected) < 0.06, "EQ boost and cut match requested gain");
    }
    p.enabled = false;
    for (int block = 0; block < 40; ++block)
    {
        left = original;
        right = original;
        eq.process(left.data(), right.data(), 256, p);
    }
    left = original;
    right = original;
    eq.process(left.data(), right.data(), 256, p);
    passed &= check(left == original && right == original, "disabled EQ returns to exact bypass after fade");

    SpectralPhaserAudioProcessor processor;
    for (std::size_t band = 0; band < ParametricEQ::bandCount; ++band)
        for (const auto* field : { "Frequency", "Gain", "Q" })
        {
            const auto* parameter = processor.parameters.getParameter(SpectralPhaserParameters::eqId(band, field));
            passed &= check(parameter != nullptr && parameter->isAutomatable(), "EQ band parameter is automatable");
        }
    auto legacyState = processor.parameters.copyState();
    for (int i = legacyState.getNumChildren(); --i >= 0;)
        if (legacyState.getChild(i).getProperty("id").toString().startsWith("eq"))
            legacyState.removeChild(i, nullptr);
    juce::MemoryBlock legacy;
    if (const auto xml = legacyState.createXml())
        juce::AudioProcessor::copyXmlToBinary(*xml, legacy);
    auto* enabled = processor.parameters.getParameter("eqEnabled");
    auto* gain = processor.parameters.getParameter("eq1Gain");
    if (!check(enabled != nullptr && gain != nullptr, "new EQ parameters exist"))
        return false;
    enabled->setValueNotifyingHost(1.0f);
    gain->setValueNotifyingHost(gain->convertTo0to1(9.0f));
    processor.setStateInformation(legacy.getData(), static_cast<int>(legacy.getSize()));
    passed &= check(enabled->getValue() < 0.5f && std::abs(gain->convertFrom0to1(gain->getValue())) < 1.0e-5f,
                    "legacy sessions restore the new EQ to bypassed defaults");
    enabled->setValueNotifyingHost(1.0f);
    gain->setValueNotifyingHost(gain->convertTo0to1(-6.0f));
    juce::MemoryBlock state;
    processor.getStateInformation(state);
    gain->setValueNotifyingHost(gain->convertTo0to1(4.0f));
    enabled->setValueNotifyingHost(0.0f);
    processor.setStateInformation(state.getData(), static_cast<int>(state.getSize()));
    passed &= check(enabled->getValue() > 0.5f && std::abs(gain->convertFrom0to1(gain->getValue()) + 6.0f) < 1.0e-5f,
                    "EQ state is restored");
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

bool interfaceTests()
{
    bool passed = true;
    SpectralPhaserAudioProcessor processor;
    processor.prepareToPlay(48000.0, 512);
    {
        std::unique_ptr<juce::AudioProcessorEditor> editor(processor.createEditor());
        passed &= check(processor.spectrumEnabled.load(), "editor enables output analysis");
        juce::AudioBuffer<float> audio(2, 512);
        for (int i = 0; i < audio.getNumSamples(); ++i)
        {
            audio.setSample(0, i, 0.1f);
            audio.setSample(1, i, -0.1f);
        }
        juce::MidiBuffer midi;
        processor.processBlock(audio, midi);
        std::array<SpectrumFifo::Frame, 512> frames {};
        passed &= check(processor.spectrumFifo.pop(frames.data(), 512) == 512, "output frames reach the analyser");
        for (int i = 0; i < audio.getNumSamples(); ++i)
            passed &= check(std::abs(frames[static_cast<std::size_t>(i)].left - audio.getSample(0, i)) < 1.0e-7f
                            && std::abs(frames[static_cast<std::size_t>(i)].right - audio.getSample(1, i)) < 1.0e-7f,
                            "analyser receives both processed channels");

        juce::Slider* rateSlider = nullptr;
        juce::TextButton* advancedButton = nullptr;
        EQDisplay* eq = nullptr;
        ParametricEQDisplay* parametricEq = nullptr;
        juce::TextButton* phaserView = nullptr;
        juce::TextButton* eqView = nullptr;
        juce::ToggleButton* eqEnabled = nullptr;
        Spectrogram* spectrogram = nullptr;
        for (auto* child : editor->getChildren())
        {
            if (auto* slider = dynamic_cast<juce::Slider*>(child))
                if (slider->getName() == "Rate") rateSlider = slider;
            if (auto* button = dynamic_cast<juce::TextButton*>(child))
            {
                advancedButton = button;
                if (button->getButtonText() == "PHASER") phaserView = button;
                if (button->getButtonText() == "8-BAND EQ") eqView = button;
            }
            if (auto* button = dynamic_cast<juce::ToggleButton*>(child))
                if (button->getButtonText() == "EQ ON") eqEnabled = button;
            if (auto* display = dynamic_cast<EQDisplay*>(child))
                eq = display;
            if (auto* display = dynamic_cast<ParametricEQDisplay*>(child))
                parametricEq = display;
            if (auto* display = dynamic_cast<Spectrogram*>(child))
                spectrogram = display;
        }
        passed &= check(rateSlider != nullptr && advancedButton != nullptr && eq != nullptr
                        && spectrogram != nullptr && parametricEq != nullptr && phaserView != nullptr
                        && eqView != nullptr && eqEnabled != nullptr, "interface controls exist");
        if (rateSlider == nullptr || advancedButton == nullptr || eq == nullptr || spectrogram == nullptr
            || parametricEq == nullptr || phaserView == nullptr || eqView == nullptr || eqEnabled == nullptr) return false;
        phaserView->onClick();
        passed &= check(eq->isVisible() && !parametricEq->isVisible(), "phaser view can be selected");
        eqView->onClick();
        passed &= check(!eq->isVisible() && parametricEq->isVisible(), "eight-band EQ view can be selected");
        eqEnabled->setToggleState(true, juce::sendNotificationSync);
        passed &= check(processor.parameters.getRawParameterValue("eqEnabled")->load() > 0.5f,
                        "EQ toggle changes the host parameter");
        const auto before = spectrogram->createComponentSnapshot(spectrogram->getLocalBounds());
        for (int block = 0; block < 8; ++block)
        {
            for (int i = 0; i < audio.getNumSamples(); ++i)
            {
                const auto signal = static_cast<float>(0.2 * std::sin(2.0 * 3.14159265358979323846
                                                                     * 1000.0 * (block * 512 + i) / 48000.0));
                audio.setSample(0, i, signal);
                audio.setSample(1, i, -signal);
            }
            processor.processBlock(audio, midi);
        }
        int changedPixels = 0;
        float brightestSignal = 0.0f;
        for (int attempt = 0; attempt < 50 && changedPixels == 0; ++attempt)
        {
            juce::Thread::sleep(10);
            juce::Timer::callPendingTimersSynchronously();
            const auto after = spectrogram->createComponentSnapshot(spectrogram->getLocalBounds());
            for (int y = 36; y < after.getHeight() - 34; ++y)
                for (int x = 16; x < after.getWidth() - 16; ++x)
                    if (before.getPixelAt(x, y) != after.getPixelAt(x, y))
                    {
                        ++changedPixels;
                        brightestSignal = std::max(brightestSignal, after.getPixelAt(x, y).getBrightness());
                    }
        }
        passed &= check(changedPixels > 50, "stereo output produces a live spectrogram");
        passed &= check(brightestSignal > 0.55f, "moderate output produces a bright spectrogram trace");
        rateSlider->setValue(2.0, juce::sendNotificationSync);
        passed &= check(std::abs(processor.parameters.getRawParameterValue("rate")->load() - 2.0f) < 1.0e-5f,
                        "main control updates automation parameter");
        const auto initialHeight = editor->getHeight();
        advancedButton->onClick();
        passed &= check(editor->getHeight() > initialHeight, "advanced panel opens");
        advancedButton->onClick();
        passed &= check(editor->getHeight() == initialHeight, "advanced panel closes");

        const auto plot = eq->getLocalBounds().toFloat().reduced(20.0f).withTrimmedTop(28.0f).withTrimmedBottom(15.0f);
        const auto x = plot.getX() + std::log(87.0f / 20.0f) / std::log(1000.0f) * plot.getWidth();
        const auto y = plot.getBottom() - (0.58f * (5.0f + 0.42f * 11.0f) / 24.0f) * plot.getHeight();
        const auto source = juce::Desktop::getInstance().getMainMouseSource();
        const auto time = juce::Time::getCurrentTime();
        const auto makeEvent = [&](juce::Point<float> point)
        {
            return juce::MouseEvent(source, point, juce::ModifierKeys::leftButtonModifier,
                                    0.0f, 0.0f, 0.0f, 0.0f, 0.0f, eq, eq, time,
                                    { x, y }, time, 1, true);
        };
        eq->mouseDown(makeEvent({ x, y }));
        eq->mouseDrag(makeEvent({ x + 70.0f, y - 20.0f }));
        eq->mouseUp(makeEvent({ x + 70.0f, y - 20.0f }));
        passed &= check(processor.parameters.getRawParameterValue("lowFrequency")->load() > 87.0f
                        && processor.parameters.getRawParameterValue("low")->load() > 0.58f,
                        "dragging the EQ updates frequency and intensity");
        const auto eqPlot = parametricEq->getLocalBounds().toFloat().reduced(20.0f).withTrimmedTop(28.0f).withTrimmedBottom(15.0f);
        const auto eqX = eqPlot.getX() + std::log(1000.0f / 20.0f) / std::log(1000.0f) * eqPlot.getWidth();
        const auto eqY = eqPlot.getCentreY();
        const auto paramEvent = [&](juce::Point<float> point)
        {
            return juce::MouseEvent(source, point, juce::ModifierKeys::leftButtonModifier,
                                    0.0f, 0.0f, 0.0f, 0.0f, 0.0f, parametricEq, parametricEq, time,
                                    { eqX, eqY }, time, 1, true);
        };
        parametricEq->mouseDown(paramEvent({ eqX, eqY }));
        parametricEq->mouseDrag(paramEvent({ eqX + 30.0f, eqY + 20.0f }));
        parametricEq->mouseUp(paramEvent({ eqX + 30.0f, eqY + 20.0f }));
        passed &= check(processor.parameters.getRawParameterValue("eq5Frequency")->load() > 1000.0f
                        && processor.parameters.getRawParameterValue("eq5Gain")->load() < -1.0f,
                        "parametric EQ point edits frequency and cut");
        juce::MouseWheelDetails wheel;
        wheel.deltaY = 1.0f;
        parametricEq->mouseWheelMove(paramEvent({ eqX + 30.0f, eqY + 20.0f }), wheel);
        passed &= check(processor.parameters.getRawParameterValue("eq5Q")->load() > 1.0f,
                        "mouse wheel adjusts band Q");
        passed &= check(processor.liveBandFrequencies[0][0].load() > 20.0f,
                        "live LFO-modulated frequencies are published");
        const auto initialLfo = processor.liveLfo[0].load();
        const auto initialFrequency = processor.liveBandFrequencies[0][0].load();
        for (int block = 0; block < 20; ++block)
            processor.processBlock(audio, midi);
        passed &= check(std::abs(processor.liveLfo[0].load() - initialLfo) > 0.001f
                        && std::abs(processor.liveBandFrequencies[0][0].load() - initialFrequency) > 0.01f,
                        "published LFO and band frequencies change during processing");

        const auto screenshot = editor->createComponentSnapshot(editor->getLocalBounds());
        passed &= check(screenshot.isValid(), "interface renders");
    }
    passed &= check(!processor.spectrumEnabled.load(), "closing editor disables output analysis");
    processor.releaseResources();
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
    passed &= parametricEQTests();
    passed &= integrationTests();
    passed &= interfaceTests();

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
