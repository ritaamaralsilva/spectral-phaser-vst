#include "PluginEditor.h"

SpectralPhaserAudioProcessorEditor::SpectralPhaserAudioProcessorEditor(
    SpectralPhaserAudioProcessor& owner)
    : AudioProcessorEditor(&owner)
{
    for (std::size_t i = 0; i < controls.size(); ++i)
    {
        const auto& parameter = SpectralPhaserParameters::floats[i];
        auto& control = controls[i];
        control.label.setText(parameter.name, juce::dontSendNotification);
        control.label.setJustificationType(juce::Justification::centred);
        control.label.setColour(juce::Label::textColourId, juce::Colour(0xffc7cfdf));
        addAndMakeVisible(control.label);

        control.slider.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
        control.slider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 90, 22);
        control.slider.setTextValueSuffix(parameter.suffix);
        control.slider.setColour(juce::Slider::rotarySliderFillColourId, juce::Colour(0xff72b9d1));
        control.slider.setColour(juce::Slider::thumbColourId, juce::Colour(0xffd5eff7));
        control.slider.setColour(juce::Slider::textBoxTextColourId, juce::Colours::white);
        control.slider.setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        addAndMakeVisible(control.slider);
        control.attachment = std::make_unique<SliderAttachment>(
            owner.parameters, parameter.id, control.slider);
    }

    shapeLabel.setText("Shape", juce::dontSendNotification);
    shapeLabel.setColour(juce::Label::textColourId, juce::Colour(0xffc7cfdf));
    addAndMakeVisible(shapeLabel);
    shapeBox.addItemList({ "SINE", "TRI", "SQUARE", "RANDOM", "S&H" }, 1);
    addAndMakeVisible(shapeBox);
    addAndMakeVisible(syncButton);
    shapeAttachment = std::make_unique<ComboBoxAttachment>(
        owner.parameters, SpectralPhaserParameters::shape, shapeBox);
    syncAttachment = std::make_unique<ButtonAttachment>(
        owner.parameters, SpectralPhaserParameters::sync, syncButton);
    setSize(900, 650);
}

void SpectralPhaserAudioProcessorEditor::paint(juce::Graphics& graphics)
{
    graphics.fillAll(juce::Colour(0xff151a23));
    graphics.setColour(juce::Colours::white);
    graphics.setFont(28.0f);
    graphics.drawText("SpectralPhaser", 24, 16, getWidth() - 48, 36, juce::Justification::centredLeft);
    graphics.setColour(juce::Colour(0xff8894a8));
    graphics.setFont(13.0f);
    graphics.drawText("PASSTHROUGH  /  DSP COMING SOON", 26, 50, getWidth() - 52, 20,
                      juce::Justification::centredLeft);
}

void SpectralPhaserAudioProcessorEditor::resized()
{
    auto area = getLocalBounds().reduced(24);
    area.removeFromTop(58);
    auto grid = area.removeFromTop(492);
    constexpr int columns = 6;
    constexpr int rows = 3;
    const auto cellWidth = grid.getWidth() / columns;
    const auto cellHeight = grid.getHeight() / rows;

    for (std::size_t i = 0; i < controls.size(); ++i)
    {
        auto cell = juce::Rectangle<int>(
            grid.getX() + static_cast<int>(i % columns) * cellWidth,
            grid.getY() + static_cast<int>(i / columns) * cellHeight,
            cellWidth, cellHeight).reduced(4);
        controls[i].label.setBounds(cell.removeFromTop(24));
        controls[i].slider.setBounds(cell);
    }

    area.removeFromTop(8);
    auto options = area.removeFromTop(32);
    shapeLabel.setBounds(options.removeFromLeft(55));
    shapeBox.setBounds(options.removeFromLeft(140));
    options.removeFromLeft(24);
    syncButton.setBounds(options.removeFromLeft(100));
}
