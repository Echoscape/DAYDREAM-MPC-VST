#!/usr/bin/env python3
"""build_skins.py - builds Daydream's MPC touch UI into ../skins/.

  F1 DREAM  8 moons (tap to switch), New Dreams / More Like / Save / Save All
  F2 STYLE  10 styles, and the Wild / Busy / Swing / Loose sliders
  F3 START  what the dreams are built from: the style, your keys, your drums or a MIDI file; key and length
  F4 MIX    a level and Change / Keep / Off for each part, and the volume
  F5 PADS   the four corners of an MPCe pad; F5 again: SETUP  pads, playback and MIDI out
  F6 CABLES the mod matrix: six patch cables and two LFOs

The pictures are drawn by art/pages.js (node skin/art/render.js) into images/, with their places in layout.json.

Usage (after a native build, so build/params.json exists):
    python3 skin/build_skins.py
"""
import json
import os
import shutil
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
PROJECT = os.path.dirname(HERE)
CREAM, SOFT, PEACH, INK = "fffff1da", "ffcfd5f5", "ffffd9a0", "ff16204a"
TINTS = ["fff7b6c8", "ffb0e6cf", "ffa9d3f2", "ffc9b3f1"]
ROLES = ["Chords", "Bass", "Melody", "Arp", "Drums"]

# ---------------------------------------------------------------- order-preserving JSON
# The MPC's skin parser reads keys in order and relies on duplicate "version" keys, so the
# files are handled as lists of (key, value) pairs, never as dicts.

class Obj(list):
    pass


def load_pairs(path):
    with open(path, encoding="utf-8") as f:
        return json.load(f, object_pairs_hook=lambda pairs: Obj(pairs))


def dump_pairs(value, indent=0):
    pad = "  " * indent
    if isinstance(value, Obj):
        if not value:
            return "{}"
        items = ["%s  %s: %s" % (pad, json.dumps(k), dump_pairs(v, indent + 1)) for k, v in value]
        return "{\n" + ",\n".join(items) + "\n" + pad + "}"
    if isinstance(value, list):
        if not value:
            return "[]"
        items = ["%s  %s" % (pad, dump_pairs(v, indent + 1)) for v in value]
        return "[\n" + ",\n".join(items) + "\n" + pad + "]"
    return json.dumps(value)


def get(obj, key):
    for k, v in obj:
        if k == key:
            return v
    raise KeyError(key)


def setk(obj, key, value):
    for i, (k, v) in enumerate(obj):
        if k == key:
            obj[i] = (k, value)
            return
    obj.append((key, value))


def O(*pairs):
    return Obj(list(pairs))

# ---------------------------------------------------------------- component helpers

def bounds(x, y, w, h, focus="No", when=None, hide=False):
    pairs = [("version", 2 if when else 1), ("acceptsHWFocus", focus), ("showWhenDataModelInvalid", "Hide" if hide else "Show"),
             ("whenVisible", "Always"), ("boundsType", "Absolute"), ("bounds", "%d %d %d %d" % (x, y, w, h))]
    if when:
        pairs.append(("additionalInvalidatingHandles", list(when)))
    return Obj(pairs)


def entry(name, kind, data, b, handle=None):
    remap = [O(("key", "Data"), ("value", handle))] if handle else []
    return O(("version", 2), ("componentData", O(("version", 1), ("name", name), ("type", kind), ("data", data))),
             ("handle remapping", O(("version", 1), ("map", remap))), ("bounds", b))


def text_style(height, colour, just, style="Bold"):
    return O(("version", 1), ("font", O(("version", 1), ("name", "Titillium Web"), ("style", style), ("height", float(height)))),
             ("colour", colour), ("justification", just), ("case", "Original"))


def background(colour="0"):
    side = lambda: O(("version", 1), ("colour", colour), ("image", ""))
    return O(("version", 1), ("focussed", side()), ("unfocussed", side()))


def component(children, actions=(), colour="0", ignore=False):
    return O(("version", 2), ("actions", list(actions)), ("backgroundData", background(colour)), ("ignoreMousePresses", ignore),
             ("disableCoarseDataWheel", False), ("componentsData", children))


