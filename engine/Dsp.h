// GRAVE engine building blocks. Plain C++17, no framework, no allocation after prepare().
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <vector>

#if defined(__aarch64__) || defined(_M_ARM64)
 #include <arm_neon.h>
#elif defined(__SSE2__) || defined(_M_X64)
 #include <emmintrin.h>
#endif

namespace grave {

// Dot product: NEON on Apple Silicon, SSE2 on Intel/AMD, plain C++ anywhere else.
inline double dot (const double* a, const double* b, int n) {
    double r = 0; int i = 0;
   #if defined(__aarch64__) || defined(_M_ARM64)
    float64x2_t s0 = vdupq_n_f64 (0), s1 = s0;
    for (; i + 4 <= n; i += 4) { s0 = vaddq_f64 (s0, vmulq_f64 (vld1q_f64 (a + i), vld1q_f64 (b + i))); s1 = vaddq_f64 (s1, vmulq_f64 (vld1q_f64 (a + i + 2), vld1q_f64 (b + i + 2))); }
    r = vaddvq_f64 (vaddq_f64 (s0, s1));
   #elif defined(__SSE2__) || defined(_M_X64)
    __m128d s0 = _mm_setzero_pd(), s1 = s0;
    for (; i + 4 <= n; i += 4) { s0 = _mm_add_pd (s0, _mm_mul_pd (_mm_loadu_pd (a + i), _mm_loadu_pd (b + i))); s1 = _mm_add_pd (s1, _mm_mul_pd (_mm_loadu_pd (a + i + 2), _mm_loadu_pd (b + i + 2))); }
    s0 = _mm_add_pd (s0, s1); r = _mm_cvtsd_f64 (_mm_add_sd (s0, _mm_unpackhi_pd (s0, s0)));
   #endif
    for (; i < n; ++i) r += a[i] * b[i];
    return r;
}

constexpr double kPi = 3.14159265358979323846;
constexpr int kTick = 32;       // control-rate chunk; independent of the host's block size
constexpr int kMaxOs = 8;

inline double dbToGain (double db) { return std::pow (10.0, db * 0.05); }
inline double clamp01 (double x)   { return x < 0 ? 0 : (x > 1 ? 1 : x); }
inline double smoothstep (double x){ x = clamp01 (x); return x * x * (3 - 2 * x); }

// Control-rate one-pole smoother, stepped once per tick.
struct Smooth {
    double v = 0, target = 0, k = 1;
    void prepare (double tickRate, double ms) { k = 1 - std::exp (-1.0 / (tickRate * ms * 0.001)); }
    void snap (double x) { v = target = x; }
    double step() { v += (target - v) * k; if (std::abs (target - v) < 1e-7) v = target; return v; }
};

struct OnePole { // trapezoidal one-pole low-pass
    double s = 0;
    static double coef (double hz, double sr) { const double g = std::tan (kPi * std::min (hz, 0.45 * sr) / sr); return g / (1 + g); }
    double lp (double x, double c) { const double u = (x - s) * c; const double y = u + s; s = y + u; return y; }
    void reset() { s = 0; }
};

struct Biquad { // transposed direct form II
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
    double tick (double x) { const double y = b0 * x + z1; z1 = b1 * x - a1 * y + z2; z2 = b2 * x - a2 * y; return y; }
    void reset() { z1 = z2 = 0; }
    void lowpass (double hz, double q, double sr) {
        const double w = 2 * kPi * hz / sr, c = std::cos (w), al = std::sin (w) / (2 * q), a = 1 + al;
        b0 = (1 - c) / 2 / a; b1 = (1 - c) / a; b2 = b0; a1 = -2 * c / a; a2 = (1 - al) / a;
    }
    void highpass (double hz, double q, double sr) {
        const double w = 2 * kPi * hz / sr, c = std::cos (w), al = std::sin (w) / (2 * q), a = 1 + al;
        b0 = (1 + c) / 2 / a; b1 = -(1 + c) / a; b2 = b0; a1 = -2 * c / a; a2 = (1 - al) / a;
    }
    void highshelf (double hz, double q, double db, double sr) {
        const double A = std::pow (10.0, db / 40), w = 2 * kPi * hz / sr, c = std::cos (w), al = std::sin (w) / (2 * q), r = 2 * std::sqrt (A) * al;
        const double a = (A + 1) - (A - 1) * c + r;
        b0 = A * ((A + 1) + (A - 1) * c + r) / a; b1 = -2 * A * ((A - 1) + (A + 1) * c) / a; b2 = A * ((A + 1) + (A - 1) * c - r) / a;
        a1 = 2 * ((A - 1) - (A + 1) * c) / a; a2 = ((A + 1) - (A - 1) * c - r) / a;
    }
};

// ITU-R BS.1770 K-weighting.
struct KWeight {
    Biquad shelf, hp;
    void prepare (double sr) { shelf.highshelf (1681.97, 0.7072, 4.0, sr); hp.highpass (38.135, 0.5003, sr); reset(); }
    double tick (double x) { return hp.tick (shelf.tick (x)); }
    void reset() { shelf.reset(); hp.reset(); }
};

// Linear-phase half-band 2x stage. Length L = 4k+3; round-trip delay is L-1 samples at the high rate.
class HalfBand {
public:
    void design (int length, double beta) {
        L = length; K = (L + 1) / 2; centre = (L - 1) / 2;
        taps.assign ((size_t) K, 0.0);
        double sum = 0;
        for (int j = 0; j < K; ++j) {
            const double t = 2 * j - centre;
            const double r = t / (centre + 1.0);
            taps[(size_t) j] = std::sin (kPi * t / 2) / (kPi * t) * bessel (beta * std::sqrt (1 - r * r)) / bessel (beta);
            sum += taps[(size_t) j];
        }
        for (auto& t : taps) t *= 0.5 / sum;
        const size_t cap = (size_t) (L + 2 * kTick * kMaxOs + 8);
        up.assign (cap, 0.0); dn.assign (cap, 0.0); dnOdd.assign (cap, 0.0);
    }
    void reset() { std::fill (up.begin(), up.end(), 0.0); std::fill (dn.begin(), dn.end(), 0.0); std::fill (dnOdd.begin(), dnOdd.end(), 0.0); }
    // n input samples -> 2n
    void upsample (const double* in, double* out, int n) {
        const int h = K; // history
        double* b = up.data();
        std::copy (in, in + n, b + h);
        for (int i = 0; i < n; ++i) {
            const double* x = b + h + i - (K - 1);
            out[2 * i] = 2 * dot (taps.data(), x, K); // symmetric, so direction is irrelevant
            out[2 * i + 1] = b[h + i - (centre - 1) / 2];
        }
        std::copy (b + n, b + n + h, b);
    }
    // 2n input samples -> n. Even and odd phases are kept apart so the filter reads contiguous memory.
    void downsample (const double* in, double* out, int n) {
        const int h = K;
        double* e = dn.data(); double* o = dnOdd.data();
        for (int i = 0; i < n; ++i) { e[h + i] = in[2 * i]; o[h + i] = in[2 * i + 1]; }
        for (int i = 0; i < n; ++i) out[i] = dot (taps.data(), e + h + i - (K - 1), K) + 0.5 * o[h + i - (centre + 1) / 2];
        std::copy (e + n, e + n + h, e); std::copy (o + n, o + n + h, o);
    }
    int length() const { return L; }
private:
    static double bessel (double x) { double s = 1, t = 1; for (int k = 1; k < 40; ++k) { t *= (x / (2 * k)) * (x / (2 * k)); s += t; } return s; }
    int L = 0, K = 0, centre = 0;
    std::vector<double> taps, up, dn, dnOdd;
};

// Power-of-two oversampler whose round trip is a whole number of base-rate samples.
class Oversampler {
public:
    void prepare (double sr) {
        stages = sr < 50000 ? 3 : (sr < 100000 ? 2 : 1);
        static const int len[3] = { 127, 31, 19 };
        for (int s = 0; s < stages; ++s) st[(size_t) s].design (len[s], 9.5);
        const int f = factor();
        int d = 0; // in high-rate samples
        for (int s = 0; s < stages; ++s) d += (len[s] - 1) * (f >> (s + 1));
        pad = (f - d % f) % f;
        lat = (d + pad) / f;
        reset();
    }
    void reset() { for (int s = 0; s < stages; ++s) st[(size_t) s].reset(); padBuf.fill (0.0); }
    int factor() const { return 1 << stages; }
    int latency() const { return lat; }
    void up (const double* in, double* out, int n) {
        const double* src = in; int m = n;
        for (int s = 0; s < stages; ++s) {
            double* dst = s == stages - 1 ? out : tmp[(size_t) s].data();
            st[(size_t) s].upsample (src, dst, m); src = dst; m *= 2;
        }
    }
    void down (double* in, double* out, int n) { // 'in' needs 'pad' writable slack after its end
        const int N = n * factor();
        if (pad > 0) {
            std::array<double, kMaxOs> keep {};
            std::copy (in + N - pad, in + N, keep.begin());
            std::copy_backward (in, in + N - pad, in + N);
            std::copy (padBuf.begin(), padBuf.begin() + pad, in);
            padBuf = keep;
        }
        const double* src = in; int m = N / 2;
        for (int s = stages - 1; s >= 0; --s) {
            double* dst = s == 0 ? out : tmp[(size_t) (s - 1)].data();
            st[(size_t) s].downsample (src, dst, m); src = dst; m /= 2;
        }
    }
private:
    int stages = 3, pad = 0, lat = 0;
    std::array<HalfBand, 3> st;
    std::array<double, kMaxOs> padBuf {};
    std::array<std::array<double, kTick * kMaxOs>, 2> tmp {};
};

// Delay line with windowed-sinc fractional reads (16 taps, flat to about 0.42 fs).
class SincDelay {
public:
    static constexpr int kTaps = 16, kPhases = 512;
    void prepare (int maxDelay) {
        int n = 1; while (n < maxDelay + kTaps + kTick + 8) n <<= 1;
        buf.assign ((size_t) (n + kTaps), 0.0); mask = n - 1; w = 0;
        if (table.empty()) {
            table.resize ((size_t) ((kPhases + 1) * kTaps));
            for (int p = 0; p <= kPhases; ++p) {
                const double fr = (double) p / kPhases; double sum = 0;
                double* t = table.data() + p * kTaps;
                for (int i = 0; i < kTaps; ++i) {
                    const double x = i - (kTaps / 2 - 1) - fr;
                    const double c = std::cos (kPi * x / kTaps);
                    t[kTaps - 1 - i] = (std::abs (x) < 1e-9 ? 1.0 : std::sin (kPi * x) / (kPi * x)) * c * c; sum += t[kTaps - 1 - i];
                }
                for (int i = 0; i < kTaps; ++i) t[i] /= sum;
            }
        }
    }
    void reset() { std::fill (buf.begin(), buf.end(), 0.0); }
    void push (double x) { w = (w + 1) & mask; buf[(size_t) w] = x; if (w < kTaps) buf[(size_t) (w + mask + 1)] = x; }
    double at (int d) const { return buf[(size_t) ((w - d) & mask)]; }
    double read (double d) const { // d >= kTaps/2
        const int di = (int) d; const double fr = d - di;
        const double pf = fr * kPhases; const int p = (int) pf; const double q = pf - p;
        const double* a = table.data() + p * kTaps; const double* b = a + kTaps;
        const double* x = buf.data() + ((w - di - kTaps / 2) & mask); // oldest of the 16 samples
        return dot (a, x, kTaps) * (1 - q) + dot (b, x, kTaps) * q;
    }
private:
    std::vector<double> buf, table; int mask = 0, w = 0;
};

} // namespace grave
