#pragma once
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
struct Audio { double sr = 48000; std::vector<std::vector<float>> ch; int frames() const { return ch.empty() ? 0 : (int) ch[0].size(); } };
inline bool readWav (const std::string& path, Audio& a) {
    FILE* f = std::fopen (path.c_str(), "rb"); if (! f) return false;
    std::vector<uint8_t> d; uint8_t tmp[65536]; size_t r; while ((r = std::fread (tmp, 1, sizeof tmp, f)) > 0) d.insert (d.end(), tmp, tmp + r); std::fclose (f);
    if (d.size() < 44 || std::memcmp (d.data(), "RIFF", 4) || std::memcmp (d.data() + 8, "WAVE", 4)) return false;
    auto u32 = [&] (size_t p) { return (uint32_t) (d[p] | d[p+1] << 8 | d[p+2] << 16 | (uint32_t) d[p+3] << 24); }; auto u16 = [&] (size_t p) { return (int) (d[p] | d[p+1] << 8); };
    int fmt = 0, nc = 0, bits = 0; size_t p = 12;
    while (p + 8 <= d.size()) {
        const size_t len = u32 (p + 4), b = p + 8;
        if (! std::memcmp (&d[p], "fmt ", 4) && b + 16 <= d.size()) { fmt = u16 (b); nc = u16 (b + 2); a.sr = u32 (b + 4); bits = u16 (b + 14); if (fmt == 0xFFFE && len >= 26 && b + 26 <= d.size()) fmt = u16 (b + 24); }
        if (! std::memcmp (&d[p], "data", 4)) {
            const int by = bits / 8; if (nc < 1 || by < 2 || by > 4) return false;
            const size_t n = std::min (len, d.size() - b) / (size_t) (nc * by); a.ch.assign ((size_t) nc, std::vector<float> (n));
            for (size_t i = 0; i < n; ++i) for (int c = 0; c < nc; ++c) {
                const size_t q = b + (i * (size_t) nc + (size_t) c) * (size_t) by; float v;
                if (fmt == 3) { std::memcpy (&v, &d[q], 4); }
                else { int32_t s = 0; for (int k = 0; k < by; ++k) s |= (int32_t) ((uint32_t) d[q + (size_t) k] << (8 * (4 - by + k))); v = (float) (s / 2147483648.0); }
                a.ch[(size_t) c][i] = v;
            }
            return true;
        }
        p = b + len + (len & 1);
    }
    return false;
}
inline bool writeWav (const std::string& path, const Audio& a) { // 32-bit float
    FILE* f = std::fopen (path.c_str(), "wb"); if (! f) return false;
    const uint32_t nc = (uint32_t) a.ch.size(), n = (uint32_t) a.frames(), bytes = n * nc * 4;
    auto w32 = [&] (uint32_t v) { std::fwrite (&v, 4, 1, f); }; auto w16 = [&] (uint16_t v) { std::fwrite (&v, 2, 1, f); };
    std::fwrite ("RIFF", 1, 4, f); w32 (36 + bytes); std::fwrite ("WAVEfmt ", 1, 8, f); w32 (16); w16 (3); w16 ((uint16_t) nc); w32 ((uint32_t) a.sr); w32 ((uint32_t) a.sr * nc * 4); w16 ((uint16_t) (nc * 4)); w16 (32); std::fwrite ("data", 1, 4, f); w32 (bytes);
    for (uint32_t i = 0; i < n; ++i) for (uint32_t c = 0; c < nc; ++c) std::fwrite (&a.ch[c][i], 4, 1, f);
    std::fclose (f); return true;
}