def action(on, handler, extra=""):
    return O(("version", 1), ("onAction", on), ("handler", handler), ("handleName", "Data"), ("additionalData", extra))


def overlay(kind, *extra):
    lost = O(("version", 1), ("onAction", "Focus Lost"), ("handler", "Focus Lost"), ("handleName", "Focus Lost"), ("additionalData", ""))
    first = 2 if kind == "KnobOverlay" else 1
    data = O(("version", first), ("version", 1), ("actions", [lost]), *extra, ("handleName", "Data"))
    return component([entry("overlay", kind, data, bounds(0, 0, 1280, 800))], colour="ff141d45", ignore=True)


def touch(overlay_name):
    """Touching a control brings its Q-Links up; a double tap opens the big editor or the list."""
    return [action("Mouse Down", "Q-Link"), action("Double Click", "Show Overlay", overlay_name), action("Enter Pressed", "Show Overlay", overlay_name)]


def focus_ring(w, h):
    e = entry("focus", "Focus", O(("version", 1), ("backgroundColour", "14ffffff"), ("outlineColour", "fffff1da"), ("backgroundInset", 4.0),
                                  ("outlineThickness", 2.0)), bounds(0, 0, w, h))
    setk(get(e, "bounds"), "whenVisible", "WhenFocussed")
    return e


def fader(pic, drag, overlay_name="knob overlay"):
    w, h = pic["w"], pic["h"]
    knob = O(("version", 3), ("knobType", "FilmStrip"), ("filmStrip", pic["name"] + ".png"), ("numFrames", pic["frames"]), ("invert", False),
             ("dragOrientation", drag), ("handleName", "Data"))
    return component([focus_ring(w, h), entry("fader", "Knob", knob, bounds(0, 0, w, h))], touch(overlay_name))


def value_box(w, h, height, colour, overlay_name):
    """A value on its own: drag it, or double-tap it."""
    knob = O(("version", 4), ("knobType", "ValueSlider"), ("textStyle", text_style(height, colour, "horizontallyCentred verticallyCentred")),
             ("dragOrientation", "Vertical"), ("handleName", "Data"))
    return component([focus_ring(w, h), entry("value", "Knob", knob, bounds(0, 0, w, h))], touch(overlay_name))


