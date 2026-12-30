#include "Heat.h"

namespace grave {

Heat::Voice Heat::voiceFor (Source s)
{
    //                         maxDrive preShelf drift  sub  mono  bias  bump
    switch (s) {
        case Source::Vocal:   return { 26.0,  4.0,  1.00, 0.00, 0.0, 0.30, 0.0 };
        case Source::Synth:   return { 28.0,  6.0,  1.00, 0.00, 0.0, 0.35, 2.0 };
        case Source::Drums:   return { 24.0,  5.0,  0.15, 0.35, 0.0, 0.20, 2.0 };
        case Source::Eight08: return { 32.0,  3.0,  0.25, 1.00, 1.0, 0.45, 0.0 };
        case Source::Bus:     return { 16.0,  4.0,  0.45, 0.60, 0.5, 0.20, 1.0 };
    }
    return { 26.0, 4.0, 1.0, 0.0, 0.0, 0.3, 0.0 };
}

void Heat::prepare (double sampleRate)
{
    sr = sampleRate;
    centre = (int) std::ceil (sr * 0.0042);
    for (int c = 0; c < 2; ++c) {
        os[(size_t) c].prepare (sr);
        line[(size_t) c].prepare (centre * 2 + os[0].latency() + 64);
        kDry[(size_t) c].prepare (sr); kWet[(size_t) c].prepare (sr);
        for (int i = 0; i < 2; ++i) {
            subWet[(size_t) c][(size_t) i].lowpass (95, 0.7071, sr);
            subDry[(size_t) c][(size_t) i].lowpass (95, 0.7071, sr);
        }
    }
    sideLp.lowpass (120, 0.7071, sr);
    const double tr = sr / kTick;
    for (auto* s : { &sChar, &sDepth, &sDrift, &sMix, &sOut, &sDrive, &sShelf, &sDriftScale, &sSub, &sMono, &sBias, &sBump, &sAuto }) s->prepare (tr, 25);
    cPre = OnePole::coef (3800, sr);
    cBumpA = OnePole::coef (130, sr); cBumpB = OnePole::coef (45, sr);
    cDc = OnePole::coef (5, sr);
    delayK = 1 - std::exp (-1.0 / (sr * 0.03));
    reset();
}

void Heat::reset()
{
    for (int c = 0; c < 2; ++c) {
        const auto i = (size_t) c;
        os[i].reset(); line[i].reset(); pre[i].reset(); post[i].reset(); dc[i].reset(); bumpA[i].reset(); bumpB[i].reset();
        kDry[i].reset(); kWet[i].reset(); px[i] = 0; pb[i] = 0; delay[i] = driftTarget[i] = centre;
        for (auto& f : subWet[i]) f.reset();
        for (auto& f : subDry[i]) f.reset();
    }
    sideLp.reset();
    level2 = dbToGain (-18) * dbToGain (-18); dryE = wetE = 0; seen = 0; corr = 1; accLevel = accDry = accWet = 0; tickPos = 0; satAmount = 0; warm = 0; songTime = 0; primed = false;
    snapAll();
}

void Heat::setTargets()
{
    const Voice v = voiceFor (params.source);
    sChar.target = clamp01 (params.character); sDepth.target = clamp01 (params.depth); sDrift.target = clamp01 (params.drift);
    sMix.target = clamp01 (params.mix); sOut.target = params.outputDb; sByp.target = params.bypass || (warm > 0) ? 1 : 0; sAuto.target = params.autoGain ? 1 : 0;
    sDrive.target = v.maxDrive; sShelf.target = v.preShelf; sDriftScale.target = v.drift; sSub.target = v.sub; sMono.target = v.monoSub; sBias.target = v.bias; sBump.target = v.bump;
}

void Heat::snapAll()
{
    setTargets();
    for (auto* s : { &sChar, &sDepth, &sDrift, &sMix, &sOut, &sDrive, &sShelf, &sDriftScale, &sSub, &sMono, &sBias, &sBump, &sByp, &sAuto }) s->snap (s->target);
    a = b = computeControls (true);
}

// Expected level change of the shaper for programme material at the tracked level (Laplacian amplitudes).
// Feed-forward: it moves with the knobs instantly, so sweeping DEPTH never jumps in volume.
double Heat::prior (const Ctl& c) const
{
    static const auto nodes = [] { std::array<double, 24> n {}; for (int i = 0; i < 24; ++i) n[(size_t) i] = -std::log (1 - (i + 0.5) / 24.0); return n; }();
    const double s = std::sqrt (level2 / 2) * c.drive;
    double in = 0, out = 0, dcSum = 0; const double sb = c.bias / std::sqrt (1 + c.bias * c.bias);
    for (double e : nodes) for (double sign : { -1.0, 1.0 }) {
        const double x = sign * e * s;
        const double y = c.tape * x / std::sqrt (1 + x * x) + c.tube * ((x + c.bias) / std::sqrt (1 + (x + c.bias) * (x + c.bias)) - sb) + c.clip * std::clamp (x, -1.0, 1.0);
        in += x * x; out += y * y; dcSum += y;
    }
    const double m = dcSum / 48.0;
    out = std::max (out - 48 * m * m, 1e-12);
    return std::sqrt (in / out) / c.drive;
}

Heat::Ctl Heat::computeControls (bool snap)
{
    if (! snap)
        for (auto* s : { &sChar, &sDepth, &sDrift, &sMix, &sOut, &sDrive, &sShelf, &sDriftScale, &sSub, &sMono, &sBias, &sBump, &sAuto }) s->step();
    if (! snap) { const double d = kTick / (sr * 0.024); sByp.v += std::clamp (sByp.target - sByp.v, -d, d); }
    const double ch = sChar.v, d = sDepth.v;
    Ctl c {};
    c.drive = dbToGain (-14 + d * (sDrive.v + 14));
    c.tape = 1 - smoothstep (ch * 2); c.clip = smoothstep (ch * 2 - 1); c.tube = 1 - c.tape - c.clip;
    c.bias = sBias.v * (0.3 + 0.7 * d);
    const double comp = prior (c) * corr;
    // Auto Gain off still removes most of the raw drive so the switch can never blast the speakers.
    const double manual = std::pow (c.drive, -0.65);
    c.gain = std::pow (comp, sAuto.v) * std::pow (manual, 1 - sAuto.v);
    c.mix = sMix.v; c.out = dbToGain (sOut.v); c.byp = smoothstep (sByp.v); c.sub = sSub.v; c.mono = sMono.v;

    const double emph = d * sShelf.v;
    gPre = dbToGain (emph);
    const double undo = 1 - 0.75 * smoothstep (ch);          // DUSK undoes the emphasis, CHROME keeps the ice
    gPost = dbToGain (-emph * undo - 6.0 * d * (1 - smoothstep (ch * 1.6)));
    cPostPole = OnePole::coef (3800 / std::max (0.25, dbToGain (emph * undo)), sr);
    bumpG = (dbToGain (sBump.v * d * c.tape) - 1);
    return c;
}

void Heat::process (float* const* io, int channels, int n)
{
    setTargets();
    if (! primed) { snapAll(); primed = true; }
    for (int o = 0; o < n;) {
        const int m = std::min (kTick - tickPos, n - o);
        runTick (io, std::min (channels, 2), o, m);
        o += m; tickPos += m;
        if (tickPos == kTick) { tickPos = 0; endTick (std::min (channels, 2)); a = b; b = computeControls (false); }
    }
}

// Slow, irregular tape movement, a pure function of song time. Worst case about 25 cents.
void Heat::updateDrift()
{
    const double amt = sDrift.v * sDriftScale.v * sr * 0.001, t = songTime;
    for (int c = 0; c < 2; ++c) {
        const double ph = c * 0.9 * (1 - sMono.v);
        driftTarget[(size_t) c] = centre + amt * (1.45 * std::sin (2 * kPi * 0.53 * t + ph) + 0.8 * std::sin (2 * kPi * 0.87 * t + 1.7 + ph * 1.6)
                                                + 1.0 * std::sin (2 * kPi * 0.29 * t + 4.1 - ph) + 0.030 * std::sin (2 * kPi * 6.1 * t + 0.5 + ph));
    }
}

// Once per tick: level tracking for the auto gain (gated, quick to settle, then slow) and a slow loudness trim.
void Heat::endTick (int channels)
{
    const double dt = kTick / sr, norm = 1.0 / (kTick * channels);
    if (accLevel * norm > 1e-6) {
        seen = std::min (seen + dt, 3.0);
        level2 += (accLevel * norm - level2) * (1 - std::exp (-dt / std::max (0.15, seen)));
    }
    if (accDry * norm > 1e-6 && params.autoGain) {
        const double k = 1 - std::exp (-dt / std::max (0.3, seen));
        dryE += (accDry - dryE) * k;
        wetE += (accWet / (corr * corr) - wetE) * k; // measured relative to the feed-forward estimate alone
        const double want = std::clamp (std::sqrt ((dryE + 1e-9) / (wetE + 1e-9)), 0.35, 2.0);
        corr += (want - corr) * (1 - std::exp (-dt / 0.4));
    }
    accLevel = accDry = accWet = 0;

    // Coming out of bypass: run the wet path silently until its filters hold current audio, then fade it in.
    const bool idle = a.byp >= 1 && b.byp >= 1;
    if (params.bypass) warm = idle ? kWarm : 0;
    else if (warm > 0) --warm;
}

// The ADAA quotient (F(x1)-F(x0))/(x1-x0), falling back to f(midpoint) when the step is tiny.
void shapeBlock (const double* x, double x0, const double* wTape, const double* wTube, const double* wClip, const double* bias, double b0, double* y, int n);

void Heat::runTick (float* const* io, int channels, int offset, int n)
{
    const bool active = a.byp < 1 || b.byp < 1 || (! params.bypass && warm > 0);
    const int f = os[0].factor(), N = n * f, lat = latency();
    double driveR[kTick * kMaxOs], wt[kTick * kMaxOs], wu[kTick * kMaxOs], wc[kTick * kMaxOs], bi[kTick * kMaxOs];
    const double inc = 1.0 / (kTick * f);
    if (active) for (int i = 0; i < N; ++i) {
        const double t = (tickPos * f + i) * inc;
        driveR[i] = a.drive + t * (b.drive - a.drive); wt[i] = a.tape + t * (b.tape - a.tape); wu[i] = a.tube + t * (b.tube - a.tube);
        wc[i] = a.clip + t * (b.clip - a.clip); bi[i] = a.bias + t * (b.bias - a.bias);
    }

    if (tickPos == 0 && active) updateDrift();

    bool ok = true;
    for (int c = 0; c < channels; ++c) {
        const auto ci = (size_t) c;
        double* w = wet[ci].data(); double* dr = dry[ci].data();
        double p = delay[ci];
        for (int i = 0; i < n; ++i) {
            double x = io[c][offset + i];
            if (! std::isfinite (x)) x = 0;
            x = std::clamp (x, -16.0, 16.0);
            line[ci].push (x);
            dr[i] = line[ci].at (lat);
            if (! active) continue;
            p += (driftTarget[ci] - p) * delayK;
            const double v = std::abs (p - centre) < 1e-6 ? line[ci].at (centre) : line[ci].read (p);
            const double lo = pre[ci].lp (v, cPre);
            w[i] = lo + gPre * (v - lo);
        }
        delay[ci] = p;
    }
    songTime += n / sr;

    if (active) for (int c = 0; c < channels; ++c) for (int i = 0; i < n; ++i) accLevel += wet[(size_t) c][(size_t) i] * wet[(size_t) c][(size_t) i];

    double sat = 0;
    if (active) for (int c = 0; c < channels; ++c) {
        const auto ci = (size_t) c;
        double* h = hi[ci].data(); double* w = wet[ci].data();
        os[ci].up (w, h, n);
        for (int i = 0; i < N; ++i) h[i] *= driveR[i];
        const double last = h[N - 1];
        double y[kTick * kMaxOs + 16];
        shapeBlock (h, px[ci], wt, wu, wc, bi, pb[ci], y, N);
        for (int i = 0; i < N; i += f) sat = std::max (sat, std::abs (h[i]) - std::abs (y[i]));
        px[ci] = last; pb[ci] = bi[N - 1];
        os[ci].down (y, w, n);
        for (int i = 0; i < n; ++i) {
            const double t = (tickPos + i) / (double) kTick;
            const double lo = post[ci].lp (w[i], cPostPole);
            double v = lo + gPost * (w[i] - lo);
            const double bump = bumpA[ci].lp (v, cBumpA); v += bumpG * (bump - bumpB[ci].lp (bump, cBumpB));
            v -= dc[ci].lp (v, cDc);
            v *= a.gain + t * (b.gain - a.gain);
            // Sub protection: swap everything under ~95 Hz for the clean original.
            const double sw = subWet[ci][1].tick (subWet[ci][0].tick (v)), sd = subDry[ci][1].tick (subDry[ci][0].tick (dry[ci][(size_t) i]));
            w[i] = v + (a.sub + t * (b.sub - a.sub)) * (sd - sw);
            if (! std::isfinite (w[i])) { ok = false; w[i] = 0; }
        }
    }
    satAmount = std::max (sat, 0.0);

    if (active && channels == 2) for (int i = 0; i < n; ++i) { // mono the low side for 808 / Bus
        const double t = (tickPos + i) / (double) kTick, m = a.mono + t * (b.mono - a.mono);
        const double side = 0.5 * (wet[0][(size_t) i] - wet[1][(size_t) i]);
        const double lowSide = sideLp.tick (side) * m;
        wet[0][(size_t) i] -= lowSide; wet[1][(size_t) i] += lowSide;
    }

    if (active) for (int c = 0; c < channels; ++c) for (int i = 0; i < n; ++i) {
        const double kd = kDry[(size_t) c].tick (dry[(size_t) c][(size_t) i]), kw = kWet[(size_t) c].tick (wet[(size_t) c][(size_t) i]);
        accDry += kd * kd; accWet += kw * kw;
    }

    if (! ok) { const double st = songTime; reset(); primed = true; songTime = st; }

    for (int c = 0; c < channels; ++c) for (int i = 0; i < n; ++i) {
        const double t = (tickPos + i) / (double) kTick;
        const double mix = a.mix + t * (b.mix - a.mix), out = a.out + t * (b.out - a.out), byp = a.byp + t * (b.byp - a.byp);
        const double d = dry[(size_t) c][(size_t) i];
        const double y = active ? (d + mix * (wet[(size_t) c][(size_t) i] - d)) * out : d;
        io[c][offset + i] = (float) (byp >= 1 ? d : y + byp * (d - y));
    }
}

void shapeBlock (const double* x, double x0, const double* wTape, const double* wTube, const double* wClip, const double* bias, double b0, double* y, int n)
{
    constexpr double eps = 1e-5;
    double buf[kTick * kMaxOs + 1]; buf[0] = x0; std::copy (x, x + n, buf + 1);
    const double* p = buf; const double* q = buf + 1;
    const bool tape = wTape[0] > 0 || wTape[n - 1] > 0, tube = wTube[0] > 0 || wTube[n - 1] > 0, clip = wClip[0] > 0 || wClip[n - 1] > 0;
    for (int i = 0; i < n; ++i) y[i] = 0;
    // s(x) = x/sqrt(1+x^2), S(x) = sqrt(1+x^2). (S1-S0)/(x1-x0) = (x1+x0)/(S1+S0): exact, and no division by a tiny step.
    if (tape) {
        double S[kTick * kMaxOs + 1]; for (int i = 0; i <= n; ++i) S[i] = std::sqrt (1 + buf[i] * buf[i]);
        for (int i = 0; i < n; ++i) y[i] += wTape[i] * (q[i] + p[i]) / (S[i + 1] + S[i]);
    }
    if (tube) { // the bias moves with the signal, so one square root per sample covers both ends of the step
        double u[kTick * kMaxOs + 1], S[kTick * kMaxOs + 1]; u[0] = x0 + b0;
        for (int i = 0; i < n; ++i) u[i + 1] = x[i] + bias[i];
        for (int i = 0; i <= n; ++i) S[i] = std::sqrt (1 + u[i] * u[i]);
        const double r0 = bias[0] / std::sqrt (1 + bias[0] * bias[0]), r1 = bias[n - 1] / std::sqrt (1 + bias[n - 1] * bias[n - 1]);
        for (int i = 0; i < n; ++i) y[i] += wTube[i] * ((u[i + 1] + u[i]) / (S[i + 1] + S[i]) - (r0 + (r1 - r0) * i / n));
    }
    if (clip) for (int i = 0; i < n; ++i) {
        const double au = std::abs (q[i]), av = std::abs (p[i]), dx = q[i] - p[i];
        const double Fu = au < 1 ? 0.5 * q[i] * q[i] : au - 0.5, Fv = av < 1 ? 0.5 * p[i] * p[i] : av - 0.5;
        const double mid = std::min (1.0, std::max (-1.0, 0.5 * (q[i] + p[i])));
        const bool tiny = std::abs (dx) < eps;
        y[i] += wClip[i] * (tiny ? mid : (Fu - Fv) / (tiny ? 1.0 : dx));
    }
}

} // namespace grave
