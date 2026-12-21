#!/usr/bin/env python3
# Draws the launcher's Wolfenstein 3D tab images into wolf3d/launcher/ (tools/patch_retro_go.sh builds them into the
# launcher), in the formats of Celeste's (celeste/tools/make_launcher_images.py): background_wolf3d.png (320x240,
# two shades), banner_wolf3d.png (272x24, the title in white on the launcher's transparent magenta) and
# logo_wolf3d.png (46x50, a 1-pixel transparent frame). Original art (a stone brick wall, a pistol's silhouette), not
# the game's. Pillow and DejaVu Sans Bold (fonts-dejavu-core).
import os
from PIL import Image, ImageDraw, ImageFont

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "launcher")
FONT = "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf"
KEY = (255, 0, 255)  # the launcher's transparent colour


def bricks(d, x0, y0, w, h, bw, bh, mortar, fill=None, shade=None):
    """A wall of bw x bh bricks, every other row offset by half a brick; mortar lines between them."""
    for row, y in enumerate(range(y0, y0 + h, bh)):
        off = (bw // 2) * (row % 2)
        for x in range(x0 - off, x0 + w, bw):
            if fill is not None:
                d.rectangle((x, y, x + bw - 1, y + bh - 1), fill=fill)
            if shade is not None:  # a darker lower edge: a little depth
                d.rectangle((x, y + bh - 3, x + bw - 1, y + bh - 1), fill=shade)
            d.line((x, y, x, y + bh - 1), fill=mortar)
        d.line((x0, y, x0 + w - 1, y), fill=mortar)


def pistol(d, x, y, s, fill):
    """A plain pistol's side view facing right, s pixels long: slide, trigger guard, grip."""
    d.rectangle((x, y, x + s, y + s * 0.18), fill=fill)  # slide and barrel
    d.rectangle((x + s * 0.05, y + s * 0.18, x + s * 0.55, y + s * 0.26), fill=fill)  # frame
    d.polygon([(x + s * 0.08, y + s * 0.26), (x + s * 0.32, y + s * 0.26), (x + s * 0.26, y + s * 0.72),
               (x + s * 0.0, y + s * 0.72)], fill=fill)  # grip, raked back
    d.arc((x + s * 0.3, y + s * 0.16, x + s * 0.52, y + s * 0.44), 0, 180, fill=fill, width=max(1, int(s * 0.04)))


def text_mask(text, size):
    """White text on black as a mask, without anti-aliasing (it would fringe with the magenta)."""
    font = ImageFont.truetype(FONT, size)
    l, t, r, b = font.getbbox(text)
    im = Image.new("L", (r - l, b - t), 0)
    ImageDraw.Draw(im).text((-l, -t), text, font=font, fill=255)
    return im.point(lambda v: 255 if v >= 128 else 0)


def background():
    base, shade = (52, 54, 60), (42, 44, 50)
    im = Image.new("P", (320, 240))
    im.putpalette(base + shade)
    d = ImageDraw.Draw(im)
    bricks(d, 0, 0, 320, 240, 40, 20, 1)
    return im


def banner():
    im = Image.new("RGB", (272, 24), KEY)
    text = text_mask("WOLFENSTEIN 3D", 17)
    x = 13
    im.paste((255, 255, 255), (x, 4), text.crop((0, 0, text.width, min(text.height, 16))))
    d = ImageDraw.Draw(im)
    d.line((0, 12, 7, 12), fill=(255, 255, 255))
    d.line((x + text.width + 4, 12, 271, 12), fill=(255, 255, 255))
    return im.quantize(colors=2)


def logo():
    s = 8  # drawn 8 times bigger, then scaled down: smooth edges inside the frame
    big = Image.new("RGB", (44 * s, 48 * s))
    d = ImageDraw.Draw(big)
    bricks(d, 0, 0, 44 * s, 48 * s, 15 * s, 8 * s, (40, 40, 46), (110, 112, 122), (84, 86, 96))
    pistol(d, 7 * s, 15 * s, 30 * s, (20, 20, 24))
    im = Image.new("RGB", (46, 50), KEY)
    im.paste(big.resize((44, 48), Image.LANCZOS), (1, 1))
    return im.quantize(colors=48, dither=Image.Dither.NONE)


os.makedirs(OUT, exist_ok=True)
for name, im in (("background", background()), ("banner", banner()), ("logo", logo())):
    path = os.path.join(OUT, name + "_wolf3d.png")
    im.save(path, optimize=True)
    print(path, os.path.getsize(path), "bytes")
