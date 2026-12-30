# Daydream by ECHOSCAPE

Daydream: genre-flavoured MIDI variations (chords, bass, melody, arp, drums) of a captured loop, a .mid file or a genre progression, played with built-in sounds and exported as .mid.

![Daydream](previews/Daydream_DREAM.png)

| | |
|---|---|
| ![STYLE](previews/Daydream_STYLE.png) | ![START](previews/Daydream_START.png) |
| ![MIX](previews/Daydream_MIX.png) | ![SETUP](previews/Daydream_SETUP.png) |
| ![PADS](previews/Daydream_PADS.png) | ![CABLES](previews/Daydream_CABLES.png) |

## New in 1.2

**PADS**, for MPCe pads (MPC Live III and XL). Switch MPCe PADS on, and turn MPE on for the track. Pads 1 to 8 pick a
dream, and the corner you strike plays it closer to your idea, wilder, sparser or busier. Double-tap a corner to give it
another job, such as No Drums. HIT keeps the corner until the next pad; SLIDE follows your finger. Save and More Like This
use the version you hear.

**CABLES**, the mod matrix. Six cables run from an LFO, the loop position, the kick drum, pad pressure or the mod wheel to
the dream itself, a part's level, brightness, pitch or note length. Every cable amount can be automated.

With the pads off and no cables plugged in, 1.2 sounds exactly like 1.1 (`tests/pads_test.cpp`).

## Downloads

**Version 1.2.0, MPCe pads and mod matrix** (tested on an MPC Live III; the 32-bit Gen1 build has not been run on hardware)

- [`ECHOSCAPE-Daydream-v1.2.0-MPC-Gen1.zip`](dist/ECHOSCAPE-Daydream-v1.2.0-MPC-Gen1.zip): MPC Live, Live II, One, One+, X, X SE, Key 61/37, Force (32-bit)
- [`ECHOSCAPE-Daydream-v1.2.0-MPC-Gen2.zip`](dist/ECHOSCAPE-Daydream-v1.2.0-MPC-Gen2.zip): MPC Live III, MPC XL and later (64-bit)

**Version 1.1.0, the night-sky interface**: [`MPC-Gen1`](dist/ECHOSCAPE-Daydream-v1.1.0-MPC-Gen1.zip) and [`MPC-Gen2`](dist/ECHOSCAPE-Daydream-v1.1.0-MPC-Gen2.zip)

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

Full MPC Plugin SDK project: `src/` (engine and plugin), `skin/` (artwork and skin builder), `skins/` (built skin), `plugin.json`, plus the original notes in `PLUGIN-NOTES.md`. Put it in `plugins/Daydream` of the MPC Plugin SDK 1.2 or later and run `./release.sh`.

*Screens above are drawn from the skin by `tools/preview.py`, not photographed on an MPC.*

---
ECHOSCAPE · [thumpermusic.us](https://www.thumpermusic.us) · [Bandcamp](https://thumper1.bandcamp.com/) · [Ko-fi](https://ko-fi.com/jamiestarrmusic)
