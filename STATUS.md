# STATUS (read this first; "continue GRAVE" starts here)
**Now:** 0.1.0, HEAT only. **Owner's machine: Mac.** Audience: Grave and friends, private, no formality needed.

## How to work
- Linux: `cmake -S . -B build -G Ninja -DJUCE_DIR=<JUCE 9.0.7>`, then `tools/run_tests.sh build/grave_cli`, `grave_cli golden check tests/golden-1.txt`, `xvfb-run build/grave_plugin_check tests/projects`, pluginval at 10. First build is about 6 minutes.
- Release: test on Linux, add a section at the top of CHANGES.md, save the version's state with `grave_plugin_check tests/projects out/ui tests/projects/<ver>.xml`, bump VERSION, push to main. The workflow builds, tests and publishes.
- Build budget: GitHub Free gives $12 a month; Mac $0.062/min, Windows $0.010/min. Only VERSION changes trigger a build.

## Done
HEAT, undo/redo, A/B, pad, five sources, auto gain, bypass, typed values, resizing, installers (install / update / roll back / uninstall tested), golden sound recordings.

## Next
0.2: THE CRYPT, PREMONITION (from `proto/premonition.py`), SPACE.

## Not done yet
Presets, module lock, "upgrade sound" button (only matters once engine 2 exists), 1.0 Stable side-by-side install test.

## Known problems
- 2026-12-30: every GitHub Actions job on this account (Linux, Mac, Windows) stays queued and never gets a machine, while GitHub's status page is all green. 0.1.0 is not published yet. Waiting for the owner to check billing and account notices.
- Installers are unsigned, so macOS asks once per update.
- Nobody has yet confirmed it inside Ableton Live on a real Mac.
