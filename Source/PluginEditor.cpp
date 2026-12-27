#include "PluginEditor.h"
#include <BinaryData.h>

namespace {
const char* ids[] = {"lowCut", "highCut", "comp", "bright", "width", "ceiling", "output"};
const float knobX[] = {161, 410, 649, 893, 1142, 1389};
const float pillX[] = {156, 406, 647, 897, 1141, 1388};
const char* matrix[] = {"Pop Master", "Rock Master", "Dance Master", "Hip Hop Master", "Latin Master",
                        "Vocal Master", "Classical Master", "Electronic Master", "Custom"};
const juce::Colour blue(0xff08a8ff), dark(0xff05080c);

juce::Rectangle<float> matrixRect(int i) {
    const float x[] = {870, 1018, 1165}, y[] = {781, 846, 910};
    return {x[i % 3], y[i / 3], i % 3 == 2 ? 124.0f : 129.0f, 55.0f};
}
juce::String db(float v) { return v <= -99.0f ? juce::String("--") : juce::String(v, 1); }

struct Invisible : juce::LookAndFeel_V4 {
    void drawButtonBackground(juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool) override {
        if (over || b.hasKeyboardFocus(false)) {
            g.setColour(blue.withAlpha(0.14f));
            g.fillRoundedRectangle(b.getLocalBounds().toFloat().reduced(3), 10);
        }
    }
    void drawButtonText(juce::Graphics&, juce::TextButton&, bool, bool) override {}
    void drawRotarySlider(juce::Graphics&, int, int, int, int, float, float, float, juce::Slider&) override {}
};
Invisible& invisible() { static Invisible l; return l; }
}

FelinoPanel::FelinoPanel(FelinoProcessor& p) : proc(p) {
    background = juce::ImageCache::getFromMemory(BinaryData::background_png, BinaryData::background_pngSize);
    face = juce::Typeface::createSystemTypefaceFor(BinaryData::RobotoCondensedBold_ttf,
                                                   BinaryData::RobotoCondensedBold_ttfSize);
    for (int i = 0; i < 7; ++i) {
        auto& k = knobs[i];
        k.setSliderStyle(juce::Slider::RotaryVerticalDrag);
        k.setTextBoxStyle(juce::Slider::NoTextBox, true, 0, 0);
        k.setLookAndFeel(&invisible());
        addAndMakeVisible(k);
        k.setBounds(i < 6 ? juce::Rectangle<int>((int) knobX[i] - 100, 470, 200, 200)
                          : juce::Rectangle<int>(375, 823, 134, 130));
        attachments[i] = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(proc.apvts, ids[i], k);
        auto* param = proc.apvts.getParameter(ids[i]);
        k.setDoubleClickReturnValue(true, param->convertFrom0to1(param->getDefaultValue()));
        k.setTitle(param->getName(64));
        k.onValueChange = [this] { repaint(); };
    }
    // clic derecho sobre COMPRESSOR: modo multibanda
    knobs[2].setPopupMenuEnabled(false);
    knobs[2].addMouseListener(this, false);

    const juce::Rectangle<int> areas[] = {{872, 95, 364, 84}, {1258, 92, 68, 84}, {1342, 92, 68, 84},
                                          {1424, 92, 72, 84}, {42, 795, 213, 146}, {1218, 260, 140, 116}};
    for (int i = 0; i < 6; ++i) hot[i].setBounds(areas[i]);
    for (int i = 0; i < 9; ++i) hot[6 + i].setBounds(matrixRect(i).toNearestInt());
    const char* titles[] = {"Presets", "Preset anterior", "Preset siguiente", "Guardar y restaurar",
                            "Encendido", "Cambiar medidor"};
    for (int i = 0; i < 15; ++i) {
        hot[i].setLookAndFeel(&invisible());
        hot[i].setTitle(i < 6 ? titles[i] : matrix[i - 6]);
        addAndMakeVisible(hot[i]);
    }
    hot[0].onClick = [this] {
        juce::PopupMenu m;
        const auto names = proc.presetNames();
        for (int i = 0; i < names.size(); ++i) m.addItem(i + 1, names[i], true, names[i] == proc.presetName());
        juce::Component::SafePointer<FelinoPanel> safe(this);
        m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(hot[0]).withParentComponent(getParentComponent()),
                        [safe, names](int r) { if (safe != nullptr && r > 0) safe->choose(names[r - 1]); });
    };
    hot[1].onClick = [this] { step(-1); };
    hot[2].onClick = [this] { step(1); };
    hot[3].onClick = [this] { menu(); };
    hot[4].onClick = [this] { proc.setParam("bypass", proc.value("bypass") > 0.5f ? 0.0f : 1.0f); repaint(); };
    hot[5].onClick = [this] { meterMode = (meterMode + 1) % 6; repaint(); };
    for (int i = 0; i < 8; ++i) hot[6 + i].onClick = [this, i] { choose(matrix[i]); };
    // "Custom": recupera el último preset guardado por el usuario
    hot[14].onClick = [this] {
        const auto last = proc.apvts.state.getProperty("custom", "").toString();
        if (last.isNotEmpty() && proc.loadPreset(last)) { repaint(); return; }
        const auto names = proc.presetNames();
        if (names.size() > (int) felino::factory.size()) choose(names[names.size() - 1]);
        else saveDialog();
    };
    setSize(1536, 1024);
    startTimerHz(30);
}

