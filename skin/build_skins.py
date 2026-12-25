#!/usr/bin/env python3
"""build_skins.py - builds Daydream's MPC touch UI into ../skins/.

  F1 DREAM  hand-written: 8 variation pads (tap to switch), Dream / Evolve / Export / Export All /
            Recapture buttons, the status line and the chord row of the selected variation.
  F2 SHAPE  genre, source, key, bars, wildness, complexity, swing, humanize, input, playback...
  F3 PARTS  vary / keep / off and level for chords, bass, melody, arp and drums.

Usage (after a native build so build/params.json exists):
    python3 skin/build_skins.py --sdk /path/to/mpc-plugin-builder-sdk
"""
import argparse
import json
import os
import shutil
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
PROJECT = os.path.dirname(HERE)

DYNAMIC = {"Source", "Pad Base", "Status", "Chord Row"} | {"Var %d Name" % i for i in range(1, 9)}
FN = {"DREAM": (0, 0), "SHAPE": (1, 0), "PARTS": (2, 0)}
INK = (24, 32, 74)
PAD_COLOURS = [(255, 93, 115), (255, 194, 61), (47, 107, 255), (24, 198, 166), (155, 123, 255), (255, 140, 66), (62, 200, 255), (255, 120, 200)]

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

def bounds(x, y, w, h, focus="No", hide=False):
    return O(("version", 1), ("acceptsHWFocus", focus), ("showWhenDataModelInvalid", "Hide" if hide else "Show"),
             ("whenVisible", "Always"), ("boundsType", "Absolute"), ("bounds", "%d %d %d %d" % (x, y, w, h)))


def entry(name, wtype, data, b, remap=None):
    return O(("version", 2),
             ("componentData", O(("version", 1), ("name", name), ("type", wtype), ("data", data))),
             ("handle remapping", O(("version", 1), ("map", [O(("key", k), ("value", v)) for k, v in (remap or [])]))),
             ("bounds", b))


def text_style(height, colour, just="horizontallyCentred verticallyCentred", style="SemiBold", case="Original"):
    return O(("version", 1), ("font", O(("version", 1), ("name", "Titillium Web"), ("style", style), ("height", float(height)))),
             ("colour", colour), ("justification", just), ("case", case))


def label_value(name, handle, x, y, w, h, height=22, colour="fff6eeff", just="horizontallyCentred verticallyCentred"):
    return entry(name, "Label", O(("version", 1), ("textStyle", text_style(height, colour, just)), ("type", "Value"), ("handleName", handle)),
                 bounds(x, y, w, h, hide=True))


def label_text(name, text, x, y, w, h, height=20, colour="ff8f7cab", just="left verticallyCentred"):
    return entry(name, "Label", O(("version", 1), ("textStyle", text_style(height, colour, just, "Regular", "Upper Case")),
                                  ("type", "Text"), ("handleName", "Invalid"), ("text", text)), bounds(x, y, w, h))


def image(name, path, x, y, w, h):
    return entry(name, "Image", O(("version", 2), ("imageType", "Regular"), ("colour", "0"), ("image", path)), bounds(x, y, w, h))

# ---------------------------------------------------------------- images

