#!/bin/bash
# Installs (or updates) the Dub plug-in: Dub and Dub FX as Audio Units (Logic
# Pro, GarageBand), VST3 (Ableton Live, FL Studio, Cubase, Studio One, Reaper)
# and CLAP (Bitwig, Reaper), plus Dub Mini, the small window for video editors.
# Paste into Terminal:
#   curl -fsSL https://raw.githubusercontent.com/Jasperpi/dub/main/install-plugin.sh | bash
# Or double-click Install.command in the unzipped Dub Plug-in folder.
# The plug-in needs the Dub app too; this installs it if it's missing.
set -euo pipefail

[ "$(uname -s)" = Darwin ] || { echo "The Dub plug-in is for Macs."; exit 1; }

HERE="$(cd "$(dirname "${BASH_SOURCE[0]:-$0}")" 2>/dev/null && pwd || echo .)"
TMP="$(mktemp -d)"
trap 'rm -rf "$TMP"' EXIT

if [ -d "$HERE/Dub.component" ]; then
  SRC="$HERE"
else
  echo "Downloading the Dub plug-in..."
  curl -fL --progress-bar -o "$TMP/plugin.zip" \
    "https://github.com/Jasperpi/dub/releases/latest/download/Dub-Plugin-mac.zip"
  ditto -x -k "$TMP/plugin.zip" "$TMP"
  SRC="$TMP/Dub Plug-in"
fi

PLUGINS="$HOME/Library/Audio/Plug-Ins"
mkdir -p "$PLUGINS/Components" "$PLUGINS/VST3" "$PLUGINS/CLAP"

put() {  # put BUNDLE FOLDER
  [ -e "$SRC/$1" ] || return 0
  rm -rf "$2/$1"
  ditto "$SRC/$1" "$2/$1"
  xattr -dr com.apple.quarantine "$2/$1" 2>/dev/null || true
  echo "  $2/$1"
}

echo "Installing:"
put "Dub.component"    "$PLUGINS/Components"
put "Dub FX.component" "$PLUGINS/Components"
put "Dub.vst3"         "$PLUGINS/VST3"
put "Dub FX.vst3"      "$PLUGINS/VST3"
put "Dub.clap"         "$PLUGINS/CLAP"
put "Dub FX.clap"      "$PLUGINS/CLAP"

APPS=/Applications
[ -w "$APPS" ] || { APPS="$HOME/Applications"; mkdir -p "$APPS"; }
put "Dub Mini.app" "$APPS"

# Make Logic and GarageBand notice the new Audio Units without a restart.
killall -9 AudioComponentRegistrar 2>/dev/null || true

if ! open -Ra Dub 2>/dev/null && [ ! -d /Applications/Dub.app ] && [ ! -d "$HOME/Applications/Dub.app" ]; then
  echo "The plug-in uses the Dub app to download. Installing Dub too..."
  curl -fsSL https://raw.githubusercontent.com/Jasperpi/dub/main/install.sh | bash
fi

cat <<'DONE'

Done. In Logic Pro: make a Software Instrument track, click its Instrument
slot, and pick AU Instruments > Jasper Meller > Dub. (Or put Dub FX in any
track's Audio FX slot.) If Logic was open, its Plug-in Manager may ask to
rescan: let it.
DONE
