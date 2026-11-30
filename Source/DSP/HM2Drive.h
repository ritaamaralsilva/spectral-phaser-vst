#pragma once

#include <array>

class HM2Drive
{
public:
    struct Parameters
    {
        bool enabled = false;
        double drive = 0.65, low = 0.5, high = 0.5;
    };

    void prepare(double sampleRate);
    void reset();
    void process(float* left, float* right, int numSamples, const Parameters& parameters);

private:
    struct Coefficients { double b0 = 1.0, b1 = 0.0, b2 = 0.0, a1 = 0.0, a2 = 0.0; };
    struct Filter
    {
        double x1 = 0.0, x2 = 0.0, y1 = 0.0, y2 = 0.0;
        double process(double input, const Coefficients& coefficients);
    };
    struct Channel
    {
        std::array<Filter, 3> filters {};
        double previousDriveInput = 0.0, previousClipInput = 0.0;
        double dcInput = 0.0, dcOutput = 0.0;
    };

    Coefficients peak(double frequency, double q, double gainDb) const;
    static double saturate(double input, double previousInput, double bias);

    std::array<Channel, 2> channels {};
    std::array<Coefficients, 3> coefficients {};
    double sampleRate = 44100.0, smoothing = 0.0, dcPole = 0.0;
    double drive = 0.65, wet = 0.0;
    double inputPower = 0.0, outputPower = 0.0;
};
