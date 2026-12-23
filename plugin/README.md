# The Dub plug-in

Dub inside Logic Pro and other music and video software. Search YouTube or
SoundCloud (or paste a link), pick MP3 or WAV the same way as in the app, and
the file comes back into a list you can **drag straight onto a track**. You can
also play it through the track first, or have Dub put it into Logic for you.

![Dub Mini](../packaging/dub-plugin.png)

## What gets installed

| File | For | Where it shows up |
| --- | --- | --- |
| `Dub.component` (Audio Unit instrument) | Logic Pro, GarageBand, MainStage | Instrument slot > AU Instruments > Jasper Meller > Dub |
| `Dub FX.component` (Audio Unit effect) | Logic Pro, GarageBand | Audio FX slot > Audio Units > Jasper Meller > Dub FX |
| `Dub.vst3`, `Dub FX.vst3` | Ableton Live, FL Studio, Cubase, Studio One, Reaper, Bitwig | the host's plug-in browser, under Jasper Meller |
| `Dub.clap`, `Dub FX.clap` | Bitwig, Reaper, FL Studio 2024+ | the same |
| `Dub Mini.app` | Final Cut Pro, Premiere, Resolve, CapCut, Pro Tools, anything else | its own small window: tick **Keep on top** and drag files onto the timeline |

On Windows there are no Audio Units; the VST3s go in
`C:\Program Files\Common Files\VST3`, the CLAPs in `...\Common Files\CLAP`, and
Dub Mini is in the Start menu.

"Dub" and "Dub FX" are the same thing. Dub (an instrument) is the easy one in
Logic: Logic keeps the selected instrument track running, so its Play button
can be heard even with the transport stopped. Dub FX is for putting it in the
effect slots of a track you already have.

The "universal plug-in file" people mean is usually **VST3**: one format most
DAWs load. Logic is the exception, it only loads Audio Units, so both are
included. Pro Tools only loads AAX, which needs a paid Avid developer
signature, so use Dub Mini beside Pro Tools.

## Install

The plug-in needs the **Dub app** (version 1.2 or newer): the app does the
downloading and converting, and the plug-in is its remote control. The
installer adds the app too if it's missing.

