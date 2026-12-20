#!/usr/bin/env python3
# Draws the launcher's Tyrian tab images into opentyrian/launcher/ (tools/patch_retro_go.sh builds them into the
# launcher), in the formats of Duke's (duke3d/tools/make_launcher_images.py): background_tyrian.png (320x240, two
# shades), banner_tyrian.png (272x24, the title in white on the launcher's transparent magenta) and logo_tyrian.png
# (46x50, a 1-pixel transparent frame). Original art (a delta-wing fighter over stars), not the game's. Pillow and
# DejaVu Sans Bold (fonts-dejavu-core).
import os, random
from PIL import Image, ImageDraw, ImageFont

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "launcher")
FONT = "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf"
KEY = (255, 0, 255)  # the launcher's transparent colour


def fighter(d, cx, cy, s, fill):
    """A delta-wing fighter pointing up, s pixels tall: fuselage, swept wings, tail fins."""
    d.polygon([(cx, cy - s / 2), (cx + s * 0.08, cy - s * 0.15), (cx + s * 0.45, cy + s * 0.3), (cx + s * 0.45, cy + s * 0.4),
               (cx + s * 0.1, cy + s * 0.3), (cx + s * 0.2, cy + s / 2), (cx - s * 0.2, cy + s / 2), (cx - s * 0.1, cy + s * 0.3),
               (cx - s * 0.45, cy + s * 0.4), (cx - s * 0.45, cy + s * 0.3), (cx - s * 0.08, cy - s * 0.15)], fill=fill)


def text_mask(text, size):
    """White text on black as a mask, without anti-aliasing (it would fringe with the magenta)."""
    font = ImageFont.truetype(FONT, size)
    l, t, r, b = font.getbbox(text)
    im = Image.new("L", (r - l, b - t), 0)
    ImageDraw.Draw(im).text((-l, -t), text, font=font, fill=255)
    return im.point(lambda v: 255 if v >= 128 else 0)


def background():
    base, shade = (40, 30, 84), (32, 24, 70)
    im = Image.new("P", (320, 240))
    im.putpalette(base + shade)
    d = ImageDraw.Draw(im)
    rnd = random.Random(2)  # the same stars every run
    for _ in range(70):
        x, y, r = rnd.randrange(320), rnd.randrange(240), rnd.choice((1, 1, 2))
        d.rectangle((x, y, x + r - 1, y + r - 1), fill=1)
    fighter(d, 238, 112, 170, 1)
    return im


def banner():
    im = Image.new("RGB", (272, 24), KEY)
    text = text_mask("TYRIAN", 17)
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
    for y in range(48 * s):  # deep blue to black
        k = 1 - y / (48 * s)
        d.line((0, y, 44 * s, y), fill=(int(10 + 30 * k), int(10 + 40 * k), int(40 + 110 * k)))
    rnd = random.Random(5)
    for _ in range(14):
        x, y = rnd.randrange(44 * s), rnd.randrange(48 * s)
        d.ellipse((x - s // 2, y - s // 2, x + s // 2, y + s // 2), fill=(220, 220, 255))
    fighter(d, 22 * s, 22 * s, 34 * s, (200, 210, 225))
    d.polygon([(19 * s, 39 * s), (25 * s, 39 * s), (22 * s, 46 * s)], fill=(255, 150, 20))  # the engine's flame
    im = Image.new("RGB", (46, 50), KEY)
    im.paste(big.resize((44, 48), Image.LANCZOS), (1, 1))
    return im.quantize(colors=48, dither=Image.Dither.NONE)


os.makedirs(OUT, exist_ok=True)
for name, im in (("background", background()), ("banner", banner()), ("logo", logo())):
    path = os.path.join(OUT, name + "_tyrian.png")
    im.save(path, optimize=True)
    print(path, os.path.getsize(path), "bytes")
