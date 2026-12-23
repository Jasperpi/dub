# Dub

## [Download Dub for Mac](https://github.com/Jasperpi/dub/releases/latest/download/Dub-apple-silicon.zip)

For Macs with an Apple chip (M1 or newer). Older Intel Mac?
[Download this one](https://github.com/Jasperpi/dub/releases/latest/download/Dub-intel.zip).
The first time you open it, macOS says **Dub Not Opened**: click **Done**, then
**System Settings > Privacy & Security > Open Anyway**. Or paste this into
Terminal to install and open it with no prompt:

```
curl -fsSL https://raw.githubusercontent.com/Jasperpi/dub/main/install.sh | bash
```

## [Download Dub for Windows](https://github.com/Jasperpi/dub/releases/latest/download/Dub-Setup-windows.exe)

For Windows 10 and 11. One installer adds the app, the VST3 and CLAP plug-ins
and Dub Mini. If Windows says **Windows protected your PC**, click **More
info**, then **Run anyway** (the installer isn't signed with a paid
certificate).

## What it is

Paste a YouTube or SoundCloud link and get an MP3 (64 to 320 kbps) or a WAV in
your Downloads folder or any folder you pick. It runs only on your computer. MP3s get the title, the artist and the
cover art, so they look right in Music. On a Mac, the "Dub Not Opened" prompt appears
because the app isn't signed with a paid Apple developer certificate.

The app bundles Python, yt-dlp, ffmpeg and Deno, so nothing else needs
installing. It opens in its own window, plays finished
files, lets you pick the folder files go to, and downloads newer yt-dlp
versions by itself (see [updater.py](updater.py)).

## Use it inside Logic (and other DAWs)

The Dub plug-in brings the same thing into Logic Pro, GarageBand, Ableton
Live, FL Studio, Reaper, Bitwig and the rest: search YouTube or SoundCloud or
paste a link, pick MP3 or WAV, then drag the finished file onto a track, or
let Dub put it into the open Logic project. **Dub Mini** does the same in a
small window that floats beside Final Cut, Premiere, Resolve or Pro Tools.
On Windows the installer above already added it. On a Mac, with the Dub app
installed, paste this into Terminal:

```
curl -fsSL https://raw.githubusercontent.com/Jasperpi/dub/main/install-plugin.sh | bash
```

Then in Logic: new Software Instrument track > Instrument slot > AU
Instruments > Jasper Meller > **Dub**. The full guide, and how to build it, is
in [plugin/README.md](plugin/README.md).

The app's own page can search too now: type words instead of a link and pick
YouTube or SoundCloud.

## Run from source (Mac)

1. Once, in Terminal:

   ```
   git clone https://github.com/Jasperpi/dub.git ~/Applications/dub && open ~/Applications/dub
   ```

2. Double-click **Start Dub**.

The first start installs yt-dlp, ffmpeg and Deno into `dub/.venv` (no Homebrew
needed) and takes a minute or two. Later starts take a few seconds and update
yt-dlp. Close the Terminal window to stop Dub. To get changes:
`git -C ~/Applications/dub pull`.

## Releasing

Push a version tag and GitHub Actions builds both apps on its Macs, launches
each one, converts a SoundCloud track to check it, and publishes the release
with the notes in [packaging/RELEASE_NOTES.md](packaging/RELEASE_NOTES.md):

```
git tag v1.0.1 && git push origin v1.0.1
```

Also update `VERSION` in `server.py`. The build is defined in
[packaging/Dub.spec](packaging/Dub.spec) and
[.github/workflows/release.yml](.github/workflows/release.yml). The Windows
installer is [packaging/Dub.iss](packaging/Dub.iss), built and tested by
[.github/workflows/windows.yml](.github/workflows/windows.yml).

## Notes

- YouTube's audio is about 130 to 160 kbps (Opus), and SoundCloud's is about
  128 to 160 kbps. Going above that makes the file bigger, not better. The page
  tells you when you've picked more than the source has.
- WAV has no bitrate setting: it's uncompressed, about 10 MB a minute.
- Links to playlists or SoundCloud sets are refused; paste a single track.
- A file with the same name gets ` (2)` added instead of being overwritten.
- The plug-in talks to the app over `127.0.0.1` (`/api/search`, `/api/jobs`
  with `dir` and `rate`, `/api/logic`); nothing leaves the computer except the
  downloads themselves.
- Settings: `DUB_DIR=/some/folder` changes where files go, `DUB_PORT=9000`
  changes the first port tried.
- For audio you own or have permission to keep.
