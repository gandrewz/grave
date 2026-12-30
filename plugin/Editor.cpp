#include "Editor.h"
#include <BinaryData.h>

using namespace juce;

const Colour GraveLook::ground { 0xff17181b }, GraveLook::panel { 0xff1f2125 }, GraveLook::line { 0xff383b42 },
             GraveLook::dim { 0xff9499a3 }, GraveLook::silver { 0xffb4b8c0 }, GraveLook::platinum { 0xffe4e6ea };

GraveLook::GraveLook()
{
    serif  = Typeface::createSystemTypefaceFor (BinaryData::TinosRegular_ttf, BinaryData::TinosRegular_ttfSize);
    sans   = Typeface::createSystemTypefaceFor (BinaryData::InterRegular_otf, BinaryData::InterRegular_otfSize);
    medium = Typeface::createSystemTypefaceFor (BinaryData::InterMedium_otf, BinaryData::InterMedium_otfSize);
    setColour (Slider::textBoxTextColourId, platinum); setColour (Slider::textBoxOutlineColourId, Colours::transparentBlack);
    setColour (Label::textColourId, platinum); setColour (TextEditor::backgroundColourId, ground); setColour (TextEditor::textColourId, platinum);
    setColour (TextEditor::highlightColourId, line); setColour (TextEditor::focusedOutlineColourId, silver); setColour (Label::outlineWhenEditingColourId, silver);
    setColour (CaretComponent::caretColourId, platinum);
}

void GraveLook::drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, Slider& s)
{
    auto r = Rectangle<int> (x, y, w, h).toFloat(); const float d = jmin (r.getWidth(), r.getHeight()) - 12 * scale;
    r = r.withSizeKeepingCentre (d, d); const auto c = r.getCentre(); const float rad = d / 2, ang = a0 + pos * (a1 - a0), t = 2.2f * scale;
    const PathStrokeType st (t, PathStrokeType::curved, PathStrokeType::rounded);
    Path track; track.addCentredArc (c.x, c.y, rad, rad, 0, a0, a1, true); g.setColour (line); g.strokePath (track, st);
    const double zero = s.getMinimum() < 0 ? s.valueToProportionOfLength (0) : 0; const float az = a0 + (float) zero * (a1 - a0);
    Path val; val.addCentredArc (c.x, c.y, rad, rad, 0, jmin (az, ang), jmax (az, ang), true); g.setColour (s.isEnabled() ? silver : dim); g.strokePath (val, st);
    g.setColour (platinum); g.drawLine ({ c.getPointOnCircumference (rad * 0.38f, ang), c.getPointOnCircumference (rad * 0.76f, ang) }, t);
}

void GraveLook::drawButtonBackground (Graphics& g, Button& b, const Colour&, bool over, bool down)
{
    if (b.getComponentID() == "link") return;
    const auto r = b.getLocalBounds().toFloat().reduced (0.75f); const float c = 4 * scale;
    if (b.getToggleState()) { g.setColour (silver.withMultipliedAlpha (down ? 0.8f : 1.f)); g.fillRoundedRectangle (r, c); }
    else { g.setColour (over ? panel.brighter (0.08f) : panel); g.fillRoundedRectangle (r, c); g.setColour (line); g.drawRoundedRectangle (r, c, jmax (1.f, scale)); }
}

void GraveLook::drawButtonText (Graphics& g, TextButton& b, bool over, bool)
{
    const bool link = b.getComponentID() == "link";
    g.setFont (sansFont ((link ? 12.5f : 13.5f) * scale, ! link));
    g.setColour (link ? (over ? platinum : dim) : (b.getToggleState() ? ground : silver).withMultipliedAlpha (b.isEnabled() ? 1.f : 0.4f));
    g.drawText (b.getButtonText(), b.getLocalBounds(), link ? Justification::centredRight : Justification::centred);
}

Label* GraveLook::createSliderTextBox (Slider& s)
{
    auto* l = LookAndFeel_V4::createSliderTextBox (s); l->setFont (sansFont (13 * scale)); l->setJustificationType (Justification::centred);
    l->setColour (Label::backgroundColourId, Colours::transparentBlack); return l;
}

