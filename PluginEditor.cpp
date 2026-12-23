#include "PluginEditor.h"
#include <array>
#include <cmath>

namespace
{
const juce::Colour caseColour (0xffd9cbb1);
const juce::Colour caseLight  (0xfff7ead4);
const juce::Colour caseDark   (0xff8c7d63);
const juce::Colour ink        (0xff30271d);
const juce::Colour screen     (0xff101a71);
const juce::Colour screenDark (0xff090f4a);
const juce::Colour cyan       (0xff15dbeb);
const juce::Colour orange     (0xffff801e);
const juce::Colour cream      (0xfff5e7c9);
const juce::Colour meterOff   (0xff273a98);

// Original 5x7 pixel-style lettering; no external typefaces or assets.
using Glyph = std::array<unsigned char, 7>;
Glyph glyph (juce::juce_wchar c)
{
    switch (c)
    {
        case 'A': return { 14,17,17,31,17,17,17 };
        case 'B': return { 30,17,17,30,17,17,30 };
        case 'C': return { 14,17,16,16,16,17,14 };
        case 'D': return { 30,17,17,17,17,17,30 };
        case 'E': return { 31,16,16,30,16,16,31 };
        case 'F': return { 31,16,16,30,16,16,16 };
        case 'G': return { 14,17,16,23,17,17,14 };
        case 'H': return { 17,17,17,31,17,17,17 };
        case 'I': return { 31,4,4,4,4,4,31 };
        case 'J': return { 7,2,2,2,18,18,12 };
        case 'K': return { 17,18,20,24,20,18,17 };
        case 'L': return { 16,16,16,16,16,16,31 };
        case 'M': return { 17,27,21,21,17,17,17 };
        case 'N': return { 17,25,21,19,17,17,17 };
        case 'O': return { 14,17,17,17,17,17,14 };
        case 'P': return { 30,17,17,30,16,16,16 };
        case 'Q': return { 14,17,17,17,21,18,13 };
        case 'R': return { 30,17,17,30,20,18,17 };
        case 'S': return { 15,16,16,14,1,1,30 };
        case 'T': return { 31,4,4,4,4,4,4 };
        case 'U': return { 17,17,17,17,17,17,14 };
        case 'V': return { 17,17,17,17,17,10,4 };
        case 'W': return { 17,17,17,21,21,21,10 };
        case 'X': return { 17,17,10,4,10,17,17 };
        case 'Y': return { 17,17,10,4,4,4,4 };
        case 'Z': return { 31,1,2,4,8,16,31 };
        case '0': return { 14,17,19,21,25,17,14 };
        case '1': return { 4,12,4,4,4,4,14 };
        case '2': return { 14,17,1,2,4,8,31 };
        case '3': return { 30,1,1,14,1,1,30 };
        case '4': return { 2,6,10,18,31,2,2 };
        case '5': return { 31,16,16,30,1,1,30 };
        case '6': return { 14,16,16,30,17,17,14 };
        case '7': return { 31,1,2,4,8,8,8 };
        case '8': return { 14,17,17,14,17,17,14 };
        case '9': return { 14,17,17,15,1,1,14 };
        case '%': return { 25,25,2,4,8,19,19 };
        case '.': return { 0,0,0,0,0,12,12 };
        default:  return {};
    }
}

void pixels (juce::Graphics& g, const juce::String& text, int x, int y,
             int scale, juce::Colour colour, bool centred = false)
{
    if (centred)
        x -= (text.length() * 6 * scale - scale) / 2;

    g.setColour (colour);
    for (int i = 0; i < text.length(); ++i)
    {
        const auto bits = glyph (text[i]);
        for (int row = 0; row < 7; ++row)
            for (int col = 0; col < 5; ++col)
                if (bits[static_cast<std::size_t> (row)] & (1 << (4 - col)))
                    g.fillRect (x + i * 6 * scale + col * scale,
                                y + row * scale, scale, scale);
    }
}

void bevel (juce::Graphics& g, juce::Rectangle<int> r, bool recessed)
{
    if (r.isEmpty()) return;
    g.setColour (recessed ? caseDark : caseLight);
    g.fillRect (r.getX(), r.getY(), r.getWidth(), 2);
    g.fillRect (r.getX(), r.getY(), 2, r.getHeight());
    g.setColour (recessed ? caseLight : caseDark);
    g.fillRect (r.getX(), r.getBottom() - 2, r.getWidth(), 2);
    g.fillRect (r.getRight() - 2, r.getY(), 2, r.getHeight());
}

void stripes (juce::Graphics& g, float x, float y)
{
    const juce::Colour colours[] { juce::Colour (0xffd74612), orange,
                                   juce::Colour (0xff163d9b) };
    for (int i = 0; i < 3; ++i)
    {
        const float yy = y + 8.0f * i;
        juce::Path p;
        p.startNewSubPath (x + 5.0f - i * 3.0f, yy);
        p.lineTo (x + 36.0f - i * 3.0f, yy);
        p.lineTo (x + 32.0f - i * 3.0f, yy + 6.0f);
        p.lineTo (x + 1.0f - i * 3.0f, yy + 6.0f);
        p.closeSubPath();
        g.setColour (colours[i]);
        g.fillPath (p);
    }
}
} // namespace

