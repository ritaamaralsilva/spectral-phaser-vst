#pragma once

#include "PluginProcessor.h"
#include "Visualisation.h"

#include <memory>

class HolographicLookAndFeel final : public juce::LookAndFeel_V4
{
public:
    HolographicLookAndFeel();
    void drawRotarySlider(juce::Graphics&, int x, int y, int width, int height,
                          float sliderPosition, float startAngle, float endAngle, juce::Slider&) override;
};

class SpectralPhaserAudioProcessorEditor final : public juce::AudioProcessorEditor
{
public:
    explicit SpectralPhaserAudioProcessorEditor(SpectralPhaserAudioProcessor&);
    ~SpectralPhaserAudioProcessorEditor() override;

    void paint(juce::Graphics& graphics) override;
    void resized() override;

private:
    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ComboBoxAttachment = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    using ButtonAttachment = juce::AudioProcessorValueTreeState::ButtonAttachment;

    struct Control
    {
        juce::Slider slider;
        juce::Label label;
        std::unique_ptr<SliderAttachment> attachment;
    };

    HolographicLookAndFeel lookAndFeel;
    juce::TooltipWindow tooltipWindow { this, 700 };
    std::array<Control, 3> primary;
    std::array<Control, 8> advanced;
    std::array<Control, 3> hm2Controls;
    juce::Label shapeLabel;
    juce::ComboBox shapeBox;
    juce::ToggleButton syncButton { "SYNC" };
    juce::TextButton phaserViewButton { "PHASER" };
    juce::TextButton eqViewButton { "8-BAND EQ" };
    juce::ToggleButton eqEnabledButton { "EQ ON" };
    juce::ToggleButton hm2EnabledButton { "DISTORTION ON" };
    juce::TextButton distortionButton { "DISTORTION  +" };
    juce::TextButton advancedButton { "ADVANCED  +" };
    LevelMeters levelMeters;
    EQDisplay eq;
    ParametricEQDisplay parametricEq;
    Spectrogram spectrogram;
    std::unique_ptr<ComboBoxAttachment> shapeAttachment;
    std::unique_ptr<ButtonAttachment> syncAttachment;
    std::unique_ptr<ButtonAttachment> eqEnabledAttachment;
    std::unique_ptr<ButtonAttachment> hm2EnabledAttachment;
    enum class Panel { spectrum, distortion, advanced };
    void selectPanel(Panel panel);
    Panel currentPanel = Panel::spectrum;
    juce::Rectangle<int> panelBounds;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SpectralPhaserAudioProcessorEditor)
};
