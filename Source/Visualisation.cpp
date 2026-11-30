#include "Visualisation.h"
#include "PastelTheme.h"

#include <algorithm>
#include <cmath>
#include <complex>

namespace
{
constexpr float minFrequency = 20.0f;
constexpr float maxFrequency = 20000.0f;
constexpr float maxDb = 24.0f;
constexpr double pi = 3.14159265358979323846;
const std::array<juce::Colour, 3> bandColours {
    PastelTheme::surfGreen, PastelTheme::sonicBlue, PastelTheme::pink
};
const std::array<juce::Colour, 5> spectrumColours {
    juce::Colour(0xffff6ab9), juce::Colour(0xffcf82ff), juce::Colour(0xff69dfff),
    juce::Colour(0xff87f9d4), juce::Colour(0xff9caeff)
};

float frequencyForX(float x)
{
    return minFrequency * std::pow(maxFrequency / minFrequency, juce::jlimit(0.0f, 1.0f, x));
}

float xForFrequency(float frequency)
{
    return std::log(frequency / minFrequency) / std::log(maxFrequency / minFrequency);
}

float raw(const juce::RangedAudioParameter* parameter)
{
    return parameter->convertFrom0to1(parameter->getValue());
}

double bandResponse(double frequency, double centre, double q, double gain, double sampleRate, double minQ = 0.5)
{
    const auto omega = 2.0 * pi * std::clamp(centre, 20.0, sampleRate * 0.45) / sampleRate;
    const auto amplitude = std::pow(10.0, std::clamp(gain, -12.0, 20.0) / 40.0);
    const auto alpha = std::sin(omega) / (2.0 * std::clamp(q, minQ, 8.0));
    const auto a0 = 1.0 + alpha / amplitude;
    const auto b0 = (1.0 + alpha * amplitude) / a0;
    const auto b1 = -2.0 * std::cos(omega) / a0;
    const auto b2 = (1.0 - alpha * amplitude) / a0;
    const auto a1 = b1;
    const auto a2 = (1.0 - alpha / amplitude) / a0;
    const auto z = std::polar(1.0, -2.0 * pi * frequency / sampleRate);
    const auto response = (b0 + b1 * z + b2 * z * z) / (1.0 + a1 * z + a2 * z * z);
    return 20.0 * std::log10(std::max(std::abs(response), 1.0e-12));
}

void drawPanel(juce::Graphics& g, juce::Rectangle<float> area)
{
    juce::ColourGradient surface(juce::Colour(0xff302341), area.getTopLeft(),
                                  PastelTheme::screen, area.getBottomRight(), false);
    surface.addColour(0.55, juce::Colour(0xff27243e));
    g.setGradientFill(surface);
    g.fillRoundedRectangle(area, 12.0f);
    juce::ColourGradient rim(PastelTheme::pink.withAlpha(0.8f), area.getTopLeft(),
                             PastelTheme::sonicBlue.withAlpha(0.8f), area.getBottomRight(), false);
    rim.addColour(0.5, PastelTheme::surfGreen.withAlpha(0.8f));
    g.setGradientFill(rim);
    g.drawRoundedRectangle(area.reduced(0.5f), 12.0f, 1.2f);
}

void drawVhsCasing(juce::Graphics& g, juce::Rectangle<float> area, float radius)
{
    juce::ColourGradient casing(juce::Colour(0xffffd6e9), area.getTopLeft(),
                                juce::Colour(0xff9ecddb), area.getBottomRight(), false);
    casing.addColour(0.45, juce::Colour(0xffdfd1ec));
    casing.addColour(0.75, juce::Colour(0xffb7e5d6));
    g.setGradientFill(casing);
    g.fillRoundedRectangle(area.reduced(0.5f), radius);
    g.setColour(juce::Colour(0xffa881a8));
    g.drawRoundedRectangle(area.reduced(0.5f), radius, 1.0f);
    g.setColour(juce::Colours::white.withAlpha(0.7f));
    g.drawRoundedRectangle(area.reduced(2.5f), radius - 2.0f, 1.0f);
}

void drawEQPanel(juce::Graphics& g, juce::Rectangle<float> area)
{
    drawVhsCasing(g, area, 12.0f);
    drawPanel(g, area.reduced(7.0f));

    const auto reelY = area.getCentreY() + 10.0f;
    for (const auto proportion : { 0.32f, 0.68f })
    {
        const auto reelX = area.getX() + area.getWidth() * proportion;
        g.setColour(PastelTheme::screenMuted.withAlpha(0.12f));
        g.drawEllipse(reelX - 36.0f, reelY - 36.0f, 72.0f, 72.0f, 1.0f);
        g.drawEllipse(reelX - 15.0f, reelY - 15.0f, 30.0f, 30.0f, 1.0f);
        g.setColour(PastelTheme::screenMuted.withAlpha(0.07f));
        g.drawLine(reelX - 34.0f, reelY, reelX + 34.0f, reelY, 1.0f);
        g.drawLine(reelX, reelY - 34.0f, reelX, reelY + 34.0f, 1.0f);
    }
}

void drawFrequencyScale(juce::Graphics& g, juce::Rectangle<float> plot, int labelY, bool drawGrid)
{
    struct Tick { float frequency; const char* label; };
    constexpr std::array<Tick, 13> ticks {{
        { 20.0f, "20 Hz" }, { 50.0f, "50" }, { 100.0f, "100" }, { 200.0f, "200" },
        { 300.0f, "300" }, { 400.0f, "400" }, { 500.0f, "500" }, { 800.0f, "800" },
        { 1000.0f, "1k" }, { 2000.0f, "2k" }, { 5000.0f, "5k" },
        { 10000.0f, "10k" }, { 20000.0f, "20 kHz" }
    }};
    g.setFont(10.0f);
    for (const auto& tick : ticks)
    {
        const auto x = plot.getX() + plot.getWidth() * xForFrequency(tick.frequency);
        if (drawGrid)
        {
            g.setColour(juce::Colour(0xff514060));
            g.drawVerticalLine(static_cast<int>(x), plot.getY(), plot.getBottom());
        }
        g.setColour(PastelTheme::screenMuted);
        g.drawLine(x, plot.getBottom(), x, plot.getBottom() + 3.0f, 1.0f);
        const auto labelX = juce::jlimit(plot.getX(), plot.getRight() - 48.0f, x - 24.0f);
        const auto alignment = tick.frequency <= minFrequency ? juce::Justification::centredLeft
                             : tick.frequency >= maxFrequency ? juce::Justification::centredRight
                                                              : juce::Justification::centred;
        g.drawText(tick.label, static_cast<int>(labelX), labelY, 48, 14, alignment);
    }
}

void drawLfoMeter(juce::Graphics& g, const SpectralPhaserAudioProcessor& owner, int width)
{
    const auto left = static_cast<float>(width - 164);
    const auto right = static_cast<float>(width - 24);
    g.setColour(PastelTheme::screenMuted);
    g.setFont(10.0f);
    g.drawText("LFO L/R", width - 230, 10, 65, 20, juce::Justification::centredRight);
    g.drawLine(left, 20.0f, right, 20.0f, 1.0f);
    const std::array<juce::Colour, 2> colours { PastelTheme::surfGreen, PastelTheme::pink };
    for (std::size_t channel = 0; channel < colours.size(); ++channel)
    {
        const auto value = juce::jlimit(-1.0f, 1.0f, owner.liveLfo[channel].load(std::memory_order_relaxed));
        const auto x = left + (value + 1.0f) * 0.5f * (right - left);
        g.setColour(colours[channel]);
        g.fillEllipse(x - 3.0f, channel == 0 ? 13.0f : 20.0f, 6.0f, 6.0f);
    }
}
}

