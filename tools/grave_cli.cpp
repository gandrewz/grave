// grave_cli: runs the real engine offline.
//   grave_cli test [group]                      full proof suite (non-zero exit on any failure)
//   grave_cli golden write|check file
//   grave_cli render in.wav out.wav [source=vocal character=0.25 depth=0.4 drift=0.2 mix=1 output=0 autogain=1]
#include "../engine/Heat.h"
#include "Wav.h"
#include <chrono>
#include <complex>
#include <cstdlib>
#include <functional>
#include <limits>
#include <random>
#if defined(__SSE2__) || defined(_M_X64)
 #include <immintrin.h>
 static void ftz() { _mm_setcsr (_mm_getcsr() | 0x8040); }
#else
 static void ftz() {}
#endif
using namespace grave;
using Buf = std::vector<std::vector<float>>;
static const char* kNames[] = { "vocal", "synth", "drums", "808", "bus" };
static int fails = 0;
static void check (bool ok, const char* what, double got, const char* rule) { std::printf ("%s  %-58s %10.3f  (%s)\n", ok ? "PASS" : "FAIL", what, got, rule); if (! ok) ++fails; }
static double db (double x) { return 20 * std::log10 (std::max (x, 1e-12)); }

static Buf run (const Buf& in, double sr, HeatParams p, int block = 256, std::function<void (HeatParams&, double)> automate = {}, int* latency = nullptr) {
    Heat h; h.prepare (sr); h.setParams (p); h.reset(); Buf out = in; const int n = (int) in[0].size();
    std::mt19937 rng (7);
    for (int o = 0; o < n;) {
        const int m = std::min (n - o, block > 0 ? block : 1 + (int) (rng() % 1500));
        if (automate) { automate (p, o / sr); }
        h.setParams (p); h.setSongTime (o / sr);
        float* io[2] = { out[0].data() + o, out[out.size() - 1].data() + o };
        h.process (io, (int) out.size(), m); o += m;
    }
    if (latency) *latency = h.latency();
    return out;
}

static double loud (const Buf& b, double sr, int from = 0, int to = -1) { // ungated K-weighted level
    double e = 0; int n = to < 0 ? (int) b[0].size() : to;
    for (auto& c : b) { KWeight k; k.prepare (sr); for (int i = 0; i < n; ++i) { const double y = k.tick (c[(size_t) i]); if (i >= from) e += y * y; } }
    return -0.691 + 10 * std::log10 (e / std::max (1, n - from) + 1e-12);
}

// Test signals that resemble the five sources.
static Buf material (int src, double sr, double secs) {
    const int n = (int) (sr * secs); Buf b (2, std::vector<float> ((size_t) n)); uint32_t seed = 3; auto g = [&] { double x = 0; for (int k = 0; k < 6; ++k) { seed = seed * 1664525u + 1013904223u; x += seed / 4294967296.0 - .5; } return x * 1.414; }; // same on every platform
    double ph[8] = {}; OnePole lp[2]; const double c = OnePole::coef (2500, sr);
    for (int i = 0; i < n; ++i) {
        const double t = i / sr, beat = std::fmod (t, 0.5), bar = std::fmod (t, 2.0); double l = 0, rr = 0;
        auto osc = [&] (int k, double hz) { ph[k] += hz / sr; ph[k] -= std::floor (ph[k]); return ph[k]; };
        if (src == 0 || src == 4) { const double p = osc (0, 220 * (1 + 0.004 * std::sin (33 * t))); double v = 0; for (int k = 1; k <= 12; ++k) v += std::sin (2 * kPi * k * p) / k * (k == 3 || k == 5 ? 1.6 : 1); v *= 0.18 * std::min (1.0, 8 * std::min (bar, std::max (0.0, 1.6 - bar))); l += v; rr += v; }
        if (src == 1 || src == 4) { const double f[3] = { 110, 130.81, 164.81 }; for (int k = 0; k < 3; ++k) { const double p = 2 * osc (1 + k, f[k]) - 1, q = 2 * osc (4 + k, f[k] * 1.006) - 1; l += 0.09 * p + 0.04 * q; rr += 0.04 * p + 0.09 * q; } }
        if (src == 2 || src == 4) { const double kick = std::sin (2 * kPi * (50 * beat + 6 * (1 - std::exp (-beat * 40)))) * std::exp (-beat * 9); const double sb = std::fmod (t + 0.5, 1.0); const double sn = g() * std::exp (-sb * 22) * 0.35; l += 0.7 * kick + sn; rr += 0.7 * kick + sn; }
        if (src == 3) { const double v = std::sin (2 * kPi * osc (7, 49)) * std::exp (-bar * 1.2) * std::min (1.0, bar * 400) * 0.7; l += v * 1.02; rr += v * 0.98; }
        b[0][(size_t) i] = (float) (src == 1 ? lp[0].lp (l, c) : l * (src == 4 ? 0.5 : 1)); b[1][(size_t) i] = (float) (src == 1 ? lp[1].lp (rr, c) : rr * (src == 4 ? 0.5 : 1));
    }
    return b;
}

