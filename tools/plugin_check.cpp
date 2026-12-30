// Drives the real plugin object: saved-song recall, latency, engine-vs-plugin match, and interface snapshots.
#include "../plugin/Processor.h"
#include <iostream>
using namespace juce;
static int fails = 0;
static void check (bool ok, const String& what) { std::cout << (ok ? "PASS  " : "FAIL  ") << what << std::endl; if (! ok) ++fails; }

int main (int argc, char** argv)
{
    ScopedJuceInitialiser_GUI gui; const ArgumentList args (argc, argv);
    std::unique_ptr<AudioProcessor> a (createPluginFilter()); auto* p = dynamic_cast<GraveProcessor*> (a.get());
    auto set = [&] (GraveProcessor& q, const String& id, float v) { auto* x = q.state.getParameter (id); x->setValueNotifyingHost (x->convertTo0to1 (v)); };
    set (*p, ids::source, 3); set (*p, ids::character, 0.81f); set (*p, ids::depth, 0.66f); set (*p, ids::output, -4.5f); set (*p, ids::autogain, 0);
    MemoryBlock m; p->getStateInformation (m);
    std::unique_ptr<AudioProcessor> b (createPluginFilter()); auto* q = dynamic_cast<GraveProcessor*> (b.get()); q->setStateInformation (m.getData(), (int) m.getSize());
    bool same = true; for (auto& id : { ids::source, ids::character, ids::depth, ids::drift, ids::mix, ids::output, ids::autogain, ids::bypass }) same = same && std::abs (p->state.getRawParameterValue (id)->load() - q->state.getRawParameterValue (id)->load()) < 1e-4f;
    check (same, "a saved song recalls every setting"); check (q->engineVersion() == 1, "sound-engine version is stored with the song");

    const File dir = File::getCurrentWorkingDirectory().getChildFile (args.size() > 0 ? args[0].text : String ("tests/projects")); int songs = 0;
    for (auto& f : dir.findChildFiles (File::findFiles, false, "*.xml")) { // settings saved by every past release must still load
        auto xml = parseXML (f); if (xml == nullptr) { check (false, "reads " + f.getFileName()); continue; }
        MemoryBlock sm; AudioProcessor::copyXmlToBinary (*xml, sm); std::unique_ptr<AudioProcessor> o (createPluginFilter()); auto* g = dynamic_cast<GraveProcessor*> (o.get()); g->setStateInformation (sm.getData(), (int) sm.getSize());
        bool ok = g->engineVersion() == xml->getIntAttribute ("engineVersion", 1);
        for (auto* e : xml->getChildWithTagNameIterator ("PARAM")) { auto* v = g->state.getRawParameterValue (e->getStringAttribute ("id")); ok = ok && v != nullptr && std::abs (v->load() - (float) e->getDoubleAttribute ("value")) < 1e-3f; }
        check (ok, "old project recalls exactly: " + f.getFileName()); ++songs;
    }
    check (songs > 0, "old projects found: " + String (songs));
    if (args.size() > 2) { auto t = p->state.copyState(); t.setProperty ("engineVersion", p->engineVersion(), nullptr); t.setProperty ("savedWith", JucePlugin_VersionString, nullptr); File::getCurrentWorkingDirectory().getChildFile (args[2].text).replaceWithText (t.createXml()->toString()); }

    for (double sr : { 44100.0, 96000.0 }) { // the plugin must equal the bare engine
        q->setPlayConfigDetails (2, 2, sr, 512); q->prepareToPlay (sr, 512); grave::Heat h; h.prepare (sr); grave::HeatParams hp; hp.source = grave::Source::Eight08; hp.character = q->state.getRawParameterValue (ids::character)->load(); hp.depth = q->state.getRawParameterValue (ids::depth)->load(); hp.drift = 0.2f; hp.outputDb = q->state.getRawParameterValue (ids::output)->load(); hp.autoGain = false; h.setParams (hp); h.reset();
        AudioBuffer<float> x (2, 512), y; MidiBuffer mb; Random r (1); float e = 0;
        for (int k = 0; k < 100; ++k) { for (int c = 0; c < 2; ++c) for (int i = 0; i < 512; ++i) x.setSample (c, i, 0.3f * std::sin ((float) (k * 512 + i) * 0.02f) + 0.1f * r.nextFloat()); y.makeCopyOf (x); q->processBlock (x, mb); h.setParams (hp); h.process (y.getArrayOfWritePointers(), 2, 512); for (int i = 0; i < 512; ++i) e = jmax (e, std::abs (x.getSample (0, i) - y.getSample (0, i))); }
        check (e < 1e-6f, "plugin output equals the tested engine @ " + String (sr) + " (diff " + String (e) + ")"); check (q->getLatencySamples() == h.latency(), "reported latency is right: " + String (q->getLatencySamples()));
    }
    if (args.size() > 1) for (int w : { 760, 1520 }) {
        AudioBuffer<float> x (2, 512); MidiBuffer mb; Random r (4); set (*q, ids::source, 0); set (*q, ids::autogain, 1); q->prepareToPlay (48000, 512);
        for (int k = 0; k < 500; ++k) { for (int c = 0; c < 2; ++c) for (int i = 0; i < 512; ++i) { const float t = (float) (k * 512 + i) / 48000.f, bt = std::fmod (t, 0.5f); x.setSample (c, i, (0.6f * std::exp (-bt * 9) + 0.06f) * std::sin (t * 1300) ); } q->processBlock (x, mb); }
        q->editorWidth = w; std::unique_ptr<AudioProcessorEditor> ed (q->createEditor()); auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, w == 760 ? 2.f : 1.f);
        const File out = File::getCurrentWorkingDirectory().getChildFile (args[1].text + String (w) + ".png"); out.deleteFile(); FileOutputStream os (out); PNGImageFormat().writeImageToStream (img, os);
    }
    std::cout << (fails ? "FAILED" : "ALL PASSED") << std::endl; return fails ? 1 : 0;
}
