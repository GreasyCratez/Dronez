"""panel_paint.py - the print on Dronez's petrol panel (3x screen pixels).

    python tools/panel_paint.py     writes tools/chassis/print_<page>.png

Pale warm-white print on satin petrol blue, copper column tabs. Uses gc_mark.stamp for the Greasy.wtf logo (never text).
"""
import math
import os
import sys

from PIL import Image, ImageDraw, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import gc_mark  # noqa: E402
import panel  # noqa: E402
import panel_geom as G  # noqa: E402

S = 3
OUT = os.path.join(HERE, "chassis")


def font(size, kind="semi"):
    name = {"semi": "BarlowSemiCondensed-SemiBold.ttf", "medium": "BarlowSemiCondensed-Medium.ttf",
            "black": "TitilliumWeb-Black.ttf", "bold": "TitilliumWeb-Bold.ttf"}[kind]
    return ImageFont.truetype(os.path.join(HERE, "fonts", name), int(round(size * S)))


def text(d, x, y, s, size, fill=G.INK, anchor="lm", track=0.0, kind="semi"):
    f = font(size, kind)
    if not track:
        d.text((x * S, y * S), s, font=f, fill=fill, anchor=anchor)
        return f.getlength(s) / S
    w = sum(f.getlength(c) for c in s) / S + track * (len(s) - 1)
    cx = x - w / 2.0 if anchor[0] == "m" else x - w if anchor[0] == "r" else x
    for c in s:
        d.text((cx * S, y * S), c, font=f, fill=fill, anchor="l" + anchor[1])
        cx += f.getlength(c) / S + track
    return w


def frame(d, box, title):
    x0, y0, x1, y1 = box
    d.rounded_rectangle([x0 * S, y0 * S, x1 * S, y1 * S], radius=9 * S, outline=G.RULE, width=int(1.4 * S))
    f = font(19)
    w = sum(f.getlength(c) for c in title) / S + 1.8 * (len(title) - 1)
    tab = G.COPPER
    d.rounded_rectangle([x0 * S, y0 * S, (x0 + w + 30) * S, (y0 + G.TAB_H) * S], radius=9 * S, fill=tab)
    d.rectangle([x0 * S, (y0 + 12) * S, (x0 + 12) * S, (y0 + G.TAB_H) * S], fill=tab)
    d.rectangle([(x0 + w + 18) * S, y0 * S, (x0 + w + 30) * S, (y0 + 12) * S], fill=tab)
    text(d, x0 + 15, y0 + G.TAB_H / 2.0 - 0.5, title, 19, (18, 40, 48), "lm", 1.8)


