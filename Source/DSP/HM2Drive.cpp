#include "HM2Drive.h"

#include <juce_audio_basics/juce_audio_basics.h>

#include <algorithm>
#include <cmath>

namespace
{
constexpr double pi = 3.14159265358979323846;

double control(double value, double fallback)
{
    return std::isfinite(value) ? std::clamp(value, 0.0, 1.0) : fallback;
}

double logCosh(double x)
{
    const auto magnitude = std::abs(x);
    return magnitude + std::log1p(std::exp(-2.0 * magnitude)) - std::log(2.0);
}
}

void HM2Drive::prepare(double newSampleRate)
{
    sampleRate = std::isfinite(newSampleRate) && newSampleRate >= 100.0 ? newSampleRate : 44100.0;
    smoothing = 1.0 - std::exp(-1.0 / (sampleRate * 0.02));
    dcPole = std::exp(-2.0 * pi * 20.0 / sampleRate);
    reset();
}

void HM2Drive::reset()
{
    channels = {};
    coefficients = {};
    drive = 0.65;
    wet = 0.0;
    inputPower = outputPower = 0.0;
}

double HM2Drive::Filter::process(double input, const Coefficients& c)
{
    const auto output = c.b0 * input + c.b1 * x1 + c.b2 * x2 - c.a1 * y1 - c.a2 * y2;
    x2 = x1;
    x1 = input;
    y2 = y1;
    y1 = std::isfinite(output) ? output : 0.0;
    return y1;
}

HM2Drive::Coefficients HM2Drive::peak(double frequency, double q, double gainDb) const
{
    const auto omega = 2.0 * pi * std::min(frequency, sampleRate * 0.45) / sampleRate;
    const auto amplitude = std::pow(10.0, gainDb / 40.0);
    const auto alpha = std::sin(omega) / (2.0 * q);
    const auto a0 = 1.0 + alpha / amplitude;
    const auto b1 = -2.0 * std::cos(omega) / a0;
    return { (1.0 + alpha * amplitude) / a0, b1, (1.0 - alpha * amplitude) / a0,
             b1, (1.0 - alpha / amplitude) / a0 };
}

double HM2Drive::saturate(double input, double previousInput, double bias)
{
    const auto delta = input - previousInput;
    const auto biasOutput = std::tanh(bias);
    if (std::abs(delta) < 1.0e-4)
        return std::tanh((input + previousInput) * 0.5 + bias) - biasOutput;
    return (logCosh(input + bias) - logCosh(previousInput + bias)) / delta - biasOutput;
}

void HM2Drive::process(float* left, float* right, int numSamples, const Parameters& parameters)
{
    if (!parameters.enabled && wet == 0.0)
        return;

    juce::ScopedNoDenormals noDenormals;
    const auto targetDrive = control(parameters.drive, 0.65);
    const auto low = control(parameters.low, 0.5);
    const auto high = control(parameters.high, 0.5);
    const std::array<Coefficients, 3> target {
        peak(87.0, 0.8, (low - 0.5) * 18.0),
        peak(900.0, 0.9, (high - 0.5) * 12.0),
        peak(1300.0, 0.9, (high - 0.5) * 12.0)
    };
    const std::array<float*, 2> buffers { left, right };
    const auto fadeStep = 1.0 / (sampleRate * 0.01);
    for (int i = 0; i < numSamples; ++i)
    {
        wet = std::clamp(wet + (parameters.enabled ? fadeStep : -fadeStep), 0.0, 1.0);
        if (!parameters.enabled && wet == 0.0)
        {
            reset();
            break;
        }
        drive += (targetDrive - drive) * smoothing;
        for (std::size_t band = 0; band < coefficients.size(); ++band)
        {
            auto& c = coefficients[band];
            const auto& t = target[band];
            c.b0 += (t.b0 - c.b0) * smoothing;
            c.b1 += (t.b1 - c.b1) * smoothing;
            c.b2 += (t.b2 - c.b2) * smoothing;
            c.a1 += (t.a1 - c.a1) * smoothing;
            c.a2 += (t.a2 - c.a2) * smoothing;
        }
        std::array<double, 2> drySamples {}, distortedSamples {};
        double inputPeak = 0.0, outputPeak = 0.0;
        for (std::size_t ch = 0; ch < buffers.size(); ++ch)
        {
            if (buffers[ch] == nullptr)
                continue;
            auto& state = channels[ch];
            const auto sample = static_cast<double>(buffers[ch][i]);
            const auto dry = std::isfinite(sample) ? sample : 0.0;
            const auto input = std::clamp(dry, -8.0, 8.0);
            const auto driven = input * (2.0 + 300.0 * drive * drive);
            const auto firstStage = saturate(driven, state.previousDriveInput, 0.18);
            state.previousDriveInput = driven;
            const auto clipInput = firstStage * 2.4;
            const auto value = 0.32 * saturate(clipInput, state.previousClipInput, 0.0);
            state.previousClipInput = clipInput;
            drySamples[ch] = dry;
            distortedSamples[ch] = value;
            inputPeak = std::max(inputPeak, std::abs(dry));
            outputPeak = std::max(outputPeak, std::abs(value));
        }
        inputPower += smoothing * (inputPeak * inputPeak - inputPower);
        outputPower += smoothing * (outputPeak * outputPeak - outputPower);
        const auto level = outputPower > 1.0e-20 ? std::min(1.0, std::sqrt(inputPower / outputPower)) : 1.0;
        for (std::size_t ch = 0; ch < buffers.size(); ++ch)
            if (buffers[ch] != nullptr)
            {
                auto& state = channels[ch];
                auto value = distortedSamples[ch] * level;
                for (std::size_t band = 0; band < coefficients.size(); ++band)
                    value = state.filters[band].process(value, coefficients[band]);
                const auto dcBlocked = value - state.dcInput + dcPole * state.dcOutput;
                state.dcInput = value;
                state.dcOutput = std::isfinite(dcBlocked) ? dcBlocked : 0.0;
                buffers[ch][i] = static_cast<float>(drySamples[ch] + (state.dcOutput - drySamples[ch]) * wet);
            }
    }
}
