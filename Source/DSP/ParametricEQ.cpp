#include "ParametricEQ.h"

#include <algorithm>
#include <cmath>

namespace
{
constexpr double pi = 3.14159265358979323846;
double finiteOr(double value, double fallback)
{
    return std::isfinite(value) ? value : fallback;
}
}

void ParametricEQ::prepare(double newSampleRate)
{
    sampleRate = std::isfinite(newSampleRate) && newSampleRate >= 100.0 ? newSampleRate : 44100.0;
    smoothing = 1.0 - std::exp(-1.0 / (sampleRate * 0.012));
    reset();
}

void ParametricEQ::reset()
{
    current = {};
    target = {};
    filters = {};
    wet = 0.0;
}

ParametricEQ::Coefficients ParametricEQ::calculate(const Band& band, double fs)
{
    const auto frequency = std::clamp(finiteOr(band.frequency, 1000.0), 20.0, fs * 0.45);
    const auto gain = std::clamp(finiteOr(band.gain, 0.0), -12.0, 12.0);
    const auto q = std::clamp(finiteOr(band.q, 1.0), 0.25, 8.0);
    const auto omega = 2.0 * pi * frequency / fs;
    const auto amplitude = std::pow(10.0, gain / 40.0);
    const auto alpha = std::sin(omega) / (2.0 * q);
    const auto a0 = 1.0 + alpha / amplitude;
    return { (1.0 + alpha * amplitude) / a0, -2.0 * std::cos(omega) / a0,
             (1.0 - alpha * amplitude) / a0, -2.0 * std::cos(omega) / a0,
             (1.0 - alpha / amplitude) / a0 };
}

void ParametricEQ::process(float* left, float* right, int numSamples, const Parameters& parameters)
{
    if (!parameters.enabled && wet == 0.0)
        return;
    for (std::size_t band = 0; band < bandCount; ++band)
        target[band] = calculate(parameters.bands[band], sampleRate);
    const std::array<float*, 2> channels { left, right };
    for (int i = 0; i < numSamples; ++i)
    {
        wet += ((parameters.enabled ? 1.0 : 0.0) - wet) * smoothing;
        for (std::size_t band = 0; band < bandCount; ++band)
        {
            auto& c = current[band];
            const auto& t = target[band];
            c.b0 += (t.b0 - c.b0) * smoothing;
            c.b1 += (t.b1 - c.b1) * smoothing;
            c.b2 += (t.b2 - c.b2) * smoothing;
            c.a1 += (t.a1 - c.a1) * smoothing;
            c.a2 += (t.a2 - c.a2) * smoothing;
        }
        for (std::size_t ch = 0; ch < channels.size(); ++ch)
        {
            const auto dry = static_cast<double>(channels[ch][i]);
            auto value = dry;
            for (std::size_t band = 0; band < bandCount; ++band)
            {
                auto& state = filters[ch][band];
                const auto& c = current[band];
                const auto next = c.b0 * value + c.b1 * state.x1 + c.b2 * state.x2
                                - c.a1 * state.y1 - c.a2 * state.y2;
                state.x2 = state.x1;
                state.x1 = value;
                state.y2 = state.y1;
                state.y1 = finiteOr(next, 0.0);
                value = state.y1;
            }
            channels[ch][i] = static_cast<float>(finiteOr(dry + (value - dry) * wet, 0.0));
        }
    }
    if (!parameters.enabled && wet < 1.0e-5)
        reset();
}