static void fft (std::vector<std::complex<double>>& a) {
    const size_t n = a.size(); for (size_t i = 1, j = 0; i < n; ++i) { size_t bit = n >> 1; for (; j & bit; bit >>= 1) j ^= bit; j ^= bit; if (i < j) std::swap (a[i], a[j]); }
    for (size_t len = 2; len <= n; len <<= 1) { const auto wl = std::polar (1.0, -2 * kPi / (double) len); for (size_t i = 0; i < n; i += len) { std::complex<double> w = 1; for (size_t k = 0; k < len / 2; ++k) { auto u = a[i + k], v = a[i + k + len / 2] * w; a[i + k] = u + v; a[i + k + len / 2] = u - v; w *= wl; } } }
}

static double aliasDb (double sr, double character, Source src) { // everything audible that is not a harmonic
    const int N = 65536; const int bin = (int) std::round (4987.0 / sr * N) | 1; const double f = bin * sr / N;
    const int n = N + (int) sr; Buf in (1, std::vector<float> ((size_t) n)); for (int i = 0; i < n; ++i) in[0][(size_t) i] = (float) (0.5 * std::sin (2 * kPi * f * i / sr));
    HeatParams p; p.source = src; p.character = character; p.depth = 1; p.drift = 0; auto out = run (in, sr, p);
    std::vector<std::complex<double>> x ((size_t) N); for (int i = 0; i < N; ++i) { const double w = 2 * kPi * i / N; x[(size_t) i] = out[0][(size_t) (n - N + i)] * (0.35875 - 0.48829 * std::cos (w) + 0.14128 * std::cos (2 * w) - 0.01168 * std::cos (3 * w)); }
    fft (x); double sig = 0, al = 0;
    for (int k = 20; k < N / 2 && k * sr / N < 20000; ++k) { const double m = std::norm (x[(size_t) k]); const int d = std::abs (k - (int) std::round ((double) k / bin) * bin); (d <= 5 ? sig : al) += m; }
    return 10 * std::log10 (al / sig);
}

