#!/bin/bash
# Installs (or updates) Dub and opens it. Paste into Terminal:
#   curl -fsSL https://raw.githubusercontent.com/Jasperpi/dub/main/install.sh | bash
# Downloading with curl instead of a browser means macOS doesn't stop the first
# launch with "Dub Not Opened".
set -euo pipefail

case "$(uname -m)" in
  arm64) ARCH=apple-silicon ;;
  x86_64) ARCH=intel ;;
  *) echo "Dub runs on Macs only (this is $(uname -s) $(uname -m))."; exit 1 ;;
esac

DEST=/Applications
[ -w "$DEST" ] || { DEST="$HOME/Applications"; mkdir -p "$DEST"; }

TMP="$(mktemp -d)"
trap 'rm -rf "$TMP"' EXIT

echo "Downloading Dub for $ARCH Macs..."
curl -fL --progress-bar -o "$TMP/Dub.zip" \
  "https://github.com/Jasperpi/dub/releases/latest/download/Dub-$ARCH.zip"
ditto -x -k "$TMP/Dub.zip" "$TMP"

# Quit a running copy so it can be replaced.
curl -s -m 2 -X POST -H 'Content-Type: application/json' -d '{}' \
  http://127.0.0.1:8765/api/quit >/dev/null 2>&1 || true
sleep 1

rm -rf "$DEST/Dub.app"
ditto "$TMP/Dub.app" "$DEST/Dub.app"
xattr -dr com.apple.quarantine "$DEST/Dub.app" 2>/dev/null || true

echo "Dub is in $DEST. Opening it now."
open "$DEST/Dub.app"