//==============================================================================
Pad::Pad (GraveProcessor& p, GraveLook& l) : proc (p), look (l),
    ax (*p.state.getParameter (ids::character), [this] (float v) { x = v; repaint(); }),
    ay (*p.state.getParameter (ids::depth), [this] (float v) { y = v; repaint(); })
{
    ax.sendInitialUpdate(); ay.sendInitialUpdate(); setMouseCursor (MouseCursor::PointingHandCursor);
    setTooltip ("Drag. Left is warm and worn, right is icy and clipped, up is deeper. Hold Shift for fine moves, double-click to reset.");
}

Rectangle<float> Pad::field() const { return getLocalBounds().toFloat().reduced (16 * look.scale); }

void Pad::mouseDown (const MouseEvent& e)
{
    dragging = true; ax.beginGesture(); ay.beginGesture(); last = e.position;
    if (! e.mods.isShiftDown()) mouseDrag (e);
}
void Pad::mouseDrag (const MouseEvent& e)
{
    const auto f = field();
    float nx, ny;
    if (e.mods.isShiftDown()) { nx = x + (e.position.x - last.x) / f.getWidth() * 0.2f; ny = y - (e.position.y - last.y) / f.getHeight() * 0.2f; }
    else { nx = (e.position.x - f.getX()) / f.getWidth(); ny = 1 - (e.position.y - f.getY()) / f.getHeight(); }
    last = e.position;
    ax.setValueAsPartOfGesture (jlimit (0.f, 1.f, nx)); ay.setValueAsPartOfGesture (jlimit (0.f, 1.f, ny));
}
void Pad::mouseUp (const MouseEvent&) { if (dragging) { ax.endGesture(); ay.endGesture(); dragging = false; repaint(); } }
void Pad::mouseDoubleClick (const MouseEvent&)
{
    ax.beginGesture(); ay.beginGesture(); // one undo step for both
    ax.setValueAsPartOfGesture (proc.state.getParameter (ids::character)->getDefaultValue()); ay.setValueAsPartOfGesture (proc.state.getParameter (ids::depth)->getDefaultValue());
    ax.endGesture(); ay.endGesture();
}

void Pad::paint (Graphics& g)
{
    const float s = look.scale; const auto b = getLocalBounds().toFloat(); const auto f = field();
    Path clip; clip.addRoundedRectangle (b, 6 * s);
    {
        Graphics::ScopedSaveState save (g); g.reduceClipRegion (clip);
        g.setGradientFill (ColourGradient (Colour (0xff1c1c1e), b.getX(), 0, Colour (0xff2b2e33), b.getRight(), 0, false)); g.fillAll();
        // The last few seconds of real output. Brighter where HEAT is working harder.
        const int n = 240, head = proc.trace.head.load (std::memory_order_acquire); const float w = b.getWidth() / n, cy = b.getCentreY(), hh = b.getHeight() * 0.42f;
        for (int i = 0; i < n; ++i) {
            const auto k = (size_t) ((head - n + i + Trace::size) % Trace::size);
            const float lv = proc.trace.level[k].load (std::memory_order_relaxed), ht = proc.trace.heat[k].load (std::memory_order_relaxed);
            if (lv < 0.0005f) continue;
            const float h = jmax (0.5f, hh * jlimit (0.f, 1.f, 1.f + Decibels::gainToDecibels (lv) / 42.f));
            g.setColour (GraveLook::silver.withAlpha (0.10f + 0.30f * (ht / (ht + 1.5f)))); g.fillRect (Rectangle<float> (b.getX() + i * w, cy - h, w * 0.62f, 2 * h));
        }
    }
    g.setColour (GraveLook::line); g.strokePath (clip, PathStrokeType (jmax (1.f, s)));
    g.setFont (look.sansFont (12.5f * s, true)); g.setColour (GraveLook::silver);
    const auto edge = b.reduced (14 * s, 10 * s);
    g.drawText ("DUSK", edge, Justification::bottomLeft); g.drawText ("CHROME", edge, Justification::bottomRight); g.drawText ("DEPTH", edge, Justification::centredTop);
    const Point<float> p { f.getX() + x * f.getWidth(), f.getBottom() - y * f.getHeight() };
    g.setColour (GraveLook::platinum.withAlpha (0.16f)); g.drawVerticalLine (roundToInt (p.x), b.getY() + 1, b.getBottom() - 1); g.drawHorizontalLine (roundToInt (p.y), b.getX() + 1, b.getRight() - 1);
    const float r = (dragging ? 12.f : 10.f) * s;
    g.setColour (GraveLook::ground); g.fillEllipse (Rectangle<float> (2 * r, 2 * r).withCentre (p));
    g.setColour (GraveLook::platinum); g.drawEllipse (Rectangle<float> (2 * r, 2 * r).withCentre (p), 2 * s); g.fillEllipse (Rectangle<float> (5 * s, 5 * s).withCentre (p));
}