static int tests (const std::string& g) {
    char nm[128]; const bool all = g.empty();
    if (all || g == "null") for (double sr : { 44100.0, 48000.0, 96000.0, 192000.0 }) { // latency & bypass null
        Buf in = material (4, sr, 2); HeatParams p; p.bypass = true; int lat = 0; auto o = run (in, sr, p, 0, {}, &lat);
        double e = 0; for (size_t i = (size_t) lat; i < o[0].size(); ++i) e = std::max (e, (double) std::abs (o[0][i] - in[0][i - (size_t) lat]));
        std::snprintf (nm, sizeof nm, "bypass null at reported latency (%d smp @ %.0f)", lat, sr); check (e == 0, nm, db (e), "exact");
        p.bypass = false; p.mix = 0; o = run (in, sr, p, 0); e = 0; for (size_t i = (size_t) lat; i < o[0].size(); ++i) e = std::max (e, (double) std::abs (o[0][i] - in[0][i - (size_t) lat]));
        check (db (e) < -120, "mix 0% null", db (e), "< -120 dB");
        // wet path must sit exactly on the dry path: find best integer alignment of a barely driven band-limited signal
        p.mix = 1; p.depth = 0; p.drift = 0; p.source = Source::Vocal; o = run (in, sr, p); double best = -1; int at = 0;
        for (int k = lat - 6; k <= lat + 6; ++k) { double xy = 0, xx = 0, yy = 0; for (size_t i = (size_t) lat + 20; i < o[0].size(); ++i) { const double x = in[0][i - (size_t) k], y = o[0][i]; xy += x * y; xx += x * x; yy += y * y; } const double c = xy / std::sqrt (xx * yy); if (c > best) { best = c; at = k; } }
        check (at == lat && best > 0.99, "wet path aligned with dry (offset, samples)", at - lat, "0, corr > 0.99");
    }
    if (all || g == "alias") for (double sr : { 44100.0, 48000.0, 96000.0, 192000.0 }) for (double c : { 0.0, 0.5, 1.0 }) {
        const double a = aliasDb (sr, c, Source::Vocal); std::snprintf (nm, sizeof nm, "aliasing, 5 kHz, full depth, character %.1f @ %.0f", c, sr); check (a < -60, nm, a, "< -60 dB");
    }
    const double sr = 48000;
    if (all || g == "match") { Buf in = material (4, sr, 4); HeatParams p; p.depth = .7; p.character = .6; p.drift = .8; auto x = run (in, sr, p, 512); double e = 0; for (int b : { 0, 1, 33, 4096 }) { auto y = run (in, sr, p, b); for (size_t i = 0; i < x[0].size(); ++i) e = std::max (e, (double) std::abs (x[0][i] - y[0][i])); } check (db (e) < -110, "same sound at any buffer size", db (e), "< -110 dB"); }
    if (all || g == "match") { // play from the middle vs. export from the top
        Buf in = material (4, sr, 16); HeatParams p; p.depth = .6; p.character = .4; p.drift = .6; auto full = run (in, sr, p);
        Heat h; h.prepare (sr); h.setParams (p); h.reset(); const int s0 = (int) (sr * 6); Buf part = in; for (int o = s0; o < (int) in[0].size(); o += 256) { h.setSongTime (o / sr); float* io[2] = { part[0].data() + o, part[1].data() + o }; h.process (io, 2, std::min (256, (int) in[0].size() - o)); }
        double e = 0, s = 0; for (size_t i = (size_t) (sr * 11); i < in[0].size(); ++i) { e += std::pow (part[0][i] - full[0][i], 2); s += std::pow (full[0][i], 2); } check (10 * std::log10 (e / s) < -30, "playing from the middle matches export after 5 s", 10 * std::log10 (e / s), "< -30 dB"); }
    if (all || g == "pad") { double worst = 0, jump = 0; int wsrc = 0;
    for (int s = 0; s < 5; ++s) { // pad: loudness anywhere on the pad, and while sweeping it
        Buf in = material (s, sr, 8); const double ref = loud (in, sr, (int) (4 * sr));
        for (double c : { 0.0, 0.25, 0.5, 0.75, 1.0 }) for (double d : { 0.0, 0.25, 0.5, 0.75, 1.0 }) { HeatParams p; p.source = (Source) s; p.character = c; p.depth = d; auto o = run (in, sr, p); const double dl = loud (o, sr, (int) (4 * sr)) - ref; if (std::abs (dl) > std::abs (worst)) { worst = dl; wsrc = s; } }
        HeatParams p; p.source = (Source) s; auto o = run (in, sr, p, 64, [] (HeatParams& q, double t) { q.depth = std::fmod (t, 0.5) < 0.25 ? 0 : 1; q.character = std::fmod (t, 1.0) < 0.5 ? 0 : 1; });
        double pin = -99, pout = -99;
        for (int k = 4; k < 32; ++k) { const int w = (int) (sr / 4); auto seg = [&] (const Buf& b) { double e = 1e-9; for (auto& ch : b) for (int i = k * w; i < (k + 1) * w; ++i) e += ch[(size_t) i] * ch[(size_t) i]; return 10 * std::log10 (e / (2 * w)); }; pin = std::max (pin, seg (in)); pout = std::max (pout, seg (o)); if (std::getenv ("V") && seg (o) - seg (in) > 6) std::printf ("  %s seg %d in %.1f out %.1f dBFS\n", kNames[s], k, seg (in), seg (o)); }
        jump = std::max (jump, pout - pin);
    }
    std::snprintf (nm, sizeof nm, "auto gain: worst loudness error on the pad (%s)", kNames[wsrc]); check (std::abs (worst) < 1.0, nm, worst, "within 1 dB");
    check (jump < 6, "slamming the pad: loudest moment out vs loudest moment in", jump, "< 6 dB"); }
    if (all || g == "clicks") { // clicks: with a pure low tone, automation may not create broadband splatter
        const int n = (int) (sr * 6); Buf in (2, std::vector<float> ((size_t) n)); for (int i = 0; i < n; ++i) in[0][(size_t) i] = in[1][(size_t) i] = (float) (0.4 * std::sin (2 * kPi * 100 * i / sr));
        auto hf = [&] (const Buf& b) { Biquad q[4]; double m = 0; for (auto& f : q) f.highpass (9000, 0.7071, sr); for (int i = 0; i < n; ++i) { double x = b[0][(size_t) i]; for (auto& f : q) x = f.tick (x); if (i > sr) m = std::max (m, std::abs (x)); } return m; };
        HeatParams p; p.drift = 1; double stat = 0; for (double c : { 0.0, 0.3, 0.5, 0.7, 1.0 }) { p.character = c; p.depth = 1; stat = std::max (stat, hf (run (in, sr, p, 64))); }
        const double sw = hf (run (in, sr, p, 64, [] (HeatParams& q, double t) { const int k = (int) (t * 7); q.depth = (k % 3) / 2.0; q.character = (k % 5) / 4.0; q.source = (Source) (k % 5); q.outputDb = k % 2 ? -6 : 0; q.mix = k % 4 ? 1 : 0.2; }));
        check (db (sw) < std::max (db (stat) + 3, -60.0), "no clicks when everything is automated at once", db (sw) - db (stat), "< +3 dB vs. static");
        const double by = hf (run (in, sr, p, 64, [] (HeatParams& q, double t) { q.depth = 0.3; q.character = 0; q.bypass = std::fmod (t, 0.4) < 0.2; }));
        check (db (by) < -55, "no clicks on bypass", db (by), "< -55 dBFS above 9 kHz"); }
    if (all || g == "misc") { Buf in = material (3, sr, 4); HeatParams p; p.source = Source::Eight08; p.depth = 1; p.character = .8; p.drift = 1; auto o = run (in, sr, p); Biquad l[2][2]; for (auto& c : l) for (auto& f : c) f.lowpass (70, .7071, sr); double m = 0, s = 0, im = 0; Biquad li[2]; for (auto& f : li) f.lowpass (70, .7071, sr);
        for (size_t i = 0; i < o[0].size(); ++i) { const double a = l[0][1].tick (l[0][0].tick (o[0][i])), b = l[1][1].tick (l[1][0].tick (o[1][i])), d = li[1].tick (li[0].tick (.5 * (in[0][i] + in[1][i]))); m += .25 * (a + b) * (a + b); s += .25 * (a - b) * (a - b); im += d * d; }
        check (10 * std::log10 (s / m) < -30, "808 sub is mono (side vs mid)", 10 * std::log10 (s / m), "< -30 dB"); check (std::abs (10 * std::log10 (m / im)) < 1, "808 sub level kept at full depth", 10 * std::log10 (m / im), "within 1 dB"); }
    if (all || g == "misc") { // mono compatibility of drift on a synth
        Buf in = material (1, sr, 8); HeatParams p; p.source = Source::Synth; p.drift = 1; auto o = run (in, sr, p); auto mono = [] (const Buf& b) { double m = 0, t = 0; for (size_t i = 48000; i < b[0].size(); ++i) { m += std::pow (.5 * (b[0][i] + b[1][i]), 2); t += .5 * (b[0][i] * b[0][i] + b[1][i] * b[1][i]); } return 10 * std::log10 (m / t); }; const double d = mono (o) - mono (in); check (d > -3, "mono fold-down loss at full drift (synth)", d, "> -3 dB"); }
    if (all || g == "misc") { Heat h; h.prepare (sr); HeatParams p; p.depth = 1; h.setParams (p); std::vector<float> l (512), r (512); float* io[2] = { l.data(), r.data() }; bool fin = true; double pk = 0;
        for (int k = 0; k < 600; ++k) { for (int i = 0; i < 512; ++i) l[(size_t) i] = r[(size_t) i] = k % 50 == 7 ? std::numeric_limits<float>::quiet_NaN() : k % 50 == 9 ? 1e30f : k % 50 == 11 ? -std::numeric_limits<float>::infinity() : k % 50 > 30 ? 0.f : 0.2f * (float) std::sin (i * .05); h.process (io, 2, 512); for (float x : l) { fin = fin && std::isfinite (x); pk = std::max (pk, (double) std::abs (x)); } }
        check (fin, "survives NaN, infinity and huge input (peak out)", pk, "finite");
        double tail = 0; for (int k = 0; k < 400; ++k) { std::fill (l.begin(), l.end(), 0.f); std::fill (r.begin(), r.end(), 0.f); h.process (io, 2, 512); if (k > 200) for (float x : l) tail = std::max (tail, (double) std::abs (x)); } check (db (tail) < -120, "silence in, silence out", db (tail), "< -120 dBFS"); }
    if (all || g == "cpu") { Buf in = material (4, sr, 20); for (int m = 0; m < 3; ++m) { HeatParams p; p.character = m == 1 ? .75 : .25; p.drift = .5; p.bypass = m == 2; double s = 1e9; for (int rep = 0; rep < 3; ++rep) { const auto t0 = std::chrono::steady_clock::now(); run (in, sr, p, 128); s = std::min (s, std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count() / 20 * 100); }
        check (s < (m == 2 ? .6 : 3.0), m == 0 ? "CPU, one stereo instance, typical (% of one core)" : m == 1 ? "CPU, one stereo instance, tube+clip (% of one core)" : "CPU, bypassed (% of one core)", s, m == 2 ? "< 0.6" : "< 3.0"); } }
    std::printf ("\n%s (%d failed)\n", fails ? "FAILED" : "ALL PASSED", fails); return fails ? 1 : 0;
}