LevelMeters::LevelMeters(SpectralPhaserAudioProcessor& processor) : owner(processor)
{
    setName("Input and output meters");
    setHelpText("Stereo sample peaks: -60 to 0 dBFS. GR shows limiter gain reduction in dB.");
    for (auto& peak : owner.inputPeaks) peak.store(0.0f);
    for (auto& peak : owner.outputPeaks) peak.store(0.0f);
    owner.gainReduction.store(0.0f);
    startTimerHz(30);
}

void LevelMeters::timerCallback()
{
    for (std::size_t channel = 0; channel < input.size(); ++channel)
    {
        input[channel] = std::max(owner.inputPeaks[channel].exchange(0.0f), input[channel] * 0.92f);
        output[channel] = std::max(owner.outputPeaks[channel].exchange(0.0f), output[channel] * 0.92f);
    }
    reduction = std::max(owner.gainReduction.exchange(0.0f), reduction * 0.92f);
    repaint();
}

void LevelMeters::paint(juce::Graphics& g)
{
    const auto casingBounds = getLocalBounds().toFloat();
    drawVhsCasing(g, casingBounds, 9.0f);
    g.setColour(PastelTheme::ink);
    g.setFont(juce::FontOptions(9.0f, juce::Font::bold));
    g.drawText("STEREO PREAMP", 12, 3, 125, 12, juce::Justification::centredLeft);
    g.setFont(9.0f);
    g.drawText("PEAK / dBFS", getWidth() - 110, 3, 98, 12, juce::Justification::centredRight);
    drawPanel(g, casingBounds.reduced(7.0f).withTrimmedTop(8.0f));
    auto area = getLocalBounds().reduced(12, 0).withTrimmedTop(19).withTrimmedBottom(8);
    const auto drawMeter = [&g](juce::Rectangle<int> bounds, const char* name, const std::array<float, 2>& levels)
    {
        g.setColour(PastelTheme::screenText);
        g.setFont(10.0f);
        g.drawText(name, bounds.removeFromLeft(30), juce::Justification::centred);
        for (int channel = 0; channel < 2; ++channel)
        {
            auto row = bounds.removeFromTop(13);
            g.setColour(PastelTheme::screenMuted);
            g.drawText(channel == 0 ? "L" : "R", row.removeFromLeft(10), juce::Justification::centredLeft);
            const auto bar = row.toFloat().reduced(0.0f, 3.0f);
            g.setColour(juce::Colour(0xff514060));
            g.fillRoundedRectangle(bar, 2.0f);
            const auto db = juce::Decibels::gainToDecibels(levels[static_cast<std::size_t>(channel)], -60.0f);
            auto fill = bar.withWidth(bar.getWidth() * juce::jlimit(0.0f, 1.0f, (db + 60.0f) / 60.0f));
            g.setColour(channel == 0 ? PastelTheme::surfGreen : PastelTheme::pink);
            g.fillRoundedRectangle(fill, 2.0f);
        }
    };
    auto inputArea = area.removeFromLeft((area.getWidth() - 58) / 2);
    auto outputArea = area.removeFromLeft(area.getWidth() - 58);
    drawMeter(inputArea, "IN", input);
    drawMeter(outputArea, "OUT", output);
    g.setColour(PastelTheme::screenMuted);
    g.setFont(10.0f);
    const auto gain = std::max(1.0e-6f, 1.0f - reduction);
    g.setFont(9.0f);
    g.drawText("GR " + juce::String(-juce::Decibels::gainToDecibels(gain), 1) + " dB",
               area, juce::Justification::centred);
}

