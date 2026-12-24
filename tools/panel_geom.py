"""panel_geom.py - where everything sits on Dronez's pages, in final screen pixels (1280 x 628).

The print painter (panel_paint.py), the Blender bake (render_plates.py) and the skin (make_skin.py) all read this one
file, so the art, the hardware and the touch areas cannot drift apart. It needs only panel.py.

Camera is orthographic, tilted TILT degrees: panel rectangles stay rectangles, raised knob caps shift up by
height * sin(TILT) * PPU pixels.
"""
import math

import panel

W, H = 1280, 628
PPU = 100.0
TILT = 15.0
CT = math.cos(math.radians(TILT))
PANEL_Z = 0.42
CHEEK = 36
KNOB = (0.33, 0.37)
CAP = 0.56
SWEEP = 270.0

HEADER_Y = 32
COL_TOP, COL_BOT = 64, 620
TAB_H = 26
ROW0, PITCH, CELL_H = 98, 129, 124
WIN_H = 42

# satin petrol-blue, pale warm-white print, copper
PANEL = (33, 80, 93)
INK = (238, 231, 214)
SOFT = (178, 196, 196)
RULE = (104, 144, 152)
COPPER = (198, 128, 86)
COPPER_DEEP = (150, 88, 56)

# ---- PLAY ------------------------------------------------------------------------------------------------------------
TUBE_FRAME = (44, 64, 492, 620)
GLASS_FRAME = (500, 64, 718, 620)
TUBE_X = [103, 213, 323, 433]
TUBE_R = 46                                   # radius of the glass
TUBE_TOP, TUBE_BASE, TUBE_END = 100, 424, 492  # dome top, where the copper base begins, where it ends
TUBE_HIT = (100, 414)                          # width, height of a tube's button
FIL_W, FIL_H = 34, 230
FIL_DX = 17                                    # the two filaments either side of the middle
FIL_Y = 160
NAME_Y, SRC_Y, RATIO_Y = 522, 558, 590
DIAL = (609, 204, 96)                          # the weather glass: centre and radius of its face
PAD = (DIAL[0] - DIAL[2], DIAL[1] - DIAL[2], DIAL[0] + DIAL[2], DIAL[1] + DIAL[2])
KEYS = {"still": (515, 386, 703, 458), "hold": (515, 476, 703, 548)}
# weather page: the four tubes seen small
MINI_X = [718, 866, 1014, 1162]
MINI_Y = 190


def columns_x(page):
    """(x of the first column, column width, gap)."""
    if page == "PLAY":
        return (726, 255, 8)
    return (44, 292, 8)


def cell_rect(page, c, r):
    x0, w, gap = columns_x(page)
    x = x0 + (w + gap) * c
    return (x + 5, ROW0 + PITCH * r, x + w - 5, ROW0 + PITCH * r + CELL_H)


def parts(cell):
    x0, y0, x1, y1 = cell
    return dict(knob=(x0 + 50, y0 + 66), name=(x0 + 104, y0 + 36), window=(x0 + 100, y0 + 56, x1 - 9, y0 + 56 + WIN_H))


PAGES = [t[0] for t in panel.TABS]
SUBTITLE = {"PLAY": "press a key and leave it to the weather", "TUNE": "what each station is, and how it is tuned",
            "REEDS": "colour, level, drift and floor of each station", "CROSS": "the stations pushing each other",
            "WEATHER": "what keeps it alive", "FILTER": "two filters and a throat", "DELAY": "two bending lines, then the dirt",
            "SPACE": "the hall, the haze, the way out", "KEYS": "how you play it"}
# (x0, x1, title, lines) - a printed note in the columns a page leaves free
NOTES = {
    "FILTER": [(644, 1236, "SHAPE", ["LOW      two low-passes, Split apart", "BAND     a low-pass and a high-pass: Split sets the width",
                                     "TWIN     two peaks, Split sets how far apart", "", "Sweep moves the cut-off slowly; Wander in the",
                                     "weather moves it too. Throat lays three vowel", "peaks over the sound, Vowel goes A E I O U."])],
    "DELAY": [(944, 1236, "NOTES", ["The two lines feed", "each other: Cross", "Feed says how much.", "", "Bend lets their",
                                    "times wander, and", "loud sound pushes", "them too.", "", "Rust is a lower", "sample rate."])],
    "SPACE": [(944, 1236, "NOTES", ["Haze is a long loop", "that holds what", "goes into it.", "", "FREEZE shuts the door:",
                                    "nothing new goes in", "and nothing fades", "until you open it", "again, or press Still."])],
    "KEYS": [(644, 1236, "THE KEYS", ["ROOT       the last key moves all four stations", "CHORD      keys take over the stations in turn",
                                      "STATIONS   below C3 A, C3 to B3 B, C4 to B4 C, above D",
                                      "", "HOLD on: a key starts it, the same key lets it go.", "STILL fades everything, floors and tails too.",
                                      "Aftertouch is Swell (WEATHER page)."])],
}
PREFIX = ()
NAMES = {"set": "RATIO SET", "wdrift": "DRIFT", "dfeed": "REPEATS", "time_a": "TIME A", "bdepth": "BEND", "brate": "BEND RATE",
         "dcross": "CROSS FEED", "dtone": "TONE", "hlong": "LENGTH", "htone": "HAZE TONE", "swdepth": "SWEEP", "swrate": "RATE",
         "strike": "STRIKES", "pluck": "PLUCK", "spread": "SPREAD", "focus": "FOCUS", "talk": "CROSS TALK", "feedtone": "FEED TONE",
         "wheel": "WHEEL", "up": "GLASS UP", "pre": "PRE-DELAY", "velo": "VELOCITY", "bend": "BEND"}


def short(i):
    pid, name = panel.params[i][:2]
    if pid in NAMES:
        return NAMES[pid]
    head = pid.split("_")[0]
    if head in ("src", "ratio", "oct", "beat", "col", "lvl", "dr", "floor"):
        return {"src": "SOURCE", "ratio": "RATIO", "oct": "OCTAVE", "beat": "BEAT", "col": "COLOUR", "lvl": "LEVEL",
                "dr": "DRIFT", "floor": "FLOOR"}[head]
    if head == "fm":
        return "INTO " + pid[-1].upper()
    return name.upper()


def columns(page):
    """[(caption, frame, [(parameter, cell)])]"""
    x0, w, gap = columns_x(page)
    return [(caption, (x0 + (w + gap) * c, COL_TOP, x0 + (w + gap) * c + w, COL_BOT), [(i, cell_rect(page, c, r)) for r, i in enumerate(ids)])
            for c, (caption, ids) in enumerate(panel.pages[page])]


def cells(page):
    return [q for _, _, col in columns(page) for q in col]
