#include "SpectralPhaser.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <limits>

namespace
{
constexpr double pi = 3.14159265358979323846;

double finiteOrZero(double value)
{
    return std::isfinite(value) ? value : 0.0;
}

}

SpectralPhaserDSP::SpectralPhaserDSP()
    : seed(static_cast<std::uint32_t>(std::chrono::steady_clock::now().time_since_epoch().count()))
{
    prepare(sampleRate);
}

void SpectralPhaserDSP::prepare(double newSampleRate)
{
    sampleRate = std::isfinite(newSampleRate) && newSampleRate >= 100.0 ? newSampleRate : 44100.0;
    coefficientSmoothing = 1.0 - std::exp(-1.0 / (sampleRate * 0.012));
    controlSmoothing = 1.0 - std::exp(-1.0 / (sampleRate * 0.02));
    panSmoothing = 1.0 - std::exp(-1.0 / (sampleRate * 0.005));
    reset();
}

void SpectralPhaserDSP::reset()
{
    channels = {};
    phases = {};
    bandFrequencies = {};
    allPassModulation = {};
    controls = {};
    coefficientCounter = 0;
    feedbackHeadroom = 1.0;
    panPosition = 0.0;
    for (auto& channel : channels)
        for (auto& lfo : channel.lfos)
        {
            seed += 0x9e3779b9u;
            lfo.randomState = seed != 0 ? seed : 1u;
            lfo.target = lfo.randomBipolar();
        }
}

double SpectralPhaserDSP::Lfo::randomBipolar()
{
    randomState ^= randomState << 13;
    randomState ^= randomState >> 17;
    randomState ^= randomState << 5;
    return static_cast<double>(randomState) * (2.0 / 4294967296.0) - 1.0;
}

double SpectralPhaserDSP::Lfo::next(double phaseValue, int shape)
{
    const auto newCycle = static_cast<int>(std::floor(phaseValue));
    const auto position = phaseValue - newCycle;
    if (!initialised || cycle != newCycle)
    {
        previous = target;
        target = randomBipolar();
        cycle = newCycle;
        initialised = true;
    }

    switch (shape)
    {
        case 1: return 1.0 - 4.0 * std::abs(position - 0.5);
        case 2: return position < 0.5 ? 1.0 : -1.0;
        case 3: return previous + (target - previous) * position * position * (3.0 - 2.0 * position);
        case 4: return target;
        default: return std::sin(position * 2.0 * pi);
    }
}

double SpectralPhaserDSP::AllPass::process(double input, double smoothing)
{
    coefficient += (target - coefficient) * smoothing;
    const auto result = coefficient * input + x1 - coefficient * y1;
    x1 = input;
    y1 = finiteOrZero(result);
    return y1;
}

double SpectralPhaserDSP::Biquad::process(double input, double smoothing)
{
    current.b0 += (target.b0 - current.b0) * smoothing;
    current.b1 += (target.b1 - current.b1) * smoothing;
    current.b2 += (target.b2 - current.b2) * smoothing;
    current.a1 += (target.a1 - current.a1) * smoothing;
    current.a2 += (target.a2 - current.a2) * smoothing;
    const auto result = current.b0 * input + current.b1 * x1 + current.b2 * x2
                      - current.a1 * y1 - current.a2 * y2;
    x2 = x1;
    x1 = input;
    y2 = y1;
    y1 = finiteOrZero(result);
    return y1;
}

SpectralPhaserDSP::Coefficients SpectralPhaserDSP::peakingCoefficients(
    double frequency, double q, double gain, double fs)
{
    const auto omega = 2.0 * pi * std::clamp(frequency, 20.0, fs * 0.45) / fs;
    const auto cosine = std::cos(omega);
    const auto amplitude = std::pow(10.0, std::clamp(gain, 0.0, 20.0) / 40.0);
    const auto alpha = std::sin(omega) / (2.0 * std::clamp(q, 0.5, 8.0));
    const auto a0 = 1.0 + alpha / amplitude;
    return { (1.0 + alpha * amplitude) / a0, -2.0 * cosine / a0,
             (1.0 - alpha * amplitude) / a0, -2.0 * cosine / a0,
             (1.0 - alpha / amplitude) / a0 };
}

