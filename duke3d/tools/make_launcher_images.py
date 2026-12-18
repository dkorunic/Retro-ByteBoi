#!/usr/bin/env python3
# Draws the launcher's Duke Nukem 3D tab images into duke3d/launcher/ (tools/patch_retro_go.sh builds them into the
# launcher): background_duke3d.png (320x240, two shades, as retro-go's), banner_duke3d.png (272x24, the title in
# white on the launcher's transparent magenta) and logo_duke3d.png (46x50, a 1-pixel transparent frame). Original
# art (a radiation trefoil over a skyline), not the game's. Pillow and DejaVu Sans Bold (fonts-dejavu-core).
import math, os
from PIL import Image, ImageDraw, ImageFont

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "launcher")
FONT = "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf"
KEY = (255, 0, 255)  # the launcher's transparent colour


def trefoil(d, cx, cy, r, fill, hub=True):
    """Three 60-degree blades between 0.3 r and r, and the hub: the radiation sign."""
    for a in (90, 210, 330):
        pts = [(cx + 0.3 * r * math.cos(math.radians(t)), cy - 0.3 * r * math.sin(math.radians(t))) for t in range(a - 30, a + 31, 2)]
        pts += [(cx + r * math.cos(math.radians(t)), cy - r * math.sin(math.radians(t))) for t in range(a + 30, a - 31, -2)]
        d.polygon(pts, fill=fill)
    if hub:
        d.ellipse((cx - 0.2 * r, cy - 0.2 * r, cx + 0.2 * r, cy + 0.2 * r), fill=fill)


def italic_text(text, size):
    """White text sheared to an italic, on black, as a mask: no anti-aliasing (it would fringe with the magenta)."""
    font = ImageFont.truetype(FONT, size)
    l, t, r, b = font.getbbox(text)
    w, h = r - l + h_pad(size), b - t
    im = Image.new("L", (w, h), 0)
    ImageDraw.Draw(im).text((-l + h_pad(size) // 2, -t), text, font=font, fill=255)
    shear = 0.2
    im = im.transform((w + int(h * shear), h), Image.AFFINE, (1, -shear, -h * shear, 0, 1, 0), Image.BILINEAR)
    return im.point(lambda v: 255 if v >= 128 else 0)


def h_pad(size):
    return size // 4


def background():
    base, shade = (34, 72, 120), (28, 61, 104)
    im = Image.new("P", (320, 240))
    im.putpalette(base + shade)
    d = ImageDraw.Draw(im)
    # skyline along the bottom
    x = -4
    for w, h in ((22, 40), (16, 62), (26, 48), (14, 84), (24, 56), (18, 70), (30, 36), (20, 92), (16, 60), (26, 44),
                 (18, 76), (24, 52), (14, 66), (28, 40), (20, 58), (16, 46)):
        d.rectangle((x, 240 - h, x + w - 2, 239), fill=1)
        x += w
    trefoil(d, 238, 92, 86, 1)
    d.ellipse((238 - 100, 92 - 100, 238 + 100, 92 + 100), outline=1, width=8)
    return im


def banner():
    im = Image.new("RGB", (272, 24), KEY)
    text = italic_text("DUKE NUKEM 3D", 17)
    x = 13
    im.paste((255, 255, 255), (x, 4), text.crop((0, 0, text.width, min(text.height, 16))))
    d = ImageDraw.Draw(im)
    d.line((0, 12, 7, 12), fill=(255, 255, 255))
    d.line((x + text.width + 4, 12, 271, 12), fill=(255, 255, 255))
    return im.quantize(colors=2)


def logo():
    yellow, black = (250, 204, 0), (16, 12, 8)
    s = 8  # drawn 8 times bigger, then scaled down: smooth edges inside the frame
    big = Image.new("RGB", (44 * s, 48 * s))
    d = ImageDraw.Draw(big)
    for y in range(48 * s):  # dark red to black
        k = 1 - y / (48 * s)
        d.line((0, y, 44 * s, y), fill=(int(24 + 120 * k), int(4 + 8 * k), 4))
    cx, cy, r = 22 * s, 17 * s, 15 * s
    d.ellipse((cx - r, cy - r, cx + r, cy + r), fill=yellow)
    trefoil(d, cx, cy, 0.86 * r, black)
    im = Image.new("RGB", (46, 50), KEY)
    im.paste(big.resize((44, 48), Image.LANCZOS), (1, 1))
    text = italic_text("3D", 12)
    im.paste(yellow, ((46 - text.width) // 2, 35), text.crop((0, 0, text.width, min(text.height, 13))))
    return im.quantize(colors=48, dither=Image.Dither.NONE)


os.makedirs(OUT, exist_ok=True)
for name, im in (("background", background()), ("banner", banner()), ("logo", logo())):
    path = os.path.join(OUT, name + "_duke3d.png")
    im.save(path, optimize=True)
    print(path, os.path.getsize(path), "bytes")
