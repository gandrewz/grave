"""PREMONITION offline prototype. Usage: python3 premonition.py speech.ogg outdir
Builds a short dark song, then makes sounds arrive before each vocal phrase and snare using only the audio itself:
the detector never sees the arrangement, so landing accuracy is measured against the true start times."""
import sys, numpy as np, soundfile as sf, pyworld as pw
from scipy.signal import butter, sosfilt, fftconvolve, resample_poly, bilinear_zpk, lfilter
SR = 48000; BPM = 84; BEAT = 60 / BPM; rng = np.random.default_rng(5)
SCALE = {9, 11, 0, 2, 4, 5, 7}                      # A natural minor
hz = lambda m: 440 * 2 ** ((np.asarray(m, float) - 69) / 12)
filt = lambda x, k, f, o=2: sosfilt(butter(o, f, k, fs=SR, output='sos'), x, axis=0)
def snap(m, off): # nearest scale note to m+off, at or below
    t = int(round(m + off))
    while t % 12 not in SCALE: t -= 1
    return t
def lufs(x):
    x = x if x.ndim == 2 else np.stack([x, x], 1) / np.sqrt(2)
    b1, a1 = [1.53512485958697, -2.69169618940638, 1.19839281085285], [1, -1.69065929318241, .73248077421585]
    y = lfilter([1, -2, 1], [1, -1.99004745483398, .99007225036621], lfilter(b1, a1, x, axis=0), axis=0)
    n, h = int(.4 * SR), int(.1 * SR); e = np.array([np.sum(np.mean(y[i:i+n] ** 2, 0)) for i in range(0, len(y) - n, h)]) + 1e-12
    l = -.691 + 10 * np.log10(e); g = e[l > -70]; g = g[-.691 + 10 * np.log10(g) > -.691 + 10 * np.log10(g.mean()) - 10]; return -.691 + 10 * np.log10(g.mean())

def hall(secs, dark, pre=0): # stereo dark hall: noise with frequency-dependent decay
    n = int(secs * 1.3 * SR); t = np.arange(n) / SR; out = np.zeros((n, 2))
    for lo, hi, k in ((90, 400, 1.0), (400, 1500, .85), (1500, dark, .5)):
        out += filt(rng.normal(size=(n, 2)), 'bandpass', (lo, hi)) * np.exp(-6.9 * t / (secs * k))[:, None]
    out *= np.minimum(1, t / .012)[:, None]; return out / np.sqrt((out ** 2).sum(0).mean())
wet = lambda x, ir: np.stack([fftconvolve(x if x.ndim == 1 else x[:, c], ir[:, c]) for c in range(2)], 1)
def add(buf, x, at, g=1.0):
    a = max(0, at); b = min(len(buf), at + len(x))
    if b > a: buf[a:b] += g * (x[a - at:b - at] if x.ndim == 2 else x[a - at:b - at, None])

