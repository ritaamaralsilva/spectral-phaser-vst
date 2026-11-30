#pragma once

#include <array>
#include <cstdint>

class SpectralPhaserDSP
{
public:
    enum Parameter : std::size_t
    {
        rate, depth, resonance, feedback, mix, output, low, high1, high2,
        lowFrequency, high1Frequency, high2Frequency, sweep, phase, stereoWidth,
        lowRate, highRate, parameterCount
    };

    struct Parameters
    {
        std::array<double, parameterCount> values {
            0.35, 0.65, 0.42, 0.22, 0.58, 1.0, 0.58, 0.74, 0.70,
            87.0, 958.0, 1279.0, 0.55, 0.15, 0.20, 0.45, 1.3
        };
        double bpm = 120.0;
        int shape = 0;
        bool sync = false;
    };

    SpectralPhaserDSP();
    void prepare(double newSampleRate);
    void reset();
    void process(float* left, float* right, int numSamples, const Parameters& parameters);
    const std::array<std::array<float, 3>, 2>& getBandFrequencies() const { return bandFrequencies; }
    const std::array<float, 2>& getAllPassModulation() const { return allPassModulation; }

private:
    struct Coefficients
    {
        double b0 = 1.0, b1 = 0.0, b2 = 0.0, a1 = 0.0, a2 = 0.0;
    };

    struct Biquad
    {
        double x1 = 0.0, x2 = 0.0, y1 = 0.0, y2 = 0.0;
        Coefficients current, target;
        double process(double input, double smoothing);
    };

    struct AllPass
    {
        double x1 = 0.0, y1 = 0.0, coefficient = 0.0, target = 0.0;
        double process(double input, double smoothing);
    };

    struct Lfo
    {
        int cycle = 0;
        double previous = 0.0, target = 0.0;
        bool initialised = false;
        std::uint32_t randomState = 1;
        double randomBipolar();
        double next(double position, int shape);
    };

    struct Channel
    {
        std::array<AllPass, 6> allPass;
        std::array<Biquad, 3> bands;
        std::array<Lfo, 4> lfos;
        double feedback = 0.0, dcInput = 0.0, dcOutput = 0.0;
    };

    static Coefficients peakingCoefficients(double frequency, double q, double gain, double sampleRate);
    static double snapRateToTempo(double rate, double bpm);

    std::array<Channel, 2> channels;
    std::array<std::array<float, 3>, 2> bandFrequencies {};
    std::array<float, 2> allPassModulation {};
    std::array<double, 4> phases {};
    Parameters controls;
    double sampleRate = 44100.0;
    double coefficientSmoothing = 0.0, controlSmoothing = 0.0, panSmoothing = 0.0;
    double feedbackHeadroom = 1.0;
    double panPosition = 0.0;
    unsigned int coefficientCounter = 0;
    std::uint32_t seed;
};
