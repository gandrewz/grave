#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "Heat.h"
#include "History.h"

// Parameter IDs are permanent from the first Stable release. Never rename or reuse one.
namespace ids {
inline const juce::String source { "source" }, character { "character" }, depth { "depth" }, drift { "drift" },
                          mix { "mix" }, output { "output" }, autogain { "autogain" }, bypass { "bypass" };
}

// Audio thread -> display. Fixed size, lock-free; the display may miss a value, never block one.
struct Trace {
    static constexpr int size = 512;
    std::array<std::atomic<float>, size> level {}, heat {};
    std::atomic<int> head { 0 };
    void push (float l, float h) { const int i = head.load (std::memory_order_relaxed); level[(size_t) i].store (l, std::memory_order_relaxed); heat[(size_t) i].store (h, std::memory_order_relaxed); head.store ((i + 1) % size, std::memory_order_release); }
};

class GraveProcessor final : public juce::AudioProcessor {
public:
    GraveProcessor();
    void prepareToPlay (double, int) override;
    void releaseResources() override {}
    void reset() override { heat.reset(); }
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    using juce::AudioProcessor::processBlock;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    juce::AudioProcessorParameter* getBypassParameter() const override { return state.getParameter (ids::bypass); }
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.05; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return "Default"; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    juce::AudioProcessorValueTreeState state;
    Trace trace;
    History history { *this, getBypassParameter() }; // after 'state': it watches those parameters
    std::atomic<int> editorWidth { 760 };
    int engineVersion() const { return songEngine.load(); } // the sound this song was made with

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout layout();
    grave::HeatParams read() const;
    grave::Heat heat;
    std::atomic<int> songEngine { grave::Heat::kEngineVersion };
    struct Raw { std::atomic<float>*source, *character, *depth, *drift, *mix, *output, *autogain, *bypass; } raw {};
    float tracePeak = 0, traceHeat = 0; int traceCount = 0, traceEvery = 480;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (GraveProcessor)
};