double SpectralPhaserDSP::snapRateToTempo(double rateValue, double bpm)
{
    const auto beatRate = std::clamp(bpm, 20.0, 300.0) / 60.0;
    constexpr std::array<double, 8> divisions { 0.125, 0.25, 0.5, 1.0, 2.0, 4.0, 8.0, 16.0 };
    auto closest = beatRate;
    auto distance = std::numeric_limits<double>::infinity();
    for (const auto division : divisions)
    {
        const auto candidate = beatRate * division;
        const auto nextDistance = std::abs(std::log(candidate / rateValue));
        if (nextDistance < distance)
        {
            closest = candidate;
            distance = nextDistance;
        }
    }
    return std::clamp(closest, 0.03, 20.0);
}

void SpectralPhaserDSP::process(float* left, float* right, int numSamples, const Parameters& parameters)
{
    constexpr std::array<double, parameterCount> minimum {
        0.03, 0, 0, 0, 0, 0, 0, 0, 0, 30, 300, 400, 0, 0, 0, 0.1, 0.1
    };
    constexpr std::array<double, parameterCount> maximum {
        8, 1, 1, 0.8, 1, 1.5, 1, 1, 1, 500, 5000, 8000, 1, 1, 1, 4, 4
    };
    auto targets = parameters.values;
    for (std::size_t i = 0; i < targets.size(); ++i)
        targets[i] = std::isfinite(targets[i]) ? std::clamp(targets[i], minimum[i], maximum[i])
                                               : controls.values[i];
    const auto targetBpm = std::isfinite(parameters.bpm) && parameters.bpm > 0.0
                         ? std::clamp(parameters.bpm, 20.0, 300.0) : 120.0;
    const auto shape = std::clamp(parameters.shape, 0, 4);
    std::array<float*, 2> buffers { left, right };

    for (int frame = 0; frame < numSamples; ++frame)
    {
        for (std::size_t i = 0; i < targets.size(); ++i)
            controls.values[i] += (targets[i] - controls.values[i]) * controlSmoothing;
        controls.bpm += (targetBpm - controls.bpm) * controlSmoothing;
        const auto& c = controls.values;
        const auto lfoRate = parameters.sync ? snapRateToTempo(c[rate], controls.bpm) : c[rate];
        const auto lowLfoRate = std::clamp(lfoRate * c[lowRate], 0.01, 20.0);
        const auto highLfoRate = std::clamp(lfoRate * c[highRate], 0.01, 20.0);
        const std::array<double, 4> speeds { lowLfoRate, highLfoRate, highLfoRate * 1.19, lfoRate * 0.73 };
        for (std::size_t i = 0; i < phases.size(); ++i)
        {
            phases[i] += speeds[i] / sampleRate;
            phases[i] -= std::floor(phases[i]);
        }
        const bool updateCoefficients = coefficientCounter == 0;
        coefficientCounter = (coefficientCounter + 1u) % 4u;
        const auto dryLevel = std::cos(c[mix] * pi * 0.5);
        const auto wetLevel = std::sin(c[mix] * pi * 0.5);
        if (updateCoefficients)
        {
            const auto bandGain = 5.0 + c[resonance] * 11.0;
            const auto maxBoostDb = c[low] * bandGain + (c[high1] + c[high2]) * (bandGain + 2.0);
            const auto safeHeadroom = std::pow(10.0, -maxBoostDb / 20.0);
            // The product of the three peak gains bounds their combined gain, even when bands overlap.
            feedbackHeadroom = std::min(safeHeadroom,
                                        feedbackHeadroom + (safeHeadroom - feedbackHeadroom) * coefficientSmoothing * 4.0);
        }
        const auto feedbackAmount = 0.72 * (c[feedback] / 0.8) * feedbackHeadroom;
        const auto modulationDepth = c[depth] * c[sweep];
        std::array<double, 2> wetPanGains {};

        for (std::size_t channelIndex = 0; channelIndex < channels.size(); ++channelIndex)
        {
            auto& channel = channels[channelIndex];
            const auto dry = finiteOrZero(static_cast<double>(buffers[channelIndex][frame]));
            const auto stereoPhase = (channelIndex == 0 ? -1.0 : 1.0) * c[stereoWidth] * 0.25;
            const auto lowMod = channel.lfos[0].next(phases[0] + c[phase] * 0.5 + stereoPhase, shape);
            const auto high1Mod = channel.lfos[1].next(phases[1] + c[phase] + stereoPhase, shape);
            const auto high2Mod = channel.lfos[2].next(phases[2] - c[phase] * 0.37 + stereoPhase, shape);
            const auto allPassMod = channel.lfos[3].next(phases[3] + c[phase] * 0.25 + stereoPhase, shape);
            allPassModulation[channelIndex] = static_cast<float>(allPassMod);
            if (channelIndex == 0)
            {
                const auto panTarget = std::clamp(1.2 * c[stereoWidth] * c[depth] * allPassMod, -0.65, 0.65);
                panPosition += (panTarget - panPosition) * panSmoothing;
                const auto normalisation = 1.0 / std::sqrt(1.0 + panPosition * panPosition);
                wetPanGains = { (1.0 - panPosition) * normalisation, (1.0 + panPosition) * normalisation };
            }

            if (updateCoefficients)
            {
                for (std::size_t stage = 0; stage < channel.allPass.size(); ++stage)
                {
                    const auto s = static_cast<double>(stage);
                    const auto frequency = 90.0 * std::exp2(s * 0.88 + allPassMod * modulationDepth * 1.25
                                                           + (s - 2.5) * 0.13);
                    const auto tangent = std::tan(pi * std::clamp(frequency, 20.0, sampleRate * 0.45) / sampleRate);
                    channel.allPass[stage].target = (tangent - 1.0) / (tangent + 1.0);
                }
                const auto q = 0.6 + c[resonance] * 5.4;
                const auto gain = 5.0 + c[resonance] * 11.0;
                const auto lowCentre = c[lowFrequency] * std::exp2(lowMod * modulationDepth * 1.35);
                const auto high1Centre = c[high1Frequency] * std::exp2(high1Mod * modulationDepth * 1.05);
                const auto high2Centre = c[high2Frequency] * std::exp2(high2Mod * modulationDepth * 0.9);
                bandFrequencies[channelIndex] = {
                    static_cast<float>(std::clamp(lowCentre, 20.0, sampleRate * 0.45)),
                    static_cast<float>(std::clamp(high1Centre, 20.0, sampleRate * 0.45)),
                    static_cast<float>(std::clamp(high2Centre, 20.0, sampleRate * 0.45))
                };
                channel.bands[0].target = peakingCoefficients(lowCentre,
                                                               q, c[low] * gain, sampleRate);
                channel.bands[1].target = peakingCoefficients(high1Centre,
                                                               q * 0.88, c[high1] * (gain + 2.0), sampleRate);
                channel.bands[2].target = peakingCoefficients(high2Centre,
                                                               q * 0.76, c[high2] * (gain + 2.0), sampleRate);
            }

            auto wet = channel.bands[0].process(dry + channel.feedback * feedbackAmount, coefficientSmoothing);
            for (std::size_t stage = 0; stage < channel.allPass.size(); ++stage)
            {
                wet = channel.allPass[stage].process(wet, coefficientSmoothing);
                if (stage == 1)
                    wet = channel.bands[1].process(wet, coefficientSmoothing);
                else if (stage == 3)
                    wet = channel.bands[2].process(wet, coefficientSmoothing);
            }
            channel.feedback = std::tanh(wet * 0.55);
            const auto blended = dry * dryLevel + wet * wetLevel * wetPanGains[channelIndex];
            const auto dcBlocked = blended - channel.dcInput + 0.995 * channel.dcOutput;
            channel.dcInput = finiteOrZero(blended);
            channel.dcOutput = finiteOrZero(dcBlocked);
            buffers[channelIndex][frame] = static_cast<float>(channel.dcOutput * c[output]);
        }
    }
}