Spectrogram::Spectrogram(SpectralPhaserAudioProcessor& processor) : owner(processor)
{
    image.clear(image.getBounds(), PastelTheme::screen);
    while (owner.spectrumFifo.pop(frames.data(), static_cast<int>(frames.size())) > 0) {}
    owner.spectrumEnabled.store(true, std::memory_order_relaxed);
    startTimerHz(30);
}

Spectrogram::~Spectrogram()
{
    stopTimer();
    owner.spectrumEnabled.store(false, std::memory_order_relaxed);
}

void Spectrogram::timerCallback()
{
    for (int batch = 0; batch < 16; ++batch)
    {
        const auto count = owner.spectrumFifo.pop(frames.data(), static_cast<int>(frames.size()));
        if (count == 0) break;
        for (int i = 0; i < count; ++i)
        {
            left[static_cast<std::size_t>(collected)] = frames[static_cast<std::size_t>(i)].left;
            right[static_cast<std::size_t>(collected)] = frames[static_cast<std::size_t>(i)].right;
            if (++collected == fftSize)
            {
                addSpectrumRow();
                collected = 0;
            }
        }
    }
    repaint();
}

void Spectrogram::addSpectrumRow()
{
    std::fill(left.begin() + fftSize, left.end(), 0.0f);
    std::fill(right.begin() + fftSize, right.end(), 0.0f);
    window.multiplyWithWindowingTable(left.data(), fftSize);
    window.multiplyWithWindowingTable(right.data(), fftSize);
    fft.performFrequencyOnlyForwardTransform(left.data());
    fft.performFrequencyOnlyForwardTransform(right.data());

    image.moveImageSection(0, 1, 0, 0, imageWidth, imageHeight - 1);
    juce::Image::BitmapData pixels(image, juce::Image::BitmapData::writeOnly);
    const auto sampleRate = owner.spectrumSampleRate.load(std::memory_order_relaxed);
    for (int x = 0; x < imageWidth; ++x)
    {
        const auto freq = frequencyForX(static_cast<float>(x) / static_cast<float>(imageWidth - 1));
        if (!(sampleRate > 0.0) || freq >= sampleRate * 0.5)
        {
            pixels.setPixelColour(x, 0, PastelTheme::screen);
            continue;
        }
        const auto bin = juce::jlimit(0, fftSize / 2 - 1,
                                     static_cast<int>(std::round(freq * fftSize / sampleRate)));
        const auto l = left[static_cast<std::size_t>(bin)] / static_cast<float>(fftSize);
        const auto r = right[static_cast<std::size_t>(bin)] / static_cast<float>(fftSize);
        const auto magnitude = std::sqrt((l * l + r * r) * 0.5f);
        const auto db = juce::Decibels::gainToDecibels(magnitude, -90.0f);
        const auto intensity = juce::jlimit(0.0f, 1.0f, (db + 90.0f) / 78.0f);
        const auto position = static_cast<float>(x) / static_cast<float>(imageWidth - 1);
        const auto palettePosition = position * static_cast<float>(spectrumColours.size() - 1);
        const auto index = std::min(static_cast<std::size_t>(palettePosition), spectrumColours.size() - 2);
        const auto hue = spectrumColours[index].interpolatedWith(spectrumColours[index + 1],
                                                                 palettePosition - static_cast<float>(index));
        auto colour = PastelTheme::screen.interpolatedWith(hue, std::pow(intensity, 0.65f));
        colour = colour.interpolatedWith(juce::Colour(0xfffff8ff), std::pow(intensity, 2.0f) * 0.6f);
        pixels.setPixelColour(x, 0, colour);
    }
}

