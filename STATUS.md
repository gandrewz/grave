# STATUS (read this first; "continue GRAVE" starts here)
**Now (2026-12-30): the VST3/AU release route is scrapped. GRAVE moves to a Max for Live file; see HANDOFF.md.** Sections below about releases, installers and builds describe the old route. Nothing was ever published.

**Grave has Live Suite**, so Max for Live is confirmed as the route. First test file: `m4l/build_test.py` writes `GRAVE Test.amxd` (gen~ gain, one knob). Sent 2026-12-30, NOT yet confirmed to open in Live. The container layout was written from memory, so the header is the first suspect if it fails.

**Reference engine:** HEAT 0.1.0. **Owner's machine: Mac.** Audience: Grave and friends, private, no formality needed.

## How to work
- Linux: `cmake -S . -B build -G Ninja -DJUCE_DIR=<JUCE 9.0.7>`, then `tools/run_tests.sh build/grave_cli`, `grave_cli golden check tests/golden-1.txt`, `xvfb-run build/grave_plugin_check tests/projects`, pluginval at 10. First build is about 6 minutes.
- Release: test on Linux, add a section at the top of CHANGES.md, save the version's state with `grave_plugin_check tests/projects out/ui tests/projects/<ver>.xml`, bump VERSION, push to main. The workflow builds, tests and publishes.
- Build budget: GitHub Free gives $12 a month; Mac $0.062/min, Windows $0.010/min. Only VERSION changes trigger a build.

## Done
HEAT, undo/redo, A/B, pad, five sources, auto gain, bypass, typed values, resizing, golden sound recordings.

Installer scripts are written but have never run on a Mac or Windows machine.

## Next
First a tiny test `.amxd` that opens in Grave's Live, then HEAT, then THE CRYPT, PREMONITION (from `proto/premonition.py`), SPACE.

## Not done yet
Presets, module lock, "upgrade sound" button (only matters once engine 2 exists), 1.0 Stable side-by-side install test.

## Known problems
- 2026-12-30: every GitHub Actions job on this account (Linux, Mac, Windows) stays queued and never gets a machine, while GitHub's status page is all green. 0.1.0 is not published yet. Billing looks normal to the owner and making the repo public did not help, so the hold is on the account; the owner needs GitHub Support. Codemagic (`codemagic.yaml`, `tools/ci_mac.sh`) was tried next and cancelled while still queued. Its API is api.codemagic.io with header x-auth-token; the .pkg is then published from the session with the GitHub REST API.
- Installers are unsigned, so macOS asks once per update.
- Nobody has yet confirmed it inside Ableton Live on a real Mac.
