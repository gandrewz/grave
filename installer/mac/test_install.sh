#!/bin/bash
# test_install.sh <dir with new pkgs> <version> [dir with an older pkg]. Runs on a throwaway build Mac, never on a person's machine.
set -euo pipefail
new=$1; ver=$2; old=${3:-}; V="/Library/Audio/Plug-Ins/VST3/GRAVE Beta.vst3"; A="/Library/Audio/Plug-Ins/Components/GRAVE Beta.component"
v() { /usr/libexec/PlistBuddy -c 'Print CFBundleShortVersionString' "$1/Contents/Info.plist"; }
ok() { echo "PASS  $1"; }; bad() { echo "FAIL  $1"; exit 1; }
mark="$HOME/Library/Audio/Presets/GRAVE/mine.txt"; mkdir -p "$(dirname "$mark")"; echo keep > "$mark"
inst() { sudo installer -pkg "$1" -target / >/tmp/inst.log 2>&1 || { cat /tmp/inst.log; return 1; }; }
if [ -n "$old" ] && [ -f "$old/GRAVE-Beta.pkg" ]; then inst "$old/GRAVE-Beta.pkg"; ov=$(v "$V"); ok "older version $ov installed"; fi
inst "$new/GRAVE-Beta.pkg"; [ "$(v "$V")" = "$ver" ] && [ "$(v "$A")" = "$ver" ] || bad "installed version"; ok "version $ver installed${ov:+ over $ov}"
[ "$(ls -d /Library/Audio/Plug-Ins/*/GRAVE* | wc -l)" -eq 2 ] || bad "stray copies"; ok "exactly one VST3 and one AU, no stray copies"
[ -z "$(find "$V" "$A" -exec xattr -p com.apple.quarantine {} \; 2>/dev/null)" ] || bad "quarantine flag on plugin"; ok "plugin is not quarantined, so Live can load it"
d="/tmp/Ableton Live 12 Test.app/Contents/MacOS"; mkdir -p "$d"; echo 'int sleep(unsigned);int main(){sleep(60);}' > /tmp/l.c; cc /tmp/l.c -o "$d/Live"; "$d/Live" & p=$!; sleep 1
if sudo installer -pkg "$new/GRAVE-Beta.pkg" -target / >/tmp/inst.log 2>&1; then kill $p; bad "installed while Live was open"; fi; kill $p; ok "refuses to install while Ableton Live is open"
if [ -n "${ov:-}" ]; then inst "$old/GRAVE-Beta.pkg"; [ "$(v "$V")" = "$ov" ] || bad "roll back"; ok "rolled back to $ov"; inst "$new/GRAVE-Beta.pkg"; [ "$(v "$V")" = "$ver" ] || bad "re-update"; ok "updated again to $ver"; fi
case "${4:-}" in keep) ;; *) inst "$new/GRAVE-Beta-Uninstall.pkg"; [ ! -e "$V" ] && [ ! -e "$A" ] || bad "uninstall"; ok "uninstaller removes both plugins"; inst "$new/GRAVE-Beta.pkg";; esac
[ "$(cat "$mark")" = keep ] || bad "user files touched"; ok "personal files untouched"
