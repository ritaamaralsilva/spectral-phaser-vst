#include "OutputLimiter.h"

#include <algorithm>
#include <cmath>

void OutputLimiter::prepare(double sampleRate)
{
    const auto fs = std::isfinite(sampleRate) && sampleRate >= 100.0 ? sampleRate : 44100.0;
    constexpr double pi = 3.14159265358979323846;
    for (std::size_t phase = 0; phase < interpolation.size(); ++phase)
    {
        double sum = 0.0;
        for (int k = 0; k < taps; ++k)
        {
            const auto distance = static_cast<double>(k - taps / 2)
                                + static_cast<double>(phase) / static_cast<double>(interpolation.size());
            const auto window = std::abs(distance) < taps / 2.0
                              ? 0.5 + 0.5 * std::cos(pi * distance / (taps / 2.0)) : 0.0;
            const auto sinc = std::abs(distance) < 1.0e-12 ? 1.0 : std::sin(pi * distance) / (pi * distance);
            interpolation[phase][static_cast<std::size_t>(k)] = sinc * window;
            sum += sinc * window;
        }
        for (auto& coefficient : interpolation[phase])
            coefficient /= sum;
    }
    latency = static_cast<int>(std::ceil(fs * 0.005)) + taps;
    peakWindow = latency + taps;
    for (auto& channel : delay)
        channel.assign(static_cast<std::size_t>(latency + 1), 0.0f);
    peaks.assign(static_cast<std::size_t>(peakWindow + 2), {});
    attack = std::exp(-1.0 / (fs * 0.0005));
    release = std::exp(-1.0 / (fs * 0.1));
    reset();
}

void OutputLimiter::reset()
{
    gain = 1.0;
    blockGain = 1.0f;
    history = {};
    for (auto& channel : delay)
        std::fill(channel.begin(), channel.end(), 0.0f);
    historyPosition = delayPosition = queueHead = queueSize = 0;
    time = 0;
}

void OutputLimiter::process(float* left, float* right, int numSamples)
{
    blockGain = 1.0f;
    for (int i = 0; i < numSamples; ++i)
    {
        const std::array<float, 2> input {
            std::isfinite(left[i]) ? left[i] : 0.0f,
            std::isfinite(right[i]) ? right[i] : 0.0f
        };
        for (std::size_t channel = 0; channel < history.size(); ++channel)
            history[channel][historyPosition] = input[channel];
        auto peak = std::max(std::abs(static_cast<double>(input[0])), std::abs(static_cast<double>(input[1])));
        for (std::size_t channel = 0; channel < history.size(); ++channel)
            for (const auto& phase : interpolation)
            {
                double reconstructed = 0.0;
                for (std::size_t k = 0; k < phase.size(); ++k)
                    reconstructed += phase[k] * history[channel][(historyPosition + taps - k) % taps];
                peak = std::max(peak, std::abs(reconstructed));
            }
        historyPosition = (historyPosition + 1) % taps;

        while (queueSize > 0 && peaks[queueHead].time + static_cast<std::uint64_t>(peakWindow) < time)
        {
            queueHead = (queueHead + 1) % peaks.size();
            --queueSize;
        }
        while (queueSize > 0 && peaks[(queueHead + queueSize - 1) % peaks.size()].value <= peak)
            --queueSize;
        peaks[(queueHead + queueSize) % peaks.size()] = { time, peak };
        ++queueSize;
        const auto windowPeak = peaks[queueHead].value;
        // The extra margin accounts for gain-envelope and reconstruction differences.
        const auto target = windowPeak > 0.0 ? std::min(1.0, static_cast<double>(ceiling) * 0.94 / windowPeak) : 1.0;
        const auto smoothing = target < gain ? attack : release;
        gain = target + (gain - target) * smoothing;
        for (std::size_t channel = 0; channel < delay.size(); ++channel)
            delay[channel][delayPosition] = input[channel];
        const auto readPosition = (delayPosition + 1) % delay[0].size();
        const auto outputPeak = std::max(std::abs(static_cast<double>(delay[0][readPosition])),
                                         std::abs(static_cast<double>(delay[1][readPosition])));
        if (outputPeak > 0.0)
            gain = std::min(gain, static_cast<double>(ceiling) / outputPeak);
        blockGain = std::min(blockGain, static_cast<float>(gain));
        left[i] = static_cast<float>(delay[0][readPosition] * gain);
        right[i] = static_cast<float>(delay[1][readPosition] * gain);
        delayPosition = readPosition;
        ++time;
    }
}
