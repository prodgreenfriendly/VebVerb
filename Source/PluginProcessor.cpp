#include "PluginProcessor.h"
#include "PluginEditor.h"

VebVerbProcessor::VebVerbProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "VebVerb", createLayout())
{
}

juce::AudioProcessorValueTreeState::ParameterLayout VebVerbProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;

    StringArray modes;
    for (int i = 0; i < veb::kModes; ++i)
        modes.add (veb::getMode (i).name);
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "mode", 1 }, "Mode", modes, 2));

    const auto add = [&layout] (const char* id, const char* name, float lo, float hi, float centre,
                                float def, std::function<String (float)> text, std::function<float (const String&)> parse)
    {
        NormalisableRange<float> range (lo, hi);
        if (centre > lo) range.setSkewForCentre (centre);
        layout.add (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, range, def,
            AudioParameterFloatAttributes()
                .withStringFromValueFunction ([text] (float v, int) { return text (v); })
                .withValueFromStringFunction (parse)));
    };

    const auto number = [] (const String& s) { return s.getFloatValue(); };
    const auto percent = [] (float v) { return String (roundToInt (v * 100.0f)) + " %"; };
    const auto fromPercent = [] (const String& s) { return s.getFloatValue() / 100.0f; };
    const auto hertz = [] (float v) { return v < 1000.0f ? String (roundToInt (v)) + " Hz" : String (v / 1000.0f, 1) + " kHz"; };
    const auto fromHertz = [] (const String& s) { return s.getFloatValue() * (s.containsIgnoreCase ("k") ? 1000.0f : 1.0f); };

    add ("mix",       "Mix",        0.0f, 1.0f,  0.0f, 0.3f,  percent, fromPercent);
    add ("predelay",  "Pre-delay",  0.0f, 250.0f, 60.0f, 20.0f, [] (float v) { return String (roundToInt (v)) + " ms"; }, number);
    add ("decay",     "Decay",      0.1f, 30.0f, 3.0f, 2.4f,  [] (float v) { return String (v, v < 10.0f ? 2 : 1) + " s"; }, number);
    add ("size",      "Size",       0.0f, 1.0f,  0.0f, 0.6f,  percent, fromPercent);
    add ("damping",   "Damping",    0.0f, 1.0f,  0.0f, 0.45f, percent, fromPercent);
    add ("diffusion", "Diffusion",  0.0f, 1.0f,  0.0f, 0.8f,  percent, fromPercent);
    add ("mod",       "Modulation", 0.0f, 1.0f,  0.0f, 0.25f, percent, fromPercent);
    add ("early",     "Early",      0.0f, 1.0f,  0.0f, 0.5f,  percent, fromPercent);
    add ("lowcut",    "Low cut",    20.0f, 1000.0f, 150.0f, 80.0f, hertz, fromHertz);
    add ("highcut",   "High cut",   1000.0f, 20000.0f, 6000.0f, 12000.0f, hertz, fromHertz);
    add ("width",     "Width",      0.0f, 1.5f,  0.0f, 1.0f,  percent, fromPercent);

    const auto millis = [] (float v) { return String (roundToInt (v)) + " ms"; };
    add ("bassdecay", "Bass decay", 0.25f, 2.0f, 1.0f, 1.0f, [] (float v) { return String (v, 2) + " x"; }, number);
    add ("bassfreq",  "Bass freq",  60.0f, 1000.0f, 250.0f, 250.0f, hertz, fromHertz);
    add ("modrate",   "Mod rate",   0.1f, 4.0f, 1.0f, 1.0f, [] (float v) { return String (v, 2) + " x"; }, number);
    add ("tone",      "Tone",       -1.0f, 1.0f, -1.0f, 0.0f, percent, fromPercent);
    add ("shimmer",   "Shimmer",    0.0f, 1.0f, 0.0f, 0.0f, percent, fromPercent);
    add ("drive",     "Drive",      0.0f, 1.0f, 0.0f, 0.0f, percent, fromPercent);
    add ("duck",      "Ducking",    0.0f, 1.0f, 0.0f, 0.0f, percent, fromPercent);
    add ("release",   "Release",    30.0f, 1000.0f, 250.0f, 250.0f, millis, number);
    add ("gate",      "Gate",       0.0f, 1000.0f, 250.0f, 0.0f,
         [] (float v) { return v > 1.0f ? String (roundToInt (v)) + " ms" : String ("Off"); }, number);

    layout.add (std::make_unique<AudioParameterBool> (ParameterID { "freeze", 1 }, "Freeze", false));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { "bypass", 1 }, "Bypass", false));
    return layout;
}

