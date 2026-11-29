#pragma once

#include <array>

class ParametricEQ
{
public:
    static constexpr std::size_t bandCount = 8;
    struct Band
    {
        double frequency = 1000.0;
        double gain = 0.0;
        double q = 1.0;
    };
    struct Parameters
    {
        std::array<Band, bandCount> bands {};
        bool enabled = false;
    };

    void prepare(double newSampleRate);
    void reset();
    void process(float* left, float* right, int numSamples, const Parameters& parameters);

private:
    struct Coefficients { double b0 = 1.0, b1 = 0.0, b2 = 0.0, a1 = 0.0, a2 = 0.0; };
    struct Filter
    {
        double x1 = 0.0, x2 = 0.0, y1 = 0.0, y2 = 0.0;
    };
    static Coefficients calculate(const Band& band, double sampleRate);

    std::array<Coefficients, bandCount> current {}, target {};
    std::array<std::array<Filter, bandCount>, 2> filters {};
    double sampleRate = 44100.0;
    double smoothing = 0.0;
    double wet = 0.0;
};