void Spectrogram::paint(juce::Graphics& g)
{
    const auto area = getLocalBounds().toFloat();
    drawVhsCasing(g, area, 18.0f);

    auto interior = getLocalBounds().reduced(9);
    auto side = interior.removeFromRight(72).reduced(5, 6);
    auto face = interior.reduced(3);
    juce::ColourGradient surround(juce::Colour(0xff65526e), face.toFloat().getTopLeft(),
                                  juce::Colour(0xff32273f), face.toFloat().getBottomRight(), false);
    g.setGradientFill(surround);
    g.fillRoundedRectangle(face.toFloat(), 16.0f);
    g.setColour(juce::Colour(0xffc7a6c5));
    g.drawRoundedRectangle(face.toFloat().reduced(1.0f), 15.0f, 1.0f);
    auto content = face.reduced(12, 9);
    g.setColour(PastelTheme::screen);
    g.fillRoundedRectangle(content.toFloat(), 11.0f);
    content.reduce(7, 4);
    g.setColour(PastelTheme::screenText);
    g.setFont(juce::FontOptions(11.0f, juce::Font::bold));
    auto header = content.removeFromTop(20);
    g.drawText("OUTPUT SPECTROGRAM", header.removeFromLeft(260), juce::Justification::centredLeft);
    g.setColour(PastelTheme::surfGreen);
    g.setFont(10.0f);
    g.drawText("LIVE  /  STEREO  /  NEWEST AT TOP", header, juce::Justification::centredRight);
    auto footer = content.removeFromBottom(18);
    {
        juce::Graphics::ScopedSaveState state(g);
        juce::Path screenShape;
        screenShape.addRoundedRectangle(content.toFloat(), 8.0f);
        g.reduceClipRegion(screenShape);
        g.drawImage(image, content.toFloat());
        g.setColour(juce::Colour(0x1e0b0615));
        for (int y = content.getY(); y < content.getBottom(); y += 4)
            g.drawHorizontalLine(y, static_cast<float>(content.getX()), static_cast<float>(content.getRight()));
    }
    juce::ColourGradient imageRim(PastelTheme::pink.withAlpha(0.75f), content.toFloat().getTopLeft(),
                                  PastelTheme::sonicBlue.withAlpha(0.75f), content.toFloat().getBottomRight(), false);
    imageRim.addColour(0.5, PastelTheme::surfGreen.withAlpha(0.75f));
    g.setGradientFill(imageRim);
    g.drawRoundedRectangle(content.toFloat().reduced(0.5f), 8.0f, 1.0f);
    drawFrequencyScale(g, content.toFloat(), footer.getY() + 3, false);

    g.setColour(PastelTheme::ink);
    g.setFont(juce::FontOptions(13.0f, juce::Font::bold));
    g.drawText("VHS", side.removeFromTop(26), juce::Justification::centred);
    g.setFont(9.0f);
    g.drawText("HI-FI", side.removeFromTop(16), juce::Justification::centred);
    side.removeFromTop(82);
    auto grille = side.removeFromTop(50).reduced(8, 2);
    g.setColour(juce::Colour(0x88745d7e));
    for (int y = grille.getY(); y < grille.getBottom(); y += 5)
        g.drawHorizontalLine(y, static_cast<float>(grille.getX()), static_cast<float>(grille.getRight()));
    g.setColour(PastelTheme::ink);
    g.setFont(8.0f);
    g.drawText("STEREO", side.removeFromBottom(20), juce::Justification::centred);
}