veb::Params VebVerbProcessor::readParams() const
{
    const auto v = [this] (const char* id) { return apvts.getRawParameterValue (id)->load(); };
    veb::Params p;
    p.mode = juce::roundToInt (v ("mode"));
    p.mix = v ("mix");            p.preDelayMs = v ("predelay");  p.decay = v ("decay");
    p.size = v ("size");          p.damping = v ("damping");      p.diffusion = v ("diffusion");
    p.mod = v ("mod");            p.early = v ("early");          p.lowCut = v ("lowcut");
    p.highCut = v ("highcut");    p.width = v ("width");
    p.bassDecay = v ("bassdecay");  p.bassFreq = v ("bassfreq");  p.modRate = v ("modrate");
    p.tone = v ("tone");            p.shimmer = v ("shimmer");    p.drive = v ("drive");
    p.duck = v ("duck");            p.release = v ("release");    p.gate = v ("gate");
    p.freeze = v ("freeze") > 0.5f;
    p.bypass = v ("bypass") > 0.5f;
    return p;
}

void VebVerbProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    engine.prepare (sampleRate, samplesPerBlock);
}

bool VebVerbProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in = layouts.getMainInputChannelSet();
    const auto out = layouts.getMainOutputChannelSet();
    if (out == juce::AudioChannelSet::stereo())
        return in == juce::AudioChannelSet::stereo() || in == juce::AudioChannelSet::mono();
    return out == juce::AudioChannelSet::mono() && in == out;
}

void VebVerbProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    if (n == 0 || buffer.getNumChannels() == 0)
        return;

    const bool stereo = getTotalNumOutputChannels() > 1 && buffer.getNumChannels() > 1;
    if (stereo && getTotalNumInputChannels() == 1)
        buffer.copyFrom (1, 0, buffer, 0, 0, n);

    // Un NaN o infinito de entrada envenenaria la realimentacion
    for (int c = 0; c < buffer.getNumChannels(); ++c)
    {
        auto* d = buffer.getWritePointer (c);
        for (int i = 0; i < n; ++i)
            if (! std::isfinite (d[i])) d[i] = 0.0f;
    }

    engine.process (buffer.getWritePointer (0), stereo ? buffer.getWritePointer (1) : nullptr, n, readParams());
    outputLevel.store (buffer.getMagnitude (0, n));
}

double VebVerbProcessor::getTailLengthSeconds() const
{
    const auto p = readParams();
    return p.freeze ? 60.0 : (double) p.decay + p.preDelayMs * 0.001;
}

juce::AudioProcessorParameter* VebVerbProcessor::getBypassParameter() const
{
    return apvts.getParameter ("bypass");
}

void VebVerbProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void VebVerbProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