void FelinoPanel::choose(const juce::String& name) { proc.loadPreset(name); repaint(); }
void FelinoPanel::step(int d) {
    const auto n = proc.presetNames();
    choose(n[(std::max(0, n.indexOf(proc.presetName())) + d + n.size()) % n.size()]);
}
void FelinoPanel::menu() {
    juce::PopupMenu m;
    m.addItem(1, juce::String::fromUTF8("Guardar preset…"));
    m.addItem(2, "Restaurar valores originales");
    m.addItem(3, "Reiniciar medidor de loudness");
    m.addItem(4, "Compresor multibanda", true, proc.value("multiband") > 0.5f);
    juce::Component::SafePointer<FelinoPanel> safe(this);
    m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(hot[3]).withParentComponent(getParentComponent()),
                    [safe](int r) {
        if (safe == nullptr) return;
        if (r == 1) safe->saveDialog();
        if (r == 2) { safe->choose("Music Master HD"); safe->proc.setParam("output", 0);
                      safe->proc.setParam("multiband", 0); safe->proc.setParam("bypass", 0); }
        if (r == 3) safe->proc.engine.meters.resetRequest = true;
        if (r == 4) safe->proc.setParam("multiband", safe->proc.value("multiband") > 0.5f ? 0.0f : 1.0f);
    });
}
void FelinoPanel::saveDialog() {
    dialog = std::make_unique<juce::AlertWindow>("Guardar preset", "Nombre del preset:", juce::MessageBoxIconType::NoIcon);
    dialog->addTextEditor("name", "Mi preset");
    dialog->addButton("Guardar", 1, juce::KeyPress(juce::KeyPress::returnKey));
    dialog->addButton("Cancelar", 0, juce::KeyPress(juce::KeyPress::escapeKey));
    getParentComponent()->addAndMakeVisible(*dialog);
    dialog->centreWithSize(dialog->getWidth(), dialog->getHeight());
    juce::Component::SafePointer<FelinoPanel> safe(this);
    dialog->enterModalState(true, juce::ModalCallbackFunction::create([safe](int r) {
        if (safe == nullptr || safe->dialog == nullptr) return;
        const auto name = safe->dialog->getTextEditorContents("name");
        safe->dialog->setVisible(false);
        if (r == 1 && ! safe->proc.savePreset(name))
            juce::NativeMessageBox::showAsync(juce::MessageBoxOptions()
                .withTitle("MASTERING FELINO")
                .withMessage(juce::String::fromUTF8("No se pudo guardar. Usa un nombre distinto de los de fábrica."))
                .withButton("OK"), nullptr);
        safe->repaint();
    }), false);
}

void FelinoPanel::refresh() {
    auto& m = proc.engine.meters;
    const float l = juce::Decibels::gainToDecibels(m.peakL.exchange(0), -100.0f);
    const float r = juce::Decibels::gainToDecibels(m.peakR.exchange(0), -100.0f);
    const float tp = juce::Decibels::gainToDecibels(m.truePeak.exchange(0), -100.0f);
    levelL = std::max(l, levelL - 1.2f); levelR = std::max(r, levelR - 1.2f);
    if (std::max(l, r) >= peak || ++hold > 45) { peak = std::max(l, r); truePeak = tp; hold = 0; }
    {
        const auto scope = proc.fifo.read(proc.fifo.getNumReady());
        const int fresh = scope.blockSize1 + scope.blockSize2;
        const int keep = std::max(0, 2048 - fresh);
        std::move(history.end() - keep, history.end(), history.begin());
        int skip = std::max(0, fresh - 2048), pos = keep;
        scope.forEach([&](int i) { if (skip > 0) --skip; else history[(size_t) pos++] = proc.fifoData[(size_t) i]; });
        if (fresh == 0) history.fill(0);
    }
    spectrum.fill(0);
    for (int i = 0; i < 2048; ++i)
        spectrum[(size_t) i] = history[(size_t) i] * (0.5f - 0.5f * std::cos(juce::MathConstants<float>::twoPi * (float) i / 2047.0f));
    fft.performFrequencyOnlyForwardTransform(spectrum.data());
    const double sr = proc.getSampleRate() > 0 ? proc.getSampleRate() : 48000.0;
    for (int b = 0; b < 30; ++b) {
        auto bin = [sr](int k) { return juce::jlimit(1, 1023, (int) (30.0 * std::pow(600.0, k / 30.0) * 2048.0 / sr)); };
        float mag = 0;
        for (int i = bin(b); i <= std::max(bin(b), bin(b + 1) - 1); ++i) mag = std::max(mag, spectrum[(size_t) i]);
        const float norm = juce::jlimit(0.0f, 1.0f, (juce::Decibels::gainToDecibels(mag / 512.0f) + 72.0f) / 66.0f);
        bars[(size_t) b] = std::max(norm, bars[(size_t) b] - 0.04f);
    }
    repaint();
}

