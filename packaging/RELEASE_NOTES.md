Paste a YouTube or SoundCloud link and get an MP3 (64 to 320 kbps) or a WAV in your Downloads folder. Dub runs on your Mac only; nothing is uploaded anywhere.

## Which file to download

- **Dub-apple-silicon.zip** for any Mac with an M1, M2, M3, M4 or later chip (most Macs from late 2020 on).
- **Dub-intel.zip** for older Intel Macs.

Not sure? Apple menu, About This Mac. If it lists a **Chip** that starts with "Apple", take Apple silicon; if it lists a **Processor** that says Intel, take Intel.

## Install

1. Open the zip, then drag **Dub** into your **Applications** folder.
2. Double-click Dub. The first time, macOS says it can't verify the app, because Dub isn't signed with a paid Apple developer certificate. Click **Done**.
3. Open **System Settings**, then **Privacy & Security**, scroll down to the message about Dub, and click **Open Anyway**. Confirm with your password. You only do this once.
4. Dub opens a page in your browser. If macOS asks whether Dub may use your Downloads folder, click **Allow**.

If step 3 doesn't show an Open Anyway button, run this once in Terminal instead, then open Dub again:

```
xattr -dr com.apple.quarantine /Applications/Dub.app
```

## Using it

Paste a link, pick MP3 or WAV and a bitrate, and click **Make the file**. The page shows the estimated size before you start and tells you when a bitrate is higher than the source has, which only makes the file bigger. Each MP3 gets its title, artist and cover art.

Dub has no window or Dock icon: it lives in that browser tab. Open the app again to bring the page back. It quits by itself a few minutes after you close the tab, or right away with **Quit now** at the bottom of the page.

YouTube changes often, so Dub downloads the newest version of its YouTube engine (yt-dlp) in the background and uses it from the next launch. If a YouTube link stops working, quit Dub and open it again.

Use it for audio you own or have permission to keep.
