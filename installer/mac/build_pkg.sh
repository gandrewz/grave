#!/bin/bash
# build_pkg.sh <dir with .vst3/.component> <version> <Beta|Stable> <out dir>
set -euo pipefail
src=$1; ver=$2; ch=$3; out=$4; here=$(cd "$(dirname "$0")" && pwd)
if [ "$ch" = Stable ]; then name="GRAVE"; id=com.grave.grave; file=GRAVE; else name="GRAVE Beta"; id=com.grave.grave.beta; file=GRAVE-Beta; fi
w=$(mktemp -d); root=$w/root; mkdir -p "$root/Library/Audio/Plug-Ins/VST3" "$root/Library/Audio/Plug-Ins/Components" "$w/scripts" "$w/un" "$out"
ditto "$src/VST3/$name.vst3" "$root/Library/Audio/Plug-Ins/VST3/$name.vst3"
ditto "$src/AU/$name.component" "$root/Library/Audio/Plug-Ins/Components/$name.component"
for b in "$root/Library/Audio/Plug-Ins/VST3/$name.vst3" "$root/Library/Audio/Plug-Ins/Components/$name.component"; do
  codesign --force --deep --sign "${SIGN_APP:--}" "$b"; codesign --verify --deep --strict "$b"; done   # SIGN_APP: for a paid certificate later
for s in "$w/scripts" "$w/un"; do sed "s|@NAME@|$name|g; s|@ID@|$id|g" "$here/preinstall" > "$s/preinstall"; done
cp "$here/postinstall" "$w/scripts/postinstall"; sed "s|@NAME@|$name|g; s|@ID@|$id|g" "$here/uninstall" > "$w/un/postinstall"; chmod +x "$w"/scripts/* "$w"/un/*
pkgbuild --analyze --root "$root" "$w/c.plist" >/dev/null
for i in 0 1; do # always install to the standard folder, and allow installing an older version over a newer one
  plutil -replace $i.BundleIsRelocatable -bool NO "$w/c.plist"; plutil -replace $i.BundleIsVersionChecked -bool NO "$w/c.plist"; plutil -replace $i.BundleOverwriteAction -string upgrade "$w/c.plist"; done
pkgbuild --root "$root" --component-plist "$w/c.plist" --scripts "$w/scripts" --identifier "$id.pkg" --version "$ver" --install-location / "$w/plugin.pkg"
cat > "$w/dist.xml" <<X
<?xml version="1.0" encoding="utf-8"?>
<installer-gui-script minSpecVersion="2"><title>$name $ver</title><options customize="never" require-scripts="false" hostArchitectures="arm64,x86_64"/>
<volume-check><allowed-os-versions><os-version min="11.0"/></allowed-os-versions></volume-check><domains enable_localSystem="true"/>
<choices-outline><line choice="d"/></choices-outline><choice id="d" title="$name"><pkg-ref id="$id.pkg"/></choice><pkg-ref id="$id.pkg" version="$ver">plugin.pkg</pkg-ref></installer-gui-script>
X
sign=(); [ -n "${SIGN_INSTALLER:-}" ] && sign=(--sign "$SIGN_INSTALLER")
productbuild --distribution "$w/dist.xml" --package-path "$w" ${sign[@]+"${sign[@]}"} "$out/$file.pkg"
pkgbuild --nopayload --scripts "$w/un" --identifier "$id.uninstall" --version "$ver" ${sign[@]+"${sign[@]}"} "$out/$file-Uninstall.pkg"
rm -r "$w"; ls -la "$out"
