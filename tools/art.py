"""Dronez's moving parts, drawn from code (Pillow + NumPy): the glowing filaments, the needle and mist of the weather
glass, the ring that marks the finger on it, the veil over a tube that is switched off, and the Sounds tile's picture."""
import math
from functools import lru_cache
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont

import panel
import panel_geom as G

HERE = Path(__file__).resolve().parent


@lru_cache(None)
def font(size, kind="semi"):
    name = {"semi": "BarlowSemiCondensed-SemiBold.ttf", "medium": "BarlowSemiCondensed-Medium.ttf",
            "black": "TitilliumWeb-Black.ttf", "bold": "TitilliumWeb-Bold.ttf"}[kind]
    return ImageFont.truetype(str(HERE / "fonts" / name), size)


def filament(level, w=G.FIL_W, h=G.FIL_H, s=4):
    """one hairpin filament at `level` 0..1: a soft amber bloom, the wire, and a pale core when it runs hot"""
    im = Image.new("RGBA", (w, h))
    if level <= 0:
        return im
    wire = Image.new("L", (w * s, h * s))
    d = ImageDraw.Draw(wire)
    cx = w * s / 2.0
    top, bot = 14 * s, (h - 14) * s
    xa, xb = cx - 5 * s, cx + 5 * s
    d.line([(xa, bot), (xa, top + 5 * s)], fill=255, width=int(2.0 * s))
    d.line([(xb, bot), (xb, top + 5 * s)], fill=255, width=int(2.0 * s))
    d.arc([xa - s, top, xb + s, top + 11 * s], 180, 360, fill=255, width=int(2.0 * s))
    wire = wire.resize((w, h), Image.LANCZOS)
    a = np.asarray(wire, np.float32) / 255.0
    near = np.asarray(wire.filter(ImageFilter.GaussianBlur(3)), np.float32) / 255.0
    far = np.asarray(wire.filter(ImageFilter.GaussianBlur(9)), np.float32) / 255.0
    x = (np.arange(w) - w / 2.0 + 0.5) / (w / 2.0)
    fade = np.clip(1.6 * (1 - np.abs(x)), 0, 1)[None, :]               # the bloom must not show the frame's edge
    glow = np.clip(near * 2.2 + far * 2.6 * fade, 0, 1) * fade
    heat = level ** 0.8
    alpha = np.clip(a * (0.35 + 0.65 * heat) + glow * 0.85 * heat, 0, 1)
    hot = np.clip(a * (heat * 1.4 - 0.45), 0, 1)
    rgb = np.zeros((h, w, 3), np.float32)
    base = np.array((196, 76, 20), np.float32) + (np.array((255, 176, 64), np.float32) - np.array((196, 76, 20), np.float32)) * heat
    rgb[:] = base
    rgb += (np.array((255, 244, 214), np.float32) - rgb) * hot[..., None]
    return Image.fromarray(np.dstack([rgb, alpha * 255]).astype(np.uint8), "RGBA")


def filament_strip():
    n = panel.FIL_F
    strip = Image.new("RGBA", (G.FIL_W, G.FIL_H * n))
    for k in range(n):
        strip.paste(filament(k / (n - 1)), (0, k * G.FIL_H))
    return strip


def needle_strip(size=160, s=4):
    """a copper barometer needle swinging from -120 to +120 degrees"""
    n = panel.NEEDLE_F
    strip = Image.new("RGBA", (size, size * n))
    for k in range(n):
        a = math.radians(-120 + 240 * k / (n - 1))
        im = Image.new("RGBA", (size * s, size * s))
        d = ImageDraw.Draw(im)
        c = size * s / 2.0
        u, v = (math.sin(a), -math.cos(a)), (math.cos(a), math.sin(a))
        at = lambda r, q: (c + (u[0] * r + v[0] * q) * s, c + (u[1] * r + v[1] * q) * s)    # noqa: E731
        d.polygon([at(73, 0), at(8, 3.6), at(-20, 2.2), at(-20, -2.2), at(8, -3.6)], fill=(222, 156, 108, 255))
        d.polygon([at(73, 0), at(8, 0), at(-20, 0), at(-20, -2.2), at(8, -3.6)], fill=(176, 112, 74, 255))
        d.ellipse([c - 9 * s, c - 9 * s, c + 9 * s, c + 9 * s], fill=(198, 128, 86, 255), outline=(96, 58, 36, 255), width=2 * s)
        d.ellipse([c - 3 * s, c - 3 * s, c + 3 * s, c + 3 * s], fill=(74, 44, 28, 255))
        strip.paste(im.resize((size, size), Image.LANCZOS), (0, k * size))
    return strip


