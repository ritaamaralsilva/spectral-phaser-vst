#pragma once

#include "PluginProcessor.h"

#include <memory>

class SpectralPhaserAudioProcessorEditor final : public juce::AudioProcessorEditor
{
public:
    explicit SpectralPhaserAudioProcessorEditor(SpectralPhaserAudioProcessor&);
    ~SpectralPhaserAudioProcessorEditor() override = default;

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

    std::array<Control, SpectralPhaserParameters::floats.size()> controls;
    juce::Label shapeLabel;
    juce::ComboBox shapeBox;
    juce::ToggleButton syncButton { "Sync" };
    std::unique_ptr<ComboBoxAttachment> shapeAttachment;
    std::unique_ptr<ButtonAttachment> syncAttachment;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SpectralPhaserAudioProcessorEditor)
};
