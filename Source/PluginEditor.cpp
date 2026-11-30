#include "PluginEditor.h"
#include "PastelTheme.h"

#include <cmath>

HolographicLookAndFeel::HolographicLookAndFeel()
{
    setColour(juce::Slider::trackColourId, juce::Colour(0xff7cabb1));
    setColour(juce::Slider::thumbColourId, juce::Colour(0xfffff8fc));
    setColour(juce::Slider::backgroundColourId, juce::Colour(0xffb9b3c5));
    setColour(juce::ComboBox::backgroundColourId, juce::Colour(0xfffff5fa));
    setColour(juce::ComboBox::textColourId, PastelTheme::ink);
    setColour(juce::ComboBox::outlineColourId, juce::Colour(0xffba9fb8));
    setColour(juce::ComboBox::arrowColourId, PastelTheme::ink);
    setColour(juce::PopupMenu::backgroundColourId, juce::Colour(0xfffff5fa));
    setColour(juce::PopupMenu::textColourId, PastelTheme::ink);
    setColour(juce::PopupMenu::highlightedBackgroundColourId, juce::Colour(0xffd5edf0));
    setColour(juce::PopupMenu::highlightedTextColourId, PastelTheme::ink);
    setColour(juce::ToggleButton::textColourId, PastelTheme::ink);
    setColour(juce::ToggleButton::tickColourId, juce::Colour(0xff477f78));
    setColour(juce::ToggleButton::tickDisabledColourId, juce::Colour(0xff806982));
    setColour(juce::TextButton::buttonColourId, juce::Colour(0xffffd6e8));
    setColour(juce::TextButton::buttonOnColourId, PastelTheme::surfGreen);
    setColour(juce::TextButton::textColourOffId, PastelTheme::ink);
    setColour(juce::TextButton::textColourOnId, PastelTheme::ink);
    setColour(juce::TooltipWindow::backgroundColourId, juce::Colour(0xfffff4fa));
    setColour(juce::TooltipWindow::textColourId, PastelTheme::ink);
    setColour(juce::TooltipWindow::outlineColourId, juce::Colour(0xffbb91b8));
}

