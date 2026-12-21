#!/usr/bin/env python3
# Draws the launcher's Cave Story tab images into cavestory/launcher/ (tools/patch_retro_go.sh builds them into the
# launcher), in the formats of Wolf's (wolf3d/tools/make_launcher_images.py): background_cavestory.png (320x240,
# two shades), banner_cavestory.png (272x24, the title in white on the launcher's transparent magenta) and
# logo_cavestory.png (46x50, a 1-pixel transparent frame). Original art (rock, a cave mouth, a small plain figure),
# not the game's characters. Pillow and DejaVu Sans Bold (fonts-dejavu-core).
import math
import os
import random
from PIL import Image, ImageDraw, ImageFont

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "launcher")
FONT = "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf"
KEY = (255, 0, 255)  # the launcher's transparent colour


def rocks(d, w, h, size, fill, seed):
    """Irregular stones scattered over w x h: polygons around a jittered grid, the same every run (seeded)."""
    rnd = random.Random(seed)
    for gy in range(-size, h + size, size):
        for gx in range(-size, w + size, size):
            cx, cy = gx + rnd.randint(0, size // 2), gy + rnd.randint(0, size // 2)
            r = size * rnd.uniform(0.25, 0.45)
            points = []
            for k in range(6):
                a = k * 60 + rnd.uniform(-20, 20)
                rr = r * rnd.uniform(0.7, 1.0)
                points.append((cx + rr * math.cos(math.radians(a)), cy + rr * math.sin(math.radians(a))))
            d.polygon(points, fill=fill)


def figure(d, x, y, s, fill):
    """A small plain figure standing, s pixels tall: head, body, legs."""
    d.ellipse((x - s * 0.16, y, x + s * 0.16, y + s * 0.3), fill=fill)  # head
    d.rectangle((x - s * 0.14, y + s * 0.32, x + s * 0.14, y + s * 0.7), fill=fill)  # body
    d.rectangle((x - s * 0.14, y + s * 0.7, x - s * 0.03, y + s), fill=fill)  # legs
    d.rectangle((x + s * 0.03, y + s * 0.7, x + s * 0.14, y + s), fill=fill)


def text_mask(text, size):
    """White text on black as a mask, without anti-aliasing (it would fringe with the magenta)."""
    font = ImageFont.truetype(FONT, size)
    l, t, r, b = font.getbbox(text)
    im = Image.new("L", (r - l, b - t), 0)
    ImageDraw.Draw(im).text((-l, -t), text, font=font, fill=255)
    return im.point(lambda v: 255 if v >= 128 else 0)


def background():
    base, shade = (46, 40, 38), (38, 33, 31)
    im = Image.new("P", (320, 240))
    im.putpalette(base + shade)
    rocks(ImageDraw.Draw(im), 320, 240, 28, 1, 7)
    return im


def banner():
    im = Image.new("RGB", (272, 24), KEY)
    text = text_mask("CAVE STORY", 17)
    x = 13
    im.paste((255, 255, 255), (x, 4), text.crop((0, 0, text.width, min(text.height, 16))))
    d = ImageDraw.Draw(im)
    d.line((0, 12, 7, 12), fill=(255, 255, 255))
    d.line((x + text.width + 4, 12, 271, 12), fill=(255, 255, 255))
    return im.quantize(colors=2)


def logo():
    s = 8  # drawn 8 times bigger, then scaled down: smooth edges inside the frame
    w, h = 44 * s, 48 * s
    big = Image.new("RGB", (w, h), (112, 92, 78))
    d = ImageDraw.Draw(big)
    rocks(d, w, h, 12 * s, (90, 74, 62), 3)
    # The cave mouth: a dark arch on the ground, lit a little at its rim
    d.ellipse((6 * s, 10 * s, 38 * s, 50 * s), fill=(64, 50, 42))
    d.ellipse((9 * s, 13 * s, 35 * s, 52 * s), fill=(14, 12, 16))
    d.rectangle((0, 41 * s, w, h), fill=(70, 58, 48))  # the ground
    figure(d, 22 * s, 27 * s, 14 * s, (236, 228, 210))
    im = Image.new("RGB", (46, 50), KEY)
    im.paste(big.resize((44, 48), Image.LANCZOS), (1, 1))
    return im.quantize(colors=48, dither=Image.Dither.NONE)


os.makedirs(OUT, exist_ok=True)
for name, im in (("background", background()), ("banner", banner()), ("logo", logo())):
    path = os.path.join(OUT, name + "_cavestory.png")
    im.save(path, optimize=True)
    print(path, os.path.getsize(path), "bytes")
