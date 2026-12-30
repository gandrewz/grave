#!/bin/bash
# Builds, tests, packages and install-tests GRAVE Beta on a throwaway build Mac. Results land in out/. Never run on a person's Mac.
set -euo pipefail
cd "$(dirname "$0")/.."; mkdir -p out old; exec > >(tee out/build-log.txt) 2>&1
ver=$(head -1 VERSION); step() { echo; echo "=== $1"; }
step "tools"; for t in cmake ninja ccache; do command -v $t >/dev/null || brew install -q $t; done; sw_vers; xcodebuild -version
step "build $ver (Apple Silicon and Intel)"
cmake -S . -B build -G Ninja "-DCMAKE_OSX_ARCHITECTURES=arm64;x86_64" -DCMAKE_C_COMPILER_LAUNCHER=ccache -DCMAKE_CXX_COMPILER_LAUNCHER=ccache -DCMAKE_OBJC_COMPILER_LAUNCHER=ccache -DCMAKE_OBJCXX_COMPILER_LAUNCHER=ccache > out/configure.txt 2>&1 || { tail -40 out/configure.txt; exit 1; }
cmake --build build --target GravePlugin_VST3 GravePlugin_AU grave_cli grave_plugin_check > out/compile.txt 2>&1 || { grep -A6 -E "error:|FAILED" out/compile.txt | head -80; exit 1; }
step "engine and plugin tests"
tools/run_tests.sh build/grave_cli
build/grave_cli golden check tests/golden-1.txt
if arch -x86_64 /usr/bin/true 2>/dev/null; then echo "Intel version:"; arch -x86_64 build/grave_cli golden check tests/golden-1.txt; else echo "SKIP  Intel run: no Rosetta on this machine"; fi
build/grave_plugin_check tests/projects
step "installer"
installer/mac/build_pkg.sh build/GravePlugin_artefacts/Release "$ver" Beta out
curl -fsSL -o old/GRAVE-Beta.pkg https://github.com/gandrewz/grave/releases/latest/download/GRAVE-Beta.pkg || { rm -f old/GRAVE-Beta.pkg; echo "SKIP  update-over-old test: no earlier release to download"; }
installer/mac/test_install.sh out "$ver" old
step "validators, on the installed plugin"
V="/Library/Audio/Plug-Ins/VST3/GRAVE Beta.vst3"; A="/Library/Audio/Plug-Ins/Components/GRAVE Beta.component"
lipo -archs "$V/Contents/MacOS/GRAVE Beta"; sleep 2
auval -v aufx GrvB Grve > out/auval.txt 2>&1 || { tail -40 out/auval.txt; exit 1; }; echo "PASS  auval"
curl -fsSLo old/pv.zip https://github.com/Tracktion/pluginval/releases/latest/download/pluginval_macOS.zip; unzip -qo old/pv.zip -d old
for f in "$V" "$A"; do old/pluginval.app/Contents/MacOS/pluginval --strictness-level 10 --validate "$f" > out/pluginval.txt 2>&1 || { tail -60 out/pluginval.txt; exit 1; }; echo "PASS  pluginval strictness 10: $(basename "$f")"; done
echo; echo "GRAVE $ver READY"
