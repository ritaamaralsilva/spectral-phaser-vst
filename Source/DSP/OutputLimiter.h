#pragma once

#include <array>
#include <cstdint>
#include <vector>

class OutputLimiter
{
public:
    static constexpr float ceiling = 0.8912509f;

    void prepare(double sampleRate);
    void reset();
    void process(float* left, float* right, int numSamples);
    int getLatencySamples() const { return latency; }
    float getBlockGain() const { return blockGain; }

private:
    static constexpr int taps = 64;
    struct Peak { std::uint64_t time = 0; double value = 0.0; };
    std::array<std::array<double, taps>, 8> interpolation {};
    std::array<std::array<double, taps>, 2> history {};
    std::array<std::vector<float>, 2> delay;
    std::vector<Peak> peaks;
    std::size_t historyPosition = 0, delayPosition = 0, queueHead = 0, queueSize = 0;
    std::uint64_t time = 0;
    int latency = 0, peakWindow = 0;
    double gain = 1.0;
    double attack = 0.0, release = 0.0;
    float blockGain = 1.0f;
};