def make_images(out):
    from PIL import Image, ImageDraw, ImageFont

    def font(size):
        try:
            return ImageFont.load_default(size=size)
        except TypeError:
            return ImageFont.load_default()

    # pastel daylight sky with drifting glyphs
    W, H = 1280, 628
    sky = Image.new("RGBA", (W, H))
    top, mid, bot = (154, 216, 255), (207, 234, 255), (255, 225, 238)
    px = sky.load()
    for y in range(H):
        t = y / (H - 1)
        c = [int(top[i] + (mid[i] - top[i]) * min(1, t * 2)) if t < 0.5 else int(mid[i] + (bot[i] - mid[i]) * (t - 0.5) * 2) for i in range(3)]
        for x in range(W):
            px[x, y] = tuple(c) + (255,)
    glow = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    g = ImageDraw.Draw(glow)
    for cx, cy, r in [(180, 90, 220), (1050, 200, 260), (640, 560, 300)]:
        for k in range(r, 0, -12):
            g.ellipse((cx - k, cy - k * 0.45, cx + k, cy + k * 0.45), fill=(255, 255, 255, int(14 * (1 - k / r)) + 2))
    sky.alpha_composite(glow)
    sky.save(os.path.join(out, "dream_bg.png"))

    def chunky(w, h, fill, label, on, size=26, radius=18):
        im = Image.new("RGBA", (w, h), (0, 0, 0, 0))
        d = ImageDraw.Draw(im)
        off = 0 if on else 5
        d.rounded_rectangle((5, 5, w - 1, h - 1), radius, fill=INK + (255,))                 # offset shadow
        d.rounded_rectangle((off, off, w - 6 + off, h - 6 + off), radius, fill=fill + (255,), outline=INK + (255,), width=4)
        shine = Image.new("RGBA", (w, h), (0, 0, 0, 0))
        ImageDraw.Draw(shine).rounded_rectangle((off + 10, off + 8, w - 16 + off, off + (h - 6) // 2 - 2), radius - 6, fill=(255, 255, 255, 70 if on else 40))
        im.alpha_composite(shine)
        d = ImageDraw.Draw(im)
        dark = sum(fill) / 3 > 150
        d.text(((w - 6) // 2 + off, (h - 6) // 2 + off), label, fill=INK + (255,) if dark else (255, 255, 255, 255), font=font(size), anchor="mm")
        return im

    for i in range(8):
        c = PAD_COLOURS[i]
        chunky(184, 200, c, str(i + 1), True, 64, 26).save(os.path.join(out, "var%d_on.png" % (i + 1)))
        chunky(184, 200, (255, 255, 255), str(i + 1), False, 60, 26).save(os.path.join(out, "var%d_off.png" % (i + 1)))
    for name, colour in [("DREAM", (47, 107, 255)), ("EVOLVE", (255, 194, 61)), ("EXPORT", (255, 93, 115)), ("EXPORT ALL", (255, 93, 115)), ("RECAPTURE", (24, 198, 166))]:
        key = name.lower().replace(" ", "_")
        chunky(404, 70, colour, name, True, 28, 16).save(os.path.join(out, "btn_%s_on.png" % key))
        chunky(404, 70, colour, name, False, 28, 16).save(os.path.join(out, "btn_%s_off.png" % key))

# ---------------------------------------------------------------- DREAM page

def dream_tab(params):
    by_name = {p["name"]: p["index"] for p in params}
    P = lambda name: "Parameter %d" % by_name[name]
    ink = "ff18204a"
    comps = [image("sky", "dream_bg.png", 0, 0, 1280, 628),
             label_value("status", P("Status"), 24, 6, 620, 40, 26, ink, "left verticallyCentred"),
             label_value("chords", P("Chord Row"), 650, 6, 610, 40, 24, "ffd8344f", "right verticallyCentred")]
    x0, y0, cw, ch = 22, 58, 202, 282
    for i in range(8):
        col, row = i % 4, i // 4
        x, y = x0 + col * cw, y0 + row * ch
        data = O(("version", 2), ("onImage", "var%d_on.png" % (i + 1)), ("offImage", "var%d_off.png" % (i + 1)),
                 ("buttonId", i), ("numButtonsInGroup", 8), ("handleName", P("Variation")), ("gestureBehaviour", "Instant"))
        comps.append(entry("var %d" % (i + 1), "Button", data, bounds(x, y, 184, 200)))
        comps.append(label_value("var %d name" % (i + 1), P("Var %d Name" % (i + 1)), x - 6, y + 204, 196, 60, 16, ink, "horizontallyCentred top"))
    bx, by = 846, 58
    for j, (name, param) in enumerate([("dream", "Dream"), ("evolve", "Evolve"), ("export", "Export"), ("export_all", "Export All"), ("recapture", "Recapture")]):
        data = O(("version", 2), ("onImage", "btn_%s_on.png" % name), ("offImage", "btn_%s_off.png" % name), ("buttonId", 1), ("numButtonsInGroup", 2),
                 ("handleName", "ResetOnGestureEnd/" + P(param)), ("gestureBehaviour", "Hold"))
        comps.append(entry("btn " + name, "Button", data, bounds(bx, by + j * 84, 404, 70)))
    comps.append(label_text("hint", "Pads: Input = Pads, notes from Pad Base", 846, 482, 410, 28, 17, "ff4a557f"))
    comps.append(label_text("src caption", "Source", 846, 516, 100, 30, 18, "ff4a557f"))
    comps.append(label_value("src", P("Source"), 946, 516, 314, 30, 20, ink, "left verticallyCentred"))
    comps.append(label_text("genre caption", "Genre", 846, 550, 100, 30, 18, "ff4a557f"))
    comps.append(label_value("genre", P("Genre"), 946, 550, 314, 30, 20, ink, "left verticallyCentred"))
    comps.append(label_text("input caption", "Input", 846, 584, 100, 30, 18, "ff4a557f"))
    comps.append(label_value("input", P("Input"), 946, 584, 314, 30, 20, ink, "left verticallyCentred"))
    root = O(("version", 2), ("actions", []),
             ("backgroundData", O(("version", 1), ("focussed", O(("version", 1), ("colour", "ffcfeaff"), ("image", ""))),
                                  ("unfocussed", O(("version", 1), ("colour", "ffcfeaff"), ("image", ""))))),
             ("ignoreMousePresses", False), ("disableCoarseDataWheel", False), ("componentsData", comps))
    return O(("version", 1), ("tabName", "DREAM"), ("fnKeyIndex", 0), ("fnKeySubIndex", 0),
             ("componentDefinition", root), ("qlinkBoundsData", []))

# ---------------------------------------------------------------- ui.json for gen_ui

def control(p):
    if p["kind"] == "bool":
        return {"param": p["name"], "widget": "switch"}
    c = {"param": p["name"], "widget": "knob"}
    if p["kind"] == "choice":
        c["overlay"] = "menu"
    return c


def make_ui(params):
    by = {p["name"]: p for p in params}
    shape = ["Genre", "Source", "Key", "Bars", "Wildness", "Complexity", "Swing", "Humanize",
             "Variation", "Input", "Pad Base", "Playback", "MIDI Out", "Output"]
    roles = ["Chords", "Bass", "Melody", "Arp", "Drums"]
    parts = [r + " Mode" for r in roles] + [r + " Level" for r in roles]
    return {"kit": {"theme": "cyan", "accent": "ffff5d73"}, "qlinkGroups": "rows",
            "pages": [{"name": "SHAPE", "controls": [control(by[n]) for n in shape]},
                      {"name": "PARTS", "controls": [control(by[n]) for n in parts]}],
            "style": {"background": "ff13305a", "text": "fff3f1ff", "muted": "ffb9c3ea"}}


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--sdk", required=True, help="path to the MPC plugin builder SDK")
    ap.add_argument("--basic", action="store_true", help="skip the DREAM page (fallback if the MPC rejects it)")
    ap.add_argument("--out", default=os.path.join(PROJECT, "skins"), help="destination folder (default: skins/)")
    args = ap.parse_args()

    params_path = os.path.join(PROJECT, "build", "params.json")
    if not os.path.exists(params_path):
        sys.exit("build/params.json not found: run  python tools/build.py <project> --target native  first")
    data = json.load(open(params_path))
    for p in data["params"]:
        if p["name"] in DYNAMIC:
            p["kind"], p["choices"] = "int", []
    params = data["params"]

    tmp = tempfile.mkdtemp()
    patched = os.path.join(tmp, "params.json")
    json.dump(data, open(patched, "w"))
    ui_path = os.path.join(tmp, "ui.json")
    json.dump(make_ui(params), open(ui_path, "w"), indent=1)
    shutil.copy(ui_path, os.path.join(PROJECT, "ui.json"))
    out = os.path.join(tmp, "skins")
    subprocess.check_call([sys.executable, os.path.join(args.sdk, "tools", "gen_ui.py"), "--params", patched,
                           "--ui", ui_path, "--out", out, "--kit-cache", os.path.join(tmp, "kit")])

    tui_path, ql_path = os.path.join(out, "TUI.json"), os.path.join(out, "Q-Links.json")
    tui = load_pairs(tui_path)
    tabs = get(get(tui, "pageData"), "tabs")
    names = [get(t, "tabName") for t in tabs]
    if not args.basic:
        tabs.insert(0, dream_tab(params))
    shift = 0 if args.basic else 0
    for t in tabs:
        key, sub = FN[get(t, "tabName")]
        if args.basic:
            key -= 1
        setk(t, "fnKeyIndex", key)
        setk(t, "fnKeySubIndex", sub)
    open(tui_path, "w").write(dump_pairs(tui) + "\n")

    by_name = {p["name"]: p["index"] for p in params}
    ql = load_pairs(ql_path)
    mapping = get(get(ql, "Screen Mode Q-Links"), "map")
    for m in mapping:
        key, sub = FN[names[get(m, "Tab") - 1]]
        if args.basic:
            key -= 1
        setk(m, "Tab", key + 1)
        setk(m, "SubTab", sub + 1)
    if not args.basic:
        order = ["Variation", "Genre", "Wildness", "Complexity", "Swing", "Humanize", "Key", "Bars",
                 "Chords Level", "Bass Level", "Melody Level", "Arp Level", "Drums Level", "Output", "Source", "Input"]
        qlinks = O(*[("Q-Link %d" % (i + 1), by_name[order[i]]) for i in range(16)])
        mapping.insert(0, O(("Tab", 1), ("SubTab", 1), ("Bank Direction", "RowTopDown"), ("Q-Links", qlinks)))
    open(ql_path, "w").write(dump_pairs(ql) + "\n")

    if not args.basic:
        make_images(out)
    dest = os.path.abspath(args.out)
    if os.path.exists(dest):
        shutil.rmtree(dest)
    shutil.copytree(out, dest)
    shutil.rmtree(tmp)
    print("skins written to", dest)


if __name__ == "__main__":
    main()