# ---------- the song ----------
def song(path):
    n = int(16 * BEAT * SR * 2); mix = np.zeros((n, 2)); drums = np.zeros((n, 2)); snare = np.zeros((n, 2)); voc = np.zeros(n)
    s, sr = sf.read(path); s = s if s.ndim == 1 else s[:, 0]; s = resample_poly(s, 160, int(round(sr / 300))) if sr == 24000 else resample_poly(s, SR, sr)
    s = s / np.abs(s).max(); e = np.sqrt(np.convolve(s ** 2, np.ones(960) / 960, 'same')); on = e > .035; runs = []; i = 0
    edges = np.flatnonzero(np.diff(np.r_[0, on.astype(int), 0])).reshape(-1, 2); merged = [list(edges[0])]
    for a, b in edges[1:]:
        if a - merged[-1][1] < .16 * SR: merged[-1][1] = b
        else: merged.append([a, b])
    runs = sorted((r for r in merged if r[1] - r[0] > .7 * SR), key=lambda r: r[0])
    truth = []; starts = [4, 11.5, 20, 27.5]; tunes = [[69, 72, 71, 67, 69], [67, 69, 64, 65, 64], [72, 76, 74, 71, 72], [71, 69, 67, 64, 57 + 12]]
    for k, (st, tune) in enumerate(zip(starts, tunes)):
        a, b = runs[k % len(runs)]; b = min(b, a + int(2.6 * SR)); x = s[a:b].copy(); x[-2400:] *= np.linspace(1, 0, 2400)
        f0, tt = pw.harvest(x, SR, f0_floor=60, f0_ceil=500); sp = pw.cheaptrick(x, f0, tt, SR); ap = pw.d4c(x, f0, tt, SR)
        idx = np.minimum((np.arange(len(f0)) * len(tune) / len(f0)).astype(int), len(tune) - 1); mel = np.array(tune, float)[idx] - 12
        mel = np.convolve(np.pad(mel, 10, 'edge'), np.ones(21) / 21, 'valid') + .18 * np.sin(2 * np.pi * 5.3 * tt) * np.minimum(1, tt)
        y = pw.synthesize(np.where(f0 > 0, hz(mel), 0.), sp, ap, SR); at = int(st * BEAT * SR); m = min(len(y), n - at); voc[at:at+m] += y[:m]
        q = np.sqrt(np.convolve(y ** 2, np.ones(240) / 240, 'same')); truth.append((at + int(np.argmax(q > .1 * q.max()))) / SR)
    voc = filt(voc, 'highpass', 90); voc *= .5 / np.abs(voc).max()
    ch = [[45, 57, 60, 64], [41, 57, 60, 65], [48, 55, 60, 64], [40, 55, 59, 64]]; t = np.arange(n) / SR; pad = np.zeros((n, 2))
    for i in range(8):
        a = int(i * 4 * BEAT * SR); L = int(4 * BEAT * SR) + 9600; tt = np.arange(L) / SR; env = np.minimum(1, tt / .25) * np.minimum(1, (L / SR - tt) / .2)
        for m in ch[i % 4][1:]:
            for d, p in ((-.08, 0), (.0, 1), (.09, .5)):
                w = 2 * ((hz(m + d) * tt + rng.random()) % 1) - 1; add(pad, np.stack([w * (1 - p), w * p], 1) * env[:, None], a, .05)
        sub = np.sin(2 * np.pi * hz(ch[i % 4][0] - 12) * tt) * np.exp(-tt * .9) * np.minimum(1, tt / .004); add(mix, np.tanh(1.6 * sub) * env ** .3, a, .26)
    mix += filt(pad, 'lowpass', 1300, 2) * .75; snares = []
    for b in range(32):
        a = int(b * BEAT * SR); tt = np.arange(int(.35 * SR)) / SR
        if b % 4 in (0,) or b % 8 == 6.0: add(drums, np.sin(2 * np.pi * (48 * tt + 5 * (1 - np.exp(-tt * 35)))) * np.exp(-tt * 9), a, .5)
        if b % 4 == 2: add(snare, (filt(rng.normal(size=len(tt)), 'bandpass', (900, 9000)) * np.exp(-tt * 20) * .5 + np.sin(2 * np.pi * 190 * tt) * np.exp(-tt * 30) * .6), a, .42); snares.append(b * BEAT)
        for h in (0, .5): add(drums, filt(rng.normal(size=2400), 'highpass', 7500) * np.exp(-np.arange(2400) / 420), a + int(h * BEAT * SR), .05)
    return mix + drums, voc, snare, truth, snares

# ---------- the effect ----------
def landings(x, gap):  # moments where sound starts after at least `gap` seconds of quiet
    m = x if x.ndim == 1 else x.mean(1); h = 48; e = np.sqrt(np.convolve(m ** 2, np.ones(240) / 240, 'same'))[::h]; hi = .1 * np.percentile(e, 99.5); out = []; last = -1e9
    for i, v in enumerate(e):
        if v > hi:
            if (i - last) * h / SR > gap:
                loc = .1 * e[i:i + int(.25 * SR / h)].max(); j = i + int(np.argmax(e[i:i + 250] > loc)); out.append(j * h / SR)
            last = i
    return out