EQDisplay::EQDisplay(SpectralPhaserAudioProcessor& processor) : owner(processor)
{
    constexpr std::array<const char*, 3> frequencyIds { "lowFrequency", "high1Frequency", "high2Frequency" };
    constexpr std::array<const char*, 3> gainIds { "low", "high1", "high2" };
    for (std::size_t i = 0; i < frequencies.size(); ++i)
    {
        frequencies[i] = owner.parameters.getParameter(frequencyIds[i]);
        gains[i] = owner.parameters.getParameter(gainIds[i]);
        jassert(frequencies[i] != nullptr && gains[i] != nullptr);
    }
    setWantsKeyboardFocus(true);
    setHelpText("Drag a band to change its base frequency and intensity. Arrow keys adjust the selected band.");
    startTimerHz(30);
}

juce::Rectangle<float> EQDisplay::plotBounds() const
{
    return getLocalBounds().toFloat().reduced(20.0f).withTrimmedTop(28.0f).withTrimmedBottom(15.0f);
}

juce::Point<float> EQDisplay::handlePosition(int band) const
{
    const auto plot = plotBounds();
    const auto resonance = owner.parameters.getRawParameterValue("resonance")->load();
    const auto gainScale = 5.0f + resonance * 11.0f + (band == 0 ? 0.0f : 2.0f);
    const auto gainDb = raw(gains[static_cast<std::size_t>(band)]) * gainScale;
    return { plot.getX() + xForFrequency(raw(frequencies[static_cast<std::size_t>(band)])) * plot.getWidth(),
             plot.getBottom() - (gainDb / maxDb) * plot.getHeight() };
}

void EQDisplay::paint(juce::Graphics& g)
{
    drawEQPanel(g, getLocalBounds().toFloat());
    g.setColour(PastelTheme::screenText);
    g.setFont(12.0f);
    g.drawText("BASE EQ  /  DRAG BANDS  /  0-24 dB", 20, 10, getWidth() - 40, 20, juce::Justification::centredLeft);
    drawLfoMeter(g, owner, getWidth());
    const auto plot = plotBounds();
    g.setColour(juce::Colour(0xff514060));
    for (int i = 0; i <= 4; ++i)
    {
        const auto y = plot.getY() + plot.getHeight() * static_cast<float>(i) / 4.0f;
        g.drawHorizontalLine(static_cast<int>(y), plot.getX(), plot.getRight());
    }
    drawFrequencyScale(g, plot, getHeight() - 21, true);

    const auto resonance = owner.parameters.getRawParameterValue("resonance")->load();
    const auto q = 0.6 + static_cast<double>(resonance) * 5.4;
    const auto gain = 5.0 + static_cast<double>(resonance) * 11.0;
    const std::array<double, 3> qs { q, q * 0.88, q * 0.76 };
    const std::array<double, 3> gainScales { gain, gain + 2.0, gain + 2.0 };
    const auto sampleRate = std::max(100.0, owner.spectrumSampleRate.load(std::memory_order_relaxed));
    juce::Path response;
    const int steps = std::max(1, static_cast<int>(plot.getWidth()));
    for (int i = 0; i <= steps; ++i)
    {
        const auto proportion = static_cast<float>(i) / static_cast<float>(steps);
        const auto frequency = frequencyForX(proportion);
        double db = 0.0;
        for (std::size_t band = 0; band < frequencies.size(); ++band)
            db += bandResponse(std::min(static_cast<double>(frequency), sampleRate * 0.499),
                               raw(frequencies[band]), qs[band], raw(gains[band]) * gainScales[band], sampleRate);
        const auto x = plot.getX() + proportion * plot.getWidth();
        const auto y = plot.getBottom() - juce::jlimit(0.0f, 1.0f, static_cast<float>(db) / maxDb) * plot.getHeight();
        if (i == 0) response.startNewSubPath(x, y); else response.lineTo(x, y);
    }
    g.setColour(PastelTheme::pink.withAlpha(0.3f));
    g.strokePath(response, juce::PathStrokeType(7.0f));
    juce::ColourGradient curve(PastelTheme::pink, plot.getX(), 0.0f,
                                PastelTheme::sonicBlue, plot.getRight(), 0.0f, false);
    curve.addColour(0.5, PastelTheme::surfGreen);
    g.setGradientFill(curve);
    g.strokePath(response, juce::PathStrokeType(1.7f));
    constexpr std::array<const char*, 3> names { "LOW", "HIGH 1", "HIGH 2" };
    for (int band = 0; band < 3; ++band)
    {
        const auto point = handlePosition(band);
        g.setColour(bandColours[static_cast<std::size_t>(band)].withAlpha(0.25f));
        g.fillEllipse(point.x - 13.0f, point.y - 13.0f, 26.0f, 26.0f);
        g.setColour(bandColours[static_cast<std::size_t>(band)]);
        g.fillEllipse(point.x - 5.0f, point.y - 5.0f, 10.0f, 10.0f);
        for (std::size_t channel = 0; channel < 2; ++channel)
        {
            const auto frequency = owner.liveBandFrequencies[channel][static_cast<std::size_t>(band)].load(std::memory_order_relaxed);
            if (frequency >= minFrequency)
            {
                const auto liveX = plot.getX() + xForFrequency(std::min(frequency, maxFrequency)) * plot.getWidth();
                g.setColour(bandColours[static_cast<std::size_t>(band)].withAlpha(0.75f));
                g.drawEllipse(liveX - 3.0f, point.y + (channel == 0 ? 9.0f : 17.0f), 6.0f, 6.0f, 1.0f);
            }
        }
        g.setFont(11.0f);
        const auto labelX = static_cast<int>(point.x) + (band == 1 ? -62 : band == 2 ? 2 : -30);
        g.drawText(names[static_cast<std::size_t>(band)],
                   labelX, static_cast<int>(point.y) - 25, 60, 16,
                   juce::Justification::centred);
    }
}