// Golden recordings of the sound. If a finished song would change, or Mac/Windows/Linux disagree, this fails.
static int golden (bool write, const char* path) {
    FILE* f = std::fopen (path, write ? "w" : "r"); if (! f) { std::fprintf (stderr, "cannot open %s\n", path); return 2; }
    double worst = 0; int count = 0;
    for (double sr : { 44100.0, 96000.0 }) for (int s = 0; s < 5; ++s) { const Buf in = material (s, sr, 2.5);
        for (double c : { 0.1, 0.5, 0.9 }) { HeatParams p; p.source = (Source) s; p.character = c; p.depth = 0.65; p.drift = 0.6; const auto o = run (in, sr, p, 480);
            for (size_t i = 997; i < o[0].size(); i += 997) { const double v = o[i & 1][i]; if (write) std::fprintf (f, "%.7f\n", v); else { double w; if (std::fscanf (f, "%lf", &w) != 1) { std::puts ("FAIL  golden file is too short"); return 1; } worst = std::max (worst, std::abs (v - w)); ++count; } } } }
    std::fclose (f); if (write) return 0;
    check (worst < 1e-4, "sound identical to the golden recording, engine 1 (dB)", db (worst), "< -80 dB"); std::printf ("%d points compared\n", count); return fails ? 1 : 0;
}

