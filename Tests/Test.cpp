// Pruebas sin interfaz de audio: estabilidad, cola, freeze y guardado de estado
#include "PluginProcessor.h"
#include <iostream>

static int failures = 0;
static void check (bool ok, const juce::String& what)
{
    if (! ok) { ++failures; std::cout << "FALLO: " << what << std::endl; }
}

static void set (VebVerbProcessor& p, const char* id, float value)
{
    auto* param = p.apvts.getParameter (id);
    param->setValueNotifyingHost (param->convertTo0to1 (value));
}

static float run (VebVerbProcessor& p, double sr, double seconds, bool impulse)
{
    juce::MidiBuffer midi;
    juce::AudioBuffer<float> b (2, 512);
    double energy = 0.0;
    const int blocks = (int) (seconds * sr / 512);
    for (int n = 0; n < blocks; ++n)
    {
        b.clear();
        if (impulse && n == 0) { b.setSample (0, 0, 1.0f); b.setSample (1, 0, 1.0f); }
        p.processBlock (b, midi);
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < 512; ++i)
            {
                const float v = b.getSample (c, i);
                check (std::isfinite (v) && std::abs (v) < 4.0f, "muestra invalida");
                if (failures > 20) std::exit (1);
                energy += (double) v * v;
            }
    }
    return (float) (energy / juce::jmax (1, blocks));
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;

    for (double sr : { 44100.0, 48000.0, 96000.0, 192000.0 })
        for (int mode = 0; mode < veb::kModes; ++mode)
        {
            VebVerbProcessor p;
            set (p, "mode", (float) mode);
            set (p, "mix", 1.0f);
            set (p, "decay", 2.0f);
            p.prepareToPlay (sr, 512);
            const float head = run (p, sr, 0.5, true);
            run (p, sr, 3.0, false);
            const float tail = run (p, sr, 0.5, false);
            check (head > 1.0e-6f, "sin cola en modo " + juce::String (mode));
            check (tail < head * 0.001f, "la cola no decae en modo " + juce::String (mode));
        }

    VebVerbProcessor p;
    set (p, "mix", 1.0f);
    set (p, "decay", 30.0f);
    set (p, "mod", 1.0f);
    p.prepareToPlay (48000.0, 512);
    run (p, 48000.0, 1.0, true);
    set (p, "freeze", 1.0f);
    run (p, 48000.0, 1.0, false);
    const float a = run (p, 48000.0, 1.0, false);
    run (p, 48000.0, 20.0, false);
    const float b = run (p, 48000.0, 1.0, false);
    check (b > a * 0.5f && b < a * 2.0f, "freeze no mantiene la energia");

    juce::MemoryBlock state;
    set (p, "size", 0.9f);
    p.getStateInformation (state);
    VebVerbProcessor q;
    q.setStateInformation (state.getData(), (int) state.getSize());
    check (std::abs (q.readParams().size - 0.9f) < 0.001f && q.readParams().freeze, "estado no restaurado");

    // Presets de fabrica: deben sonar sin valores invalidos
    VebVerbProcessor f;
    f.prepareToPlay (48000.0, 512);
    for (int i = 0; i < f.factoryNames().size(); ++i)
    {
        f.loadFactory (i);
        f.reset();
        check (run (f, 48000.0, 1.0, true) > 0.0f, "preset sin sonido " + juce::String (i));
    }

    // Guardar y cargar un archivo
    const auto file = juce::File::createTempFile (".vebpreset");
    f.loadFactory (5);
    check (f.savePreset (file), "no se guarda el preset");
    f.loadFactory (0);
    check (f.loadPreset (file) && std::abs (f.readParams().shimmer - 0.45f) < 0.001f, "preset no restaurado");
    file.replaceWithText ("esto no es un preset");
    check (! f.loadPreset (file), "acepta un archivo invalido");
    file.deleteFile();

    // Peor caso: todo al maximo durante un minuto
    f.loadFactory (0);
    for (auto id : { "shimmer", "drive", "mod" }) set (f, id, 1.0f);
    set (f, "decay", 30.0f);
    set (f, "bassdecay", 2.0f);
    set (f, "mix", 1.0f);
    f.reset();
    run (f, 48000.0, 60.0, true);

    if (argc > 1)
    {
        VebVerbProcessor v;
        std::unique_ptr<juce::AudioProcessorEditor> e (v.createEditor());
        juce::File out (argv[1]);
        out.deleteFile();
        juce::FileOutputStream stream (out);
        juce::PNGImageFormat().writeImageToStream (e->createComponentSnapshot (e->getLocalBounds()), stream);
    }

    std::cout << (failures == 0 ? "TODO OK" : "HAY FALLOS") << std::endl;
    return failures == 0 ? 0 : 1;
}
