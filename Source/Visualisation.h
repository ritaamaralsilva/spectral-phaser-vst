#pragma once

#include "PluginProcessor.h"

#include <juce_dsp/juce_dsp.h>

class LevelMeters final : public juce::Component, public juce::SettableTooltipClient, private juce::Timer
{
public:
    explicit LevelMeters(SpectralPhaserAudioProcessor& processor);
    void paint(juce::Graphics& graphics) override;

private:
    void timerCallback() override;
    SpectralPhaserAudioProcessor& owner;
    std::array<float, 2> input {}, output {};
    float reduction = 0.0f;
};

class Spectrogram final : public juce::Component, private juce::Timer
{
public:
    explicit Spectrogram(SpectralPhaserAudioProcessor& processor);
    ~Spectrogram() override;
    void paint(juce::Graphics& graphics) override;

private:
    void timerCallback() override;
    void addSpectrumRow();

    static constexpr int fftOrder = 11;
    static constexpr int fftSize = 1 << fftOrder;
    static constexpr int imageWidth = 512;
    static constexpr int imageHeight = 120;
    SpectralPhaserAudioProcessor& owner;
    juce::dsp::FFT fft { fftOrder };
    juce::dsp::WindowingFunction<float> window { fftSize, juce::dsp::WindowingFunction<float>::hann };
    std::array<float, fftSize * 2> left {}, right {};
    std::array<SpectrumFifo::Frame, 512> frames {};
    int collected = 0;
    juce::Image image { juce::Image::RGB, imageWidth, imageHeight, true };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(Spectrogram)
};

class EQDisplay final : public juce::Component, public juce::SettableTooltipClient, private juce::Timer
{
public:
    explicit EQDisplay(SpectralPhaserAudioProcessor& processor);
    ~EQDisplay() override { endGesture(); }
    void paint(juce::Graphics& graphics) override;
    void mouseDown(const juce::MouseEvent& event) override;
    void mouseDrag(const juce::MouseEvent& event) override;
    void mouseUp(const juce::MouseEvent& event) override;
    bool keyPressed(const juce::KeyPress& key) override;

private:
    void timerCallback() override { repaint(); }
    juce::Rectangle<float> plotBounds() const;
    juce::Point<float> handlePosition(int band) const;
    void moveHandle(juce::Point<float> position);
    void endGesture();

    SpectralPhaserAudioProcessor& owner;
    std::array<juce::RangedAudioParameter*, 3> frequencies {};
    std::array<juce::RangedAudioParameter*, 3> gains {};
    int selected = -1;
    bool dragging = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(EQDisplay)
};

class ParametricEQDisplay final : public juce::Component, public juce::SettableTooltipClient, private juce::Timer
{
public:
    explicit ParametricEQDisplay(SpectralPhaserAudioProcessor& processor);
    ~ParametricEQDisplay() override { endGesture(); }
    void paint(juce::Graphics& graphics) override;
    void mouseDown(const juce::MouseEvent& event) override;
    void mouseDrag(const juce::MouseEvent& event) override;
    void mouseUp(const juce::MouseEvent& event) override;
    void mouseWheelMove(const juce::MouseEvent& event, const juce::MouseWheelDetails& wheel) override;
    bool keyPressed(const juce::KeyPress& key) override;

private:
    void timerCallback() override { if (isVisible()) repaint(); }
    juce::Rectangle<float> plotBounds() const;
    juce::Point<float> handlePosition(int band) const;
    void moveHandle(juce::Point<float> position);
    void endGesture();

    SpectralPhaserAudioProcessor& owner;
    std::array<juce::RangedAudioParameter*, ParametricEQ::bandCount> frequencies {}, gains {}, qs {};
    int selected = -1;
    bool dragging = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ParametricEQDisplay)
};
