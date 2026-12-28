# Daydream — ECHOSCAPE (MPC instrument plugin)

The Daydream Engine, standalone on the MPC. It writes **8 variations** (chords, bass, melody, arp and drums) in one of ten genre styles:

- Hyperpop
- Slushwave
- PluggnB
- Future R&B
- K-Pop
- Future Bass
- French Touch
- Euphoric EDM
- Lo-fi
- Synthwave

It plays the selected variation with built-in sounds, locked to the MPC's transport, and exports any of them as `.mid` files.

## The one limit, and how this works around it

MPC plugins can't send MIDI to other MPC tracks: the MPC ignores plugin MIDI output. So Daydream does three things instead:

1. **Plays the variations itself** with built-in sounds: saw-pad chords, an 808-style gliding bass, lead, pluck arp and a synthesized drum kit, each with its own level.
2. **Exports `.mid` files** to `<drive>/Daydream/MIDI Out/`. Load them onto tracks from the MPC browser to use your own sounds.
3. **Has a MIDI Out switch** for hosts or future firmware that pass plugin MIDI through. Channels: chords 1, bass 2, melody 3, arp 4, drums 10.

## Where the source comes from

| Source | How |
|---|---|
| **The style** | The default: each style's own chord progression, in a key picked by the seed (or set Key yourself) |
| **A MIDI file** | Put files in `<drive>/Daydream/MIDI In/` (sub-folders are fine), tap **A MIDI FILE** and step through them. Three starter loops ship with the plugin |
| **My keys / My drums** | Tap **MY KEYS** or **MY DRUMS**, press Play and play (or let the track's pattern play) into the Daydream track. You hear what you play; while it records, only the parts you are not playing stay on. The first note starts the capture at its bar, and after **Length** bars (4 when Length = Auto) it becomes the source. Single notes below about G2, and the low note under a chord, become bass. Chords stay chords, and other single notes become melody. MY DRUMS replaces just the drum groove. **START OVER** listens again |
| **More like this** | Makes the selected dream the new source, so you can keep iterating |


## Screens (1.1)

* **DREAM:** 8 moons, one per variation. Moon 1 stays closest to the source, 8 is the wildest. **NEW DREAMS** makes 8 fresh takes, **MORE LIKE n** makes the selected one the source, **SAVE** and **SAVE ALL** write `.mid` files, and a line confirms it.
* **STYLE:** ten styles, and Wild, Busy, Swing and Loose (Wildness, Complexity, Swing and Humanize in 1.0).
* **START:** what the dreams grow from, plus Key and Length.
* **MIX:** level and Change / Keep / Off for each part, and the volume.
* **SETUP:** pads, First Pad, when Daydream plays, MIDI Out.

Changing the style, key, length, any of the four sliders or a part's mode re-dreams the 8 takes with the same seed.

## Performing with the pads

Turn on **PADS PICK DREAMS** in SETUP. Starting at **FIRST PAD** (default C1 = note 36), the first 8 notes pick dreams 1 to 8, the 9th makes new dreams and the 10th makes more like the selected one. If your pads start at a different note, change FIRST PAD (MPC pad 1 is often note 37). While START is listening to you, the pads play instead.

## Taps and redrawing on the MPC

One tap can reach a plugin as two presses, and the MPC redraws a value the plugin changes itself only when told. So the action buttons ignore a second press within 250 ms, and a separate thread reports changed values. `tests/touch_test.cpp` checks both in simulation. Neither is confirmed on an MPC yet.

## Projects from 1.0

Parameter ids and order are unchanged, and new parameters are at the end. 1.0's Input parameter still exists: when a project or automation sets it, it is passed on to Start From or Pads Pick Dreams.

## Building

```bash
python3 <sdk>/tools/build.py . --target native   # writes build/params.json
node skin/art/render.js                          # draws skin/images/ (not in git); needs Playwright
python3 skin/build_skins.py                      # writes skins/
python3 <sdk>/tools/build.py .                   # arm32 + arm64 + output folder
python3 tools/make_zips.py                       # dist/
```

### Files

* `src/Daydream.cpp`: the plugin (parameters, pads/capture input, playback, export, state)
* `src/DreamEngine.h`: the variation engine: MIDI read/write, analysis, the 10 genre presets, all generators (a C++ port of the web Daydream Engine)
* `src/DreamSynth.h`: the built-in sounds
* `skin/art/`: the artwork, drawn in code (fonts: Elsie Swash Caps and Titillium Web, SIL OFL)
* `skin/build_skins.py`: the MPC touch UI
* `tools/preview.py`: draws the pages from the built skin
* `tools/make_demos.cpp`: writes the starter loops into `Content/MIDI`
* `tests/engine_test.cpp`: every genre × wildness × 8 takes, MIDI round trip, analysis, parser fuzzing
* `tests/plugin_test.cpp`: drives the plugin directly: captures Am–F–C–G from MIDI input, switches takes with a pad, exports, saves and restores

## Tested here

* `host_sim`: passes over many random seeds and buffer sizes. State save/restore brings every parameter back.
  * One expected warning: "still sounding after all-notes-off", because the sequence keeps playing while the transport runs.
  * Another expected warning: "silence with the transport stopped", because playback follows the transport by default.
* **Capture:** a played Am–F–C–G loop is read back as A minor, Am F C G, with the bass split out.
* **Export:** writes valid `.mid` files.
* **State restore:** a restored project regenerates identical takes.
* **1.0 projects:** a project saved by a 1.0 build loads with every setting and the same chords (`tests/touch_test.cpp`).
* AddressSanitizer, UndefinedBehaviorSanitizer and ThreadSanitizer runs are clean.
* CPU is about 1% of one desktop core. Please check the load on the MPC with a busy genre such as Hyperpop or French Touch.
* **Not tested on hardware yet:**
  * the 1.1 touch pages;
  * capture timing from a real MPC track;
  * that the plugin can write the `Daydream/MIDI Out` folder on the MPC's drive.