class Pages:
    def __init__(self, params, layout):
        self.index = {p["name"]: p["index"] for p in params}
        self.pics = {p["name"]: p for p in layout}
        self.defs = [("knob overlay", overlay("KnobOverlay", ("overlayType", "Knob With Header"), ("scaleType", "Linear"),
                                              ("polarityType", "Unipolar"), ("showMinusSign", True))),
                     ("bipolar overlay", overlay("KnobOverlay", ("overlayType", "Knob With Header"), ("scaleType", "Linear"),
                                                 ("polarityType", "Bipolar"), ("showMinusSign", True))),
                     ("menu overlay", overlay("MenuOverlay", ("withNumbers", False)))]
        self.items = []

    def p(self, name):
        return "Parameter %d" % self.index[name]

    def when(self, step, count, name):
        return "IndexedEnabling/%d/%d/%s" % (step, count, self.p(name))

    def picture(self, name, when=None):
        q = self.pics[name]
        self.items.append(entry(name, "Image", O(("version", 2), ("imageType", "Regular"), ("colour", "0"), ("image", name + ".png")),
                                bounds(q["x"], q["y"], q["w"], q["h"], when=when)))

    def follow(self, name, param):
        """A picture strip that shows the frame of a parameter's step."""
        q = self.pics[name]
        self.items.append(entry(name, "Image", O(("version", 2), ("imageType", "FilmStrip"), ("colour", "0"), ("image", name + ".png"),
                                                 ("numFrames", q["frames"]), ("handleName", self.p(param))), bounds(q["x"], q["y"], q["w"], q["h"])))

    def pick(self, name, param, step, count, when=None):
        """One choice of several."""
        q = self.pics[name + "_off"]
        self.items.append(entry(name, "Button", O(("version", 2), ("onImage", name + "_on.png"), ("offImage", name + "_off.png"), ("buttonId", step),
                                                  ("numButtonsInGroup", count), ("handleName", self.p(param)), ("gestureBehaviour", "Instant")),
                                bounds(q["x"], q["y"], q["w"], q["h"], when=when)))

    def press(self, name, param, when=None):
        """A button that acts once per tap."""
        q = self.pics[name + "_off"]
        self.items.append(entry(name, "Button", O(("version", 2), ("onImage", name + "_on.png"), ("offImage", name + "_off.png"), ("buttonId", 1),
                                                  ("numButtonsInGroup", 2), ("handleName", "ResetOnGestureEnd/" + self.p(param)), ("gestureBehaviour", "Hold")),
                                bounds(q["x"], q["y"], q["w"], q["h"], when=when)))

    def nonzero(self, *names):
        return ["NonZero/" + self.p(n) for n in names]

    def strip(self, name, param, x, y, drag="Vertical", overlay_name="menu overlay", when=None):
        """A picture strip used as a control, any number of times."""
        q = self.pics[name]
        if name not in [n for n, _ in self.defs]:
            self.defs.append((name, fader(q, drag, overlay_name)))
        self.items.append(entry(param, name, O(("version", 1), ("handleName", "Data")), bounds(x, y, q["w"], q["h"], "Yes", when=when, hide=bool(when)), self.p(param)))

    def slide(self, name, param, drag):
        q = self.pics[name]
        self.defs.append((name, fader(q, drag)))
        self.items.append(entry(name, name, O(("version", 1), ("handleName", "Data")), bounds(q["x"], q["y"], q["w"], q["h"], "Yes"), self.p(param)))

    def value(self, param, x, y, w, h, height, colour, just="horizontallyCentred verticallyCentred", style="Bold", when=None):
        self.items.append(entry(param, "Label", O(("version", 1), ("textStyle", text_style(height, colour, just, style)), ("type", "Value"),
                                                  ("handleName", self.p(param))), bounds(x, y, w, h, when=when, hide=True)))

    def box(self, name, param, x, y, w, h, height, colour, overlay_name):
        self.defs.append((name, value_box(w, h, height, colour, overlay_name)))
        self.items.append(entry(name, name, O(("version", 1), ("handleName", "Data")), bounds(x, y, w, h, "Yes"), self.p(param)))

    def tab(self, number, name, sub=0):
        root = component(self.items, colour="ff0e1838")
        self.items = []
        return O(("version", 1), ("tabName", name), ("fnKeyIndex", number), ("fnKeySubIndex", sub), ("componentDefinition", root), ("qlinkBoundsData", []))


