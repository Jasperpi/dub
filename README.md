# Dub

Paste a YouTube or SoundCloud link and get an MP3 (64 to 320 kbps) or a WAV in
`~/Downloads`. It runs only on your Mac: a small Python server at
`http://127.0.0.1:8765` and one page. MP3s get the title, the artist and the
cover art, so they look right in Music.

## On the Mac

1. Once, in Terminal:

   ```
   gh repo clone Jasperpi/dub ~/Applications/dub && open ~/Applications/dub
   ```

   (No `gh`? `git clone https://github.com/Jasperpi/dub.git ~/Applications/dub`
   works too and asks you to sign in to GitHub.)

2. Double-click **Start Dub**. If macOS says it can't check the developer,
   right-click it, choose Open, then Open again (needed only once).

The first start installs yt-dlp, ffmpeg and Deno into `dub/.venv` (no Homebrew
needed) and takes a minute or two. Later starts take a few seconds. Your
browser opens to the form; close the Terminal window to stop Dub.

## Notes

- To get changes to Dub itself: `git -C ~/Applications/dub pull`.
- Each start updates yt-dlp. When YouTube changes something and a link stops
  working, quit and start Dub again before anything else.
- YouTube's audio is about 130 to 160 kbps (Opus), and SoundCloud's is about
  128 to 160 kbps. Going above that makes the file bigger, not better. The page
  tells you when you've picked more than the source has.
- WAV has no bitrate setting: it's uncompressed, about 10 MB a minute.
- Links to playlists or SoundCloud sets are refused; paste a single track.
- A file with the same name gets ` (2)` added instead of being overwritten.
- Settings: `DUB_DIR=/some/folder` changes where files go, `DUB_PORT=9000`
  changes the port.
