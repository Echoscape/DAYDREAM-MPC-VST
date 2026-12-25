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
| **Genre only** | The default: each genre's own chord progression, in a key picked by the seed (or set Key yourself) |
| **A .mid file** | Put files in `<drive>/Daydream/MIDI In/` (sub-folders are fine), then turn the **Source** knob. Three starter loops ship with the plugin |
| **Capture from the track** | Set **Input = Capture Keys**, press Play and play (or let the track's pattern play) into the Daydream track. The first note starts the capture at its bar. After **Bars** bars (4 when Bars = Source), that becomes the source. Single notes below about G2, and the low note under a chord, become bass. Chords stay chords, and other single notes become melody. **Capture Drums** replaces just the drum groove. Press **RECAPTURE** to grab again |
| **Evolve** | Makes the selected variation the new source, so you can keep iterating |

## Screens

* **F1 DREAM:**
  * 8 big variation pads. Tap one to switch, live.
  * **DREAM**: 8 fresh takes, new seed.
  * **EVOLVE**: the selected take becomes the source.
  * **EXPORT**: the selected take, as `.mid`.
  * **EXPORT ALL**: all 8.
  * **RECAPTURE**: grab a new source from the track.
  * The top line shows the take, genre, key and length, plus the chord row of the selected take.
* **F2 SHAPE:** Genre, Source, Key, Bars, Wildness, Complexity, Swing, Humanize, Variation, Input, Pad Base, Playback, MIDI Out, Output.
* **F3 PARTS:** each part set to Vary, Keep source or Off, plus its level.

Changing Genre, Key, Bars or any of the four amount knobs re-dreams the 8 takes with the same seed. Take 1 stays closest to the source, and later takes get wilder.

## Performing with the pads

Set **Input = Pads**. Starting at **Pad Base** (default C1 = note 36):
- the first 8 notes pick variations 1–8;
- the 9th note = Dream;
- the 10th note = Evolve.

If your pads start at a different note, change Pad Base (MPC pad 1 is often note 37).

**Playback** options:
- **With Transport** (default): plays only while the MPC plays.
- **Always**: free-runs its own clock.
- **Off**: silent, for when you only want the MIDI files.

## Building

Same as the other ECHOSCAPE plugins (Akai MPC Plugin SDK):

```bash
cd mpc-plugin-builder-sdk
python3 tools/build.py "path/to/Daydream" --target native --toolchain gcc   # once: writes build/params.json
python3 "path/to/Daydream/skin/build_skins.py" --sdk .                      # writes skins/
python3 tools/build.py "path/to/Daydream"                                   # full build (zig): arm32 + arm64 + output folder
```

Copy the output folder **`ECHOSCAPE - VST - Daydream`** into `VST2 Plugins` on the MPC drive, and load Daydream as a **plugin instrument** on a plugin track. The `Daydream/MIDI In` and `Daydream/MIDI Out` folders live at the top of the same drive. MIDI Out is created on your first export.

If the MPC rejects the custom DREAM page, rebuild the skins with `--basic`.

### Files

* `src/Daydream.cpp`: the plugin (parameters, pads/capture input, playback, export, state)
* `src/DreamEngine.h`: the variation engine: MIDI read/write, analysis, the 10 genre presets, all generators (a C++ port of the web Daydream Engine)
* `src/DreamSynth.h`: the built-in sounds
* `skin/build_skins.py`: the MPC touch UI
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
* AddressSanitizer, UndefinedBehaviorSanitizer and ThreadSanitizer runs are clean.
* CPU is about 1% of one desktop core. Please check the load on the MPC with a busy genre such as Hyperpop or French Touch.
* **Not tested on hardware yet:**
  * the pad buttons on the DREAM page;
  * capture timing from a real MPC track;
  * that the plugin can write the `Daydream/MIDI Out` folder on the MPC's drive.