def mist_strip(size=160):
    """slow cloud turning inside the glass: soft pale blobs, never a hard edge"""
    n = panel.MIST_F
    strip = Image.new("RGBA", (size, size * n))
    rng = np.random.default_rng(11)
    blobs = [(rng.uniform(8, 52), rng.uniform(0, 6.283), rng.uniform(13, 27), rng.choice([1, 1, -1]), rng.uniform(0.35, 1.0)) for _ in range(12)]
    y, x = np.mgrid[0:size, 0:size].astype(np.float32) - size / 2.0 + 0.5
    edge = np.clip((size * 0.47 - np.hypot(x, y)) / 18.0, 0, 1)
    for k in range(n):
        a = np.zeros((size, size), np.float32)
        for r, ph, wide, turn, strength in blobs:
            t = ph + turn * 6.283185 * k / n
            a += strength * np.exp(-((x - r * math.cos(t)) ** 2 + (y - r * math.sin(t) * 0.7) ** 2) / (wide * wide))
        alpha = np.clip(a * 0.20, 0, 0.34) * edge
        im = np.dstack([np.full((size, size), 190, np.float32), np.full((size, size), 222, np.float32), np.full((size, size), 224, np.float32), alpha * 255])
        strip.paste(Image.fromarray(im.astype(np.uint8), "RGBA"), (0, k * size))
    return strip


def puck(z=36, s=4):
    im = Image.new("RGBA", (z * s, z * s))
    d = ImageDraw.Draw(im)
    d.ellipse([4 * s, 4 * s, (z - 4) * s, (z - 4) * s], outline=(238, 231, 214, 255), width=int(2.6 * s))
    d.ellipse([(z / 2 - 3) * s, (z / 2 - 3) * s, (z / 2 + 3) * s, (z / 2 + 3) * s], fill=(238, 231, 214, 255))
    return im.resize((z, z), Image.LANCZOS)


def tube_button(on, w=G.TUBE_HIT[0], h=G.TUBE_HIT[1], s=3):
    """over a whole tube: on = only a small lit lamp at its foot, off = a dim veil and the lamp dark"""
    im = Image.new("RGBA", (w * s, h * s))
    d = ImageDraw.Draw(im)
    if not on:
        d.rounded_rectangle([3 * s, 3 * s, (w - 3) * s, (h - 4) * s], radius=46 * s, fill=(6, 18, 23, 165))
        d.text((w * s / 2, h * s * 0.5), "OFF", font=font(24 * s), fill=(178, 196, 196, 255), anchor="mm")
    cx, cy = w / 2.0, h - 34
    d.ellipse([(cx - 7) * s, (cy - 7) * s, (cx + 7) * s, (cy + 7) * s], fill=(238, 231, 214, 255) if on else (36, 44, 46, 255), outline=(60, 36, 24, 255), width=2 * s)
    return im.resize((w, h), Image.LANCZOS)


def glow_key(im, inset=5):
    """shape for a lit key: warm glass, brightest just above the middle, deeper towards its edges"""
    a = np.asarray(im.convert("RGBA"), np.float32).copy()
    h, w = a.shape[:2]
    y, x = np.mgrid[0:h, 0:w].astype(np.float32)
    nx, ny = (x - w / 2) / (w / 2 - inset), (y - h * 0.42) / (h / 2 - inset)
    f = 1.12 - 0.20 * np.clip(nx ** 2, 0, 1) - 0.24 * np.clip(ny ** 2, 0, 1)
    f += 0.07 * np.exp(-((y - inset - 6) / 3.0) ** 2) * (np.abs(nx) < 0.9)       # the light on its upper lip
    cap = (a[..., 0] > 110)                                                      # the key, not the slot round it
    rgb = np.where(cap[..., None], a[..., :3] * f[..., None], a[..., :3])
    a[..., :3] = np.minimum(rgb, np.array((236, 190, 120), np.float32) * 1.0 + 0)
    return Image.fromarray(a.astype(np.uint8), "RGBA")


def key_label(im, word, ink, s=1):
    d = ImageDraw.Draw(im)
    d.text((im.width / 2, im.height / 2), word, font=font(30, "black"), fill=ink, anchor="mm")


def tile_art(w=1080, h=440):
    """Background for the Sounds mode tile: our own four tubes from the baked plate, lit."""
    im = Image.open(HERE / "chassis" / "plate_play.png").convert("RGBA")
    levels = [(1.0, 0.7), (0.65, 0.9), (0.95, 0.55), (0.5, 0.8)]
    for x, (a, b) in zip(G.TUBE_X, levels):
        for side, lv in ((-1, a), (1, b)):
            im.alpha_composite(filament(lv), (x + side * G.FIL_DX - G.FIL_W // 2, G.FIL_Y))
    crop = im.crop((46, 96, 490, 277))
    return crop.resize((w, int(w * crop.height / crop.width)), Image.LANCZOS).crop((0, 0, w, h)).convert("RGB")
