#!/bin/bash
# Double-click to start Dub. The first run sets it up, which takes a minute or two.
# Every run updates yt-dlp, because YouTube changes often and old copies stop working.
cd "$(dirname "$0")" || exit 1

if ! command -v python3 >/dev/null 2>&1 || ! python3 -c "import sys; sys.exit(sys.version_info < (3, 9))" 2>/dev/null; then
  echo "Dub needs Python 3.9 or newer."
  echo "Install it from https://www.python.org/downloads/macos/ (or run: xcode-select --install),"
  echo "then double-click Start Dub again."
  read -r -p "Press Return to close."
  exit 1
fi

if [ ! -x .venv/bin/python ]; then
  echo "Setting up Dub for the first time..."
  python3 -m venv .venv || { read -r -p "Couldn't make the Python environment. Press Return to close."; exit 1; }
fi

echo "Checking for updates..."
.venv/bin/python -m pip install --quiet --disable-pip-version-check --upgrade -r requirements.txt \
  || echo "Couldn't update (offline?). Starting with what's installed."

exec .venv/bin/python server.py
