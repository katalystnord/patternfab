#!/bin/bash
# smoke-test.sh -- PatternFab.app run as a user's Mac would run it: the
# build's conda-forge libraries moved out of reach first, so only what the
# app carries can load. It says its version, patternfab-cli makes a stamp of
# the sample, the window opens and stays open, it carries its
# licenses, Qt's plugins and its icon, its signature holds, and no file in
# it asks for a newer macOS than the app says it runs on.
#
#   tools/macos/smoke-test.sh PatternFab.app [HIDE_DIR]
#
# HIDE_DIR, if given, is moved aside while the app runs and put back after
# (the runner's conda-forge lib), so a load from it fails.
set -euo pipefail
app="$(cd "$1" && pwd)"
hide="${2:-}"
contents="$app/Contents"

fail() { echo "FAIL: $*"; exit 1; }

if [ -n "$hide" ]; then
    mv "$hide" "$hide.away"
    trap 'mv "$hide.away" "$hide"' EXIT
fi
unset DYLD_LIBRARY_PATH DYLD_FALLBACK_LIBRARY_PATH QT_PLUGIN_PATH QT_QPA_PLATFORM_PLUGIN_PATH

version="$("$contents/MacOS/PatternFab" --version)"
[[ "$version" =~ ^PatternFab ]] || fail "--version said: $version"
echo "ok: $version"

for f in Info.plist Resources/qt.conf PlugIns/platforms/libqcocoa.dylib \
         PlugIns/iconengines/libqsvgicon.dylib MacOS/patternfab-cli \
         share/doc/patternfab/NOTICE share/doc/patternfab/LICENSE share/doc/patternfab/licenses/MIT.txt; do
    [ -e "$contents/$f" ] || fail "no $f"
done
codesign --verify --strict "$app" || fail "the signature does not hold"
echo "ok: the plugins and the licenses are in place; the ad hoc signature holds"
icon="$(/usr/libexec/PlistBuddy -c "Print :CFBundleIconFile" "$contents/Info.plist")"
[ "$(head -c 4 "$contents/Resources/$icon")" = icns ] || fail "Resources/$icon is not an icon"
echo "ok: the app's icon, Resources/$icon"

# LC_BUILD_VERSION's minos, or the older LC_VERSION_MIN_MACOSX's version
says="$(/usr/libexec/PlistBuddy -c "Print :LSMinimumSystemVersion" "$contents/Info.plist")"
needs="$(find "$contents" -type f \( -name '*.dylib' -o -path '*/MacOS/*' \) -exec otool -l {} + \
    | awk '/cmd LC_VERSION_MIN_MACOSX/{v=1} /minos /{print $2} v && /version /{print $2; v=0}' | sort -V | tail -1)"
echo "the app says macOS $says; its files need $needs"
[ "$(printf '%s\n%s\n' "$says" "$needs" | sort -V | tail -1)" = "$says" ] || [ "$says.0" = "$needs" ] \
    || fail "Info.plist says macOS $says, but a file in the app needs $needs"

made="$(mktemp -d)"
"$contents/MacOS/patternfab-cli" "$contents/share/patternfab/examples/sample_pattern.json" "$made" > "$made/said.txt" \
    || { cat "$made/said.txt"; fail "patternfab-cli ended with an error"; }
for f in pattern.stl pattern.svg pattern.dxf pattern.png; do
    [ "$(wc -c < "$made/$f")" -gt 1000 ] || fail "patternfab-cli made no $f"
done
echo "ok: patternfab-cli makes a stamp, a drawing and a print of the sample"

"$contents/MacOS/PatternFab" &
window=$!
sleep 15
kill -0 "$window" 2>/dev/null || { wait "$window" || true; fail "the window ended by itself"; }
kill "$window"; wait "$window" 2>/dev/null || true
echo "ok: the window opened and stayed open for 15 s"
