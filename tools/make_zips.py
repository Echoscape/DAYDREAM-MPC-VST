#!/usr/bin/env python3
"""Splits the finished build into one zip per MPC generation, in dist/."""
import json, os, zipfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
NAME = "ECHOSCAPE - VST - Daydream"
BUILD, OUT = os.path.join(ROOT, "build", NAME), os.path.join(ROOT, "dist")
GENERATIONS = {
    "Gen1": ("arm32", "file64", "MPC Live, Live II, One, One+, X, X SE, Key 61, Key 37 and Force (32-bit)"),
    "Gen2": ("arm64", "file32", "MPC Live III, MPC XL and later 64-bit MPCs"),
}
INSTALL = """ECHOSCAPE Daydream {version} - MPC standalone, {gen}
============================================================

For: {models}

Needs MPC OS 3.10.1 or later with External Plugin Support turned on:
  Preferences > Enhancements (Beta) > Enable Enhancements and External Plugin Support.

Install
  1. Unzip.
  2. Copy the folder "{name}" into a folder named "VST2 Plugins"
     at the top of your MPC's drive (internal drive, SD card or USB stick). Create the folder if needed.
     Updating? Delete the old "{name}" folder first.
  3. Restart the MPC, then load Daydream as a plugin instrument.

Play
  DREAM  Tap a moon to hear a dream. 1 stays closest to your idea, 8 is the wildest. Press play on the MPC to hear it.
  STYLE  Pick one of ten styles and set how wild, busy, swung and loose it is.
  START  Choose what the dreams grow from: the style, your keys, your drums or a MIDI file.
  MIX    Set each part's level, and let it Change, Keep it as you gave it, or turn it Off.
  PADS   For MPCe pads (MPC Live III and XL). Switch MPCe PADS on, and turn MPE on for the track too. Pads 1 to 8 pick
         a dream, and the corner you strike plays it closer to your idea, wilder, sparser or busier.
         HIT keeps the corner until the next pad. SLIDE follows your finger and lets go when you lift it.
  SETUP  Press the PADS key again. Let ordinary pads pick dreams, and other settings you rarely need.
  CABLES The mod matrix. Double-tap a circle to choose what moves, double-tap a square to choose what it moves, then
         drag the thread between them to set how much. Every thread can be automated.
  Saved dreams go to Daydream/MIDI Out on the same drive. Put your own .mid files in Daydream/MIDI In.

ECHOSCAPE - https://www.thumpermusic.us
"""

version = json.load(open(os.path.join(BUILD, "plugin.json")))["version"]
for gen, (arch, drop, models) in GENERATIONS.items():
    path = os.path.join(OUT, "ECHOSCAPE-Daydream-v%s-MPC-%s.zip" % (version, gen))
    with zipfile.ZipFile(path, "w", zipfile.ZIP_DEFLATED) as z:
        for folder, _, files in os.walk(BUILD):
            for f in sorted(files):
                full = os.path.join(folder, f)
                rel = os.path.join(NAME, os.path.relpath(full, BUILD))
                if f.endswith(".so") and arch not in f:
                    continue
                if rel == os.path.join(NAME, "plugin.json"):
                    info = json.load(open(full))
                    info.pop(drop, None)
                    z.writestr(rel, json.dumps(info, indent=2))
                else:
                    z.write(full, rel)
        z.writestr("INSTALL.txt", INSTALL.format(version=version, gen=gen, models=models, name=NAME))
    print(os.path.basename(path), "%.1f MB" % (os.path.getsize(path) / 1e6))
