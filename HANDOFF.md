# Continue GRAVE (paste this into a new chat, with the repo gandrewz/grave)

I'm Grave, an artist making an album in Ableton Live with Serum 2, on a **Mac**. I'm not a programmer. GRAVE is an effect for me and my friends. It doesn't need to be an official release. It has to work, and be easy to update.

**New rule, most important: I install by file only.** You send me a file in this chat, I drag it into Ableton. To update, I replace the file. No GitHub pages, build services, sign-ups, keys, installers, security warnings or terminals. Don't ask me to set up any service.

**So: change GRAVE from a VST3/AU plugin to a Max for Live device (`.amxd`).** A normal Mac plugin has to be compiled on a real Mac, which is what caused all the trouble. A Max for Live device is one file that needs no compiling. I have Live **Suite**, which includes Max for Live. Friends need Suite too, or Standard with the add-on.

## Do this first, in order
1. `m4l/build_test.py` makes a tiny test device. Ask me whether it opened, or send it again: the GRAVE name, one knob, sound passing through. Confirm it opens in my Live **before** building more. The file format is undocumented and can't be tested from the cloud, so never tell me a device works until I've opened it.
2. Once it opens, move HEAT into it (gen~ code, following `engine/Heat.cpp`) and send that.
3. Then THE CRYPT and PREMONITION, which are the make-or-break features.

## The idea
Three promises: impossible, instant, mine. Two sounds on one pad: **DUSK** (warm, drifting, wide, drenched) to **CHROME** (blown-out, icy, clipped, loud); up is DEPTH. Look: black, charcoal, silver, platinum, "GRAVE" in a Times-style serif. No red, pink, neon, skulls or fake hardware. Full rules are in `CLAUDE.md`.

## What exists
- **HEAT, finished in C++ and tested on Linux only:** tape to tube to clip, tape drift, five sources (Vocal, Synth, Drums, 808, Bus), auto gain within 0.7 dB across the pad, clean mono sub for 808, undo/redo, A/B. Never run on a Mac or in Ableton. Use `grave_cli render` as the reference the new device should match.
- **PREMONITION, offline prototype:** `proto/premonition.py`. Found 4 of 4 vocal phrases and 8 of 8 snares; swells peak 5 to 17 ms before the hit and stop on it. I haven't given a verdict on the sound yet, so ask me.
- **Research:** `RESEARCH.md`. Preverb ($49) already does live reverse swells. Ours differs by learning the whole song and building whispers and in-key shadows from the coming word.

## What went wrong, so it isn't repeated
- GitHub never gave my account a build machine (Linux, Mac or Windows). Billing looked normal and making the repo public didn't help.
- Codemagic was connected, but its build was cancelled after about 6 minutes in the queue. It never reached a Mac, so it neither worked nor failed.

## To check in Max for Live
- Whether devices on different tracks can share recorded audio (needed for THE CRYPT). I expect so with a named `buffer~`, but it isn't confirmed.
- Forum posts say Live can report the wrong song position after plugins that add latency. Test swell landing with that in mind.
- 8x oversampling may cost more CPU in Max than in C++. Measure it in my Live.

## Then build
SPACE; GHOST, CATCH, CONJURE; TUNE, WIDTH, PUNCH, MAKE ROOM; POSSESS, DECAY, AWAKEN, SCORE. One at a time, working before the next. "Next" means continue. "It's mid" means rebuild the weakest sound, no new features.