void EQDisplay::mouseDown(const juce::MouseEvent& event)
{
    grabKeyboardFocus();
    auto closest = 24.0f;
    selected = -1;
    for (int band = 0; band < 3; ++band)
    {
        const auto distance = event.position.getDistanceFrom(handlePosition(band));
        if (distance < closest) { selected = band; closest = distance; }
    }
    if (selected >= 0)
    {
        const auto index = static_cast<std::size_t>(selected);
        frequencies[index]->beginChangeGesture();
        gains[index]->beginChangeGesture();
        dragging = true;
        moveHandle(event.position);
    }
}

void EQDisplay::moveHandle(juce::Point<float> position)
{
    if (selected < 0) return;
    const auto plot = plotBounds();
    const auto index = static_cast<std::size_t>(selected);
    const auto frequency = frequencyForX((position.x - plot.getX()) / plot.getWidth());
    const auto resonance = owner.parameters.getRawParameterValue("resonance")->load();
    const auto gainScale = 5.0f + resonance * 11.0f + (selected == 0 ? 0.0f : 2.0f);
    const auto intensity = juce::jlimit(0.0f, 1.0f, (plot.getBottom() - position.y) / plot.getHeight() * maxDb / gainScale);
    frequencies[index]->setValueNotifyingHost(frequencies[index]->convertTo0to1(frequency));
    gains[index]->setValueNotifyingHost(gains[index]->convertTo0to1(intensity));
    repaint();
}

void EQDisplay::mouseDrag(const juce::MouseEvent& event) { if (dragging) moveHandle(event.position); }
void EQDisplay::mouseUp(const juce::MouseEvent&) { endGesture(); }

void EQDisplay::endGesture()
{
    if (dragging)
    {
        const auto index = static_cast<std::size_t>(selected);
        frequencies[index]->endChangeGesture();
        gains[index]->endChangeGesture();
        dragging = false;
    }
}

bool EQDisplay::keyPressed(const juce::KeyPress& key)
{
    if (selected < 0) return false;
    auto point = handlePosition(selected);
    if (key == juce::KeyPress::leftKey) point.x -= 2.0f;
    else if (key == juce::KeyPress::rightKey) point.x += 2.0f;
    else if (key == juce::KeyPress::upKey) point.y -= 2.0f;
    else if (key == juce::KeyPress::downKey) point.y += 2.0f;
    else return false;
    const auto index = static_cast<std::size_t>(selected);
    frequencies[index]->beginChangeGesture();
    gains[index]->beginChangeGesture();
    moveHandle(point);
    frequencies[index]->endChangeGesture();
    gains[index]->endChangeGesture();
    return true;
}