HorizonAudioProcessorEditor::HorizonAudioProcessorEditor (HorizonAudioProcessor& p)
    : AudioProcessorEditor (&p), processor (p)
{
    excitation.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    excitation.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    excitation.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f,
                                    juce::MathConstants<float>::pi * 2.75f, true);
    excitation.setDoubleClickReturnValue (true, 30.0);
    excitation.setMouseDragSensitivity (220);
    excitation.setName ("Excitation");
    excitation.setTooltip ("Excitation amount (0 to 200 percent). Double click to reset to 30 percent.");
    excitation.setLookAndFeel (&retroLook);
    excitation.onValueChange = [this] { repaint (190, 241, 120, 25); };
    addAndMakeVisible (excitation);

    attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        processor.parameters, "excitation", excitation);

    setSize (500, 340);
    startTimerHz (30);
}

HorizonAudioProcessorEditor::~HorizonAudioProcessorEditor()
{
    stopTimer();
    attachment.reset();
    excitation.setLookAndFeel (nullptr);
}

void HorizonAudioProcessorEditor::resized()
{
    excitation.setBounds (169, 102, 162, 136);
}

void HorizonAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (caseColour);
    bevel (g, getLocalBounds(), false);

    stripes (g, 25.0f, 15.0f);
    g.setColour (ink);
    // Legacy Font constructor works on older JUCE installations too.
    g.setFont (juce::Font (29.0f, juce::Font::bold | juce::Font::italic));
    g.drawText ("HORIZON", 67, 8, 250, 34, juce::Justification::centredLeft);
    pixels (g, "AUDIO EXCITER", 70, 43, 1, ink);
    g.setFont (juce::Font (13.0f, juce::Font::bold));
    g.drawText ("HARMONIOUS", 350, 14, 133, 16, juce::Justification::centredRight);
    g.drawText ("RECORDS", 350, 31, 133, 16, juce::Justification::centredRight);

    auto bezel = juce::Rectangle<int> (15, 64, 470, 241);
    g.setColour (caseDark);
    g.fillRect (bezel);
    bevel (g, bezel, true);
    auto display = bezel.reduced (6);
    g.setGradientFill (juce::ColourGradient (screen.brighter (0.05f), 0.0f, 70.0f,
                                            screenDark, 0.0f, 299.0f, false));
    g.fillRect (display);

    g.setColour (cyan);
    g.fillRect (35, 88, 132, 2);
    g.fillRect (333, 88, 132, 2);
    pixels (g, "EXCITATION", 250, 81, 2, cream, true);

    g.setColour (cyan);
    g.drawRect (190, 241, 120, 25, 2);
    const auto value = excitation.getValue();
    const auto shown = juce::String (value, std::abs (value - std::round (value)) < 0.001 ? 0 : 1) + "%";
    pixels (g, shown, 250, 247, 2, cream, true);

    g.setColour (cyan);
    g.fillRect (33, 272, 434, 1);
    pixels (g, "ADDED SIGNAL", 34, 282, 1, cream);
    paintMeter (g);

    for (int i = 0; i < 3; ++i)
    {
        g.setColour (caseDark);
        g.fillRect (18, 314 + 7*i, 464, 2);
        g.setColour (caseLight);
        g.fillRect (18, 316 + 7*i, 464, 1);
    }
}