void FelinoPanel::text(juce::Graphics& g, const juce::String& s, juce::Rectangle<float> r, float size, juce::Colour c) {
    g.setColour(c);
    g.setFont(juce::Font(juce::FontOptions(face).withHeight(size)));
    g.drawFittedText(s, r.toNearestInt(), juce::Justification::centred, 1, 0.7f);
}
void FelinoPanel::arc(juce::Graphics& g, juce::Point<float> c, float radius, float w, float pos) {
    const float a = juce::degreesToRadians(139.0f);
    if (pos <= 0.001f) return;
    juce::Path p;
    p.addCentredArc(c.x, c.y, radius, radius, 0, -a, -a + 2 * a * pos, true);
    g.setColour(blue.withAlpha(0.25f)); g.strokePath(p, juce::PathStrokeType(w + 7));
    g.setColour(blue);                  g.strokePath(p, juce::PathStrokeType(w));
    g.setColour(juce::Colour(0xff7fe0ff)); g.strokePath(p, juce::PathStrokeType(w * 0.25f));
}

void FelinoPanel::paint(juce::Graphics& g) {
    g.drawImageAt(background, 0, 0);
    const bool off = proc.value("bypass") > 0.5f;

    // perillas y valores
    for (int i = 0; i < 7; ++i) {
        const float pos = (float) knobs[i].valueToProportionOfLength(knobs[i].getValue());
        const juce::Point<float> c = i < 6 ? juce::Point<float>(knobX[i], 570) : juce::Point<float>(442, 890);
        if (i == 6) {
            juce::Path track; const float a = juce::degreesToRadians(139.0f);
            track.addCentredArc(c.x, c.y, 56, 56, 0, -a, a, true);
            g.setColour(juce::Colour(0xff171b20)); g.strokePath(track, juce::PathStrokeType(12));
        }
        arc(g, c, i < 6 ? 87.0f : 56.0f, i < 6 ? 16.0f : 10.0f, pos);
        const float ang = juce::degreesToRadians(-139.0f + 278.0f * pos);
        const float r0 = i < 6 ? 36.0f : 22.0f, r1 = i < 6 ? 58.0f : 37.0f;
        const juce::Line<float> pointer(c.getPointOnCircumference(r0, ang), c.getPointOnCircumference(r1, ang));
        g.setColour(juce::Colour(0xcc101418)); g.drawLine(pointer, 7);
        g.setColour(juce::Colours::white);     g.drawLine(pointer, 3);

        const double v = knobs[i].getValue();
        const juce::String s = i == 0 ? juce::String(juce::roundToInt(v)) + " Hz"
                             : i == 1 ? juce::String(v / 1000.0, 1) + " kHz"
                             : i < 5 ? juce::String(juce::roundToInt(v)) + " %"
                                     : juce::String(v, 1) + " dB";
        const auto pill = i < 6 ? juce::Rectangle<float>(pillX[i] - 76, 680, 152, 38)
                                : juce::Rectangle<float>(385, 956, 120, 30);
        g.setColour(juce::Colours::black); g.fillRoundedRectangle(pill, 12);
        text(g, s, pill, i < 6 ? 38.0f : 28.0f);
    }
    if (proc.value("multiband") > 0.5f) text(g, "MB", {720, 475, 40, 22}, 20, blue);

    // analizador
    g.setColour(dark); g.fillRoundedRectangle(46, 250, 605, 132, 8);
    for (int b = 0; b < 30; ++b) {
        const int lit = juce::jlimit(1, 14, juce::roundToInt(bars[(size_t) b] * 14));
        for (int s = 0; s < lit; ++s) {
            g.setColour(blue.withMultipliedBrightness(0.6f + 0.4f * (float) s / 13.0f));
            g.fillRect(55.0f + (float) b * 19.75f, 370.0f - (float) s * 8.4f, 17.0f, 6.0f);
        }
    }

    // medidores L / R
    for (int ch = 0; ch < 2; ++ch) {
        const float x = ch == 0 ? 1145.0f : 1389.0f, level = ch == 0 ? levelL : levelR;
        g.setColour(dark); g.fillRect(x, 254.0f, 46.0f, 126.0f);
        for (int s = 0; s < 14; ++s) {
            const auto c = s < 7 ? juce::Colour(0xff12e03a) : s < 12 ? juce::Colour(0xffd8ee18) : juce::Colour(0xffff8c10);
            g.setColour(level > -42.0f + 3.0f * (float) s ? c : juce::Colour(0xff24282d));
            for (int k = 0; k < 2; ++k) g.fillRect(x + 1 + (float) k * 24, 372.0f - (float) s * 8.7f, 20.0f, 6.5f);
        }
    }
    auto& m = proc.engine.meters;
    const char* labels[] = {"PEAK", "RMS", "LUFS M", "LUFS S", "LUFS I", "TRUE PEAK"};
    const juce::String readings[] = {db(peak) + " dB", db(juce::Decibels::gainToDecibels(m.rms.load(), -100.0f)) + " dB",
                                     db(m.lufsM), db(m.lufsS), db(m.lufsI), db(truePeak) + " dB"};
    g.setColour(juce::Colour(0xff0b1c2e)); g.fillRect(1224, 266, 128, 100);
    text(g, labels[meterMode], {1224, 274, 128, 36}, 28);
    text(g, readings[meterMode], {1224, 314, 128, 42}, 34, juce::Colour(0xffbfe6ff));

    // selector de preset
    const bool modified = proc.presetModified();
    g.setColour(juce::Colour(0xfff0f3f7));
    g.setFont(juce::Font(juce::FontOptions(face).withHeight(37)));
    g.drawFittedText(proc.presetName() + (modified ? " *" : ""), 896, 108, 290, 54,
                     juce::Justification::centredLeft, 1, 0.7f);

    // matriz: solo se ilumina la categoría activa
    const auto name = proc.presetName();
    int lit = name == "Music Master HD" ? 0 : -1;
    for (int i = 0; i < 8; ++i) if (name == matrix[i]) lit = i;
    if (modified || proc.presetNames().indexOf(name) >= (int) felino::factory.size()) lit = 8;
    if (lit >= 0) {
        const auto r = matrixRect(lit).reduced(3);
        g.setColour(blue.withAlpha(0.22f)); g.drawRoundedRectangle(r.expanded(3), 12, 8);
        g.setColour(blue.withAlpha(0.16f)); g.fillRoundedRectangle(r, 9);
        g.setColour(juce::Colour(0xff35b8ff)); g.drawRoundedRectangle(r, 9, 4);
    }

    // medidor de salida
    g.setColour(dark); g.fillRect(546, 836, 270, 90);
    for (int s = 0; s < 11; ++s) {
        const auto c = s < 5 ? juce::Colour(0xff18dc28) : s < 8 ? juce::Colour(0xffe4ee18) : juce::Colour(0xffffa012);
        g.setColour(std::max(levelL, levelR) > -33.0f + 3.0f * (float) s ? c : juce::Colour(0xff282a2e));
        g.fillRect(555.0f + (float) s * 23.5f, 845.0f, 17.0f, 70.0f);
    }

    if (off) {   // apagado: se oscurece el botón
        g.setColour(juce::Colours::black.withAlpha(0.6f)); g.fillRoundedRectangle(52, 803, 194, 132, 24);
        text(g, "BYPASS", {52, 850, 194, 44}, 40, juce::Colour(0xff9aa0a8));
    }
}

FelinoEditor::FelinoEditor(FelinoProcessor& p) : AudioProcessorEditor(p), panel(p) {
    addAndMakeVisible(panel);
    setResizable(true, true);
    setResizeLimits(760, 507, 1536, 1024);
    getConstrainer()->setFixedAspectRatio(1.5);
    const int w = juce::jlimit(760, 1536, (int) p.apvts.state.getProperty("editorWidth", 760));
    setSize(w, juce::roundToInt(w / 1.5));
}
void FelinoEditor::resized() {
    panel.setTransform(juce::AffineTransform::scale((float) getWidth() / 1536.0f));
    static_cast<FelinoProcessor&>(processor).apvts.state.setProperty("editorWidth", getWidth(), nullptr);
}