//==============================================================================
static const char* sourceHelp[] = {
    "Vocal: warms without exaggerating S sounds.", "Synth: thicker, wider wobble.", "Drums: keeps timing tight, almost no wobble.",
    "808: distorts the tone above the sub, keeps the sub clean and mono.", "Bus: gentle range for groups and the full mix." };

GraveEditor::GraveEditor (GraveProcessor& p) : AudioProcessorEditor (p), proc (p), pad (p, look),
    sourceAttach (*p.state.getParameter (ids::source), [this] (float v) { for (int i = 0; i < sources.size(); ++i) sources[i]->setToggleState (i == roundToInt (v), dontSendNotification); })
{
    setLookAndFeel (&look); addAndMakeVisible (pad);
    const StringArray names { "Vocal", "Synth", "Drums", "808", "Bus" };
    for (int i = 0; i < names.size(); ++i) {
        auto* b = sources.add (new TextButton (names[i])); b->setTooltip (sourceHelp[i]); addAndMakeVisible (b);
        b->onClick = [this, i] { sourceAttach.setValueAsCompleteGesture ((float) i); };
    }
    sourceAttach.sendInitialUpdate();
    auto knob = [this] (Slider& k, const String& id, const String& name, const String& tip, std::unique_ptr<AudioProcessorValueTreeState::SliderAttachment>& a) {
        k.setSliderStyle (Slider::RotaryHorizontalVerticalDrag); k.setName (name); k.setTitle (name); k.setTooltip (tip);
        a = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (proc.state, id, k);
        if (auto* q = proc.state.getParameter (id)) k.setDoubleClickReturnValue (true, q->convertFrom0to1 (q->getDefaultValue()));
        addAndMakeVisible (k);
    };
    knob (drift, ids::drift, "Drift", "Slow pitch wobble, like a worn tape. Click the number to type a value.", aDrift);
    knob (mix, ids::mix, "Mix", "Blend between your original sound and GRAVE.", aMix);
    knob (output, ids::output, "Output", "Final volume.", aOutput);
    for (auto* b : { &autoGain, &bypass }) { b->setClickingTogglesState (true); addAndMakeVisible (b); }
    autoGain.setTooltip ("Keeps the loudness the same while you change the sound, so you judge tone, not volume.");
    bypass.setTooltip ("Hear the untouched original.");
    aAuto = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (proc.state, ids::autogain, autoGain);
    aBypass = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (proc.state, ids::bypass, bypass);
    for (auto* b : { &undo, &redo, &slotA, &slotB }) addAndMakeVisible (b);
    undo.setTooltip ("Take back your last move in GRAVE."); redo.setTooltip ("Bring it back.");
    slotA.setTooltip ("Two versions of your settings. Change one, then switch to compare."); slotB.setTooltip (slotA.getTooltip());
    undo.onClick = [this] { proc.history.undo(); }; redo.onClick = [this] { proc.history.redo(); };
    slotA.onClick = [this] { proc.history.select (false); }; slotB.onClick = [this] { proc.history.select (true); };
    latest.setComponentID ("link"); latest.setTooltip ("Opens the GRAVE download page in your browser."); addAndMakeVisible (latest);
    latest.onClick = [] { URL (GRAVE_RELEASE_URL).launchInDefaultBrowser(); };

    setResizable (true, true); getConstrainer()->setFixedAspectRatio (760.0 / 500.0); setResizeLimits (570, 375, 1520, 1000);
    const int w = proc.editorWidth.load(); setSize (w, roundToInt (w * 500.0 / 760.0));
    refresh(); startTimerHz (30);
}