ParametricEQDisplay::ParametricEQDisplay(SpectralPhaserAudioProcessor& processor) : owner(processor)
{
    for (std::size_t i = 0; i < frequencies.size(); ++i)
    {
        frequencies[i] = owner.parameters.getParameter(SpectralPhaserParameters::eqId(i, "Frequency"));
        gains[i] = owner.parameters.getParameter(SpectralPhaserParameters::eqId(i, "Gain"));
        qs[i] = owner.parameters.getParameter(SpectralPhaserParameters::eqId(i, "Q"));
        jassert(frequencies[i] != nullptr && gains[i] != nullptr && qs[i] != nullptr);
    }
    setWantsKeyboardFocus(true);
    setHelpText("Drag a band to adjust frequency and gain. Use the mouse wheel to change Q.");
    startTimerHz(30);
}

juce::Rectangle<float> ParametricEQDisplay::plotBounds() const
{
    return getLocalBounds().toFloat().reduced(20.0f).withTrimmedTop(28.0f).withTrimmedBottom(15.0f);
}

juce::Point<float> ParametricEQDisplay::handlePosition(int band) const
{
    const auto plot = plotBounds();
    const auto index = static_cast<std::size_t>(band);
    return { plot.getX() + xForFrequency(raw(frequencies[index])) * plot.getWidth(),
             plot.getCentreY() - raw(gains[index]) / 24.0f * plot.getHeight() };
}

void ParametricEQDisplay::paint(juce::Graphics& g)
{
    drawEQPanel(g, getLocalBounds().toFloat());
    const bool enabled = owner.parameters.getRawParameterValue(SpectralPhaserParameters::eqEnabled)->load() >= 0.5f;
    g.setColour(PastelTheme::screenText);
    g.setFont(12.0f);
    g.drawText(enabled ? "8-BAND PRE-EQ  /  DRAG TO SHAPE  /  WHEEL: Q"
                       : "8-BAND PRE-EQ OFF  /  ENABLE TO HEAR",
               20, 10, getWidth() - 40, 20, juce::Justification::centredLeft);
    drawLfoMeter(g, owner, getWidth());
    const auto plot = plotBounds();
    g.setColour(juce::Colour(0xff514060));
    for (int i = 0; i <= 4; ++i)
        g.drawHorizontalLine(static_cast<int>(plot.getY() + plot.getHeight() * static_cast<float>(i) / 4.0f),
                             plot.getX(), plot.getRight());
    drawFrequencyScale(g, plot, getHeight() - 21, true);
    std::array<double, ParametricEQ::bandCount> f {}, gain {}, q {};
    for (std::size_t i = 0; i < f.size(); ++i)
    {
        f[i] = raw(frequencies[i]);
        gain[i] = raw(gains[i]);
        q[i] = raw(qs[i]);
    }
    const auto sampleRate = std::max(100.0, owner.spectrumSampleRate.load(std::memory_order_relaxed));
    const auto steps = std::max(1, static_cast<int>(plot.getWidth()));
    juce::Path response;
    for (int i = 0; i <= steps; ++i)
    {
        const auto p = static_cast<float>(i) / static_cast<float>(steps);
        const auto frequency = std::min(static_cast<double>(frequencyForX(p)), sampleRate * 0.499);
        double db = 0.0;
        for (std::size_t band = 0; band < f.size(); ++band)
            db += bandResponse(frequency, f[band], q[band], gain[band], sampleRate, 0.25);
        const auto x = plot.getX() + p * plot.getWidth();
        const auto y = plot.getCentreY() - juce::jlimit(-1.0f, 1.0f, static_cast<float>(db) / 12.0f) * plot.getHeight() * 0.5f;
        if (i == 0) response.startNewSubPath(x, y); else response.lineTo(x, y);
    }
    g.setColour(PastelTheme::pink.withAlpha(0.3f));
    g.strokePath(response, juce::PathStrokeType(7.0f));
    juce::ColourGradient curve(PastelTheme::pink, plot.getX(), 0.0f,
                                PastelTheme::sonicBlue, plot.getRight(), 0.0f, false);
    curve.addColour(0.5, PastelTheme::surfGreen);
    g.setGradientFill(curve);
    g.strokePath(response, juce::PathStrokeType(1.7f));
    for (int band = 0; band < static_cast<int>(ParametricEQ::bandCount); ++band)
    {
        const auto point = handlePosition(band);
        const auto colour = band < 4 ? PastelTheme::pink.interpolatedWith(PastelTheme::surfGreen, static_cast<float>(band) / 3.0f)
                                     : PastelTheme::surfGreen.interpolatedWith(PastelTheme::sonicBlue, static_cast<float>(band - 4) / 3.0f);
        g.setColour(colour.withAlpha(0.25f));
        g.fillEllipse(point.x - 12.0f, point.y - 12.0f, 24.0f, 24.0f);
        g.setColour(colour);
        g.fillEllipse(point.x - 5.0f, point.y - 5.0f, 10.0f, 10.0f);
        g.setFont(11.0f);
        g.drawText(juce::String(band + 1), static_cast<int>(point.x) - 12,
                   static_cast<int>(point.y) - 25, 24, 16, juce::Justification::centred);
    }
    g.setColour(PastelTheme::screenMuted);
    g.setFont(11.0f);
    g.drawText("+12 dB", getWidth() - 70, 32, 50, 15, juce::Justification::centredRight);
    g.drawText("-12 dB", getWidth() - 70, getHeight() - 40, 50, 15, juce::Justification::centredRight);
}

