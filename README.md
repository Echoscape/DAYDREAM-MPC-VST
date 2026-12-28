# Daydream by ECHOSCAPE

Daydream: genre-flavoured MIDI variations (chords, bass, melody, arp, drums) of a captured loop, a .mid file or a genre progression, played with built-in sounds and exported as .mid.

![Daydream](previews/Daydream_DREAM.png)

| | |
|---|---|
| ![STYLE](previews/Daydream_STYLE.png) | ![START](previews/Daydream_START.png) |
| ![MIX](previews/Daydream_MIX.png) | ![SETUP](previews/Daydream_SETUP.png) |

## Downloads

**Version 1.1.0, the new night-sky interface** (not yet tested on MPC hardware)

- [`ECHOSCAPE-Daydream-v1.1.0-MPC-Gen1.zip`](dist/ECHOSCAPE-Daydream-v1.1.0-MPC-Gen1.zip): MPC Live, Live II, One, One+, X, X SE, Key 61/37, Force (32-bit)
- [`ECHOSCAPE-Daydream-v1.1.0-MPC-Gen2.zip`](dist/ECHOSCAPE-Daydream-v1.1.0-MPC-Gen2.zip): MPC Live III, MPC XL and later (64-bit)

**Version 1.0.0** (Windows, and the earlier MPC builds)

- [`ECHOSCAPE-Daydream-v1.0.0-Windows-VST3.zip`](dist/ECHOSCAPE-Daydream-v1.0.0-Windows-VST3.zip) and [`CLAP`](dist/ECHOSCAPE-Daydream-v1.0.0-Windows-CLAP.zip): Windows 64-bit
- [`MPC-Gen1`](dist/ECHOSCAPE-Daydream-v1.0.0-MPC-Gen1.zip) and [`MPC-Gen2`](dist/ECHOSCAPE-Daydream-v1.0.0-MPC-Gen2.zip)

## Install on the MPC

Needs MPC OS 3.10.1 or later with External Plugin Support turned on:
Preferences > Enhancements (Beta) > Enable Enhancements and External Plugin Support.

  1. Unzip.
  2. Copy the folder "ECHOSCAPE - VST - Daydream" into a folder named "VST2 Plugins"
     at the top of your MPC's drive (internal drive, SD card or USB stick). Create the folder if needed.
  3. Restart the MPC, then load Daydream as a plugin instrument.

Each zip also has an INSTALL.txt.

## Source

Full MPC Plugin SDK project: `src/` (engine and plugin), `skin/` (artwork and skin builder), `skins/` (built skin), `plugin.json`, plus the original notes in `PLUGIN-NOTES.md`. Build with `python3 tools/build.py "plugins/Daydream" --target all` from the SDK.

*Screens above are drawn from the skin by `tools/preview.py`, not photographed on an MPC.*

---
ECHOSCAPE · [thumpermusic.us](https://www.thumpermusic.us) · [Bandcamp](https://thumper1.bandcamp.com/) · [Ko-fi](https://ko-fi.com/jamiestarrmusic)