int main (int argc, char** argv) {
    ftz(); const std::string cmd = argc > 1 ? argv[1] : "";
    if (cmd == "test") return tests (argc > 2 ? argv[2] : "");
    if (cmd == "golden" && argc == 4) return golden (std::string (argv[2]) == "write", argv[3]);
    if (cmd == "render" && argc >= 4) {
        Audio a; if (! readWav (argv[2], a)) { std::fprintf (stderr, "cannot read %s\n", argv[2]); return 2; } if (a.ch.size() > 2) a.ch.resize (2);
        HeatParams p; for (int i = 4; i < argc; ++i) { const std::string s = argv[i]; const auto e = s.find ('='); const std::string k = s.substr (0, e), v = e == std::string::npos ? "" : s.substr (e + 1); const double d = std::atof (v.c_str());
            if (k == "source") { for (int q = 0; q < 5; ++q) if (v == kNames[q]) p.source = (Source) q; } else if (k == "character") p.character = d; else if (k == "depth") p.depth = d; else if (k == "drift") p.drift = d; else if (k == "mix") p.mix = d; else if (k == "output") p.outputDb = d; else if (k == "autogain") p.autoGain = d > .5; else { std::fprintf (stderr, "unknown option %s\n", argv[i]); return 2; } }
        Heat probe; probe.prepare (a.sr); const int lat = probe.latency(); const double before = loud (a.ch, a.sr);
        for (auto& c : a.ch) c.resize (c.size() + (size_t) lat, 0.f);
        a.ch = run (a.ch, a.sr, p); for (auto& c : a.ch) c.erase (c.begin(), c.begin() + lat);
        std::printf ("%s: %.2f -> %.2f LUFS (ungated)\n", argv[3], before, loud (a.ch, a.sr)); return writeWav (argv[3], a) ? 0 : 2;
    }
    std::fprintf (stderr, "usage: grave_cli test | render in.wav out.wav [key=value ...]\n"); return 2;
}
