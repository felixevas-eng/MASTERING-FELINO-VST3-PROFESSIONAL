#include "PluginProcessor.h"
#include "PluginEditor.h"

static const char* soundIds[] = {"lowCut", "highCut", "comp", "bright", "width", "ceiling"};

juce::AudioProcessorValueTreeState::ParameterLayout FelinoProcessor::layout() {
    juce::AudioProcessorValueTreeState::ParameterLayout l;
    auto add = [&l](const char* id, const char* name, float a, float b, float def, float centre = 0) {
        juce::NormalisableRange<float> range(a, b, 0.01f);
        if (centre > 0) range.setSkewForCentre(centre);
        l.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{id, 1}, name, range, def));
    };
    add("lowCut", "Low Cut", 20, 500, 20, 80);
    add("highCut", "High Cut", 2000, 22000, 18000, 9000);
    add("comp", "Compressor", 0, 100, 40);
    add("bright", "EQ Brightness", 0, 100, 55);
    add("width", "Stereo Width", 0, 100, 70);
    add("ceiling", "Limiter", -12, 0, -0.5f);
    add("output", "Output", -24, 12, 0);
    l.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{"bypass", 1}, "Bypass", false));
    l.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{"multiband", 1}, "Multiband", false));
    return l;
}

FelinoProcessor::FelinoProcessor()
    : AudioProcessor(BusesProperties().withInput("Input", juce::AudioChannelSet::stereo(), true)
                                      .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "FELINO", layout()) {}

felino::Settings FelinoProcessor::settings() const {
    return {value("lowCut"), value("highCut"), value("comp"), value("bright"), value("width"),
            value("ceiling"), value("output"), value("bypass") > 0.5f, value("multiband") > 0.5f};
}

void FelinoProcessor::prepareToPlay(double sr, int) {
    engine.prepare(sr, settings());
    setLatencySamples(engine.latency());
}
void FelinoProcessor::reset() { if (getSampleRate() > 0) engine.prepare(getSampleRate(), settings()); }

bool FelinoProcessor::isBusesLayoutSupported(const BusesLayout& b) const {
    const auto out = b.getMainOutputChannelSet();
    return b.getMainInputChannelSet() == out
        && (out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo());
}

template <typename F> void FelinoProcessor::run(juce::AudioBuffer<F>& b) {
    juce::ScopedNoDenormals noDenormals;
    if (b.getNumChannels() == 0) return;
    auto* l = b.getWritePointer(0);
    auto* r = b.getNumChannels() > 1 ? b.getWritePointer(1) : nullptr;
    engine.set(settings());
    engine.process(l, r, b.getNumSamples());
    const auto scope = fifo.write(std::min(b.getNumSamples(), fifo.getFreeSpace()));
    int i = 0;
    scope.forEach([&](int index) {
        fifoData[(size_t) index] = (float) (r != nullptr ? (l[i] + r[i]) * F(0.5) : l[i]);
        ++i;
    });
}

juce::AudioProcessorEditor* FelinoProcessor::createEditor() { return new FelinoEditor(*this); }

void FelinoProcessor::getStateInformation(juce::MemoryBlock& data) {
    if (auto xml = apvts.copyState().createXml()) copyXmlToBinary(*xml, data);
}
void FelinoProcessor::setStateInformation(const void* data, int size) {
    if (auto xml = getXmlFromBinary(data, size))
        if (xml->hasTagName(apvts.state.getType()))
            apvts.replaceState(juce::ValueTree::fromXml(*xml));
}

void FelinoProcessor::setParam(const juce::String& id, float v) {
    if (auto* p = apvts.getParameter(id)) {
        p->beginChangeGesture();
        p->setValueNotifyingHost(p->convertTo0to1(v));
        p->endChangeGesture();
    }
}

juce::File FelinoProcessor::userFolder() {
    return juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
        .getChildFile("MasteringFelino").getChildFile("Presets");
}
juce::StringArray FelinoProcessor::presetNames() const {
    juce::StringArray names;
    for (auto& p : felino::factory) names.add(p.name);
    auto files = userFolder().findChildFiles(juce::File::findFiles, false, "*.felino");
    files.sort();
    for (auto& f : files) names.addIfNotAlreadyThere(f.getFileNameWithoutExtension());
    return names;
}
// guarda en el estado los valores de referencia del preset para detectar cambios
void FelinoProcessor::remember() {
    for (auto* id : soundIds) apvts.state.setProperty(juce::Identifier("ref_") + id, value(id), nullptr);
}
bool FelinoProcessor::presetModified() const {
    for (auto* id : soundIds) {
        const auto key = juce::Identifier("ref_") + id;
        float ref = 0;
        if (apvts.state.hasProperty(key)) ref = (float) apvts.state.getProperty(key);
        else ref = apvts.getParameter(id)->convertFrom0to1(apvts.getParameter(id)->getDefaultValue());
        if (std::abs(value(id) - ref) > 0.05f) return true;
    }
    return false;
}
bool FelinoProcessor::loadPreset(const juce::String& name) {
    bool found = false;
    for (auto& p : felino::factory)
        if (name == p.name) {
            const float v[] = {p.lowCut, p.highCut, p.comp, p.bright, p.width, p.ceiling};
            for (int i = 0; i < 6; ++i) setParam(soundIds[i], v[i]);
            found = true;
        }
    if (! found)
        if (auto xml = juce::parseXML(userFolder().getChildFile(name + ".felino"))) {
            for (auto* id : soundIds)
                if (xml->hasAttribute(id)) setParam(id, (float) xml->getDoubleAttribute(id));
            setParam("multiband", (float) xml->getDoubleAttribute("multiband"));
            found = true;
        }
    if (found) { apvts.state.setProperty("preset", name, nullptr); remember(); }
    return found;
}
bool FelinoProcessor::savePreset(const juce::String& raw) {
    const auto name = juce::File::createLegalFileName(raw).trim();
    if (name.isEmpty()) return false;
    for (auto& p : felino::factory) if (name.equalsIgnoreCase(p.name)) return false;
    juce::XmlElement xml("FelinoPreset");
    for (auto* id : soundIds) xml.setAttribute(id, (double) value(id));
    xml.setAttribute("multiband", (double) value("multiband"));
    if (! userFolder().createDirectory() || ! xml.writeTo(userFolder().getChildFile(name + ".felino")))
        return false;
    apvts.state.setProperty("preset", name, nullptr);
    apvts.state.setProperty("custom", name, nullptr);
    remember();
    return true;
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new FelinoProcessor(); }
