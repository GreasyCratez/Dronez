"""One ordered contract for Dronez: the parameter list (order and ids are permanent once released), which page and Q-Link
column each parameter is on, and src/dz_params.h for the engine. tools/make_skin.py imports it to draw the skin.

    python tools/panel.py        writes src/dz_params.h and refreshes plugin.json
"""
import json
import pathlib

VERSION = "0.1.0"
UID = "Drnz"
DESCRIPTION = (
    "A drone machine you can play like a weather system. Four stations of two reeds, tuned in pure ratios, ten kinds of "
    "source from bowed wheel to singing bowl, FM round a ring, and Weather that keeps it moving for as long as you leave "
    "it. Press a key, let go, and it lives by itself. Filters, throat, two bending delays, hall and an endless haze. "
    "64 programs."
)
root = pathlib.Path(__file__).resolve().parents[1]

NOTES = ["C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B"]
ROOT_LO = 24
ROOTS = ["%s%d" % (NOTES[n % 12], n // 12 - 1) for n in range(ROOT_LO, 73)]
SOURCES = ["Reed", "Hum", "Pipe", "String", "Wheel", "Bowl", "Wind", "Swarm", "Endless", "Under"]
RATIOS = ["1/4", "1/3", "1/2", "2/3", "3/4", "1/1", "16/15", "9/8", "8/7", "7/6", "6/5", "5/4", "9/7", "21/16", "4/3",
          "11/8", "7/5", "3/2", "8/5", "5/3", "7/4", "16/9", "9/5", "15/8", "2/1", "5/2", "3/1", "7/2", "4/1"]
# 14 sets that write the four ratios; "Own" leaves them as they are
SETS = [("Own", None),
        ("Unison", ("1/1", "1/1", "1/1", "1/1")), ("Fifths", ("1/2", "1/1", "3/2", "2/1")),
        ("Pa-Sa", ("3/4", "1/1", "1/1", "1/2")), ("Ma-Sa", ("2/3", "1/1", "1/1", "1/2")),
        ("Major", ("1/1", "5/4", "3/2", "2/1")), ("Minor", ("1/1", "6/5", "3/2", "9/5")),
        ("Seventh", ("1/1", "5/4", "3/2", "7/4")), ("Septimal", ("1/1", "9/8", "21/16", "7/4")),
        ("Overtone", ("1/1", "2/1", "3/1", "4/1")), ("Undertone", ("1/1", "1/2", "1/3", "1/4")),
        ("Otonal", ("1/1", "9/8", "5/4", "11/8")), ("Slendro", ("1/1", "8/7", "21/16", "3/2")),
        ("Cluster", ("1/1", "16/15", "15/8", "1/1")), ("Fourths", ("3/4", "1/1", "4/3", "16/9"))]
ROUTES = ["Ring", "Pairs"]
SHAPES = ["Low", "Band", "Twin"]
KEYS = ["Root", "Chord", "Stations"]
WHEELS = ["Feed", "Cross", "Colour", "Tide", "Haze", "Filter"]
UPS = ["Cross", "Feed"]
ST = "ABCD"

pages = {}      # page -> list of columns, each (caption, [parameter indices])
params = []     # (id, name, default, lo, hi, unit, kind, choices, decimals)
refs = []


def page(label):
    global cols
    cols = pages.setdefault(label, [])


def col(caption):
    global slots
    slots = []
    cols.append((caption, slots))


def ref(id):
    refs.append((slots, len(slots), id))
    slots.append(None)


def add(id, name, val, lo=0, hi=100, unit="%", kind="float", choices=None, dec=0):
    slots.append(len(params))
    params.append((id, name, val, lo, hi, unit, kind, choices, dec))


def choice(id, name, opts, index=0):
    add(id, name, opts.index(index) if isinstance(index, str) else index, 0, len(opts) - 1, "", "choice", opts, 0)


page("FIRST")
col("")
add("volume", "Volume", -8.0, -40.0, 6.0, "dB", dec=1)     # parameter 0: the MPC nudges it on every load

page("PLAY")
col("GROUND")
choice("root", "Root", ROOTS, "C2")
choice("set", "Ratio Set", [s[0] for s in SETS], "Own")
add("rise", "Rise", 1.2, 0.01, 40.0, "s", "log", dec=2)
add("fall", "Fall", 6.0, 0.01, 40.0, "s", "log", dec=2)
col("HAND")
ref("wdrift")
ref("cross")
add("colour", "Colour", 0, -100, 100, "")
ref("haze")

page("TUNE")
for i, s in enumerate(ST):
    col("STATION " + s)
    l = s.lower()
    choice("src_" + l, "Source " + s, SOURCES, ["Reed", "Hum", "Reed", "Hum"][i])
    choice("ratio_" + l, "Ratio " + s, RATIOS, ["1/2", "1/1", "3/2", "2/1"][i])
    add("oct_" + l, "Octave " + s, 0, -3, 3, "", "int")
    add("beat_" + l, "Beat " + s, [0.12, 0.2, 0.31, 0.47][i], 0.02, 12.0, "Hz", "log", dec=2)

page("REEDS")
for i, s in enumerate(ST):
    col("REEDS " + s)
    l = s.lower()
    add("col_" + l, "Colour " + s, [30, 40, 35, 30][i])
    add("lvl_" + l, "Level " + s, [80, 70, 60, 45][i])
    add("dr_" + l, "Drift " + s, 30)
    add("floor_" + l, "Floor " + s, 0)

page("CROSS")
col("INTO")
for i, s in enumerate(ST):
    add("fm_" + s.lower(), "FM " + s, [20, 20, 20, 20][i])
col("LOOP")
add("cross", "Cross", 10)
add("feed", "Feed", 0)
add("feedtone", "Feed Tone", 50)
choice("route", "Routing", ROUTES)
col("VOICES")
add("buzz", "Buzz", 40)
add("pluck", "Pluck Cycle", 4.0, 1.0, 20.0, "s", "log", dec=1)
add("strike", "Strikes", 40)
add("stair", "Stair", 30, -100, 100, "")
col("MORE")
add("spread", "Swarm Spread", 30)
add("under", "Under", 2, 2, 8, "", "int")
add("focus", "Wind Focus", 60)
add("bellows", "Bellows", 20)

page("WEATHER")
col("SKY")
add("season", "Season", 7, 1, 999, "", "int")
add("wdrift", "Drift", 30)
add("tide", "Tide", 35)
add("wander", "Wander", 35)
col("AIR")
add("gather", "Gather", 20, -100, 100, "")
add("pace", "Pace", 25.0, 4.0, 240.0, "s", "log", dec=0)
add("talk", "Cross Talk", 25)
add("swell", "Swell", 60)

page("FILTER")
col("FILTER")
add("cutoff", "Cutoff", 3500.0, 40.0, 18000.0, "Hz", "log", dec=0)
add("reso", "Resonance", 20)
add("split", "Split", 35)
choice("shape", "Shape", SHAPES)
col("SWEEP")
add("swdepth", "Sweep Depth", 25)
add("swrate", "Sweep Rate", 0.03, 0.005, 2.0, "Hz", "log", dec=3)
add("throat", "Throat", 0)
add("vowel", "Vowel", 30)

page("DELAY")
col("LINES")
add("time_a", "Time A", 0.37, 0.01, 2.0, "s", "log", dec=2)
add("time_b", "Time B", 0.53, 0.01, 2.0, "s", "log", dec=2)
add("dfeed", "Repeats", 45)
add("delay", "Delay", 25)
col("BEND")
add("bdepth", "Bend Depth", 20)
add("brate", "Bend Rate", 0.07, 0.01, 4.0, "Hz", "log", dec=2)
add("dcross", "Cross Feed", 50)
add("dtone", "Delay Tone", 50)
col("DIRT")
add("drive", "Drive", 15)
add("fold", "Fold", 0)
add("rust", "Rust", 0)
add("top", "Top", 75)

page("SPACE")
col("HALL")
add("hall", "Hall", 35)
add("size", "Size", 70)
add("damp", "Damp", 40)
add("pre", "Pre-Delay", 30, 0, 250, "ms")
col("HAZE")
add("haze", "Haze", 20)
add("hlong", "Haze Length", 60)
add("htone", "Haze Tone", 55)
add("freeze", "Freeze", 0, 0, 1, "", "bool")
col("OUT")
ref("volume")
add("width", "Width", 100, 0, 150)
add("lowcut", "Low Cut", 25.0, 15.0, 300.0, "Hz", "log", dec=0)
add("tone", "Tone", 0, -100, 100, "")

page("KEYS")
col("KEYS")
choice("keys", "Keys", KEYS)
add("glide", "Glide", 1.5, 0.01, 20.0, "s", "log", dec=2)
add("bend", "Bend Range", 2, 0, 12, "st", "int")
add("hold", "Hold", 1, 0, 1, "", "bool")
col("TOUCH")
add("velo", "Velocity", 60)
choice("wheel", "Mod Wheel", WHEELS)
choice("up", "Glass Up", UPS)
add("still", "Still", 0, 0, 1, "", "bool")

# ---- touch only -----------------------------------------------------------------------------------------------------
page("TOUCH")
col("TUBES")
for s in ST:
    add("on_" + s.lower(), "Station %s On" % s, 1, 0, 1, "", "bool")
add("lift", "Glass Lift", 0, dec=1)          # the weather glass, up and down

# ---- written by the plugin, shown by the skin -------------------------------------------------------------------------
FIL_F, NEEDLE_F, MIST_F = 13, 49, 16
for n in range(8):
    add("fil%d" % (n + 1), "Filament %d" % (n + 1), 0, 0, FIL_F - 1, "", "int")
add("needle", "Glass Needle", NEEDLE_F // 2, 0, NEEDLE_F - 1, "", "int")
add("mist", "Glass Mist", 0, 0, MIST_F - 1, "", "int")

ID = {p[0]: i for i, p in enumerate(params)}
assert len(ID) == len(params), "duplicate id"
assert len({p[1] for p in params}) == len(params), "duplicate name"
for lst, pos, pid in refs:
    lst[pos] = ID[pid]
SOUND = ID["on_a"]           # below this: sound parameters, all on the knob pages
LIVE0 = ID["fil1"]           # from here: displays the plugin writes
assert params[0][0] == "volume"
# (page, function key, sub page)
TABS = [("PLAY", 0, 0), ("TUNE", 0, 1), ("REEDS", 1, 0), ("CROSS", 1, 1), ("WEATHER", 2, 0), ("FILTER", 3, 0),
        ("DELAY", 3, 1), ("SPACE", 4, 0), ("KEYS", 5, 0)]


def ratio_value(s):
    a, b = s.split("/")
    return int(a) / int(b)


def generate():
    p = dict(name="Dronez", manufacturer="GreasyCratez", author="GreasyCratez", version=VERSION)  # vendor, never a logo
    p.update({"sdk-version": "1.2", "format": "vst2", "kind": "instrument", "uid": UID, "numInputs": 0, "numOutputs": 2,
              "category": "Synth", "license": "MIT", "file32": "VST/dronez-arm32.so",
              "file64": "VST/dronez-arm64.so", "url": "https://greasy.wtf", "description": DESCRIPTION})
    (root / "plugin.json").write_text(json.dumps(p, indent=2) + "\n", encoding="utf-8")
    consts = dict(kSound="k" + params[SOUND][0], kLive0="k" + params[LIVE0][0], kFilF=FIL_F, kNeedleF=NEEDLE_F,
                  kMistF=MIST_F, kRatios=len(RATIOS), kSets=len(SETS), kSources=len(SOURCES), kRootLo=ROOT_LO)
    src = ["// Written by tools/panel.py: do not edit. The order and the ids are permanent.", "#pragma once",
           '#include "mpc_plugin.h"', "namespace dz {",
           "enum Param { " + ", ".join("k" + a[0] for a in params) + ", Count };",
           "constexpr int " + ", ".join("%s = %s" % kv for kv in consts.items()) + ";",
           "static const float kRatioValue[] = { " + ", ".join("%.9ff" % ratio_value(r) for r in RATIOS) + " };",
           "static const int kSetRatio[][4] = { " + ", ".join("{%s}" % ",".join(str(RATIOS.index(r)) for r in (t or ("1/1",) * 4)) for _, t in SETS) + " };",
           "static const char* const kUnit[] = { " + ", ".join(json.dumps(a[5]) for a in params) + " };",
           "inline mpc::Param descriptor(int i) {", "    switch (i) {"]
    for i, (pid, name, v, lo, hi, u, k, c, dec) in enumerate(params):
        if k == "choice":
            src.append('    case %d: return mpc::choiceParam("%s","%s",{%s},%d);' % (i, pid, name, ",".join(json.dumps(t) for t in c), v))
        elif k == "bool":
            src.append('    case %d: return mpc::boolParam("%s","%s",%s);' % (i, pid, name, "true" if v else "false"))
        elif k == "int":
            src.append('    case %d: return mpc::intParam("%s","%s",%d,%d,%d,"");' % (i, pid, name, lo, hi, v))
        else:       # the unit is written by formatValue, or desktop hosts show it twice
            src.append('    case %d: return mpc::%sParam("%s","%s",%.6ff,%.6ff,%.6ff,"",%d);' % (i, k, pid, name, lo, hi, v, dec))
    src += ["    default: return {};", "    }", "}", "}"]
    (root / "src/dz_params.h").write_text("\n".join(src) + "\n", encoding="utf-8")
    print("panel: %d parameters (%d sound, %d touch, %d display), %d tabs"
          % (len(params), SOUND, LIVE0 - SOUND, len(params) - LIVE0, len(TABS)))


if __name__ == "__main__":
    generate()