void HorizonAudioProcessorEditor::paintMeter (juce::Graphics& g) const
{
    constexpr int x = 116, y = 280, w = 350, h = 13, segments = 28;
    const float db = juce::Decibels::gainToDecibels (displayPeak, -72.0f);
    const float normalized = juce::jlimit (0.0f, 1.0f, (db + 60.0f) / 54.0f);
    const int lit = displayPeak > 0.0f ? juce::roundToInt (normalized * segments) : 0;

    g.setColour (cyan);
    g.drawRect (x - 2, y - 2, w + 4, h + 4, 1);
    for (int i = 0; i < segments; ++i)
    {
        const int left = x + (i * w) / segments;
        const int rightEdge = x + ((i + 1) * w) / segments;
        g.setColour (i < lit ? orange : meterOff);
        g.fillRect (left, y, rightEdge - left - 2, h);
    }
}

void HorizonAudioProcessorEditor::timerCallback()
{
    displayPeak = processor.getAddedPeak();
    repaint (112, 276, 360, 21);
}

void HorizonAudioProcessorEditor::RetroLookAndFeel::drawRotarySlider (
    juce::Graphics& g, int x, int y, int width, int height, float pos,
    float start, float end, juce::Slider&)
{
    const float cx = x + 0.5f * width;
    const float cy = y + 0.5f * height;
    const float radius = 0.5f * juce::jmin (width, height) - 5.0f;
    const float knobR = radius - 15.0f;
    const float trackR = radius - 3.0f;
    const float angle = start + pos * (end - start);

    constexpr int steps = 32;
    for (int i = 0; i < steps; ++i)
    {
        const float fraction = static_cast<float> (i) / (steps - 1);
        const float a = start + (end - start) * fraction;
        const float px = cx + std::sin (a) * trackR;
        const float py = cy - std::cos (a) * trackR;
        g.setColour (fraction <= pos && pos > 0.0f ? orange : cyan.withAlpha (0.85f));
        g.fillRect (juce::roundToInt (px) - 2, juce::roundToInt (py) - 2, 5, 5);
    }

    for (int i = 0; i <= 6; ++i)
    {
        const float a = start + (end - start) * (static_cast<float> (i) / 6.0f);
        const float r0 = radius - 9.0f;
        const float r1 = radius - 6.0f;
        g.setColour (cream);
        g.drawLine (cx + std::sin (a)*r0, cy - std::cos (a)*r0,
                    cx + std::sin (a)*r1, cy - std::cos (a)*r1, 1.5f);
    }

    auto body = juce::Rectangle<float> (cx - knobR, cy - knobR, 2*knobR, 2*knobR);
    g.setColour (screenDark);
    g.fillEllipse (body.translated (1.5f, 2.5f));
    g.setColour (caseDark);
    g.fillEllipse (body);
    body = body.reduced (2.5f);
    g.setGradientFill (juce::ColourGradient (caseLight, body.getX(), body.getY(),
                                            caseColour.darker (0.08f),
                                            body.getRight(), body.getBottom(), false));
    g.fillEllipse (body);
    g.setColour (caseLight.withAlpha (0.75f));
    g.drawEllipse (body, 1.0f);

    juce::Path marker;
    marker.addRoundedRectangle (-2.5f, -knobR + 7.0f, 5.0f, 22.0f, 0.8f);
    g.setColour (ink);
    g.fillPath (marker, juce::AffineTransform::rotation (angle).translated (cx, cy));
}