def rise(r, power):  # flatten the wash, then impose a curve that can only peak at the landing
    L = len(r); w = 2401; m = np.pad((r ** 2).sum(1), w // 2, 'reflect'); e = np.sqrt(np.convolve(m, np.ones(w) / w, 'valid')); r = r / np.maximum(e, .02 * e.max())[:, None]
    u = np.linspace(0, 1, L); c = u ** power * (.55 + .45 * np.exp((u - 1) * L / SR / .06)); return r * c[:, None] / np.sqrt(.5)
def swell(seg, beats, ir, end):  # reverse the hall of the coming sound; its loudest instant sits on the landing
    w = wet(seg, ir); L = int(beats * BEAT * SR); w = w[:L + len(seg)]; e = np.convolve((w ** 2).sum(1), np.ones(480) / 480, 'same'); p = int(np.argmax(e))
    r = w[p:p + L]; r = np.vstack([r, np.zeros((L - len(r), 2))])[::-1]; return rise(r, 1.7)
def premonition(x, kind):
    n = len(x); mono = x if x.ndim == 1 else x.mean(1); stems = {k: np.zeros((n + 4800, 2)) for k in ('swell', 'whisper', 'shadow')}; T = landings(x, .3 if kind == 'vocal' else .5)
    big, near = hall(2.6 if kind == 'vocal' else 1.4, 5200), hall(.9, 7000)
    for k, t in enumerate(T):
        a = int(t * SR); seg = mono[a:a + int(.42 * SR)].copy(); seg[-4800:] *= np.linspace(1, 0, 4800); room = (t - (T[k - 1] if k else 0)) / BEAT
        lvl = np.sqrt((mono[a:a + int(.3 * SR)] ** 2).mean()); land = lambda y: np.vstack([y[:-96], y[-96:] * np.linspace(1, 0, 96)[:, None]])
        if kind == 'snare': add(stems['swell'], land(swell(seg, 1, big, a)), a - int(BEAT * SR), lvl * .33); continue
        b = min(2, room); add(stems['swell'], land(swell(seg, b, big, a)), a - int(b * BEAT * SR), lvl * .62)
        word = mono[a:a + int(.95 * SR)]; f0, tt = pw.harvest(word, SR, f0_floor=60, f0_ceil=700); sp = pw.cheaptrick(word, f0, tt, SR); ap = pw.d4c(word, f0, tt, SR)
        ghost = pw.synthesize(np.zeros_like(f0), sp, np.ones_like(ap), SR); ghost = filt(ghost, 'highpass', 700); ghost /= np.sqrt((ghost ** 2).mean()) + 1e-9
        for j, (back, g) in enumerate(((2, .22), (1.5, .3), (1, .42), (.5, .55))):  # fragments of the coming word, closer and louder
            L = int((.5 if j < 3 else .5) * BEAT * SR); c = ghost[:L].copy(); f = np.minimum(1, np.arange(len(c)) / 1500) * np.minimum(1, (len(c) - np.arange(len(c))) / 1500); c *= f
            p = .18 if j % 2 else .82; y = np.stack([c * np.sqrt(1 - p), c * np.sqrt(p)], 1); y = np.vstack([y, np.zeros((9600, 2))]); y += .55 * wet(c, near)[:len(y)] if len(c) + len(near) >= len(y) else 0
            stop = int(back * BEAT * SR); y = y[:stop]; y[-240:] *= np.linspace(1, 0, 240)[:, None] if len(y) >= 240 else 1; add(stems['whisper'], y, a - stop, lvl * g * .33)
        v = f0[f0 > 0]
        if len(v) > 20:                                                         # a held vowel in key, rising out of the dark into the note
            note = 69 + 12 * np.log2(np.median(v[:60]) / 440); root = snap(note + .5, 0); fr = np.flatnonzero(f0 > 0)[:80]; env = np.median(sp[fr], 0); L = int(2 * BEAT * SR); nf = int(L / SR / .005) + 2; tf = np.arange(nf) * .005; y = np.zeros((L, 2))
            for m, p, g in ((root - 12, .5, 1.), (snap(root, -5) , .2, .6), (root, .8, .5)):
                f = hz(m + .12 * np.sin(2 * np.pi * 4.7 * tf + m) - 2.0 * np.exp(-tf * 3)); q = pw.synthesize(f, np.tile(env, (nf, 1)), np.tile(np.median(ap[fr], 0) * .5, (nf, 1)), SR)[:L]; q = np.pad(q, (0, L - len(q))); q /= np.sqrt((q ** 2).mean()) + 1e-9
                y += g * np.stack([q * np.sqrt(1 - p), q * np.sqrt(p)], 1)
            y = .35 * y + .9 * wet(filt(y, 'lowpass', 2600), hall(1.2, 3500))[:L]; y = rise(y, 2.2)
            keep = int(b * BEAT * SR); add(stems['shadow'], land(y[-keep:]), a - keep, lvl * .30)
    return {k: v[:n] for k, v in stems.items()}, T

if __name__ == '__main__':
    out = sys.argv[2]; bed, voc, snare, tv, ts = song(sys.argv[1]); room = .10 * wet(voc, hall(1.8, 4500))[:len(voc)] * 1.0
    V, Tv = premonition(voc, 'vocal'); S, Ts = premonition(snare, 'snare'); vs = np.stack([voc, voc], 1); pre = sum(V.values()); ps = S['swell']
    err = [1000 * (min(Tv, key=lambda q: abs(q - t)) - t) for t in tv]; es = [1000 * (min(Ts, key=lambda q: abs(q - t)) - t) for t in ts]
    print('vocal phrases found %d of %d, start error ms: %s' % (len(Tv), len(tv), np.round(err, 1))); print('snares found %d of %d, worst start error %.1f ms' % (len(Ts), len(ts), max(map(abs, es))))
    for name, st, T in (('vocal swell', V['swell'], Tv), ('vocal shadow', V['shadow'], Tv), ('vocal, all layers', pre, Tv), ('snare', ps, Ts)):
        r = []
        for t in T:
            a = int(t * SR); w = st[a - int(1 * BEAT * SR):a + 9600]; e = np.sqrt(np.convolve((w ** 2).sum(1), np.ones(480) / 480, 'same')); r.append((1000 * (np.argmax(e) / SR - BEAT), 20 * np.log10(e[int(BEAT * SR) + 960:].max() / e.max() + 1e-9)))
        print(name, 'peak relative to landing ms:', np.round([q[0] for q in r], 1), '| left over 20 ms after landing, dB:', np.round([q[1] for q in r], 0).max())
    files = {'1_vocal_before': vs + room, '1_vocal_after': vs + room + pre, '2_song_before': bed + snare + vs + room, '2_song_after': bed + snare + vs + room + pre + ps, '3_only_the_premonition': pre + ps}
    scaled = {k: x * 10 ** ((-16 - lufs(x)) / 20) for k, x in files.items()}
    for a in ('1_vocal', '2_song', '3_only_the_premonition'): # one shared trim per pair keeps the loudness match and leaves 1 dB of headroom
        ks = [k for k in scaled if k.startswith(a)]; g = min(1, .89 / max(np.abs(scaled[k]).max() for k in ks))
        for k in ks: sf.write(f'{out}/{k}.wav', (scaled[k] * g).astype(np.float32), SR, 'PCM_24'); print(k, 'LUFS %.2f peak %.2f' % (lufs(scaled[k] * g), np.abs(scaled[k] * g).max()))
