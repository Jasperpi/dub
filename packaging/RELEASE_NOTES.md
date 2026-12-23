## [Download Dub for Mac](https://github.com/Jasperpi/dub/releases/latest/download/Dub-apple-silicon.zip)

For Macs with an Apple chip (M1 or newer). Older Intel Mac? [Download this one](https://github.com/Jasperpi/dub/releases/latest/download/Dub-intel.zip).

Unzip it and drag **Dub** into Applications. The first time you open it, macOS says **Dub Not Opened**. Click **Done**, then open **System Settings > Privacy & Security**, scroll down and click **Open Anyway**.

Or skip all that: paste this into Terminal and it installs and opens Dub for you.

```
curl -fsSL https://raw.githubusercontent.com/Jasperpi/dub/main/install.sh | bash
```

## [Download Dub for Windows](https://github.com/Jasperpi/dub/releases/latest/download/Dub-Setup-windows.exe)

For Windows 10 and 11. One installer adds the app, the VST3 and CLAP plug-ins and Dub Mini. If Windows says **Windows protected your PC**, click **More info**, then **Run anyway**.

### New in 1.3: Windows

The Dub app and Dub Mini now run on Windows. The plug-in comes as VST3 and CLAP, the types that Waveform Free, Ableton Live, FL Studio, Cubase, Reaper and Bitwig load. It passes automated plug-in checks on Windows, but nobody has tried it inside each of those programs yet, so if one gives you trouble, Dub Mini does the same job in its own window.

### Dub inside Logic

Search YouTube or SoundCloud right from Dub's page: type words instead of a link.

There's a **Dub plug-in** for Logic Pro, GarageBand, Ableton Live, FL Studio, Reaper, Bitwig and more, plus **Dub Mini** for Final Cut, Premiere and Resolve. Search or paste a link, pick your settings, then drag the file onto a track, or let Dub put it into Logic. Install it (with Dub already installed) on a Mac by pasting this into Terminal:

```
curl -fsSL https://raw.githubusercontent.com/Jasperpi/dub/main/install-plugin.sh | bash
```

Or download **Dub-Plugin-mac.zip** below and double-click **Install.command**. In Logic: new Software Instrument track, Instrument slot, AU Instruments > Jasper Meller > **Dub**. [The full guide](https://github.com/Jasperpi/dub/blob/main/plugin/README.md).

### What Dub works with

![A tree of the music and video software Dub works with, split into free and paid](https://raw.githubusercontent.com/Jasperpi/dub/main/packaging/dub-works-with.png)

[Links to every program](https://github.com/Jasperpi/dub/blob/main/plugin/WORKS-WITH.md)
