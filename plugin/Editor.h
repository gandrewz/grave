#pragma once
#include "Processor.h"

class GraveLook final : public juce::LookAndFeel_V4 {
public:
    GraveLook();
    juce::Typeface::Ptr getTypefaceForFont (const juce::Font&) override { return sans; }
    void drawRotarySlider (juce::Graphics&, int, int, int, int, float, float, float, juce::Slider&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool, bool) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool, bool) override;
    juce::Label* createSliderTextBox (juce::Slider&) override;
    juce::Font sansFont (float h, bool strong = false) const { return juce::Font (juce::FontOptions (strong ? medium : sans).withHeight (h)); }
    juce::Font serifFont (float h) const { return juce::Font (juce::FontOptions (serif).withHeight (h)); }
    float scale = 1;
    static const juce::Colour ground, panel, line, dim, silver, platinum;
private:
    juce::Typeface::Ptr serif, sans, medium;
};

class Pad final : public juce::Component, public juce::SettableTooltipClient {
public:
    Pad (GraveProcessor&, GraveLook&);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
private:
    juce::Rectangle<float> field() const;
    GraveProcessor& proc; GraveLook& look;
    float x = 0, y = 0; bool dragging = false; juce::Point<float> last;
    juce::ParameterAttachment ax, ay;
};

class GraveEditor final : public juce::AudioProcessorEditor, private juce::Timer {
public:
    explicit GraveEditor (GraveProcessor&);
    ~GraveEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;
private:
    void timerCallback() override;
    void refresh();
    GraveProcessor& proc; GraveLook look;
    Pad pad;
    juce::OwnedArray<juce::TextButton> sources;
    juce::Slider drift, mix, output;
    juce::TextButton undo { "Undo" }, redo { "Redo" }, slotA { "A" }, slotB { "B" };
    juce::TextButton autoGain { "Auto Gain" }, bypass { "Bypass" }, latest { "Get latest version" };
    juce::ParameterAttachment sourceAttach;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> aDrift, aMix, aOutput;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> aAuto, aBypass;
    juce::String hint; int lastHead = -1; bool lastBypass = false;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (GraveEditor)
};
