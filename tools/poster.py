#!/usr/bin/env python3
"""FM1EXXLSAMPLE hero picture (docs/media/FM1EXXLSAMPLE_1.jpg), in FM1EXXL's poster style: the MPC Sample (art/mpc-sample.png,
used as given) with FM1EXXLSAMPLE's own screen in its display, and three more of its screens behind, all real screenshots
from test/shots.py (each a different engine).   python3 tools/poster.py SHOTS_DIR FONT.ttf"""
import os
import sys

import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
SHOTS, FONT = sys.argv[1], sys.argv[2]
F = lambda s: ImageFont.truetype(FONT, s)  # noqa: E731
ACC = (176, 128, 245)   # FM1EXXL's purple
W, H = 1080, 1350
SCREEN = (247, 63, 314, 113)   # the display in art/mpc-sample.png (x0, y0, x1, y1)


def coeffs(src, dst):
    A, B = [], []
    for (x, y), (X, Y) in zip(dst, src):
        A.append([x, y, 1, 0, 0, 0, -X * x, -X * y]); B.append(X)
        A.append([0, 0, 0, x, y, 1, -Y * x, -Y * y]); B.append(Y)
    return list(np.linalg.solve(np.array(A, float), np.array(B, float)))


def tilt(im, k=0.08, lean=0.10):
    w, h = im.size
    ox = int(w * lean)
    dst = [(0, 0), (w - ox, int(h * k)), (w - ox, int(h * (1 - k))), (0, h)]
    return im.convert("RGBA").transform((w - ox, h), Image.PERSPECTIVE, coeffs([(0, 0), (w, 0), (w, h), (0, h)], dst), Image.BICUBIC)


def framed(im, pad=12):
    w, h = im.size
    f = Image.new("RGBA", (w + 2 * pad, h + 2 * pad), (0, 0, 0, 0))
    ImageDraw.Draw(f).rounded_rectangle([0, 0, w + 2 * pad - 1, h + 2 * pad - 1], 18, fill=(12, 11, 10, 255), outline=(70, 66, 60, 255), width=3)
    f.paste(im, (pad, pad))
    return f


def shadowed(canvas, img, xy, blur=24, off=(0, 26)):
    m = Image.new("L", canvas.size, 0)
    m.paste(img.split()[3], (xy[0] + off[0], xy[1] + off[1]))
    canvas.paste((0, 0, 0), (0, 0), m.filter(ImageFilter.GaussianBlur(blur)).point(lambda v: v * 0.75))
    canvas.paste(img, xy, img)


def background():
    bg = Image.new("RGB", (W, H), (14, 13, 12))
    d = ImageDraw.Draw(bg)
    for y in range(H):
        t = max(0.0, 1 - abs(y - H * 0.62) / (H * 0.5))
        d.line([(0, y), (W, y)], fill=(int(14 + 16 * t), int(13 + 9 * t), int(12 + 26 * t)))
    return bg


def screen(name, scale):
    im = Image.open(os.path.join(SHOTS, name + ".png")).convert("RGB")
    big = im.resize((320 * 2, 240 * 2), Image.NEAREST)   # pixel-sharp, then to size
    return big.resize((int(320 * scale), int(240 * scale)), Image.LANCZOS)


def device(width):
    """the MPC Sample picture as given; only its white surround made transparent, its display showing FM1EXXLSAMPLE"""
    im = Image.open(os.path.join(ROOT, "art", "mpc-sample.png")).convert("RGB")
    x0, y0, x1, y1 = SCREEN
    im.paste(screen("hero_ambpond", 1).resize((x1 - x0, y1 - y0), Image.LANCZOS), (x0, y0))
    k = width / im.width
    big = im.resize((width, int(im.height * k)), Image.LANCZOS)
    # the display again at full sharpness (the screenshot itself, not the scaled-up photo)
    bx0, by0, bx1, by1 = [int(round(v * k)) for v in SCREEN]
    big.paste(screen("hero_ambpond", 2).resize((bx1 - bx0, by1 - by0), Image.LANCZOS), (bx0, by0))
    a = np.array(big).astype(int)
    white = (a.min(axis=2) > 236)
    # flood the white surround from the edges, so white parts of the machine itself stay
    from collections import deque
    hgt, wid = white.shape
    out = np.zeros_like(white)
    q = deque([(0, 0), (0, wid - 1), (hgt - 1, 0), (hgt - 1, wid - 1)])
    while q:
        y, x = q.popleft()
        if 0 <= y < hgt and 0 <= x < wid and white[y, x] and not out[y, x]:
            out[y, x] = True
            q.extend([(y + 1, x), (y - 1, x), (y, x + 1), (y, x - 1)])
    alpha = Image.fromarray(np.where(out, 0, 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(0.8))
    rgba = big.convert("RGBA")
    rgba.putalpha(alpha)
    return rgba


def main():
    im = background()
    d = ImageDraw.Draw(im)
    d.text((60, 70), "L'CRONX  ·  AKAI MPC SAMPLE", font=F(30), fill=(200, 196, 188))
    f = F(122)
    x = 54
    for part, col in (("FM1E", (250, 248, 244)), ("XXL", ACC), ("SAMPLE", (250, 248, 244))):
        d.text((x, 110), part, font=f, fill=col)
        x += f.getlength(part)
    d.text((56, 300), "“", font=F(120), fill=ACC)
    d.text((112, 316), "190 FM-1 firmwares.", font=F(62), fill=(250, 248, 244))
    d.text((112, 384), "On the MPC Sample.", font=F(62), fill=(250, 248, 244))
    d.text((112, 470), "Their screens. Their sounds. One SD card.", font=F(27), fill=(200, 196, 188))
    # three of its screens behind, each another engine
    for name, xy in (("hero_rainbow", (500, 545)), ("hero_bluesbox", (290, 640)), ("hero_insertcoin", (70, 740))):
        shadowed(im, tilt(framed(screen(name, 1.6))), xy)
    dev = device(700)
    shadowed(im, dev, (W - dev.width - 20, H - dev.height - 80), blur=30, off=(0, 30))
    d = ImageDraw.Draw(im)
    d.text((60, 1290), "MPC Sample firmware  ·  1.3.0.12", font=F(32), fill=(236, 232, 224))
    d.text((W - 60, 1290), "by L'Cronx", font=F(32), fill=(236, 232, 224), anchor="ra")
    out = os.path.join(ROOT, "docs", "media", "FM1EXXLSAMPLE_1.jpg")
    im.save(out, quality=93)
    print(out)


if __name__ == "__main__":
    main()
