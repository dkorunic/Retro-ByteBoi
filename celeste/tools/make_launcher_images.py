#!/usr/bin/env python3
# Draws the launcher's Celeste tab images into celeste/launcher/ (tools/patch_retro_go.sh builds them into the
# launcher), in the formats of Tyrian's (opentyrian/tools/make_launcher_images.py): background_celeste.png (320x240,
# two shades), banner_celeste.png (272x24, the title in white on the launcher's transparent magenta) and
# logo_celeste.png (46x50, a 1-pixel transparent frame). Original art (a snowy mountain, a strawberry), not the game's.
# Pillow and DejaVu Sans Bold (fonts-dejavu-core).
import os, random
from PIL import Image, ImageDraw, ImageFont

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "launcher")
FONT = "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf"
KEY = (255, 0, 255)  # the launcher's transparent colour


def mountain(d, cx, base, w, h, fill, snow=None):
    """A peak of width w and height h on the line base, a second smaller one to its right; its top snowy."""
    peak = (cx, base - h)
    d.polygon([(cx - w / 2, base), peak, (cx + w / 2, base)], fill=fill)
    d.polygon([(cx + w * 0.1, base), (cx + w * 0.32, base - h * 0.62), (cx + w * 0.62, base)], fill=fill)
    if snow is not None:
        d.polygon([peak, (cx - w * 0.12, base - h * 0.76), (cx - w * 0.04, base - h * 0.8), (cx + w * 0.03, base - h * 0.72),
                   (cx + w * 0.12, base - h * 0.76)], fill=snow)


def strawberry(d, cx, cy, s, red, seed, leaf):
    """A strawberry s pixels tall: a rounded heart of red, light seeds, a crown of leaves."""
    d.ellipse((cx - s * 0.42, cy - s * 0.3, cx + s * 0.42, cy + s * 0.25), fill=red)
    d.polygon([(cx - s * 0.4, cy), (cx + s * 0.4, cy), (cx, cy + s * 0.5)], fill=red)
    for dx, dy in ((-0.2, -0.1), (0.05, -0.05), (0.25, -0.12), (-0.1, 0.12), (0.15, 0.15), (0.0, 0.3)):
        d.rectangle((cx + dx * s - s * 0.03, cy + dy * s - s * 0.03, cx + dx * s + s * 0.03, cy + dy * s + s * 0.03), fill=seed)
    for dx in (-0.22, 0, 0.22):
        d.polygon([(cx, cy - s * 0.28), (cx + dx * s - s * 0.1, cy - s * 0.5), (cx + dx * s + s * 0.1, cy - s * 0.5)], fill=leaf)


def text_mask(text, size):
    """White text on black as a mask, without anti-aliasing (it would fringe with the magenta)."""
    font = ImageFont.truetype(FONT, size)
    l, t, r, b = font.getbbox(text)
    im = Image.new("L", (r - l, b - t), 0)
    ImageDraw.Draw(im).text((-l, -t), text, font=font, fill=255)
    return im.point(lambda v: 255 if v >= 128 else 0)


def background():
    base, shade = (34, 40, 78), (27, 32, 64)
    im = Image.new("P", (320, 240))
    im.putpalette(base + shade)
    d = ImageDraw.Draw(im)
    rnd = random.Random(3)  # the same snow every run
    for _ in range(60):
        x, y = rnd.randrange(320), rnd.randrange(240)
        d.rectangle((x, y, x, y), fill=1)
    mountain(d, 240, 240, 230, 170, 1)
    return im


def banner():
    im = Image.new("RGB", (272, 24), KEY)
    text = text_mask("CELESTE", 17)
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
    for y in range(48 * s):  # night blue to dusk
        k = y / (48 * s)
        d.line((0, y, 44 * s, y), fill=(int(20 + 60 * k), int(25 + 30 * k), int(70 + 50 * k)))
    mountain(d, 22 * s, 48 * s, 50 * s, 36 * s, (90, 95, 120), (235, 240, 250))
    strawberry(d, 31 * s, 14 * s, 16 * s, (225, 40, 70), (255, 220, 160), (60, 190, 80))
    im = Image.new("RGB", (46, 50), KEY)
    im.paste(big.resize((44, 48), Image.LANCZOS), (1, 1))
    return im.quantize(colors=48, dither=Image.Dither.NONE)


os.makedirs(OUT, exist_ok=True)
for name, im in (("background", background()), ("banner", banner()), ("logo", logo())):
    path = os.path.join(OUT, name + "_celeste.png")
    im.save(path, optimize=True)
    print(path, os.path.getsize(path), "bytes")
