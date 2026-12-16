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

## What it is

Paste a YouTube or SoundCloud link and get an MP3 (64 to 320 kbps) or a WAV in
`~/Downloads`. It runs only on your Mac: a small local server at
`http://127.0.0.1:8765` and one page. MP3s get the title, the artist and the
cover art, so they look right in Music. The "Dub Not Opened" prompt appears
because the app isn't signed with a paid Apple developer certificate.

The app bundles Python, yt-dlp, ffmpeg and Deno, so nothing else needs
installing. It downloads newer yt-dlp versions by itself
(see [updater.py](updater.py)), lives in a browser tab with no Dock icon, and
quits a few minutes after the last tab closes.

## Run from source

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
[.github/workflows/release.yml](.github/workflows/release.yml).

## Notes

- YouTube's audio is about 130 to 160 kbps (Opus), and SoundCloud's is about
  128 to 160 kbps. Going above that makes the file bigger, not better. The page
  tells you when you've picked more than the source has.
- WAV has no bitrate setting: it's uncompressed, about 10 MB a minute.
- Links to playlists or SoundCloud sets are refused; paste a single track.
- A file with the same name gets ` (2)` added instead of being overwritten.
- Settings: `DUB_DIR=/some/folder` changes where files go, `DUB_PORT=9000`
  changes the first port tried.
- For audio you own or have permission to keep.