GraveEditor::~GraveEditor() { stopTimer(); setLookAndFeel (nullptr); }

void GraveEditor::timerCallback() { if (isShowing()) refresh(); }

void GraveEditor::refresh()
{
    const int h = proc.trace.head.load(); if (h != lastHead) { lastHead = h; pad.repaint(); }
    if (bypass.getToggleState() != lastBypass) { lastBypass = ! lastBypass; pad.setAlpha (lastBypass ? 0.45f : 1.f); }
    undo.setEnabled (proc.history.canUndo()); redo.setEnabled (proc.history.canRedo());
    slotA.setToggleState (! proc.history.onB(), dontSendNotification); slotB.setToggleState (proc.history.onB(), dontSendNotification);
    String t; // plain-language help for whatever is under the mouse
    for (auto* c = Desktop::getInstance().getMainMouseSource().getComponentUnderMouse(); c != nullptr && c != this; c = c->getParentComponent())
        if (isParentOf (c)) if (auto* tc = dynamic_cast<TooltipClient*> (c)) if (t = tc->getTooltip(); t.isNotEmpty()) break;
    if (t != hint) { hint = t; repaint (0, roundToInt (462 * look.scale), getWidth(), getHeight()); }
}

void GraveEditor::paint (Graphics& g)
{
    const float s = look.scale; g.fillAll (GraveLook::ground);
    g.setColour (GraveLook::platinum); g.setFont (look.serifFont (38 * s).withExtraKerningFactor (0.14f));
    g.drawText ("GRAVE", Rectangle<float> (24 * s, 14 * s, 260 * s, 44 * s), Justification::centredLeft);
    g.setFont (look.sansFont (12.5f * s)); g.setColour (GraveLook::dim);
    g.drawText (String (GRAVE_CHANNEL_NAME) == "Beta" ? "Beta " JucePlugin_VersionString : JucePlugin_VersionString, Rectangle<float> (516 * s, 14 * s, 90 * s, 44 * s), Justification::centredLeft);
    g.setFont (look.sansFont (12.5f * s, true)); g.setColour (GraveLook::silver);
    g.drawText ("Source", Rectangle<float> (516 * s, 68 * s, 220 * s, 18 * s), Justification::centredLeft);
    for (auto* k : { &drift, &mix, &output }) g.drawText (k->getName(), k->getBounds().toFloat().withHeight (18 * s).translated (0, -19 * s), Justification::centred);
    g.setFont (look.sansFont (13 * s)); g.setColour (GraveLook::dim);
    g.drawText (hint, Rectangle<float> (24 * s, 464 * s, 712 * s, 24 * s), Justification::centredLeft);
}

void GraveEditor::resized()
{
    const float s = look.scale = getWidth() / 760.f; proc.editorWidth = getWidth();
    auto r = [s] (float x, float y, float w, float h) { return Rectangle<float> (x * s, y * s, w * s, h * s).toNearestInt(); };
    pad.setBounds (r (24, 68, 468, 388));
    for (int i = 0; i < 5; ++i) sources[i]->setBounds (i < 3 ? r (516.f + i * 75.f, 92, 70, 32) : r (516.f + (i - 3) * 75.f, 130, 70, 32));
    drift.setBounds (r (514, 212, 74, 96)); mix.setBounds (r (589, 212, 74, 96)); output.setBounds (r (664, 212, 74, 96));
    for (auto* k : { &drift, &mix, &output }) { k->setTextBoxStyle (Slider::TextBoxBelow, false, roundToInt (74 * s), roundToInt (22 * s)); k->sendLookAndFeelChange(); }
    autoGain.setBounds (r (516, 340, 220, 34)); bypass.setBounds (r (516, 382, 220, 34));
    undo.setBounds (r (264, 22, 56, 28)); redo.setBounds (r (325, 22, 56, 28)); slotA.setBounds (r (424, 22, 32, 28)); slotB.setBounds (r (460, 22, 32, 28));
    latest.setBounds (r (606, 20, 130, 32));
}
