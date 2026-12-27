#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <iostream>

static int failures = 0;
static void check(bool ok, const juce::String& what) {
    std::cout << (ok ? "  OK    " : "  FALLO ") << what << std::endl;
    if (! ok) ++failures;
}

int main(int argc, char** argv) {
    juce::ScopedJuceInitialiser_GUI gui;
    for (double sr : {44100.0, 48000.0, 96000.0, 192000.0}) {
        for (bool mb : {false, true}) {
            felino::Engine e; felino::Settings s; s.output = 12; s.comp = 80; s.multiband = mb; s.ceiling = -1;
            e.prepare(sr, s);
            juce::Random rng(1);
            std::vector<float> l(512), r(512);
            float sample = 0, tp = 0; bool finite = true;
            for (int b = 0; b < 300; ++b) {
                for (int i = 0; i < 512; ++i) {
                    const float t = (float) (b * 512 + i);
                    l[(size_t) i] = 0.6f * (rng.nextFloat() * 2 - 1) + 0.8f * std::sin(t * 1.5707963f + 0.785f);
                    r[(size_t) i] = 0.9f * std::sin(t * 0.01f);
                }
                e.process(l.data(), r.data(), 512);
                for (float v : l) { sample = std::max(sample, std::abs(v)); finite &= std::isfinite(v); }
                tp = std::max(tp, e.meters.truePeak.exchange(0));
            }
            const float sdb = juce::Decibels::gainToDecibels(sample), tdb = juce::Decibels::gainToDecibels(tp);
            check(finite && sdb <= -0.99f && tdb <= -0.7f, juce::String(sr, 0) + (mb ? " multibanda" : " banda ancha")
                  + ": pico " + juce::String(sdb, 2) + " dB, true peak " + juce::String(tdb, 2) + " dB (techo -1)");
        }
        felino::Engine e; felino::Settings s; s.bypass = true; e.prepare(sr, s);
        std::vector<double> l(4096, 0.0), r(4096, 0.0); l[10] = r[10] = 0.5;
        e.process(l.data(), r.data(), 4096);
        check(std::abs(l[(size_t) (10 + e.latency())] - 0.5) < 1e-9, "bypass con latencia exacta: " + juce::String(e.latency()));
        s.bypass = false; s.comp = 0; s.bright = 50; s.width = 50; s.highCut = 22000; s.ceiling = 0; e.prepare(sr, s);
        const float amp = juce::Decibels::decibelsToGain(-23.0f);
        std::vector<float> a(512), b(512);
        for (int k = 0, n = 0; k < (int) (sr * 6 / 512); ++k) {
            for (int i = 0; i < 512; ++i, ++n)
                a[(size_t) i] = b[(size_t) i] = amp * (float) std::sin(juce::MathConstants<double>::twoPi * 997 * n / sr);
            e.process(a.data(), b.data(), 512);
        }
        check(std::abs(e.meters.lufsI.load() + 23.0f) < 0.3f, "LUFS de referencia -23: " + juce::String(e.meters.lufsI.load(), 2));
    }

    FelinoProcessor p;
    p.setPlayConfigDetails(2, 2, 48000, 512);
    p.prepareToPlay(48000, 512);
    for (auto& f : felino::factory) {
        const bool ok = p.loadPreset(f.name) && std::abs(p.value("comp") - f.comp) < 0.05f
                        && std::abs(p.value("highCut") - f.highCut) < 1 && ! p.presetModified();
        if (! ok) check(false, f.name);
    }
    check(p.presetNames().size() >= 15, "15 presets de fabrica cargados");
    p.loadPreset("Rock Master"); p.setParam("output", -3);
    juce::MemoryBlock state; p.getStateInformation(state);
    FelinoProcessor q; q.setStateInformation(state.getData(), (int) state.getSize());
    check(q.presetName() == "Rock Master" && std::abs(q.value("output") + 3) < 0.05f, "guardar y recuperar estado");
    check(p.savePreset("prueba_felino"), "guardar preset de usuario");
    p.loadPreset("Pop Master");
    check(p.loadPreset("prueba_felino") && std::abs(p.value("comp") - 48) < 0.05f, "recuperar preset de usuario");
    FelinoProcessor::userFolder().getChildFile("prueba_felino.felino").deleteFile();

    // capturas de la interfaz con audio de ejemplo
    p.loadPreset("Music Master HD"); p.setParam("output", 0);
    juce::AudioBuffer<float> buffer(2, 4096); juce::MidiBuffer midi; juce::Random rng(2);
    std::unique_ptr<FelinoEditor> editor(static_cast<FelinoEditor*>(p.createEditor()));
    float smooth = 0;
    for (int i = 0; i < 4096; ++i) {
        const float n = rng.nextFloat() * 2 - 1; smooth += 0.08f * (n - smooth);
        for (int ch = 0; ch < 2; ++ch) buffer.setSample(ch, i, 0.8f * smooth + 0.08f * n + 0.25f * std::sin(i * 0.013f));
    }
    p.processBlock(buffer, midi);
    editor->panel.refresh();
    auto shot = [&](int w, const juce::String& file) {
        editor->setSize(w, juce::roundToInt(w / 1.5));
        const auto image = editor->createComponentSnapshot(editor->getLocalBounds());
        juce::File out(juce::File::getCurrentWorkingDirectory().getChildFile(file)); out.deleteFile();
        juce::FileOutputStream stream(out); juce::PNGImageFormat().writeImageToStream(image, stream);
    };
    if (argc > 1) { shot(1536, "captura_1536.png"); shot(760, "captura_760.png"); }
    std::cout << (failures == 0 ? "TODAS LAS PRUEBAS PASAN" : "HAY FALLOS") << std::endl;
    return failures == 0 ? 0 : 1;
}
