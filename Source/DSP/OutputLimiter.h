#pragma once

class OutputLimiter
{
public:
    static constexpr float ceiling = 0.8912509f;

    void prepare(double sampleRate);
    void reset();
    void process(float* left, float* right, int numSamples);

private:
    double gain = 1.0;
    double release = 0.0;
};
