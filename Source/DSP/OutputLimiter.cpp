#include "OutputLimiter.h"

#include <algorithm>
#include <cmath>

void OutputLimiter::prepare(double sampleRate)
{
    const auto fs = std::isfinite(sampleRate) && sampleRate >= 100.0 ? sampleRate : 44100.0;
    release = std::exp(-1.0 / (fs * 0.1));
    reset();
}

void OutputLimiter::reset()
{
    gain = 1.0;
}

void OutputLimiter::process(float* left, float* right, int numSamples)
{
    for (int i = 0; i < numSamples; ++i)
    {
        const auto l = std::isfinite(left[i]) ? static_cast<double>(left[i]) : 0.0;
        const auto r = std::isfinite(right[i]) ? static_cast<double>(right[i]) : 0.0;
        const auto peak = std::max(std::abs(l), std::abs(r));
        const auto requiredGain = peak > ceiling ? static_cast<double>(ceiling) / peak : 1.0;
        gain = std::min(requiredGain, 1.0 - (1.0 - gain) * release);
        left[i] = static_cast<float>(l * gain);
        right[i] = static_cast<float>(r * gain);
    }
}
