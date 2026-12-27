#include "PluginEditor.h"

namespace
{
constexpr int baseW = 920, baseH = 560;

juce::Font font (float height, bool bold = false)
{
    return juce::Font (juce::FontOptions (height, bold ? juce::Font::bold : juce::Font::plain));
}
}

namespace ui
{
Look::Look()
{
    setColour (juce::Slider::textBoxTextColourId, mist);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxHighlightColourId, edge);
    setColour (juce::Label::textColourId, ivory);
    setColour (juce::TextButton::textColourOffId, mist);
    setColour (juce::TextButton::textColourOnId, night);
}

void Look::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                             float start, float end, juce::Slider& slider)
{
    const auto area = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (4.0f);
    const float r = juce::jmin (area.getWidth(), area.getHeight()) * 0.5f;
    const auto c = area.getCentre();
    const float angle = start + pos * (end - start);

    juce::Path track, value;
    track.addCentredArc (c.x, c.y, r - 2.0f, r - 2.0f, 0.0f, start, end, true);
    value.addCentredArc (c.x, c.y, r - 2.0f, r - 2.0f, 0.0f, start, angle, true);
    const juce::PathStrokeType stroke (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
    g.setColour (edge);
    g.strokePath (track, stroke);
    g.setColour (slider.isMouseOverOrDragging() ? brass.brighter (0.3f) : brass);
    g.strokePath (value, stroke);

    const float cap = r - 9.0f;
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff40364f), c.x, c.y - cap,
                                             juce::Colour (0xff1c1726), c.x, c.y + cap, false));
    g.fillEllipse (c.x - cap, c.y - cap, cap * 2.0f, cap * 2.0f);
    g.setColour (ivory.withAlpha (0.14f));
    g.drawEllipse (c.x - cap, c.y - cap, cap * 2.0f, cap * 2.0f, 1.0f);

    juce::Path pointer;
    pointer.addRoundedRectangle (-1.5f, -cap + 3.0f, 3.0f, cap * 0.45f, 1.5f);
    g.setColour (ivory);
    g.fillPath (pointer, juce::AffineTransform::rotation (angle).translated (c.x, c.y));
}

void Look::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down)
{
    const auto r = b.getLocalBounds().toFloat().reduced (1.0f);
    if (b.getToggleState())
    {
        g.setColour (b.getName() == "freeze" ? aqua : brass);
        g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
    }
    else
    {
        g.setColour (edge.withAlpha (down ? 0.9f : over ? 0.6f : 0.0f));
        g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
        g.setColour (edge);
        g.drawRoundedRectangle (r, r.getHeight() * 0.5f, 1.0f);
    }
}

Knob::Knob (juce::AudioProcessorValueTreeState& state, const juce::String& id, const juce::String& title)
{
    label.setText (title, juce::dontSendNotification);
    label.setJustificationType (juce::Justification::centred);
    label.setFont (font (14.0f));
    addAndMakeVisible (label);
    addAndMakeVisible (slider);
    slider.setTitle (title);
    attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (state, id, slider);
    if (auto* p = state.getParameter (id))
        slider.setDoubleClickReturnValue (true, p->convertFrom0to1 (p->getDefaultValue()));
}

void Knob::resized()
{
    auto r = getLocalBounds();
    label.setBounds (r.removeFromTop (20));
    slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, r.getWidth(), 18);
    slider.setBounds (r);
}

void TailView::paint (juce::Graphics& g)
{
    const auto p = processor.readParams();
    const auto r = getLocalBounds().toFloat();
    g.setColour (night.darker (0.35f));
    g.fillRoundedRectangle (r, 14.0f);

    const auto plot = r.reduced (18.0f, 14.0f).withTrimmedTop (22.0f);
    const float pre = p.preDelayMs * 0.001f;
    const float span = juce::jlimit (1.0f, 32.0f, pre + p.decay * 1.1f);
    const auto xOf = [&] (float sec) { return plot.getX() + plot.getWidth() * sec / span; };

    const auto curve = [&] (float t60, float level, juce::Colour colour)
    {
        juce::Path path;
        const float x0 = xOf (pre);
        path.startNewSubPath (x0, plot.getBottom());
        for (int i = 0; i <= 120; ++i)
        {
            const float t = (span - pre) * (float) i / 120.0f;
            const float amp = p.freeze ? 1.0f : std::pow (10.0f, -1.5f * t / t60);   // escala visual
            const float attack = juce::jmin (1.0f, t / (0.004f + 0.05f * p.size));
            path.lineTo (xOf (pre + t), plot.getBottom() - plot.getHeight() * level * amp * attack);
        }
        path.lineTo (plot.getRight(), plot.getBottom());
        path.closeSubPath();
        g.setGradientFill (juce::ColourGradient (colour.withAlpha (0.38f + 0.25f * glow), x0, plot.getY(),
                                                 colour.withAlpha (0.03f), x0, plot.getBottom(), false));
        g.fillPath (path);
        g.setColour (colour.withAlpha (0.9f));
        g.strokePath (path, juce::PathStrokeType (1.5f));
    };

    curve (p.decay, 0.86f, brass);
    curve (p.decay * (1.0f - 0.75f * p.damping), 0.70f, aqua);

    const auto& m = veb::getMode (p.mode);
    const float scale = 0.45f + 1.1f * p.size;
    g.setColour (ivory.withAlpha (0.85f));
    for (int i = 0; i < veb::kTaps; ++i)
    {
        const float x = xOf (pre + m.tapMs[i] * 0.001f * scale);
        const float h = plot.getHeight() * p.early * std::pow (0.82f, (float) i);
        if (h > 1.0f) g.fillRect (x, plot.getBottom() - h, 1.5f, h);
    }

    g.setFont (font (13.0f));
    auto top = getLocalBounds().reduced (18, 12).removeFromTop (18);
    g.setColour (brass);
    g.drawText ("Body", top.removeFromLeft (48), juce::Justification::left);
    g.setColour (aqua);
    g.drawText ("Highs", top.removeFromLeft (56), juce::Justification::left);
    g.setColour (mist);
    g.drawText (p.freeze ? juce::String ("Frozen") : juce::String (span, 1) + " s view",
                top, juce::Justification::right);
}

