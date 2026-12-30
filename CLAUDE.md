# GRAVE rules
Effect plugin for Ableton Live by the artist Grave. Private, for Grave and friends. **Grave uses a Mac**: the Mac build is the one that must work; Windows is for friends. Read HANDOFF.md and STATUS.md first, keep them current.

**Delivery (Grave's decision, 2026-12-30): files only.** Send a file in the chat; Grave drags it into Ableton; updating means replacing the file. No installers, download pages, build services, sign-ups or keys. Proposed route (Claude's, depends on which Live edition Grave has): a Max for Live device (`.amxd`). The C++ plugin stays as the reference engine. Never say a device works until Grave has opened it in Live.

**Promise.** Impossible / instant (sound in 10 s, new idea in 60 s) / mine (one dark world). Cut what serves none.
**Sound.** DUSK: warm, drifting, wide, drenched, dry punchy drums, heavy sub. CHROME: blown-out, icy, clipped, loud. No artist names in the plugin.

**Working with Grave.** Not a programmer; installs only GRAVE. No terminals or commands. Decide technical matters yourself; ask only about taste, money, or something only they can click (give exact link and steps). Stay in free limits, warn before cost. Ship small and often. Easy updating matters more than official-looking releases.
**After a release send only:** download link and what changed; three things to try in under ten minutes; before/after files and at most three listening questions; what is unsure.
"it's mid" = no new features, rebuild the weakest part of the sound. "next" = continue the build order.

**Quality (outranks features)**
1. Beat Ableton stock for this sound or do what stock can't, or cut it.
2. You can't hear. Never say it sounds good. Measure, then send loudness-matched renders.
3. Extremes stay in key, in time, click-free, no volume jumps.
4. Good defaults, musical ranges.
5. No placeholders, fake meters or dead controls. Suggest extras, don't add them. Never weaken a test to pass.

**Engineering.** C++17, CMake, JUCE pinned. Audio thread: no allocation, locks, files, logging. Smooth everything. Any buffer size, 44.1-192 kHz, NaN and silence safe. Latency constant. Parameter IDs permanent from 1.0. Changing HEAT's sound = new engine version, old one stays selectable; `tests/golden-1.txt` must keep passing. Local only: no accounts, cloud or automatic network access.
**Interface.** One pad (X DUSK-CHROME, Y DEPTH), Source, Mix, Output, Auto Gain; rest one click deeper. Black, charcoal, silver, platinum. No red, pink, neon, skulls, fake hardware. Tinos wordmark, Inter text.
**Build order.** 0.1 HEAT; 0.2 CRYPT, PREMONITION, SPACE; 0.3 GHOST, CATCH, CONJURE; 0.4 TUNE, WIDTH, PUNCH, MAKE ROOM; 0.5 final pad, presets, then 1.0 Stable on approval; then POSSESS, DECAY, AWAKEN, SCORE one at a time.