namespace
{
struct Setting { const char* id; float value; };
struct Factory { const char* name; std::vector<Setting> settings; };

// Cada preset parte de los valores iniciales y cambia solo lo indicado
const std::vector<Factory>& factory()
{
    static const std::vector<Factory> list = {
        { "Default", {} },
        { "Voz Plate", { { "mode", 4 }, { "decay", 1.8f }, { "predelay", 35 }, { "lowcut", 180 }, { "mix", 0.25f }, { "duck", 0.3f } } },
        { "Voz Hall Oscuro", { { "decay", 3.2f }, { "damping", 0.7f }, { "tone", -0.4f }, { "predelay", 45 }, { "duck", 0.4f } } },
        { "Snare Gated", { { "mode", 1 }, { "decay", 4 }, { "gate", 220 }, { "predelay", 5 }, { "diffusion", 1 }, { "mix", 0.4f } } },
        { "Drum Room", { { "mode", 0 }, { "decay", 0.7f }, { "size", 0.4f }, { "drive", 0.2f }, { "early", 0.8f }, { "mix", 0.22f } } },
        { "Lean Cloud", { { "mode", 3 }, { "decay", 7 }, { "shimmer", 0.45f }, { "mod", 0.6f }, { "modrate", 0.6f }, { "damping", 0.6f }, { "mix", 0.4f } } },
        { "Purple Wash", { { "decay", 9 }, { "size", 0.85f }, { "bassdecay", 0.6f }, { "mod", 0.8f }, { "tone", -0.3f }, { "duck", 0.5f }, { "mix", 0.45f } } },
        { "808 Ambience", { { "mode", 5 }, { "decay", 0.9f }, { "lowcut", 350 }, { "bassdecay", 0.4f }, { "mix", 0.18f } } },
        { "Catedral Infinita", { { "mode", 3 }, { "decay", 18 }, { "size", 1 }, { "predelay", 60 }, { "highcut", 8000 } } },
        { "Envio 100% Wet", { { "mix", 1 }, { "decay", 2 }, { "lowcut", 200 } } }
    };
    return list;
}
}

juce::File VebVerbProcessor::presetFolder()
{
    return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("VebVerb").getChildFile ("Presets");
}

juce::StringArray VebVerbProcessor::factoryNames() const
{
    juce::StringArray names;
    for (auto& f : factory()) names.add (f.name);
    return names;
}

juce::Array<juce::File> VebVerbProcessor::userPresets() const
{
    auto files = presetFolder().findChildFiles (juce::File::findFiles, false, "*.vebpreset");
    files.sort();
    return files;
}

void VebVerbProcessor::setValue (const char* id, float value)
{
    if (auto* p = apvts.getParameter (id))
        p->setValueNotifyingHost (p->convertTo0to1 (value));
}

void VebVerbProcessor::resetToDefaults()
{
    for (auto* p : getParameters())
        p->setValueNotifyingHost (p->getDefaultValue());
}

void VebVerbProcessor::loadFactory (int index)
{
    if (! juce::isPositiveAndBelow (index, (int) factory().size())) return;
    const auto& f = factory()[(size_t) index];
    resetToDefaults();
    for (auto& s : f.settings) setValue (s.id, s.value);
    apvts.state.setProperty ("preset", juce::String (f.name), nullptr);
}

bool VebVerbProcessor::savePreset (const juce::File& file)
{
    apvts.state.setProperty ("preset", file.getFileNameWithoutExtension(), nullptr);
    auto xml = apvts.copyState().createXml();
    return xml != nullptr && file.getParentDirectory().createDirectory().wasOk() && xml->writeTo (file);
}

bool VebVerbProcessor::loadPreset (const juce::File& file)
{
    const auto xml = juce::parseXML (file);
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType()))
        return false;                       // no es un preset de VebVerb
    resetToDefaults();
    for (auto* e : xml->getChildWithTagNameIterator ("PARAM"))
    {
        const auto id = e->getStringAttribute ("id");
        const auto value = (float) e->getDoubleAttribute ("value");
        if (id != "bypass" && std::isfinite (value))
            setValue (id.toRawUTF8(), value);
    }
    apvts.state.setProperty ("preset", file.getFileNameWithoutExtension(), nullptr);
    return true;
}

void VebVerbProcessor::stepPreset (int direction)
{
    const auto names = factoryNames();
    const auto files = userPresets();
    const int total = names.size() + files.size();
    int current = names.indexOf (presetName());
    for (int i = 0; current < 0 && i < files.size(); ++i)
        if (files[i].getFileNameWithoutExtension() == presetName())
            current = names.size() + i;
    const int next = (juce::jmax (0, current) + direction + total) % total;
    if (next < names.size()) loadFactory (next);
    else loadPreset (files[next - names.size()]);
}

juce::AudioProcessorEditor* VebVerbProcessor::createEditor() { return new VebVerbEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new VebVerbProcessor(); }
