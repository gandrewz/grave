#include "Processor.h"
#include "Editor.h"

using namespace juce;

static float leadingNumber (const String& t) { return t.retainCharacters ("0123456789.-").getFloatValue(); }

AudioProcessorValueTreeState::ParameterLayout GraveProcessor::layout()
{
    AudioProcessorValueTreeState::ParameterLayout l;
    auto pct = [&] (const String& id, const String& name, float def) {
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, NormalisableRange<float> (0.f, 1.f), def,
            AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (roundToInt (v * 100)) + " %"; })
                                           .withValueFromStringFunction ([] (const String& t) { return jlimit (0.f, 1.f, leadingNumber (t) / 100.f); })));
    };
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { ids::source, 1 }, "Source", StringArray { "Vocal", "Synth", "Drums", "808", "Bus" }, 0));
    pct (ids::character, "Dusk / Chrome", 0.25f);
    pct (ids::depth, "Depth", 0.40f);
    pct (ids::drift, "Drift", 0.20f);
    pct (ids::mix, "Mix", 1.0f);
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { ids::output, 1 }, "Output", NormalisableRange<float> (-24.f, 12.f), 0.f,
        AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return (v > 0.05f ? "+" : "") + String (v, 1) + " dB"; })
                                       .withValueFromStringFunction ([] (const String& t) { return jlimit (-24.f, 12.f, leadingNumber (t)); })));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { ids::autogain, 1 }, "Auto Gain", true));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { ids::bypass, 1 }, "Bypass", false));
    return l;
}

GraveProcessor::GraveProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", AudioChannelSet::stereo(), true).withOutput ("Output", AudioChannelSet::stereo(), true)),
      state (*this, nullptr, "GRAVE", layout())
{
    auto r = [this] (const String& id) { return state.getRawParameterValue (id); };
    raw = { r (ids::source), r (ids::character), r (ids::depth), r (ids::drift), r (ids::mix), r (ids::output), r (ids::autogain), r (ids::bypass) };
}

grave::HeatParams GraveProcessor::read() const
{
    grave::HeatParams p;
    p.source = (grave::Source) jlimit (0, 4, roundToInt (raw.source->load()));
    p.character = raw.character->load(); p.depth = raw.depth->load(); p.drift = raw.drift->load(); p.mix = raw.mix->load();
    p.outputDb = raw.output->load(); p.autoGain = raw.autogain->load() > 0.5f; p.bypass = raw.bypass->load() > 0.5f;
    return p;
}

void GraveProcessor::prepareToPlay (double sr, int)
{
    heat.prepare (sr); heat.setParams (read()); heat.reset();
    setLatencySamples (heat.latency());
    traceEvery = jmax (1, (int) (sr / 60)); traceCount = 0; tracePeak = traceHeat = 0;
}

bool GraveProcessor::isBusesLayoutSupported (const BusesLayout& b) const
{
    const auto o = b.getMainOutputChannelSet();
    return (o == AudioChannelSet::mono() || o == AudioChannelSet::stereo()) && b.getMainInputChannelSet() == o;
}

void GraveProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer&)
{
    ScopedNoDenormals noDenormals;
    const int ch = jmin (2, buffer.getNumChannels()), n = buffer.getNumSamples();
    if (ch < 1 || n < 1) return;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition(); pos.hasValue() && pos->getIsPlaying())
            if (auto s = pos->getTimeInSamples()) heat.setSongTime ((double) *s / getSampleRate());
    heat.setParams (read());

    // Work in display-sized pieces so the trace has the same time scale at every buffer size.
    for (int o = 0; o < n;) {
        const int m = jmin (n - o, traceEvery - traceCount);
        float* io[2] = { buffer.getWritePointer (0, o), buffer.getWritePointer (ch - 1, o) };
        heat.process (io, ch, m);
        for (int c = 0; c < ch; ++c) tracePeak = jmax (tracePeak, FloatVectorOperations::findMaximum (io[c], m), -FloatVectorOperations::findMinimum (io[c], m));
        traceHeat = jmax (traceHeat, (float) heat.lastSaturation());
        o += m; traceCount += m;
        if (traceCount >= traceEvery) { trace.push (tracePeak, traceHeat); traceCount = 0; tracePeak = traceHeat = 0; }
    }
}

void GraveProcessor::getStateInformation (MemoryBlock& dest)
{
    auto t = state.copyState();
    t.setProperty ("engineVersion", songEngine.load(), nullptr);
    t.setProperty ("savedWith", JucePlugin_VersionString, nullptr);
    t.setProperty ("compare", history.save(), nullptr);
    t.setProperty ("width", editorWidth.load(), nullptr);
    if (auto xml = t.createXml()) copyXmlToBinary (*xml, dest);
}

void GraveProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size)) {
        if (! xml->hasTagName (state.state.getType())) return;
        auto t = ValueTree::fromXml (*xml);
        songEngine = jlimit (1, grave::Heat::kEngineVersion, (int) t.getProperty ("engineVersion", 1));
        editorWidth = jlimit (570, 1520, (int) t.getProperty ("width", 760));
        state.replaceState (t);
        history.load (t.getProperty ("compare").toString());
    }
}

AudioProcessorEditor* GraveProcessor::createEditor() { return new GraveEditor (*this); }
AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new GraveProcessor(); }