Panel::Panel (VebVerbProcessor& p) : processor (p), tail (p)
{
    addAndMakeVisible (tail);

    const std::pair<const char*, const char*> defs[] = {
        { "predelay", "Pre-delay" }, { "size", "Size" }, { "decay", "Decay" }, { "damping", "Damping" },
        { "diffusion", "Diffusion" }, { "mix", "Mix" }, { "early", "Early" }, { "mod", "Modulation" },
        { "lowcut", "Low cut" }, { "highcut", "High cut" }, { "width", "Width" } };
    for (auto& d : defs)
        addAndMakeVisible (knobs.add (new Knob (p.apvts, d.first, d.second)));

    auto* modeParam = p.apvts.getParameter ("mode");
    for (int i = 0; i < veb::kModes; ++i)
    {
        auto* b = modeButtons.add (new juce::TextButton (veb::getMode (i).name));
        b->setRadioGroupId (1);
        b->onClick = [this, i] { modeAtt->setValueAsCompleteGesture ((float) i); };
        addAndMakeVisible (b);
        b->setClickingTogglesState (true);
    }
    modeAtt = std::make_unique<juce::ParameterAttachment> (*modeParam, [this] (float v)
    {
        if (auto* b = modeButtons[juce::roundToInt (v)])
            b->setToggleState (true, juce::dontSendNotification);
        tail.repaint();
    });
    modeAtt->sendInitialUpdate();

    freeze.setName ("freeze");
    for (auto* b : { &freeze, &bypass })
    {
        b->setClickingTogglesState (true);
        addAndMakeVisible (b);
    }
    freezeAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (p.apvts, "freeze", freeze);
    bypassAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (p.apvts, "bypass", bypass);
    startTimerHz (30);
}

void Panel::timerCallback()
{
    const float level = juce::jmin (1.0f, processor.outputLevel.exchange (0.0f));
    tail.glow = juce::jmax (level, tail.glow * 0.88f);
    tail.repaint();
}

void Panel::paint (juce::Graphics& g)
{
    g.setGradientFill (juce::ColourGradient (plum, 0.0f, 0.0f, night, 0.0f, (float) baseH, false));
    g.fillAll();

    g.setColour (ivory);
    g.setFont (juce::Font (juce::FontOptions ("Georgia", 30.0f, juce::Font::italic)));
    g.drawText ("VebVerb", 26, 14, 200, 40, juce::Justification::centredLeft);

    g.setColour (edge);
    g.fillRect (26, 396, baseW - 52, 1);
}

void Panel::resized()
{
    int x = 190;
    for (auto* b : modeButtons)
    {
        b->setBounds (x, 20, 88, 28);
        x += 93;
    }
    bypass.setBounds (baseW - 26 - 74, 20, 74, 28);

    tail.setBounds (26, 66, baseW - 52, 176);

    // Fila principal: Decay grande en el centro
    const int main[] = { 0, 1, 2, 3, 4 };
    const int mainX[] = { 40, 205, 370, 562, 740 };
    for (int i : main)
    {
        const bool big = i == 2;
        knobs[i]->setBounds (mainX[i] + (big ? -5 : 5), big ? 250 : 270, big ? 190 : 135, big ? 142 : 116);
    }

    // Fila inferior: mezcla y tono
    const int w = (baseW - 52) / 6;
    for (int i = 5; i < knobs.size(); ++i)
        knobs[i]->setBounds (26 + (i - 5) * w, 410, w, 100);

    freeze.setBounds (baseW / 2 - 60, 516, 120, 30);
}
}

VebVerbEditor::VebVerbEditor (VebVerbProcessor& p) : AudioProcessorEditor (p), panel (p)
{
    setLookAndFeel (&look);
    addAndMakeVisible (panel);
    panel.setBounds (0, 0, baseW, baseH);
    setResizable (true, true);
    setResizeLimits (baseW * 3 / 4, baseH * 3 / 4, baseW * 2, baseH * 2);
    getConstrainer()->setFixedAspectRatio ((double) baseW / baseH);
    setSize (baseW, baseH);
}

VebVerbEditor::~VebVerbEditor() { setLookAndFeel (nullptr); }

void VebVerbEditor::resized()
{
    panel.setTransform (juce::AffineTransform::scale ((float) getWidth() / (float) baseW));
}
