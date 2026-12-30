# GRAVE: one-page spec

**Promise:** impossible, instant, mine. For Grave and friends, mainly on a Mac in Ableton Live; Windows build kept for friends.

## Signal flow
```
in -> [CRYPT writer] -> HEAT -> (0.2: PREMONITION + SPACE) -> auto gain -> mix -> output
           |                         ^
           +-- song-position memory -+-- other GRAVE instances (same Live process)
```
HEAT today: drift (delay driven by song time) -> pre-shelf -> 8x oversampling -> tape/tube/clip blend with antiderivative
anti-aliasing -> post-shelf -> feed-forward auto gain plus slow K-weighted trim -> clean-sub swap -> mix. Fixed latency, about 5.7 ms.

- `engine/` is plain C++ with no framework. The plugin and `grave_cli` run the same code, so tests test what ships.
- State advances on a fixed 32-sample clock, so buffer size cannot change the sound.

## THE CRYPT (0.2)
Audio is stored in blocks keyed by song sample position, per instance ID, with a content hash per block. Writer: audio thread copies
into a preallocated ring, a background thread files it. Reader: takes immutable, already-filed blocks, never another track's live buffer.
A mismatch between incoming audio and the stored hash marks that block "needs relearn".

## Biggest risks and fallbacks
| Risk | Why | Fallback |
|---|---|---|
| Live runs plugins in separate processes, so instances cannot share memory | Host decides; may change by version | Sidechain input; shared-memory file later |
| First pass has no memory, so PREMONITION is silent until learned | Physics, unless the host hands over the clip | Clear "play once to learn" state; ARA in Live 13 could remove the pass entirely |
| Export differs from playback | Export may run faster, or tracks in another order | Read only filed song positions; test compares both |
| Clip edited after learning | Memory is stale | Per-block hash, "needs relearn" |
| Session View has no meaningful song position | Clips loop freely | Loop memory of a chosen bar length, visibly different |
| Swells sound like a stock reverse reverb | Easy to be ordinary | Whispers and in-key shadows built from the coming word; cut any layer that does not win a blind A/B |
| Unsigned installers scare friends | macOS Gatekeeper | One "Open Anyway" step; signing costs $99 a year |

## Release identity
0.x is **GRAVE Beta**. 1.0 becomes **GRAVE** (Stable). They have different plugin codes and install side by side.
Each song stores the sound-engine version. Parameter IDs freeze at 1.0.
