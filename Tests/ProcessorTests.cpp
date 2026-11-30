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
    // Samples from the previous phaser with feedback and stereo width settled at zero.
    constexpr double expected[4][2][10] = {
        { { 0.142110601, 0.089580387, 0.061595090, -0.236559063, -0.243770108, -0.177223653, -0.163853765, -0.208158746, 0.379861772, -0.249705881 },
          { 0.262358040, 0.141144589, 0.076082997, -0.183096439, -0.183959782, -0.213010207, -0.064108185, -0.107511401, -0.095095985, -0.163615182 } },
        { { 0.130404457, 0.067173757, 0.046836667, -0.390769511, -0.395498216, -0.369412810, 0.137376443, 0.140757546, -0.078123331, -0.147289187 },
          { 0.240746707, 0.101774797, 0.054499231, -0.174466923, -0.176731393, -0.216731727, 0.154428840, -0.297783613, -0.318384409, -0.267693937 } },
        { { 0.089612626, 0.028379817, -0.015274379, 0.157240108, 0.152742624, 0.161054373, -0.400418133, -0.382093549, 0.192113981, 0.008360845 },
          { 0.165438697, 0.037111610, -0.047134854, -0.014460726, -0.015421950, -0.014092875, -0.245052561, 0.000688632, 0.063216582, 0.158427566 } },
        { { 0.129999995, 0.139699772, 0.149321139, -0.313964456, -0.313751459, -0.099256739, 0.219101578, 0.178607628, 0.381899536, -0.147480071 },
          { 0.239999995, 0.235738009, 0.231397077, -0.171259299, -0.174754366, -0.116894454, -0.057039537, -0.232058972, -0.225744128, -0.290613234 } }
    };

    bool passed = true;
    for (int scenario = 0; scenario < 4; ++scenario)
    {
        SpectralPhaserDSP dsp;
        dsp.prepare(48000.0);
        SpectralPhaserDSP::Parameters p;
        for (auto& value : p.values)
            value = static_cast<double>(static_cast<float>(value));
        p.values[SpectralPhaserDSP::feedback] = 0.0;
        p.values[SpectralPhaserDSP::stereoWidth] = 0.0;
        p.shape = scenario == 1 ? 1 : scenario == 2 ? 2 : 0;
        p.sync = scenario == 1;
        if (p.sync)
            p.bpm = 90.0;
        if (scenario == 2)
            p.values[SpectralPhaserDSP::mix] = 1.0;
        if (scenario == 3)
            p.values[SpectralPhaserDSP::mix] = 0.0;

        std::array<float, 128> silenceL {}, silenceR {};
        for (int i = 0; i < 750; ++i)
            dsp.process(silenceL.data(), silenceR.data(), 128, p);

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
            }
            if (base == 16384)
            {
                p.values[SpectralPhaserDSP::lowFrequency] = 340;
                p.values[SpectralPhaserDSP::high1Frequency] = 2300;
                p.values[SpectralPhaserDSP::high2Frequency] = 4900;
                p.values[SpectralPhaserDSP::phase] = static_cast<double>(0.7f);
            }
            // Deliberately split quanta at non-multiples of four.
            dsp.process(audio[0].data() + base, audio[1].data() + base, 37, p);
            dsp.process(audio[0].data() + base + 37, audio[1].data() + base + 37, 91, p);
        }
        for (std::size_t channel = 0; channel < 2; ++channel)
            for (std::size_t i = 0; i < points.size(); ++i)
            {
                const auto sample = audio[channel][static_cast<std::size_t>(points[i])];
                if (std::abs(sample - expected[scenario][channel][i]) > 0.0002)
                {
                    std::cerr << "Reference mismatch: scenario " << scenario << ", channel " << channel
                              << ", sample " << points[i] << ", actual "
                              << audio[channel][static_cast<std::size_t>(points[i])] << '\n';
                    passed = false;
                }
            }
    }
    return passed;
}