def scale(d, x, y, bipolar, steps=0):
    r = G.KNOB[0] * G.PPU
    n = steps if 2 <= steps <= 12 else 11
    for i in range(n):
        a = math.radians(-G.SWEEP / 2.0 + G.SWEEP * i / (n - 1))
        major = i in (0, n - 1) or (n % 2 == 1 and i == n // 2) or 2 <= steps <= 12
        centre = bipolar and n % 2 == 1 and i == n // 2
        p = [(x + q * math.sin(a), y - q * math.cos(a)) for q in (r + 5, r + (13 if centre else 12 if major else 9.5))]
        d.line([(p[0][0] * S, p[0][1] * S), (p[1][0] * S, p[1][1] * S)], fill=G.INK if major else G.SOFT,
               width=int((3.2 if centre else 2.2 if major else 1.5) * S))


def header(im, d, page):
    gc_mark.stamp(im, 64 * S, int((G.HEADER_Y - 100 / gc_mark.ASPECT / 2) * S), 100 * S, G.INK)
    x = 182 + text(d, 182, G.HEADER_Y - 1, "DRONEZ", 31, G.INK, "lm", 6.5, "black") + 20
    d.line([x * S, (G.HEADER_Y - 14) * S, x * S, (G.HEADER_Y + 14) * S], fill=G.SOFT, width=int(1.4 * S))
    text(d, x + 20, G.HEADER_Y, G.SUBTITLE[page], 22, G.SOFT, "lm", 0.4, "medium")
    w = text(d, G.W - 74, G.HEADER_Y, page, 22, G.INK, "rm", 3.2)
    cx = G.W - 74 - w - 30
    # four little tubes
    for k in range(4):
        x0 = cx - 28 + k * 9
        d.rounded_rectangle([x0 * S, (G.HEADER_Y - 11) * S, (x0 + 6) * S, (G.HEADER_Y + 6) * S], radius=3 * S, outline=G.COPPER, width=int(1.4 * S))
        d.rectangle([x0 * S, (G.HEADER_Y + 6) * S, (x0 + 6) * S, (G.HEADER_Y + 11) * S], fill=G.COPPER)
    d.line([44 * S, 57 * S, (G.W - 44) * S, 57 * S], fill=G.RULE, width=int(1.2 * S))


def play_extras(d):
    frame(d, G.TUBE_FRAME, "FOUR STATIONS")
    frame(d, G.GLASS_FRAME, "WEATHER GLASS")
    for k, x in enumerate(G.TUBE_X):
        for y in (G.SRC_Y, G.RATIO_Y):
            d.rounded_rectangle([(x - 49) * S, (y - 14) * S, (x + 49) * S, (y + 14) * S], radius=5 * S, fill=(9, 20, 25))
    cx, cy, r = G.DIAL
    d.ellipse([(cx - r - 3) * S, (cy - r - 3) * S, (cx + r + 3) * S, (cy + r + 3) * S], fill=(12, 27, 33))
    for k in range(49):
        a = math.radians(-120 + 5 * k)
        r0 = r - (16 if k % 6 == 0 else 11)
        d.line([((cx + r0 * math.sin(a)) * S, (cy - r0 * math.cos(a)) * S), ((cx + (r - 6) * math.sin(a)) * S, (cy - (r - 6) * math.cos(a)) * S)],
               fill=(216, 208, 190) if k % 6 == 0 else (130, 150, 152), width=int((2 if k % 6 == 0 else 1.2) * S))
    text(d, cx - 46, cy + 42, "CALM", 17, (150, 170, 170), "mm", 1.6)
    text(d, cx + 46, cy + 42, "STORM", 17, (150, 170, 170), "mm", 1.6)
    text(d, cx, 368, "ACROSS  -  WANDER", 18, G.SOFT, "mm", 1.4)
    d.rounded_rectangle([(cx - 82) * S, 320 * S, (cx + 82) * S, 352 * S], radius=5 * S, fill=(9, 20, 25))
    text(d, cx - 72, 336, "UP", 19, G.SOFT, "lm", 1.2)


def weather_extras(d):
    frame(d, (644, 64, 1236, 350), "THE TUBES NOW")
    for k, x in enumerate(G.MINI_X):
        d.rounded_rectangle([(x - 46) * S, 104 * S, (x + 46) * S, 300 * S], radius=40 * S, fill=(12, 29, 36), outline=G.RULE, width=int(1.6 * S))
        d.rectangle([(x - 34) * S, 300 * S, (x + 34) * S, 318 * S], fill=G.COPPER_DEEP)
        text(d, x, 334, "ABCD"[k], 24, G.INK, "mm", 0, "black")
    frame(d, (644, 362, 1236, 620), "SEASONS")
    lines = ["The same Season plays out the same way every time.",
             "PACE: how long one change takes.",
             "DRIFT bends pitch, TIDE levels, WANDER colour.",
             "GATHER right: the stations breathe as one.",
             "GATHER left: they push each other apart.",
             "CROSS TALK: a loud station moves its neighbour."]
    for k, s in enumerate(lines):
        text(d, 666, 408 + 36 * k, s, 22, G.INK if k == 0 else G.SOFT, "lm", 0.2, "medium")


def paint(page):
    im = Image.new("RGB", (G.W * S, G.H * S), G.PANEL)
    d = ImageDraw.Draw(im)
    header(im, d, page)
    for caption, box, _ in G.columns(page):
        frame(d, box, caption)
    for i, cell in G.cells(page):
        p = G.parts(cell)
        par = panel.params[i]
        scale(d, p["knob"][0], p["knob"][1], par[3] < 0 and i != 0, len(par[7]) if par[6] == "choice" else 2 if par[6] == "bool" else 0)
        text(d, p["name"][0], p["name"][1], G.short(i), 22, G.INK, "lm", 1.4)
    for x0, x1, title, lines in G.NOTES.get(page, []):
        frame(d, (x0, G.COL_TOP, x1, G.COL_BOT), title)
        for k, s in enumerate(lines):
            parts = s.split("  ", 1)
            y = 118 + 38 * k
            if page in ("FILTER", "KEYS") and len(parts) == 2 and parts[0].isupper():
                text(d, x0 + 22, y, parts[0], 22, G.COPPER if False else G.INK, "lm", 1.2)
                text(d, x0 + 160, y, parts[1].strip(), 22, G.SOFT, "lm", 0.2, "medium")
            else:
                text(d, x0 + 22, y, s, 22, G.SOFT, "lm", 0.2, "medium")
    if page == "PLAY":
        play_extras(d)
    if page == "WEATHER":
        weather_extras(d)
    im.save(os.path.join(OUT, "print_%s.png" % page.lower()))


if __name__ == "__main__":
    os.makedirs(OUT, exist_ok=True)
    for page in G.PAGES:
        paint(page)
    print("print: %d pages" % len(G.PAGES))