def tabs(g):
    right, left = "right verticallyCentred", "left verticallyCentred"
    # DREAM
    g.picture("bg_dream")
    g.follow("style_name", "Style")
    g.value("Chord Row", 600, 14, 640, 60, 46, PEACH, right)
    g.value("Key And Length", 600, 72, 640, 42, 36, SOFT, right, "SemiBold")
    g.picture("dots", [g.when(0, 2, "Saved")])
    g.value("Save Note", 300, 370, 830, 46, 42, PEACH, when=[g.when(1, 2, "Saved")])
    for i in range(8):
        g.picture("now%d" % (i + 1), [g.when(i + 1, 9, "Now Playing")])
    for i in range(8):
        g.pick("moon%d" % (i + 1), "Dream", i, 8)
    g.press("new", "New Dreams")
    for i in range(8):
        g.press("more%d" % (i + 1), "More Like This", [g.when(i, 8, "Dream")])
    g.press("save", "Save")
    g.press("save_all", "Save All")
    yield g.tab(0, "DREAM")
    # STYLE
    g.picture("bg_style")
    for i in range(10):
        g.pick("style%d" % i, "Style", i, 10)
    for i, name in enumerate(["Wild", "Busy", "Swing", "Loose"]):
        g.value(name, 24 + i * 310 + 150, 430, 126, 52, 46, TINTS[i], right)
        g.slide("feel%d" % i, name, "Horizontal")
    yield g.tab(1, "STYLE")
    # START
    g.picture("bg_start")
    for i in range(4):
        g.pick("start%d" % i, "Start From", i, 5)
    frm = lambda i: g.when(i, 5, "Start From")
    for i, say in enumerate(["style", "keys", "drums", "file", "dream"]):
        g.picture("say_" + say, [frm(i)])
    for i in (1, 2):
        g.value("Listening", 54, 528, 330, 52, 38, TINTS[0], left, when=[frm(i)])
        g.press("over", "Start Over", [frm(i)])
    g.value("MIDI File", 54, 456, 560, 58, 44, TINTS[2], left, when=[frm(3)])
    g.press("file_prev", "File Back", [frm(3)])
    g.press("file_next", "File Next", [frm(3)])
    g.box("key box", "Key", 652, 452, 286, 92, 76, "ffc9b3f1", "menu overlay")
    for i in range(4):
        g.pick("bars%d" % i, "Length", i, 4)
    yield g.tab(2, "START")
    # MIX
    g.picture("bg_mix")
    for i, role in enumerate(ROLES):
        g.slide("level%d" % i, role + " Level", "Vertical")
        g.value(role + " Level", 24 + i * 207, 346, 197, 44, 42, CREAM)
        for j in range(3):
            g.pick("part%d_%d" % (i, j), role + " Mode", j, 3)
    g.slide("level5", "Volume", "Vertical")
    g.value("Volume", 24 + 5 * 207, 544, 197, 44, 42, CREAM)
    yield g.tab(3, "MIX")
    # PADS
    g.picture("bg_pads")
    g.follow("pad", "Pad Corner")
    for i, corner in enumerate(["Top Left", "Top Right", "Low Left", "Low Right"]):
        q = g.pics["corner%d" % i]
        g.strip("corner%d" % i, corner, q["x"], q["y"])
    for x, name in [(196, "Pad X"), (406, "Pad Y"), (568, "Pad Press")]:
        g.value(name, x, 548, 86, 50, 36, CREAM, left)
    for j in range(2):
        g.pick("pads_on%d" % j, "MPCe Pads", j, 2)
        g.pick("padstyle%d" % j, "Pad Style", j, 2)
    yield g.tab(4, "PADS")
    # SETUP
    g.picture("bg_setup")
    for j in range(2):
        g.pick("pads%d" % j, "Pads Pick Dreams", j, 2)
        g.pick("midi%d" % j, "MIDI Out", j, 2)
    for j in range(3):
        g.pick("play%d" % j, "Play Sound", j, 3)
    g.picture("pad_note")
    g.box("pad box", "First Pad", 1024, 197, 206, 84, 44, INK, "knob overlay")
    yield g.tab(4, "SETUP", 1)
    # CABLES
    g.picture("bg_cables")
    for i in range(6):
        x, y = [24, 646][i // 3], [14, 166, 318][i % 3]
        frm, to, amount = ("Cable %d %s" % (i + 1, k) for k in ("From", "To", "Amount"))
        both = g.nonzero(frm, to)
        g.strip("from", frm, x + 16, y + 6)
        g.strip("cable", amount, x + 133, y + 12, "Horizontal", "bipolar overlay", both)
        g.strip("to", to, x + 498, y + 6)
        g.value(frm, x + 20, y + 98, 220, 40, 36, SOFT, left)
        g.value(to, x + 370, y + 98, 220, 40, 36, SOFT, right)
        g.value(amount, x + 240, y + 98, 130, 40, 38, PEACH, when=both)
    for i, name in enumerate(["LFO 1 Shape", "LFO 1 Rate", "LFO 2 Shape", "LFO 2 Rate"]):
        g.box("lfo%d" % i, name, 24 + i * 311 + 12, 526, 275, 76, 58, TINTS[i // 2 * 2], "menu overlay")
    yield g.tab(5, "CABLES")


# The Q-Links, top row of knobs first. On an MPC with four knobs the top row comes up first.
CABLE_KNOBS = [n for i in (1, 2, 3) for n in ("Cable %d From" % i, "Cable %d Amount" % i, "Cable %d From" % (i + 3), "Cable %d Amount" % (i + 3))]
QLINKS = [["Dream", "Style", "Wild", "Busy", "Swing", "Loose", "Key", "Length",
           "Chords Level", "Bass Level", "Melody Level", "Arp Level", "Drums Level", "Volume"],
          ["Wild", "Busy", "Swing", "Loose", "Style", "Dream"],
          ["Start From", "MIDI File", "Key", "Length"],
          ["Chords Level", "Bass Level", "Melody Level", "Arp Level", "Drums Level", "Volume", None, None,
           "Chords Mode", "Bass Mode", "Melody Mode", "Arp Mode", "Drums Mode"],
          ["MPCe Pads", "Pad Style", "Dream", "Volume", "Top Left", "Top Right", "Low Left", "Low Right"],
          ["Pads Pick Dreams", "First Pad", "Play Sound", "MIDI Out"],
          CABLE_KNOBS + ["LFO 1 Shape", "LFO 1 Rate", "LFO 2 Shape", "LFO 2 Rate"]]
KEYS = [(1, 1), (2, 1), (3, 1), (4, 1), (5, 1), (5, 2), (6, 1)]      # the function key and press of each page above
KNOB_ORDER = [13, 14, 15, 16, 9, 10, 11, 12, 5, 6, 7, 8, 1, 2, 3, 4]


def knobs(index, names):
    at = dict(zip(KNOB_ORDER, names))
    return O(*[("Q-Link %d" % n, index[at[n]] if at.get(n) else -1) for n in range(1, 17)])


def main():
    params_path = os.path.join(PROJECT, "build", "params.json")
    if not os.path.exists(params_path):
        sys.exit("build/params.json not found: run  python tools/build.py <project> --target native  first")
    params = json.load(open(params_path))["params"]
    layout = json.load(open(os.path.join(HERE, "layout.json")))
    g = Pages(params, layout)
    pages = list(tabs(g))
    LISTS = [n % i for i in range(1, 7) for n in ("Cable %d From", "Cable %d To")] + [n % i for i in (1, 2) for n in ("LFO %d Shape", "LFO %d Rate")]
    fixed = ["Style", "Key", "Length", "Play Sound", "Start From", "Pad Style", "Top Left", "Top Right", "Low Left", "Low Right"] + LISTS + [r + " Mode" for r in ROLES]
    steps = {p["name"]: p["choices"] for p in params if p["name"] in fixed}
    steps["Pads Pick Dreams"] = steps["MIDI Out"] = steps["MPCe Pads"] = ["Off", "On"]
    steps["Start From"] = ["The Style", "My Keys", "My Drums", "A MIDI File", "A Dream"]      # params.json can't list these: trying them out starts things
    for name in ("New Dreams", "More Like This", "Save", "Save All", "Start Over", "File Back", "File Next"):
        steps[name] = ["Off", "On"]
    steps["Dream"] = [str(i) for i in range(1, 9)]
    info = lambda: O(("version", 1), ("type", "CompleteDescription"))
    tui = O(("pageData", O(("version", 1),
                           ("componentDefinitions", O(("version", 2), ("importFiles", []),
                                                      ("localComponentDefinitions", [O(("key", k), ("value", v)) for k, v in g.defs]))),
                           ("replacementStrings", [O(("key", g.p(n)), ("value", steps[n])) for n in sorted(steps, key=g.index.get)]),
                           ("info", info()), ("tabs", pages))))
    ql = O(("version", 4), ("info", info()),
           ("Screen Mode Q-Links", O(("version", 4), ("map", [O(("Tab", KEYS[i][0]), ("SubTab", KEYS[i][1]), ("Bank Direction", "RowTopDown"),
                                                               ("Q-Links", knobs(g.index, n))) for i, n in enumerate(QLINKS)]))),
           ("Program Mode Q-Links", knobs(g.index, QLINKS[0])))
    dest = os.path.join(PROJECT, "skins")
    shutil.rmtree(dest, ignore_errors=True)
    shutil.copytree(os.path.join(HERE, "images"), dest)
    open(os.path.join(dest, "TUI.json"), "w").write(dump_pairs(tui) + "\n")
    open(os.path.join(dest, "Q-Links.json"), "w").write(dump_pairs(ql) + "\n")
    print("skins written to", dest)


if __name__ == "__main__":
    main()
