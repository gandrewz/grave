#pragma once
#include <juce_audio_processors/juce_audio_processors.h>

// Undo/redo and A/B for the plugin's own controls. Only moves made by hand count: host automation never fills the undo list.
// Message thread only.
class History final : private juce::AudioProcessorParameter::Listener {
public:
    using Values = std::vector<float>;
    explicit History (juce::AudioProcessor& p, juce::AudioProcessorParameter* bypassToIgnore) {
        for (auto* q : p.getParameters()) if (q != bypassToIgnore) { params.push_back (q); q->addListener (this); }
        other = now();
    }
    ~History() override { for (auto* q : params) q->removeListener (this); }
    bool canUndo() const { return ! past.empty(); }
    bool canRedo() const { return ! future.empty(); }
    void undo() { step (past, future); }
    void redo() { step (future, past); }
    bool onB() const { return slotB; }
    void select (bool b) { if (b != slotB) { auto v = now(); apply (other); other = std::move (v); slotB = b; } }
    void clear() { past.clear(); future.clear(); }

    juce::String save() const { juce::StringArray a; a.add (slotB ? "B" : "A"); for (float v : other) a.add (juce::String (v, 6)); return a.joinIntoString (" "); }
    void load (const juce::String& s) { // projects saved before A/B existed have none: both sides start equal
        clear(); auto a = juce::StringArray::fromTokens (s, false); slotB = a.size() > 0 && a[0] == "B"; other = now();
        if (a.size() == (int) params.size() + 1) for (size_t i = 0; i < other.size(); ++i) other[i] = juce::jlimit (0.f, 1.f, a[(int) i + 1].getFloatValue());
    }
private:
    Values now() const { Values v; for (auto* q : params) v.push_back (q->getValue()); return v; }
    void apply (const Values& v) {
        const juce::ScopedValueSetter<bool> guard (applying, true);
        for (size_t i = 0; i < params.size(); ++i) if (! juce::approximatelyEqual (params[i]->getValue(), v[i])) { params[i]->beginChangeGesture(); params[i]->setValueNotifyingHost (v[i]); params[i]->endChangeGesture(); }
    }
    void step (std::vector<Values>& from, std::vector<Values>& to) { if (from.empty()) return; to.push_back (now()); auto v = from.back(); from.pop_back(); apply (v); }
    void parameterValueChanged (int, float) override {}
    void parameterGestureChanged (int, bool starting) override {
        if (applying || ! juce::MessageManager::existsAndIsCurrentThread()) return;
        if (starting) { if (depth++ == 0) before = now(); }
        else if (depth > 0 && --depth == 0 && before != now()) { past.push_back (before); if (past.size() > 100) past.erase (past.begin()); future.clear(); }
    }
    std::vector<juce::AudioProcessorParameter*> params; std::vector<Values> past, future; Values before, other;
    int depth = 0; bool applying = false, slotB = false;
};