**Windows**: run
[Dub-Setup-windows.exe](https://github.com/Jasperpi/dub/releases/latest/download/Dub-Setup-windows.exe).
It installs the app and the plug-ins together. No DAW yet? See
[Try it for free on Windows](#try-it-for-free-on-windows).

**Mac**: paste into Terminal:

```
curl -fsSL https://raw.githubusercontent.com/Jasperpi/dub/main/install-plugin.sh | bash
```

Or download `Dub-Plugin-mac.zip` from the
[latest release](https://github.com/Jasperpi/dub/releases/latest), unzip it,
and double-click **Install.command** (the first time, right-click it and pick
Open). Everything goes into `~/Library/Audio/Plug-Ins` and Dub Mini into
Applications. Restart Logic if it was open; it scans the new plug-in on the
next start.

## Use it in Logic Pro

1. Open Dub (the app). The plug-in can open it for you: click **Open Dub**.
2. Make a new **Software Instrument** track, click the **Instrument** slot and
   choose **AU Instruments > Jasper Meller > Dub**. (Or add **Dub FX** to any
   track's Audio FX slot.)
3. Pick **YouTube** or **SoundCloud**, type what you're looking for and press
   Return. Or paste a link.
4. Set the format: MP3 and a bitrate, or WAV and a sample rate. For WAV, pick
   your project's sample rate (File > Project Settings > Audio) so it doesn't
   get converted on the way in.
5. Double-click a result, or select some and click **Make the file**. Each
   one appears under **Your copies** with its progress.
6. When it's done:
   - **Drag it** by its row (grab the dots on the left) onto a track, or onto
     an empty spot under the tracks to make a new one. This works in every DAW.
   - **Play** plays it through the Dub track so you can hear it in the mix
     first (Logic runs it while the track is selected).
   - **Logic** puts it into the open project on the selected track at the
     playhead. Or set **When it's done** to **Put it into Logic** and every
     finished file goes straight in.

**Save to**: files go to the Dub app's folder unless you **Choose...** one.
The choice is saved with the Logic project, so each song can keep its own
samples folder (for example a `Samples` folder next to the `.logicx` file).

**The first time you use "Logic"**, macOS asks to let Dub control your Mac.
Allow it in **System Settings > Privacy & Security > Accessibility** (turn on
Dub) and, if asked, **Automation**. Logic doesn't let other apps import files
directly, so Dub clicks **File > Import > Audio File** for you and types the
path. If you've changed that menu's shortcut or Logic isn't in English, it may
not work: drag the file in instead.

## Try it for free on Windows

1. Install [Waveform Free](https://www.tracktion.com/products/waveform-free), a
   full DAW that costs nothing and loads VST3.
2. Run Dub-Setup-windows.exe.
3. In Waveform's settings, scan for plug-ins. Dub and Dub FX appear under
   Jasper Meller.
4. Add **Dub** to a track, search or paste a link, click **Make the file**, then
   drag the finished row onto a track.

No DAW at all: open **Dub Mini** from the Start menu. It is the same window.

## Other DAWs

[Every program Dub works with](WORKS-WITH.md), free and paid, with links.

- **Ableton Live**: Plug-ins > VST3 (or Audio Units) > Jasper Meller. Drag a
  finished file into Session or Arrangement view.
- **FL Studio**: add Dub as a generator from the Plugin database (VST3), then
  drag files onto the Playlist or a Channel.
- **Reaper, Bitwig, Studio One, Cubase**: load the VST3 (or CLAP), drag files
  onto the arrange view.
- **GarageBand**: Software Instrument track > Plug-ins > AU Instruments > Dub.
- **Video (Final Cut, Premiere, Resolve) and Pro Tools**: open **Dub Mini**,
  tick **Keep on top**, and drag finished files onto the timeline.

## How it works

```
 Logic / Live / FL ...           the Dub app (already there) 
 ┌──────────────────┐  HTTP on   ┌───────────────────────────────┐
 │ Dub plug-in      │ 127.0.0.1  │ server.py: yt-dlp, ffmpeg,    │
 │ search, settings ├───────────>│ Deno. /api/search, /api/jobs, │
 │ drag, play, Logic│<───────────┤ /api/logic ... files go to    │
 └──────────────────┘   JSON     │ the folder the plug-in asked  │
                                 └───────────────────────────────┘
```

The plug-in is written in C++ with [JUCE](https://juce.com) 9. It never
downloads anything itself, so it stays small, works in sandboxed hosts, and
gets yt-dlp updates whenever the app does. Its parts:

- `Source/DubClient.*`: a tiny HTTP client for Dub's API on ports 8765 to 8774.
- `Source/DubSession.*`: search, downloads, the copies list, the preview
  player, and the settings saved with the project. It lives in the processor,
  so downloads carry on while the plug-in window is closed.
- `Source/PluginEditor.*` and `Source/DubLook.h`: the window, in the same
  canary-and-blue order-form style as the app.
- `Source/PluginProcessor.*`: passes audio through and mixes in the preview.
- `Tests/ClientCheck.cpp`: `dub_client_check`, which drives a running Dub with
  the plug-in's own client (used by the build workflow).

The app's side is in [server.py](../server.py): `POST /api/search`, plus
`dir` and `rate` on `POST /api/jobs`, and `POST /api/logic`.

## Build it yourself

On a Mac you need Xcode's command-line tools (`xcode-select --install`) and CMake
(`brew install cmake`). JUCE and the CLAP extensions are downloaded by CMake.

```
cmake -S plugin -B plugin/build -DCMAKE_BUILD_TYPE=Release -DCMAKE_OSX_ARCHITECTURES="arm64;x86_64"
cmake --build plugin/build --config Release -j 8
```

On Windows you need Visual Studio's C++ tools and CMake, then the same two
commands with `-A x64` in place of the two `-D` options.

The bundles land in `plugin/build/*_artefacts/Release/`. Copy them where the
table above says, or run `install-plugin.sh` from a folder holding them. Check
the Audio Units with `auval -v aumu Dubi Jmlr` and `auval -v aufx Dubx Jmlr`.
Options: `-DDUB_CLAP=OFF`, `-DDUB_FX=OFF`, `-DDUB_JUCE_DIR=/path/to/JUCE`.

GitHub Actions builds all of it on every push that touches the plug-in
([plugin.yml](../.github/workflows/plugin.yml)): universal binaries, auval,
pluginval at strictness 7, a real download through `dub_client_check`, and a
screenshot of Dub Mini. [windows.yml](../.github/workflows/windows.yml) does the
same on Windows, with the installer. Tagged releases attach `Dub-Plugin-mac.zip`
and `Dub-Setup-windows.exe`.

## Notes

- The plug-ins are signed ad hoc, like the app, not with a paid Apple
  certificate. Installing with the script (or Install.command) avoids the
  "can't be opened" prompt. If Logic says Dub failed validation, open
  Logic Pro > Settings > Plug-in Manager, select Dub and click **Reset & Rescan
  Selection**.
- JUCE is used under the AGPLv3 (or its free Starter licence, for projects with
  under $50k revenue). Keeping this repository public and open source meets
  either one.
- For audio you own or have permission to use.