bool robustnessTests()
{
    bool passed = true;
    for (const auto sampleRate : { 44100.0, 48000.0, 96000.0 })
    for (const auto frequency : { 87.0, 400.0, 958.0, 1279.0 })
    {
        std::array<double, 2> energies {}, tails {};
        for (int setting = 0; setting < 2; ++setting)
        {
            SpectralPhaserDSP dsp;
            dsp.prepare(sampleRate);
            SpectralPhaserDSP::Parameters p;
            p.values[SpectralPhaserDSP::feedback] = setting == 0 ? 0.0 : 0.8;
            p.values[SpectralPhaserDSP::resonance] = 1.0;
            p.values[SpectralPhaserDSP::mix] = 1.0;
            p.values[SpectralPhaserDSP::depth] = 0.0;
            p.values[SpectralPhaserDSP::low] = p.values[SpectralPhaserDSP::high1]
                                              = p.values[SpectralPhaserDSP::high2] = 1.0;
            if (frequency == 400.0)
                p.values[SpectralPhaserDSP::lowFrequency] = p.values[SpectralPhaserDSP::high1Frequency]
                                                          = p.values[SpectralPhaserDSP::high2Frequency] = 400.0;
            std::array<float, 240> left {}, right {};
            for (int block = 0; block < 600; ++block)
            {
                for (std::size_t i = 0; i < left.size(); ++i)
                    left[i] = block < 400 ? static_cast<float>(0.01 * std::sin(
                        2.0 * 3.14159265358979323846 * frequency
                        * (block * 240.0 + static_cast<double>(i)) / sampleRate)) : 0.0f;
                right.fill(0.0f);
                dsp.process(left.data(), right.data(), static_cast<int>(left.size()), p);
                for (auto sample : left)
                {
                    if (block >= 300 && block < 400) energies[static_cast<std::size_t>(setting)] += sample * sample;
                    if (block >= 550) tails[static_cast<std::size_t>(setting)] += sample * sample;
                }
            }
        }
        if (energies[1] > energies[0] * 4.0 || tails[1] > 1.0e-5)
            std::cerr << "Feedback at " << frequency << " Hz: energy ratio " << energies[1] / energies[0]
                      << ", tail energy " << tails[1] << '\n';
        passed &= check(energies[1] <= energies[0] * 4.0, "feedback does not cause excessive level growth");
        passed &= check(tails[1] <= 1.0e-5, "feedback tail decays after input stops");
    }
    {
        SpectralPhaserDSP dryFeedback, fullFeedback;
        dryFeedback.prepare(48000.0);
        fullFeedback.prepare(48000.0);
        SpectralPhaserDSP::Parameters p;
        p.values[SpectralPhaserDSP::low] = p.values[SpectralPhaserDSP::high1]
                                           = p.values[SpectralPhaserDSP::high2] = 0.0;
        p.values[SpectralPhaserDSP::depth] = 0.0;
        p.values[SpectralPhaserDSP::mix] = 1.0;
        std::array<float, 240> a {}, b {}, silentA {}, silentB {};
        double energy = 0.0, difference = 0.0;
        for (int block = 0; block < 300; ++block)
        {
            for (std::size_t i = 0; i < a.size(); ++i)
                a[i] = b[i] = static_cast<float>(0.05 * std::sin(2.0 * 3.14159265358979323846
                                     * 330.0 * (block * 240.0 + static_cast<double>(i)) / 48000.0));
            silentA.fill(0.0f);
            silentB.fill(0.0f);
            p.values[SpectralPhaserDSP::feedback] = 0.0;
            dryFeedback.process(a.data(), silentA.data(), 240, p);
            p.values[SpectralPhaserDSP::feedback] = 0.8;
            fullFeedback.process(b.data(), silentB.data(), 240, p);
            if (block >= 200)
                for (std::size_t i = 0; i < a.size(); ++i)
                {
                    energy += a[i] * a[i];
                    difference += (a[i] - b[i]) * (a[i] - b[i]);
                }
        }
        passed &= check(difference > energy * 0.0025, "feedback still changes the phaser sound");
    }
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
                passed &= check(std::isfinite(left[i]), "phaser output is finite");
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

bool stereoMotionTests()
{
    bool passed = true;
    for (const auto width : { 0.0, 0.2, 1.0 })
    {
        SpectralPhaserDSP dsp;
        dsp.prepare(48000.0);
        SpectralPhaserDSP::Parameters p;
        p.values[SpectralPhaserDSP::rate] = 1.0;
        p.values[SpectralPhaserDSP::depth] = width > 0.0 && width < 1.0 ? 0.65 : 1.0;
        p.values[SpectralPhaserDSP::sweep] = 0.0;
        p.values[SpectralPhaserDSP::stereoWidth] = width;
        p.values[SpectralPhaserDSP::feedback] = 0.0;
        p.values[SpectralPhaserDSP::mix] = 1.0;
        p.values[SpectralPhaserDSP::low] = p.values[SpectralPhaserDSP::high1]
                                           = p.values[SpectralPhaserDSP::high2] = 0.0;
        std::array<float, 240> left {}, right {};
        double leftEnergy = 0.0, rightEnergy = 0.0, midEnergy = 0.0;
        double minRatio = 100.0, maxRatio = 0.0;
        for (int block = 0; block < 600; ++block)
        {
            for (std::size_t i = 0; i < left.size(); ++i)
                left[i] = right[i] = static_cast<float>(0.05 * std::sin(2.0 * 3.14159265358979323846
                                                  * 1000.0 * (block * 240.0 + static_cast<double>(i)) / 48000.0));
            dsp.process(left.data(), right.data(), 240, p);
            if (block >= 200)
            {
                for (std::size_t i = 0; i < left.size(); ++i)
                {
                    leftEnergy += left[i] * left[i];
                    rightEnergy += right[i] * right[i];
                    const auto mid = (left[i] + right[i]) * 0.5;
                    midEnergy += mid * mid;
                }
                if ((block + 1) % 40 == 0)
                {
                    const auto ratio = leftEnergy / rightEnergy;
                    minRatio = std::min(minRatio, ratio);
                    maxRatio = std::max(maxRatio, ratio);
                    passed &= check(midEnergy > 0.65 * (leftEnergy + rightEnergy) * 0.5,
                                    "stereo movement remains audible when summed to mono");
                    leftEnergy = rightEnergy = midEnergy = 0.0;
                }
            }
        }
        if (width == 0.0)
            passed &= check(std::abs(minRatio - 1.0) < 0.001 && std::abs(maxRatio - 1.0) < 0.001,
                            "zero stereo width leaves a centred mono signal centred");
        else if (width == 1.0)
            passed &= check(minRatio < 0.5 && maxRatio > 2.0,
                            "the LFO moves the wet signal in both stereo directions");
        else
            passed &= check(minRatio < 0.75 && maxRatio > 1.33,
                            "default depth and width produce measurable stereo movement");
    }

    SpectralPhaserDSP narrow, wide;
    narrow.prepare(48000.0);
    wide.prepare(48000.0);
    SpectralPhaserDSP::Parameters p;
    p.values[SpectralPhaserDSP::mix] = 0.0;
    std::array<float, 240> a {}, b {}, c {}, d {};
    for (int block = 0; block < 200; ++block)
    {
        for (std::size_t i = 0; i < a.size(); ++i)
        {
            const auto time = block * 240.0 + static_cast<double>(i);
            a[i] = c[i] = static_cast<float>(0.1 * std::sin(time * 0.1));
            b[i] = d[i] = static_cast<float>(0.1 * std::cos(time * 0.07));
        }
        p.values[SpectralPhaserDSP::stereoWidth] = 0.0;
        narrow.process(a.data(), b.data(), 240, p);
        p.values[SpectralPhaserDSP::stereoWidth] = 1.0;
        wide.process(c.data(), d.data(), 240, p);
        if (block >= 100)
            for (std::size_t i = 0; i < a.size(); ++i)
                passed &= check(std::abs(a[i] - c[i]) < 1.0e-6f && std::abs(b[i] - d[i]) < 1.0e-6f,
                                "stereo motion does not pan the dry signal");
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

bool outputLimiterTests()
{
    bool passed = true;
    {
        SpectralPhaserDSP phaser;
        phaser.prepare(48000.0);
        SpectralPhaserDSP::Parameters p;
        p.values[SpectralPhaserDSP::mix] = 0.0;
        p.values[SpectralPhaserDSP::output] = 1.0;
        std::array<float, 240> left {}, right {};
        double peak = 0.0;
        for (int block = 0; block < 100; ++block)
        {
            for (std::size_t i = 0; i < left.size(); ++i)
                left[i] = right[i] = static_cast<float>(2.0 * std::sin(2.0 * 3.14159265358979323846
                                                                    * 1000.0 * (block * 240.0 + static_cast<double>(i)) / 48000.0));
            phaser.process(left.data(), right.data(), static_cast<int>(left.size()), p);
            if (block >= 50)
                for (auto sample : left) peak = std::max(peak, std::abs(static_cast<double>(sample)));
        }
        passed &= check(peak > 1.8 && peak < 2.2, "phaser sends unclipped audio to the limiter");
    }
    for (const auto sampleRate : { 44100.0, 48000.0, 96000.0 })
    {
        OutputLimiter limiter;
        limiter.prepare(sampleRate);
        const auto latency = limiter.getLatencySamples();
        const auto length = latency + 512;
        std::vector<float> left(static_cast<std::size_t>(length), 0.0f), right(left.size(), 0.0f);
        left[0] = 0.25f;
        right[0] = -0.125f;
        left[1] = std::numeric_limits<float>::quiet_NaN();
        right[1] = std::numeric_limits<float>::infinity();
        limiter.process(left.data(), right.data(), length);
        passed &= check(std::abs(left[static_cast<std::size_t>(latency)] - 0.25f) < 1.0e-7f
                        && std::abs(right[static_cast<std::size_t>(latency)] + 0.125f) < 1.0e-7f,
                        "quiet limiter output is delayed without level change");
        passed &= check(left[static_cast<std::size_t>(latency + 1)] == 0.0f
                        && right[static_cast<std::size_t>(latency + 1)] == 0.0f,
                        "limiter contains non-finite input");
        limiter.reset();
        std::fill(left.begin(), left.end(), 0.0f);
        std::fill(right.begin(), right.end(), 0.0f);
        left[0] = 0.25f;
        limiter.process(left.data(), right.data(), length);
        passed &= check(std::abs(left[static_cast<std::size_t>(latency)] - 0.25f) < 1.0e-7f,
                        "limiter reset clears delay and restores unity");
    }

    const auto truePeak = [](const std::vector<float>& audio)
    {
        constexpr double pi = 3.14159265358979323846;
        constexpr int half = 48;
        double maximum = 0.0;
        for (int phase = 0; phase < 16; ++phase)
        {
            std::array<double, half * 2> coefficients {};
            double sum = 0.0;
            for (int k = 0; k < half * 2; ++k)
            {
                const auto x = static_cast<double>(k - half) + phase / 16.0;
                const auto window = std::abs(x) < half ? 0.5 + 0.5 * std::cos(pi * x / half) : 0.0;
                coefficients[static_cast<std::size_t>(k)] =
                    (std::abs(x) < 1.0e-12 ? 1.0 : std::sin(pi * x) / (pi * x)) * window;
                sum += coefficients[static_cast<std::size_t>(k)];
            }
            for (std::size_t n = 0; n < audio.size() + half; ++n)
            {
                double value = 0.0;
                for (int k = 0; k < half * 2; ++k)
                    if (n >= static_cast<std::size_t>(k) && n - static_cast<std::size_t>(k) < audio.size())
                        value += coefficients[static_cast<std::size_t>(k)] * audio[n - static_cast<std::size_t>(k)] / sum;
                maximum = std::max(maximum, std::abs(value));
            }
        }
        return maximum;
    };
    for (const auto sampleRate : { 44100.0, 48000.0, 96000.0 })
    for (int scenario = 0; scenario < 10; ++scenario)
    {
        OutputLimiter limiter;
        limiter.prepare(sampleRate);
        const auto latency = limiter.getLatencySamples();
        const auto count = 8192 + latency + 64;
        std::vector<float> left(static_cast<std::size_t>(count), 0.0f), right(left.size(), 0.0f);
        std::uint32_t random = 1234567u + static_cast<std::uint32_t>(scenario) * 123u;
        for (int i = 0; i < 8192; ++i)
        {
            const auto envelope = scenario == 0 ? 1.0 : (i < 3000 ? 0.12 : 1.0);
            const auto frequency = scenario == 2 ? 0.43 : scenario == 5 ? 0.49 : scenario == 6 ? 0.497 : 0.25;
            random = random * 1664525u + 1013904223u;
            const auto noise = static_cast<double>(random) / 2147483648.0 - 1.0;
            const auto signal = (scenario == 3 || scenario >= 7) ? noise * envelope
                              : scenario == 4 ? (i % 137 == 0 ? 1.0 : 0.0)
                              : envelope * 1.1 * std::sin(2.0 * 3.14159265358979323846 * frequency * i + 0.7853981633974483);
            left[static_cast<std::size_t>(i)] = static_cast<float>(signal);
            right[static_cast<std::size_t>(i)] = left[static_cast<std::size_t>(i)] * 0.5f;
        }
        if (scenario == 0)
        {
            passed &= check(*std::max_element(left.begin(), left.end()) < OutputLimiter::ceiling,
                            "inter-sample test has no over-ceiling positive samples");
            passed &= check(truePeak(left) > 1.05, "test signal contains an inter-sample peak");
        }
        for (int start = 0; start < count; start += 73)
            limiter.process(left.data() + start, right.data() + start, std::min(73, count - start));
        const auto measured = truePeak(left);
        if (measured > OutputLimiter::ceiling)
            std::cerr << "True peak exceeded ceiling: " << sampleRate << " Hz, scenario " << scenario << ": " << measured << '\n';
        passed &= check(measured <= OutputLimiter::ceiling, "reconstructed output respects true-peak ceiling");
        for (int i = latency; i < count; ++i)
            passed &= check(std::abs(right[static_cast<std::size_t>(i)] - left[static_cast<std::size_t>(i)] * 0.5f) < 1.0e-6f,
                            "true-peak limiter links stereo gain");
    }

    SpectralPhaserAudioProcessor processor;
    processor.prepareToPlay(48000.0, 127);
    for (const auto* id : { "mix", "output", "feedback", "resonance", "low", "high1", "high2" })
        processor.parameters.getParameter(id)->setValueNotifyingHost(1.0f);
    juce::AudioBuffer<float> audio(2, 127);
    juce::MidiBuffer midi;
    auto peak = 0.0f;
    for (int block = 0; block < 200; ++block)
    {
        for (int i = 0; i < audio.getNumSamples(); ++i)
        {
            const auto t = static_cast<double>(block * audio.getNumSamples() + i);
            audio.setSample(0, i, static_cast<float>(2.0 * std::sin(t * 0.08)));
            audio.setSample(1, i, static_cast<float>(1.5 * std::cos(t * 0.12)));
        }
        processor.processBlock(audio, midi);
        for (int channel = 0; channel < 2; ++channel)
            for (int i = 0; i < audio.getNumSamples(); ++i)
            {
                const auto sample = audio.getSample(channel, i);
                passed &= check(std::isfinite(sample) && std::abs(sample) <= OutputLimiter::ceiling,
                                "plugin output remains below the limiter ceiling");
                peak = std::max(peak, std::abs(sample));
            }
    }
    passed &= check(peak > 0.5f, "limiter integration test exercises high output levels");
    processor.reset();
    processor.parameters.getParameter("hm2Enabled")->setValueNotifyingHost(1.0f);
    processor.parameters.getParameter("hm2Drive")->setValueNotifyingHost(1.0f);
    processor.parameters.getParameter("eqEnabled")->setValueNotifyingHost(1.0f);
    processor.parameters.getParameter("eq5Gain")->setValueNotifyingHost(1.0f);
    std::vector<float> limitedLeft, limitedRight;
    for (int block = 0; block < 100; ++block)
    {
        for (int i = 0; i < audio.getNumSamples(); ++i)
        {
            const auto t = static_cast<double>(block * audio.getNumSamples() + i);
            audio.setSample(0, i, static_cast<float>(1.5 * std::sin(t * 0.31) + 0.7 * std::sin(t * 2.1)));
            audio.setSample(1, i, static_cast<float>(1.2 * std::cos(t * 0.19)));
        }
        processor.processBlock(audio, midi);
        for (int i = 0; i < audio.getNumSamples(); ++i)
        {
            limitedLeft.push_back(audio.getSample(0, i));
            limitedRight.push_back(audio.getSample(1, i));
        }
    }
    passed &= check(truePeak(limitedLeft) <= OutputLimiter::ceiling
                    && truePeak(limitedRight) <= OutputLimiter::ceiling,
                    "full plugin chain limits reconstructed peaks on both channels");
    return passed;
}

bool hm2Tests()
{
    bool passed = true;
    HM2Drive drive;
    drive.prepare(48000.0);
    HM2Drive::Parameters parameters;
    std::array<float, 256> left {}, right {};
    for (std::size_t i = 0; i < left.size(); ++i)
        left[i] = right[i] = static_cast<float>(0.2 * std::sin(static_cast<double>(i) * 0.04));
    const auto original = left;
    drive.process(left.data(), right.data(), 256, parameters);
    passed &= check(left == original && right == original, "disabled HM-2 is an exact bypass");

    const auto measure = [](double frequency, double amount, double low, double high, double inputLevel = 0.1)
    {
        HM2Drive stage;
        stage.prepare(48000.0);
        HM2Drive::Parameters p { true, amount, low, high };
        std::array<float, 256> signal {}, silent {};
        double energy = 0.0, difference = 0.0, silentPeak = 0.0;
        for (int block = 0; block < 200; ++block)
        {
            for (std::size_t i = 0; i < signal.size(); ++i)
            {
                const auto n = static_cast<double>(block * 256) + static_cast<double>(i);
                signal[i] = static_cast<float>(inputLevel * std::sin(2.0 * 3.14159265358979323846 * frequency * n / 48000.0));
                silent[i] = 0.0f;
            }
            stage.process(signal.data(), silent.data(), 256, p);
            if (block >= 100)
                for (std::size_t i = 0; i < signal.size(); ++i)
                {
                    energy += signal[i] * signal[i];
                    difference += std::abs(signal[i]);
                    silentPeak = std::max(silentPeak, std::abs(static_cast<double>(silent[i])));
                }
        }
        return std::array<double, 3> { energy, difference, silentPeak };
    };
    const auto driven = measure(440.0, 1.0, 0.5, 0.5);
    for (const auto inputLevel : { 0.02, 0.05, 0.1 })
        for (const auto amount : { 0.65, 1.0 })
            passed &= check(measure(1000.0, amount, 0.5, 0.5, inputLevel)[0] / (256.0 * 100.0)
                                < inputLevel * inputLevel * 0.65,
                            "distortion does not substantially boost a steady input's RMS level");
    passed &= check(driven[2] == 0.0, "HM-2 does not crossfeed channels");
    passed &= check(measure(87.0, 0.0, 1.0, 0.5)[0] > measure(87.0, 0.0, 0.0, 0.5)[0] * 10.0,
                    "HM-2 low control boosts and cuts low frequencies");
    passed &= check(measure(1100.0, 0.0, 0.5, 1.0)[0] > measure(1100.0, 0.0, 0.5, 0.0)[0] * 10.0,
                    "HM-2 high control boosts and cuts midrange frequencies");
    const auto harmonicRatio = [](double amount, double inputLevel)
    {
        HM2Drive stage;
        stage.prepare(48000.0);
        HM2Drive::Parameters p { true, amount, 0.5, 0.5 };
        std::array<float, 240> signal {};
        double fundamentalSin = 0.0, fundamentalCos = 0.0, thirdSin = 0.0, thirdCos = 0.0, mean = 0.0;
        constexpr double omega = 2.0 * 3.14159265358979323846 * 1000.0 / 48000.0;
        for (int block = 0; block < 200; ++block)
        {
            for (std::size_t i = 0; i < signal.size(); ++i)
                signal[i] = static_cast<float>(inputLevel * std::sin(omega * (block * 240.0 + static_cast<double>(i))));
            stage.process(signal.data(), nullptr, 240, p);
            if (block >= 100)
                for (std::size_t i = 0; i < signal.size(); ++i)
                {
                    const auto phase = omega * (block * 240.0 + static_cast<double>(i));
                    const auto value = static_cast<double>(signal[i]);
                    fundamentalSin += value * std::sin(phase);
                    fundamentalCos += value * std::cos(phase);
                    thirdSin += value * std::sin(3.0 * phase);
                    thirdCos += value * std::cos(3.0 * phase);
                    mean += value;
                }
        }
        return std::array<double, 2> {
            std::hypot(thirdSin, thirdCos) / std::hypot(fundamentalSin, fundamentalCos),
            mean / 24000.0
        };
    };
    const auto lowDriveHarmonics = harmonicRatio(0.0, 0.1);
    const auto highDriveHarmonics = harmonicRatio(1.0, 0.1);
    passed &= check(highDriveHarmonics[0] > lowDriveHarmonics[0] + 0.02,
                    "higher drive increases harmonic distortion");
    passed &= check(std::abs(highDriveHarmonics[1]) < 0.001,
                    "HM-2 DC blocker removes saturation offset");
    for (const auto inputLevel : { 0.02, 0.05, 0.1 })
        passed &= check(harmonicRatio(0.65, inputLevel)[0] > 0.2,
                        "default distortion adds strong harmonics at typical input levels");

    const auto pluginDistortion = [](bool enabled)
    {
        SpectralPhaserAudioProcessor processor;
        processor.parameters.getParameter("mix")->setValueNotifyingHost(0.0f);
        processor.parameters.getParameter("hm2Enabled")->setValueNotifyingHost(enabled ? 1.0f : 0.0f);
        processor.prepareToPlay(48000.0, 240);
        juce::AudioBuffer<float> buffer(2, 240);
        juce::MidiBuffer midi;
        double energy = 0.0, fundamentalSin = 0.0, fundamentalCos = 0.0, thirdSin = 0.0, thirdCos = 0.0;
        constexpr double omega = 2.0 * 3.14159265358979323846 * 1000.0 / 48000.0;
        for (int block = 0; block < 200; ++block)
        {
            for (int i = 0; i < buffer.getNumSamples(); ++i)
                buffer.setSample(0, i, static_cast<float>(0.05 * std::sin(omega * (block * 240 + i))));
            buffer.copyFrom(1, 0, buffer, 0, 0, buffer.getNumSamples());
            processor.processBlock(buffer, midi);
            if (block >= 100)
                for (int i = 0; i < buffer.getNumSamples(); ++i)
                {
                    const auto value = static_cast<double>(buffer.getSample(0, i));
                    const auto phase = omega * (block * 240 + i);
                    energy += value * value;
                    fundamentalSin += value * std::sin(phase);
                    fundamentalCos += value * std::cos(phase);
                    thirdSin += value * std::sin(3.0 * phase);
                    thirdCos += value * std::cos(3.0 * phase);
                }
        }
        return std::array<double, 2> { energy, std::hypot(thirdSin, thirdCos) / std::hypot(fundamentalSin, fundamentalCos) };
    };
    const auto cleanPlugin = pluginDistortion(false);
    const auto distortedPlugin = pluginDistortion(true);
    passed &= check(distortedPlugin[1] > 0.2 && cleanPlugin[1] < 0.01,
                    "distortion remains audible at the plugin output");
    passed &= check(distortedPlugin[0] < cleanPlugin[0] * 1.35,
                    "enabling distortion does not substantially increase output RMS");

    for (const auto sampleRate : { 44100.0, 48000.0, 96000.0 })
    {
        drive.prepare(sampleRate);
        parameters = { true, 1.0, 1.0, 1.0 };
        for (int block = 0; block < 200; ++block)
        {
            for (std::size_t i = 0; i < left.size(); ++i)
            {
                const auto n = static_cast<double>(block * 256) + static_cast<double>(i);
                left[i] = static_cast<float>(3.0 * std::sin(n * 0.2));
                right[i] = 0.0f;
            }
            if (block == 100) parameters = { true, 0.0, 0.0, 0.0 };
            drive.process(left.data(), right.data(), 256, parameters);
            for (std::size_t i = 0; i < left.size(); ++i)
                passed &= check(std::isfinite(left[i]) && std::abs(left[i]) < 10.0f && right[i] == 0.0f,
                                "HM-2 stays finite and stereo-independent at extreme settings");
        }
    }
    drive.prepare(48000.0);
    drive.reset();
    left.fill(0.2f);
    parameters.enabled = true;
    float previous = 0.2f;
    float maxStep = 0.0f;
    for (int block = 0; block < 30; ++block)
    {
        left.fill(0.2f);
        if (block == 15) parameters.enabled = false;
        drive.process(left.data(), nullptr, 256, parameters);
        for (const auto sample : left)
        {
            maxStep = std::max(maxStep, std::abs(sample - previous));
            previous = sample;
        }
    }
    passed &= check(maxStep < 0.005f, "HM-2 bypass transitions are smooth for steady input");
    left = original;
    right = original;
    drive.process(left.data(), right.data(), 256, parameters);
    passed &= check(left == original && right == original, "HM-2 returns to exact bypass after fade-out");

    SpectralPhaserAudioProcessor processor;
    for (const auto* id : { "hm2Enabled", "hm2Drive", "hm2Low", "hm2High" })
    {
        const auto* parameter = processor.parameters.getParameter(id);
        passed &= check(parameter != nullptr && parameter->isAutomatable(), "HM-2 parameters are automatable");
    }
    auto oldState = processor.parameters.copyState();
    for (int i = oldState.getNumChildren(); --i >= 0;)
        if (oldState.getChild(i).getProperty("id").toString().startsWith("hm2"))
            oldState.removeChild(i, nullptr);
    juce::MemoryBlock oldData;
    if (const auto xml = oldState.createXml()) juce::AudioProcessor::copyXmlToBinary(*xml, oldData);
    auto* enabled = processor.parameters.getParameter("hm2Enabled");
    auto* amount = processor.parameters.getParameter("hm2Drive");
    auto* low = processor.parameters.getParameter("hm2Low");
    auto* high = processor.parameters.getParameter("hm2High");
    if (enabled == nullptr || amount == nullptr || low == nullptr || high == nullptr) return false;
    passed &= check(enabled->getValue() < 0.5f && std::abs(amount->getValue() - 0.65f) < 1.0e-5f,
                    "HM-2 is disabled by default");
    enabled->setValueNotifyingHost(1.0f);
    amount->setValueNotifyingHost(0.9f);
    low->setValueNotifyingHost(0.3f);
    high->setValueNotifyingHost(0.8f);
    juce::MemoryBlock state;
    processor.getStateInformation(state);
    processor.setStateInformation(oldData.getData(), static_cast<int>(oldData.getSize()));
    passed &= check(enabled->getValue() < 0.5f && std::abs(amount->getValue() - 0.65f) < 1.0e-5f
                    && std::abs(low->getValue() - 0.5f) < 1.0e-5f && std::abs(high->getValue() - 0.5f) < 1.0e-5f,
                    "old state restores bypass and HM-2 defaults");
    processor.setStateInformation(state.getData(), static_cast<int>(state.getSize()));
    passed &= check(enabled->getValue() > 0.5f && std::abs(amount->getValue() - 0.9f) < 1.0e-5f
                    && std::abs(low->getValue() - 0.3f) < 1.0e-5f && std::abs(high->getValue() - 0.8f) < 1.0e-5f,
                    "HM-2 state is restored");

    processor.parameters.getParameter("eqEnabled")->setValueNotifyingHost(1.0f);
    auto* eqGain = processor.parameters.getParameter("eq5Gain");
    eqGain->setValueNotifyingHost(eqGain->convertTo0to1(9.0f));
    processor.prepareToPlay(48000.0, 256);
    HM2Drive referenceDrive;
    ParametricEQ referenceEq;
    SpectralPhaserDSP referencePhaser;
    OutputLimiter referenceLimiter;
    referenceDrive.prepare(48000.0);
    referenceEq.prepare(48000.0);
    referencePhaser.prepare(48000.0);
    referenceLimiter.prepare(48000.0);
    HM2Drive::Parameters driveParameters { true, amount->getValue(), low->getValue(), high->getValue() };
    ParametricEQ::Parameters eqParameters;
    eqParameters.enabled = true;
    for (std::size_t band = 0; band < eqParameters.bands.size(); ++band)
        eqParameters.bands[band] = {
            processor.parameters.getRawParameterValue(SpectralPhaserParameters::eqId(band, "Frequency"))->load(),
            processor.parameters.getRawParameterValue(SpectralPhaserParameters::eqId(band, "Gain"))->load(),
            processor.parameters.getRawParameterValue(SpectralPhaserParameters::eqId(band, "Q"))->load()
        };
    SpectralPhaserDSP::Parameters phaserParameters;
    for (std::size_t i = 0; i < phaserParameters.values.size(); ++i)
        phaserParameters.values[i] = processor.parameters.getRawParameterValue(SpectralPhaserParameters::floats[i].id)->load();
    juce::AudioBuffer<float> buffer(2, 256);
    juce::MidiBuffer midi;
    for (int block = 0; block < 60; ++block)
    {
        for (std::size_t i = 0; i < left.size(); ++i)
        {
            const auto n = static_cast<double>(block * 256) + static_cast<double>(i);
            left[i] = static_cast<float>(0.12 * std::sin(n * 0.11));
            right[i] = static_cast<float>(0.07 * std::cos(n * 0.06));
            buffer.setSample(0, static_cast<int>(i), left[i]);
            buffer.setSample(1, static_cast<int>(i), right[i]);
        }
        processor.processBlock(buffer, midi);
        referenceDrive.process(left.data(), right.data(), 256, driveParameters);
        referenceEq.process(left.data(), right.data(), 256, eqParameters);
        referencePhaser.process(left.data(), right.data(), 256, phaserParameters);
        referenceLimiter.process(left.data(), right.data(), 256);
        for (std::size_t i = 0; i < left.size(); ++i)
            passed &= check(std::abs(buffer.getSample(0, static_cast<int>(i)) - left[i]) < 1.0e-6f
                            && std::abs(buffer.getSample(1, static_cast<int>(i)) - right[i]) < 1.0e-6f,
                            "HM-2 runs before the existing pre-EQ and phaser");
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
        OutputLimiter referenceLimiter;
        referenceLimiter.prepare(44100.0);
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
            referenceLimiter.process(left.data(), right.data(), 73);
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
        juce::Image tooltipImage(juce::Image::ARGB, 250, 60, true);
        juce::Graphics tooltipGraphics(tooltipImage);
        editor->getLookAndFeel().drawTooltip(tooltipGraphics, "Drag a band to adjust the EQ", 250, 60);
        const auto tooltipBackground = tooltipImage.getPixelAt(20, 10);
        const auto tooltipText = editor->getLookAndFeel().findColour(juce::TooltipWindow::textColourId);
        passed &= check(tooltipBackground.getPerceivedBrightness() > 0.8f
                        && tooltipBackground.getRed() > tooltipBackground.getGreen()
                        && tooltipBackground.getPerceivedBrightness() - tooltipText.getPerceivedBrightness() > 0.5f,
                        "tooltips use a light pastel background and legible text");
        LevelMeters* meters = nullptr;
        for (auto* child : editor->getChildren())
            if (auto* component = dynamic_cast<LevelMeters*>(child)) meters = component;
        if (!check(meters != nullptr && meters->isVisible()
                   && editor->getLocalBounds().contains(meters->getBounds()), "level meters fit in the editor"))
            return false;
        passed &= check(std::abs(meters->getBounds().getCentreX() - editor->getWidth() / 2) <= 1,
                        "preamp meters are centered in the editor");
        passed &= check(meters->getY() >= 18, "preamp meters have space above the editor frame");
        const auto silentMeters = meters->createComponentSnapshot(meters->getLocalBounds());
        juce::AudioBuffer<float> audio(2, 512);
        for (int i = 0; i < audio.getNumSamples(); ++i)
        {
            audio.setSample(0, i, 0.1f);
            audio.setSample(1, i, -0.1f);
        }
        juce::MidiBuffer midi;
        processor.processBlock(audio, midi);
        passed &= check(std::abs(processor.inputPeaks[0].load() - 0.1f) < 1.0e-6f
                        && std::abs(processor.inputPeaks[1].load() - 0.1f) < 1.0e-6f
                        && processor.outputPeaks[0].load() > 0.0f && processor.outputPeaks[1].load() > 0.0f,
                        "input and output meters capture both channels");
        std::array<SpectrumFifo::Frame, 512> frames {};
        passed &= check(processor.spectrumFifo.pop(frames.data(), 512) == 512, "output frames reach the analyser");
        for (int i = 0; i < audio.getNumSamples(); ++i)
            passed &= check(std::abs(frames[static_cast<std::size_t>(i)].left - audio.getSample(0, i)) < 1.0e-7f
                            && std::abs(frames[static_cast<std::size_t>(i)].right - audio.getSample(1, i)) < 1.0e-7f,
                            "analyser receives both processed channels");
        int meterPixelsChanged = 0;
        for (int attempt = 0; attempt < 50 && meterPixelsChanged == 0; ++attempt)
        {
            juce::Thread::sleep(10);
            juce::Timer::callPendingTimersSynchronously();
            const auto activeMeters = meters->createComponentSnapshot(meters->getLocalBounds());
            for (int y = 0; y < activeMeters.getHeight(); ++y)
                for (int x = 0; x < activeMeters.getWidth(); ++x)
                    if (activeMeters.getPixelAt(x, y) != silentMeters.getPixelAt(x, y))
                        ++meterPixelsChanged;
        }
        passed &= check(meterPixelsChanged > 10, "level meters render the captured audio");

        juce::Slider* rateSlider = nullptr;
        juce::TextButton* advancedButton = nullptr;
        juce::TextButton* distortionButton = nullptr;
        EQDisplay* eq = nullptr;
        ParametricEQDisplay* parametricEq = nullptr;
        juce::TextButton* phaserView = nullptr;
        juce::TextButton* eqView = nullptr;
        juce::ToggleButton* eqEnabled = nullptr;
        juce::ToggleButton* hm2Enabled = nullptr;
        juce::Slider* hm2Drive = nullptr;
        Spectrogram* spectrogram = nullptr;
        for (auto* child : editor->getChildren())
        {
            if (auto* slider = dynamic_cast<juce::Slider*>(child))
            {
                if (slider->getName() == "Rate") rateSlider = slider;
                if (slider->getName() == "Distortion Drive") hm2Drive = slider;
            }
            if (auto* button = dynamic_cast<juce::TextButton*>(child))
            {
                if (button->getButtonText() == "ADVANCED  +") advancedButton = button;
                if (button->getButtonText() == "DISTORTION  +") distortionButton = button;
                if (button->getButtonText() == "PHASER") phaserView = button;
                if (button->getButtonText() == "8-BAND EQ") eqView = button;
            }
            if (auto* button = dynamic_cast<juce::ToggleButton*>(child))
            {
                if (button->getButtonText() == "EQ ON") eqEnabled = button;
                if (button->getButtonText() == "DISTORTION ON") hm2Enabled = button;
            }
            if (auto* display = dynamic_cast<EQDisplay*>(child))
                eq = display;
            if (auto* display = dynamic_cast<ParametricEQDisplay*>(child))
                parametricEq = display;
            if (auto* display = dynamic_cast<Spectrogram*>(child))
                spectrogram = display;
        }
        passed &= check(rateSlider != nullptr && advancedButton != nullptr && eq != nullptr
                        && spectrogram != nullptr && parametricEq != nullptr && phaserView != nullptr
                        && eqView != nullptr && eqEnabled != nullptr && hm2Enabled != nullptr && hm2Drive != nullptr
                        && distortionButton != nullptr,
                        "interface controls exist");
        if (rateSlider == nullptr || advancedButton == nullptr || eq == nullptr || spectrogram == nullptr
            || parametricEq == nullptr || phaserView == nullptr || eqView == nullptr || eqEnabled == nullptr
            || hm2Enabled == nullptr || hm2Drive == nullptr || distortionButton == nullptr) return false;
        const auto hasFrequencyLabel = [](const juce::Image& image, juce::Rectangle<float> plot,
                                          int labelY, float frequency)
        {
            const auto x = plot.getX() + plot.getWidth() * std::log(frequency / 20.0f) / std::log(1000.0f);
            int brightPixels = 0;
            for (int y = labelY; y < labelY + 14; ++y)
                for (int column = static_cast<int>(x) - 20; column <= static_cast<int>(x) + 20; ++column)
                    if (image.getPixelAt(column, y).getPerceivedBrightness() > 0.5f)
                        ++brightPixels;
            return brightPixels >= 5;
        };
        const auto eqPlotBounds = eq->getLocalBounds().toFloat().reduced(20.0f)
                                      .withTrimmedTop(28.0f).withTrimmedBottom(15.0f);
        const auto baseImage = eq->createComponentSnapshot(eq->getLocalBounds());
        const auto parametricImage = parametricEq->createComponentSnapshot(parametricEq->getLocalBounds());
        auto spectrumBounds = spectrogram->getLocalBounds().reduced(9);
        spectrumBounds.removeFromRight(72);
        spectrumBounds = spectrumBounds.reduced(3).reduced(12, 9);
        spectrumBounds.reduce(7, 4);
        spectrumBounds.removeFromTop(20);
        const auto spectrumFooter = spectrumBounds.removeFromBottom(18);
        const auto spectrumImage = spectrogram->createComponentSnapshot(spectrogram->getLocalBounds());
        for (const auto frequency : { 100.0f, 300.0f, 1000.0f, 10000.0f })
        {
            passed &= check(hasFrequencyLabel(baseImage, eqPlotBounds, eq->getHeight() - 21, frequency)
                            && hasFrequencyLabel(parametricImage, eqPlotBounds, eq->getHeight() - 21, frequency)
                            && hasFrequencyLabel(spectrumImage, spectrumBounds.toFloat(),
                                                 spectrumFooter.getY() + 3, frequency),
                            "EQ and spectrogram label logarithmic frequency positions");
        }
        passed &= check(!hm2Enabled->isVisible() && !hm2Drive->isVisible() && spectrogram->isVisible(),
                        "distortion controls are initially collapsed");
        distortionButton->onClick();
        passed &= check(hm2Enabled->isVisible() && editor->getLocalBounds().contains(hm2Enabled->getBounds())
                        && hm2Drive->isVisible() && editor->getLocalBounds().contains(hm2Drive->getBounds())
                        && !spectrogram->isVisible(), "distortion controls fit the expanded panel");
        std::array<juce::Slider*, 3> distortionControls {};
        constexpr std::array<const char*, 3> distortionNames { "Distortion Drive", "Distortion Low", "Distortion High" };
        for (auto* child : editor->getChildren())
            if (auto* slider = dynamic_cast<juce::Slider*>(child))
                for (std::size_t i = 0; i < distortionNames.size(); ++i)
                    if (slider->getName() == distortionNames[i]) distortionControls[i] = slider;
        for (std::size_t i = 0; i < distortionControls.size(); ++i)
        {
            const auto* control = distortionControls[i];
            passed &= check(control != nullptr && control->isVisible() && !control->getBounds().isEmpty()
                            && spectrogram->getBounds().contains(control->getBounds())
                            && !hm2Enabled->getBounds().intersects(control->getBounds()),
                            "distortion controls are accessible within the panel");
            if (control != nullptr)
                for (std::size_t j = 0; j < i; ++j)
                    if (distortionControls[j] != nullptr)
                        passed &= check(!control->getBounds().intersects(distortionControls[j]->getBounds()),
                                        "distortion controls do not overlap");
        }
        hm2Drive->setValue(0.8, juce::sendNotificationSync);
        hm2Enabled->setToggleState(true, juce::sendNotificationSync);
        passed &= check(processor.parameters.getRawParameterValue("hm2Enabled")->load() > 0.5f
                        && std::abs(processor.parameters.getRawParameterValue("hm2Drive")->load() - 0.8f) < 1.0e-5f,
                        "HM-2 controls update host parameters");
        passed &= check(distortionButton->getToggleState(), "distortion button reflects enabled state");
        hm2Enabled->setToggleState(false, juce::sendNotificationSync);
        distortionButton->onClick();
        passed &= check(!hm2Enabled->isVisible() && !hm2Drive->isVisible() && spectrogram->isVisible(),
                        "collapsing distortion restores the spectrum");
        phaserView->onClick();
        passed &= check(eq->isVisible() && !parametricEq->isVisible(), "phaser view can be selected");
        eqView->onClick();
        passed &= check(!eq->isVisible() && parametricEq->isVisible(), "eight-band EQ view can be selected");
        eqEnabled->setToggleState(true, juce::sendNotificationSync);
        passed &= check(processor.parameters.getRawParameterValue("eqEnabled")->load() > 0.5f,
                        "EQ toggle changes the host parameter");
        const auto before = spectrogram->createComponentSnapshot(spectrogram->getLocalBounds());
        auto silentBrightness = 0.0f;
        for (int y = 55; y < before.getHeight() - 55; ++y)
            for (int x = 40; x < before.getWidth() - 115; ++x)
                silentBrightness = std::max(silentBrightness, before.getPixelAt(x, y).getBrightness());
        passed &= check(silentBrightness < 0.35f, "silent spectrogram has no false bright signal");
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
        passed &= check(brightestSignal > 0.75f, "moderate output produces a bright spectrogram trace");
        rateSlider->setValue(2.0, juce::sendNotificationSync);
        passed &= check(std::abs(processor.parameters.getRawParameterValue("rate")->load() - 2.0f) < 1.0e-5f,
                        "main control updates automation parameter");
        const auto initialHeight = editor->getHeight();
        advancedButton->onClick();
        passed &= check(editor->getHeight() == initialHeight && !spectrogram->isVisible(),
                        "advanced panel opens without enlarging the window");
        constexpr std::array<const char*, 8> advancedNames {
            "Resonance", "Feedback", "Output", "Sweep", "Phase", "Stereo Width", "Low Rate", "High Rate"
        };
        std::array<juce::Slider*, advancedNames.size()> advancedControls {};
        for (std::size_t i = 0; i < advancedNames.size(); ++i)
        {
            for (auto* child : editor->getChildren())
                if (auto* slider = dynamic_cast<juce::Slider*>(child))
                    if (slider->getName() == advancedNames[i]) advancedControls[i] = slider;
            auto* control = advancedControls[i];
            passed &= check(control != nullptr && control->isVisible() && control->getWidth() > 0
                            && control->getHeight() > 0 && spectrogram->getBounds().contains(control->getBounds()),
                            "each advanced control is visible within the panel");
            if (control != nullptr)
                for (std::size_t j = 0; j < i; ++j)
                    if (advancedControls[j] != nullptr)
                        passed &= check(!control->getBounds().intersects(advancedControls[j]->getBounds()),
                                        "advanced controls do not overlap");
        }
        if (advancedControls[0] != nullptr)
        {
            advancedControls[0]->setValue(0.7, juce::sendNotificationSync);
            passed &= check(std::abs(processor.parameters.getRawParameterValue("resonance")->load() - 0.7f) < 1.0e-5f,
                            "advanced control updates automation parameter");
        }
        advancedButton->onClick();
        passed &= check(editor->getHeight() == initialHeight && spectrogram->isVisible(),
                        "closing advanced panel restores the spectrogram");
        for (auto* control : advancedControls)
            passed &= check(control != nullptr && !control->isVisible(), "advanced controls are hidden when closed");
        distortionButton->onClick();
        advancedButton->onClick();
        passed &= check(!hm2Drive->isVisible() && advancedControls[0] != nullptr && advancedControls[0]->isVisible(),
                        "switching panels hides distortion and opens advanced controls");
        advancedButton->onClick();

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

    processor.prepareToPlay(48000.0, 512);
    juce::AudioBuffer<float> audio(2, 512);
    audio.clear();
    audio.setSample(0, 0, 0.5f);
    juce::MidiBuffer midi;
    processor.processBlock(audio, midi);
    const auto latency = processor.getLatencySamples();
    passed &= check(latency > 0 && latency < audio.getNumSamples(), "limiter latency is reported");
    passed &= check(std::abs(audio.getSample(0, latency) - 0.5f) > 0.01f, "effect processes audio");
    passed &= check(audio.getMagnitude(1, 0, audio.getNumSamples()) < 1.0e-8f, "processor keeps channels independent");
    const auto firstSample = audio.getSample(0, latency);
    processor.reset();
    audio.clear();
    audio.setSample(0, 0, 0.5f);
    processor.processBlock(audio, midi);
    passed &= check(std::abs(audio.getSample(0, latency) - firstSample) < 1.0e-7f, "reset clears the DSP state");
    processor.releaseResources();
    passed &= referenceTests();
    passed &= robustnessTests();
    passed &= stereoMotionTests();
    passed &= parametricEQTests();
    passed &= outputLimiterTests();
    passed &= hm2Tests();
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
