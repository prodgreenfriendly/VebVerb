#include "PluginEditor.h"
#if VEBVERB_HAS_BACKGROUND
 #include "BinaryData.h"
#endif

namespace
{
constexpr int baseW = 1100, baseH = 700;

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
    g.setColour (night.darker (0.35f).withAlpha (0.78f));
    g.fillRoundedRectangle (r, 14.0f);

    const auto plot = r.reduced (18.0f, 12.0f).withTrimmedTop (20.0f);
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

   #if VEBVERB_HAS_BACKGROUND
    background = juce::ImageCache::getFromMemory (BinaryData::fondo_jpg, BinaryData::fondo_jpgSize);
   #endif

    // Tres filas de siete: espacio, tono y efectos
    const std::pair<const char*, const char*> defs[] = {
        { "predelay", "Pre-delay" }, { "size", "Size" }, { "decay", "Decay" }, { "diffusion", "Diffusion" },
        { "early", "Early" }, { "damping", "Damping" }, { "bassdecay", "Bass decay" },
        { "bassfreq", "Bass freq" }, { "lowcut", "Low cut" }, { "highcut", "High cut" }, { "tone", "Tone" },
        { "mod", "Modulation" }, { "modrate", "Mod rate" }, { "width", "Width" },
        { "shimmer", "Shimmer" }, { "drive", "Drive" }, { "duck", "Ducking" }, { "release", "Release" },
        { "gate", "Gate" }, { "mix", "Mix" } };
    for (auto& d : defs)
        addAndMakeVisible (knobs.add (new Knob (p.apvts, d.first, d.second)));

    for (auto* b : { &previous, &preset, &next, &save, &load })
        addAndMakeVisible (b);
    previous.onClick = [this] { processor.stepPreset (-1); };
    next.onClick = [this] { processor.stepPreset (1); };
    preset.onClick = [this] { showPresetMenu(); };
    save.onClick = [this] { choosePreset (true); };
    load.onClick = [this] { choosePreset (false); };
    preset.setButtonText (p.presetName());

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
    preset.setButtonText (processor.presetName());
}

void Panel::showPresetMenu()
{
    juce::PopupMenu menu;
    const auto names = processor.factoryNames();
    const auto files = processor.userPresets();
    menu.addSectionHeader ("Fabrica");
    for (int i = 0; i < names.size(); ++i)
        menu.addItem (i + 1, names[i]);
    if (! files.isEmpty())
    {
        menu.addSectionHeader ("Mis presets");
        for (int i = 0; i < files.size(); ++i)
            menu.addItem (1000 + i, files[i].getFileNameWithoutExtension());
    }
    juce::Component::SafePointer<Panel> safe (this);
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (preset).withParentComponent (getParentComponent()),
                        [safe, files] (int result)
    {
        if (safe == nullptr || result == 0) return;
        if (result >= 1000) safe->processor.loadPreset (files[result - 1000]);
        else safe->processor.loadFactory (result - 1);
    });
}

void Panel::choosePreset (bool saving)
{
    const auto folder = VebVerbProcessor::presetFolder();
    folder.createDirectory();
    chooser = std::make_unique<juce::FileChooser> (saving ? "Guardar preset" : "Cargar preset", folder, "*.vebpreset");
    const int chooserFlags = juce::FileBrowserComponent::canSelectFiles
                    | (saving ? juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting
                              : juce::FileBrowserComponent::openMode);
    juce::Component::SafePointer<Panel> safe (this);
    chooser->launchAsync (chooserFlags, [safe, saving] (const juce::FileChooser& fc)
    {
        const auto file = fc.getResult();
        if (safe == nullptr || file == juce::File()) return;
        const bool ok = saving ? safe->processor.savePreset (file.withFileExtension ("vebpreset"))
                               : safe->processor.loadPreset (file);
        if (! ok)
            juce::AlertWindow::showAsync (juce::MessageBoxOptions()
                .withTitle ("VebVerb")
                .withMessage (saving ? "No se pudo guardar el preset." : "Ese archivo no es un preset de VebVerb.")
                .withButton ("OK")
                .withAssociatedComponent (safe.getComponent()), nullptr);
    });
}

void Panel::paint (juce::Graphics& g)
{
    g.setGradientFill (juce::ColourGradient (plum, 0.0f, 0.0f, night, 0.0f, (float) baseH, false));
    g.fillAll();
    if (background.isValid())
        g.drawImage (background, getLocalBounds().toFloat());

    g.setColour (ivory);
    g.setFont (juce::Font (juce::FontOptions ("Georgia", 34.0f, juce::Font::italic)));
    g.drawText ("VebVerb", 18, 10, 180, 40, juce::Justification::centredLeft);

    const char* titles[] = { "Espacio", "Tono", "Efectos y mezcla" };
    g.setFont (font (12.0f, true));
    for (int row = 0; row < 3; ++row)
    {
        const juce::Rectangle<int> r (16, 262 + row * 144, 686, 138);
        g.setColour (night.withAlpha (0.76f));
        g.fillRoundedRectangle (r.toFloat(), 14.0f);
        g.setColour (brass);
        g.drawText (titles[row], r.reduced (14, 7).removeFromTop (14), juce::Justification::left);
    }
}

void Panel::resized()
{
    previous.setBounds (206, 16, 30, 30);
    preset.setBounds (240, 16, 230, 30);
    next.setBounds (474, 16, 30, 30);
    save.setBounds (514, 16, 90, 30);
    load.setBounds (610, 16, 90, 30);
    bypass.setBounds (baseW - 100, 16, 84, 30);

    int x = 16;
    for (auto* b : modeButtons)
    {
        b->setBounds (x, 58, 111, 28);
        x += 115;
    }
    tail.setBounds (16, 96, 686, 156);

    for (int i = 0; i < knobs.size(); ++i)
        knobs[i]->setBounds (16 + (i % 7) * 98, 283 + (i / 7) * 144, 98, 112);
    freeze.setBounds (16 + 6 * 98 + 6, 283 + 2 * 144 + 42, 86, 34);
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
