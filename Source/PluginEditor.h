#pragma once
#include "PluginProcessor.h"

// Todo el panel se dibuja en coordenadas de la imagen de referencia (1536 x 1024)
class FelinoPanel : public juce::Component, private juce::Timer {
public:
    explicit FelinoPanel(FelinoProcessor&);
    void paint(juce::Graphics&) override;
    void resized() override {}
    void refresh();
private:
    void timerCallback() override { refresh(); }
    void mouseDown(const juce::MouseEvent& e) override {
        if (e.eventComponent == &knobs[2] && e.mods.isPopupMenu()) {
            proc.setParam("multiband", proc.value("multiband") > 0.5f ? 0.0f : 1.0f);
            repaint();
        }
    }
    void text(juce::Graphics&, const juce::String&, juce::Rectangle<float>, float size,
              juce::Colour = juce::Colour(0xfff0f3f7));
    void arc(juce::Graphics&, juce::Point<float>, float radius, float width, float position);
    void choose(const juce::String&);
    void step(int);
    void menu();
    void saveDialog();

    FelinoProcessor& proc;
    juce::Image background;
    juce::Typeface::Ptr face;
    juce::Slider knobs[7];
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachments[7];
    juce::TextButton hot[15];          // zonas invisibles pulsables
    std::unique_ptr<juce::AlertWindow> dialog;
    juce::dsp::FFT fft{11};
    std::array<float, 2048> history{};
    std::array<float, 4096> spectrum{};
    std::array<float, 30> bars{};
    float levelL = -100, levelR = -100, peak = -100, truePeak = -100;
    int meterMode = 0, hold = 0;
};

class FelinoEditor : public juce::AudioProcessorEditor {
public:
    explicit FelinoEditor(FelinoProcessor&);
    void resized() override;
    void paint(juce::Graphics& g) override { g.fillAll(juce::Colours::black); }
    FelinoPanel panel;
};