void HolographicLookAndFeel::drawRotarySlider(juce::Graphics& g, int x, int y, int width, int height,
                                              float sliderPosition, float startAngle, float endAngle,
                                              juce::Slider& slider)
{
    const auto area = juce::Rectangle<float>(static_cast<float>(x), static_cast<float>(y),
                                              static_cast<float>(width), static_cast<float>(height)).reduced(2.0f);
    const auto radius = std::min(area.getWidth(), area.getHeight()) * 0.45f;
    const auto centre = area.getCentre();
    const auto angle = startAngle + sliderPosition * (endAngle - startAngle);
    juce::Path track;
    track.addCentredArc(centre.x, centre.y, radius, radius, 0.0f, startAngle, endAngle, true);
    const auto accent = slider.findColour(juce::Slider::rotarySliderFillColourId);
    g.setColour(juce::Colour(0xffb7abc0));
    g.strokePath(track, juce::PathStrokeType(5.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    juce::Path active;
    active.addCentredArc(centre.x, centre.y, radius, radius, 0.0f, startAngle, angle, true);
    g.setColour(accent.withAlpha(0.16f));
    g.strokePath(active, juce::PathStrokeType(18.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour(accent.withAlpha(0.50f));
    g.strokePath(active, juce::PathStrokeType(10.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    juce::ColourGradient arcGradient(PastelTheme::pink, area.getTopLeft(),
                                     PastelTheme::sonicBlue, area.getBottomRight(), false);
    arcGradient.addColour(0.5, PastelTheme::surfGreen);
    g.setGradientFill(arcGradient);
    g.strokePath(active, juce::PathStrokeType(4.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    const auto face = juce::Rectangle<float>(centre.x - radius * 0.70f, centre.y - radius * 0.70f,
                                              radius * 1.4f, radius * 1.4f);
    juce::ColourGradient gradient(juce::Colour(0xfffffbfd), face.getTopLeft(),
                                  juce::Colour(0xffc7dce9), face.getBottomRight(), false);
    gradient.addColour(0.36, juce::Colour(0xffffe0f1));
    gradient.addColour(0.72, juce::Colour(0xffd5ecdf));
    g.setGradientFill(gradient);
    g.fillEllipse(face);
    g.setColour(juce::Colours::white.withAlpha(0.55f));
    g.drawEllipse(face.reduced(3.0f), 1.0f);
    g.setColour(juce::Colour(0xffa48aa9));
    g.drawEllipse(face, 1.0f);
    const auto marker = centre.getPointOnCircumference(radius * 0.53f, angle);
    g.setColour(PastelTheme::ink);
    g.fillEllipse(marker.x - 3.5f, marker.y - 3.5f, 7.0f, 7.0f);
    g.setColour(PastelTheme::mutedInk);
    g.setFont(10.0f);
    g.drawText("MIN", static_cast<int>(centre.x - radius - 15.0f), static_cast<int>(centre.y + radius * 0.72f),
               30, 16, juce::Justification::centred);
    g.drawText("MAX", static_cast<int>(centre.x + radius - 15.0f), static_cast<int>(centre.y + radius * 0.72f),
               30, 16, juce::Justification::centred);
}

SpectralPhaserAudioProcessorEditor::SpectralPhaserAudioProcessorEditor(SpectralPhaserAudioProcessor& owner)
    : AudioProcessorEditor(&owner), levelMeters(owner), eq(owner), parametricEq(owner), spectrogram(owner)
{
    setLookAndFeel(&lookAndFeel);
    constexpr std::array<std::size_t, 3> mainIndices { 0, 1, 4 };
    constexpr std::array<std::size_t, 8> advancedIndices { 2, 3, 5, 12, 13, 14, 15, 16 };
    const auto initialise = [this, &owner](Control& control, std::size_t index, bool rotary)
    {
        const auto& parameter = SpectralPhaserParameters::floats[index];
        control.label.setText(parameter.name, juce::dontSendNotification);
        control.label.setJustificationType(juce::Justification::centred);
        control.label.setColour(juce::Label::textColourId, PastelTheme::ink);
        addAndMakeVisible(control.label);
        control.slider.setSliderStyle(rotary ? juce::Slider::RotaryHorizontalVerticalDrag : juce::Slider::LinearHorizontal);
        control.slider.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
        control.slider.setName(parameter.name);
        control.slider.setTooltip(parameter.name);
        addAndMakeVisible(control.slider);
        control.attachment = std::make_unique<SliderAttachment>(owner.parameters, parameter.id, control.slider);
    };
    for (std::size_t i = 0; i < primary.size(); ++i)
        initialise(primary[i], mainIndices[i], true);
    const std::array<juce::Colour, 3> accents { PastelTheme::pink, PastelTheme::surfGreen, PastelTheme::sonicBlue };
    for (std::size_t i = 0; i < primary.size(); ++i)
        primary[i].slider.setColour(juce::Slider::rotarySliderFillColourId, accents[i]);
    for (std::size_t i = 0; i < advanced.size(); ++i)
    {
        initialise(advanced[i], advancedIndices[i], false);
        advanced[i].label.setVisible(false);
        advanced[i].slider.setVisible(false);
    }
    for (std::size_t i = 0; i < hm2Controls.size(); ++i)
    {
        auto& control = hm2Controls[i];
        const auto& parameter = SpectralPhaserParameters::hm2Floats[i];
        constexpr std::array<const char*, 3> labels { "DRIVE", "LOW", "HIGH" };
        control.label.setText(labels[i], juce::dontSendNotification);
        control.label.setJustificationType(juce::Justification::centred);
        control.label.setColour(juce::Label::textColourId, PastelTheme::ink);
        addAndMakeVisible(control.label);
        control.slider.setSliderStyle(juce::Slider::LinearHorizontal);
        control.slider.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
        control.slider.setName(parameter.name);
        control.slider.setTooltip(parameter.name);
        addAndMakeVisible(control.slider);
        control.attachment = std::make_unique<SliderAttachment>(owner.parameters, parameter.id, control.slider);
        control.label.setVisible(false);
        control.slider.setVisible(false);
    }
    addAndMakeVisible(hm2EnabledButton);
    hm2EnabledButton.setVisible(false);
    hm2EnabledAttachment = std::make_unique<ButtonAttachment>(owner.parameters, SpectralPhaserParameters::hm2Enabled,
                                                               hm2EnabledButton);
    hm2EnabledButton.onStateChange = [this]
    {
        const auto enabled = hm2EnabledButton.getToggleState();
        const auto opacity = enabled ? 1.0f : 0.55f;
        distortionButton.setToggleState(enabled, juce::dontSendNotification);
        distortionButton.setTooltip(enabled ? "Distortion is on; show or hide its controls"
                                            : "Distortion is off; show or hide its controls");
        for (auto& control : hm2Controls)
        {
            control.slider.setAlpha(opacity);
            control.label.setAlpha(opacity);
        }
        repaint(panelBounds);
    };
    hm2EnabledButton.onStateChange();

    shapeLabel.setText("LFO SHAPE", juce::dontSendNotification);
    shapeLabel.setColour(juce::Label::textColourId, PastelTheme::mutedInk);
    addAndMakeVisible(shapeLabel);
    shapeBox.addItemList({ "SINE", "TRI", "SQUARE", "RANDOM", "S&H" }, 1);
    shapeBox.setName("LFO Shape");
    addAndMakeVisible(shapeBox);
    addAndMakeVisible(syncButton);
    shapeAttachment = std::make_unique<ComboBoxAttachment>(owner.parameters, SpectralPhaserParameters::shape, shapeBox);
    syncAttachment = std::make_unique<ButtonAttachment>(owner.parameters, SpectralPhaserParameters::sync, syncButton);
    addAndMakeVisible(eq);
    addAndMakeVisible(levelMeters);
    addAndMakeVisible(parametricEq);
    eq.setVisible(false);
    addAndMakeVisible(spectrogram);
    addAndMakeVisible(phaserViewButton);
    addAndMakeVisible(eqViewButton);
    addAndMakeVisible(eqEnabledButton);
    eqEnabledAttachment = std::make_unique<ButtonAttachment>(owner.parameters, SpectralPhaserParameters::eqEnabled,
                                                              eqEnabledButton);
    const auto selectView = [this](bool showParametric)
    {
        eq.setVisible(!showParametric);
        parametricEq.setVisible(showParametric);
        phaserViewButton.setToggleState(!showParametric, juce::dontSendNotification);
        eqViewButton.setToggleState(showParametric, juce::dontSendNotification);
    };
    phaserViewButton.onClick = [selectView] { selectView(false); };
    eqViewButton.onClick = [selectView] { selectView(true); };
    selectView(true);
    addAndMakeVisible(distortionButton);
    distortionButton.onClick = [this]
    {
        selectPanel(currentPanel == Panel::distortion ? Panel::spectrum : Panel::distortion);
    };
    addAndMakeVisible(advancedButton);
    advancedButton.setTooltip("Switch between the spectrogram and advanced controls");
    advancedButton.onClick = [this]
    {
        selectPanel(currentPanel == Panel::advanced ? Panel::spectrum : Panel::advanced);
    };
    setSize(1000, 810);
}

void SpectralPhaserAudioProcessorEditor::selectPanel(Panel panel)
{
    currentPanel = panel;
    spectrogram.setVisible(panel == Panel::spectrum);
    hm2EnabledButton.setVisible(panel == Panel::distortion);
    for (auto& control : hm2Controls)
    {
        control.slider.setVisible(panel == Panel::distortion);
        control.label.setVisible(panel == Panel::distortion);
    }
    for (auto& control : advanced)
    {
        control.slider.setVisible(panel == Panel::advanced);
        control.label.setVisible(panel == Panel::advanced);
    }
    distortionButton.setButtonText(panel == Panel::distortion ? "DISTORTION  -" : "DISTORTION  +");
    advancedButton.setButtonText(panel == Panel::advanced ? "ADVANCED  -" : "ADVANCED  +");
    repaint(panelBounds);
}

SpectralPhaserAudioProcessorEditor::~SpectralPhaserAudioProcessorEditor()
{
    setLookAndFeel(nullptr);
}

void SpectralPhaserAudioProcessorEditor::paint(juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    juce::ColourGradient background(juce::Colour(0xffffe1f1), 0.0f, 0.0f,
                                    juce::Colour(0xffbfe9e8), bounds.getRight(), bounds.getBottom(), false);
    background.addColour(0.3, juce::Colour(0xfff4ddf5));
    background.addColour(0.6, juce::Colour(0xffdbe5fa));
    background.addColour(0.82, juce::Colour(0xffe5f4ed));
    g.setGradientFill(background);
    g.fillAll();
    juce::ColourGradient shine(juce::Colours::white.withAlpha(0.5f),
                               bounds.getWidth() * 0.28f, 0.0f,
                               juce::Colours::white.withAlpha(0.0f),
                               bounds.getWidth() * 0.65f, bounds.getHeight() * 0.55f, true);
    g.setGradientFill(shine);
    g.fillRect(bounds);
    g.setColour(juce::Colour(0x0d694768));
    for (int line = 0; line < getHeight(); line += 4)
        g.drawHorizontalLine(line, 0.0f, bounds.getRight());
    juce::ColourGradient rim(PastelTheme::pink, bounds.getTopLeft(),
                             PastelTheme::sonicBlue, bounds.getBottomRight(), false);
    rim.addColour(0.5, PastelTheme::surfGreen);
    g.setGradientFill(rim);
    g.drawRoundedRectangle(bounds.reduced(10.0f), 12.0f, 1.5f);
    g.setColour(juce::Colours::white.withAlpha(0.7f));
    g.drawRoundedRectangle(bounds.reduced(12.0f), 10.0f, 0.7f);
    g.setColour(PastelTheme::ink);
    g.setFont(juce::FontOptions(27.0f, juce::Font::bold));
    g.drawText("SPECTRAL PHASER", 28, 17, 440, 32, juce::Justification::centredLeft);
    g.setColour(PastelTheme::mutedInk);
    g.setFont(12.0f);
    g.drawText("HOLOGRAPHIC STEREO MODULATION", 30, 49, 420, 20, juce::Justification::centredLeft);
    g.setFont(juce::FontOptions(12.0f, juce::Font::bold));
    g.drawText("HI-FI  /  STEREO", getWidth() - 185, 26, 150, 20, juce::Justification::centredRight);
    g.setColour(PastelTheme::pink);
    g.fillRect(getWidth() - 185, 53, 48, 3);
    g.setColour(PastelTheme::surfGreen);
    g.fillRect(getWidth() - 133, 53, 48, 3);
    g.setColour(PastelTheme::sonicBlue);
    g.fillRect(getWidth() - 81, 53, 48, 3);
    if (currentPanel != Panel::spectrum)
    {
        juce::ColourGradient panel(juce::Colour(0xd9fff5fb), panelBounds.toFloat().getTopLeft(),
                                    juce::Colour(0xc9d8f4ef), panelBounds.toFloat().getBottomRight(), false);
        panel.addColour(0.5, juce::Colour(0xd9eee5fa));
        g.setGradientFill(panel);
        g.fillRoundedRectangle(panelBounds.toFloat(), 10.0f);
        g.setColour(juce::Colour(0xffba9fb8));
        g.drawRoundedRectangle(panelBounds.toFloat().reduced(0.5f), 10.0f, 1.0f);
        if (currentPanel == Panel::distortion)
        {
            g.setColour(PastelTheme::ink);
            g.setFont(juce::FontOptions(18.0f, juce::Font::bold));
            g.drawText("DISTORTION", panelBounds.getX() + 24, panelBounds.getY() + 20, 200, 26,
                       juce::Justification::centredLeft);
            g.setColour(PastelTheme::mutedInk);
            g.setFont(12.0f);
            g.drawText("SATURATION AND TONE  /  BEFORE THE PHASER",
                       panelBounds.getX() + 24, panelBounds.getY() + 48, 350, 20, juce::Justification::centredLeft);
        }
    }
}

void SpectralPhaserAudioProcessorEditor::resized()
{
    levelMeters.setBounds(480, 18, 320, 44);
    auto content = getLocalBounds().reduced(24);
    content.removeFromTop(68);
    auto top = content.removeFromTop(150);
    auto knobs = top.removeFromLeft(660);
    for (auto& control : primary)
    {
        auto cell = knobs.removeFromLeft(220);
        control.label.setBounds(cell.removeFromBottom(24));
        control.slider.setBounds(cell);
    }
    top.removeFromLeft(20);
    shapeLabel.setBounds(top.removeFromTop(24));
    shapeBox.setBounds(top.removeFromTop(32).removeFromLeft(160));
    top.removeFromTop(12);
    syncButton.setBounds(top.removeFromTop(30).removeFromLeft(110));
    top.removeFromTop(3);
    auto views = top.removeFromTop(24);
    phaserViewButton.setBounds(views.removeFromLeft(96));
    views.removeFromLeft(6);
    eqViewButton.setBounds(views.removeFromLeft(96));
    eqEnabledButton.setBounds(top.removeFromTop(26).removeFromLeft(130));
    content.removeFromTop(8);
    const auto graphBounds = content.removeFromTop(190);
    eq.setBounds(graphBounds);
    parametricEq.setBounds(graphBounds);
    content.removeFromTop(10);
    panelBounds = content.removeFromTop(285);
    spectrogram.setBounds(panelBounds);
    auto hm2Content = panelBounds.reduced(24);
    hm2Content.removeFromTop(76);
    hm2EnabledButton.setBounds(hm2Content.removeFromTop(30).removeFromLeft(180));
    hm2Content.removeFromTop(16);
    for (std::size_t i = 0; i < hm2Controls.size(); ++i)
    {
        auto& control = hm2Controls[i];
        auto cell = hm2Content.removeFromLeft(hm2Content.getWidth() / static_cast<int>(hm2Controls.size() - i)).reduced(8, 8);
        control.label.setBounds(cell.removeFromTop(24));
        control.slider.setBounds(cell.removeFromTop(32));
    }
    content.removeFromTop(10);
    auto buttons = content.removeFromTop(32);
    advancedButton.setBounds(buttons.removeFromRight(160));
    buttons.removeFromRight(8);
    distortionButton.setBounds(buttons.removeFromRight(160));
    auto advancedContent = panelBounds.reduced(12, 40);
    for (int row = 0; row < 2; ++row)
    {
        auto rowBounds = advancedContent.removeFromTop(70);
        for (int column = 0; column < 4; ++column)
        {
            auto cell = rowBounds.removeFromLeft(rowBounds.getWidth() / (4 - column)).reduced(6, 0);
            auto& control = advanced[static_cast<std::size_t>(row * 4 + column)];
            control.label.setBounds(cell.removeFromTop(22));
            control.slider.setBounds(cell.removeFromTop(32));
        }
    }
}
