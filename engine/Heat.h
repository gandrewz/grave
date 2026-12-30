// HEAT: tape -> tube -> hard clip on one continuous axis, with pitch drift, source-aware behaviour,
// loudness-true auto gain and a protected sub.
#pragma once
#include "Dsp.h"

namespace grave {

enum class Source { Vocal = 0, Synth, Drums, Eight08, Bus };

struct HeatParams {
    Source source = Source::Vocal;
    double character = 0.25; // 0 = DUSK, 1 = CHROME
    double depth = 0.40;     // 0..1
    double drift = 0.20;     // 0..1
    double mix = 1.0;        // 0..1
    double outputDb = 0.0;
    bool autoGain = true;
    bool bypass = false;
};

class Heat {
public:
    static constexpr int kEngineVersion = 1; // bump when the sound changes; old behaviour must stay selectable

    void prepare (double sampleRate);
    void reset();
    void setParams (const HeatParams& p) { params = p; if (! primed) snapAll(); }
    // Song position in seconds. Drift follows it, so playback and export wobble identically.
    void setSongTime (double seconds) { songTime = seconds; }
    void process (float* const* io, int channels, int n); // in place, 1 or 2 channels
    int latency() const { return centre + os[0].latency(); }

    // For the display (read on the audio thread after process()).
    double lastSaturation() const { return satAmount; }

private:
    struct Voice { double maxDrive, preShelf, drift, sub, monoSub, bias, bump; };
    static constexpr int kWarm = 60;
    static Voice voiceFor (Source);
    struct Ctl { double drive, tape, tube, clip, bias, gain, mix, out, byp, sub, mono; };
    void snapAll();
    void setTargets();
    Ctl computeControls (bool snap);
    double prior (const Ctl&) const;
    void updateDrift();
    void endTick (int channels);
    void runTick (float* const* io, int channels, int offset, int n);

    HeatParams params;
    double sr = 48000; bool primed = false;
    int centre = 192, tickPos = 0, warm = 0;
    double songTime = 0;

    std::array<Oversampler, 2> os;
    std::array<SincDelay, 2> line;
    std::array<OnePole, 2> pre, post, dc;
    std::array<std::array<Biquad, 2>, 2> subWet, subDry;
    std::array<OnePole, 2> bumpA, bumpB;
    Biquad sideLp;
    std::array<KWeight, 2> kDry, kWet;
    std::array<double, 2> px {}, pb {}, delay {}, driftTarget {};
    Smooth sChar, sDepth, sDrift, sMix, sOut, sByp, sAuto, sDrive, sShelf, sDriftScale, sSub, sMono, sBias, sBump;
    Ctl a {}, b {};
    double cPre = 0, cPostPole = 0, gPre = 1, gPost = 1, loss = 1, bumpG = 0, cBumpA = 0, cBumpB = 0, cDc = 0, delayK = 0;
    double level2 = 0, dryE = 0, wetE = 0, seen = 0, corr = 1, satAmount = 0;
    double accLevel = 0, accDry = 0, accWet = 0;
    std::array<std::array<double, kTick>, 2> dry {}, wet {};
    std::array<std::array<double, kTick * kMaxOs + 16>, 2> hi {};
};

} // namespace grave