void ParametricEQDisplay::mouseDown(const juce::MouseEvent& event)
{
    grabKeyboardFocus();
    auto closest = 24.0f;
    selected = -1;
    for (int band = 0; band < static_cast<int>(ParametricEQ::bandCount); ++band)
    {
        const auto distance = event.position.getDistanceFrom(handlePosition(band));
        if (distance < closest) { selected = band; closest = distance; }
    }
    if (selected >= 0)
    {
        const auto index = static_cast<std::size_t>(selected);
        frequencies[index]->beginChangeGesture();
        gains[index]->beginChangeGesture();
        dragging = true;
        moveHandle(event.position);
    }
}

void ParametricEQDisplay::moveHandle(juce::Point<float> position)
{
    if (selected < 0) return;
    const auto index = static_cast<std::size_t>(selected);
    const auto plot = plotBounds();
    const auto frequency = frequencyForX((position.x - plot.getX()) / plot.getWidth());
    const auto gain = juce::jlimit(-12.0f, 12.0f, (plot.getCentreY() - position.y) / plot.getHeight() * 24.0f);
    frequencies[index]->setValueNotifyingHost(frequencies[index]->convertTo0to1(frequency));
    gains[index]->setValueNotifyingHost(gains[index]->convertTo0to1(gain));
    repaint();
}

void ParametricEQDisplay::mouseDrag(const juce::MouseEvent& event) { if (dragging) moveHandle(event.position); }
void ParametricEQDisplay::mouseUp(const juce::MouseEvent&) { endGesture(); }

void ParametricEQDisplay::endGesture()
{
    if (dragging)
    {
        const auto index = static_cast<std::size_t>(selected);
        frequencies[index]->endChangeGesture();
        gains[index]->endChangeGesture();
        dragging = false;
    }
}

void ParametricEQDisplay::mouseWheelMove(const juce::MouseEvent& event, const juce::MouseWheelDetails& wheel)
{
    int band = -1;
    auto closest = 24.0f;
    for (int i = 0; i < static_cast<int>(ParametricEQ::bandCount); ++i)
    {
        const auto distance = event.position.getDistanceFrom(handlePosition(i));
        if (distance < closest) { band = i; closest = distance; }
    }
    if (band < 0 || wheel.deltaY == 0.0f) return;
    selected = band;
    auto* parameter = qs[static_cast<std::size_t>(band)];
    const auto q = juce::jlimit(0.25f, 8.0f, raw(parameter) * std::exp(wheel.deltaY * 0.5f));
    parameter->beginChangeGesture();
    parameter->setValueNotifyingHost(parameter->convertTo0to1(q));
    parameter->endChangeGesture();
    repaint();
}

bool ParametricEQDisplay::keyPressed(const juce::KeyPress& key)
{
    if (selected < 0) return false;
    auto point = handlePosition(selected);
    if (key == juce::KeyPress::leftKey) point.x -= 2.0f;
    else if (key == juce::KeyPress::rightKey) point.x += 2.0f;
    else if (key == juce::KeyPress::upKey) point.y -= 2.0f;
    else if (key == juce::KeyPress::downKey) point.y += 2.0f;
    else return false;
    const auto index = static_cast<std::size_t>(selected);
    frequencies[index]->beginChangeGesture();
    gains[index]->beginChangeGesture();
    moveHandle(point);
    frequencies[index]->endChangeGesture();
    gains[index]->endChangeGesture();
    return true;
}
