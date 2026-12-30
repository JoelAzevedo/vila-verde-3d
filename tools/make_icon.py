#!/usr/bin/env python3
"""Makes the icons: windows/icon.ico for the Windows program, web/favicon.ico and web/apple-touch-icon.png for the web page.

    pip install cairosvg numpy pillow && python3 tools/make_icon.py

They show the heart that stands for the library on the embroidered map of the start page. Small sizes show web/icon.svg, a plain heart
with a seam, because thread would be a blur there; large ones the needlework itself, laid stitch by stitch from data/start.txt as
src/needle.cpp and web/index.html do it. Browsers that read SVG get web/icon.svg itself."""
import base64
import io
import re
import struct
from pathlib import Path

import cairosvg
import numpy as np
from PIL import Image

ROOT = Path(__file__).resolve().parent.parent
PLAIN = (ROOT / "web/icon.svg").read_text(encoding="utf-8")
SOLID = re.sub(r"<path[^>]*dasharray[^>]*/>", "", PLAIN)  # without its seam
TOWN, HIGH, MIDDLE = 1, 110, -197  # the map among the pieces of data/start.txt, how high the heart on it is, and where its middle lies
LEAVES = 1.7  # the thread of the three leaves in the heart, which are sewn last, see tools/make_start.py


def heart_stitches():
    """The first stitches of the map: x, y, the way of each, its width, its colour as light, and its thread."""
    data, at = base64.b64decode((ROOT / "data/start.txt").read_text()), 0

    def number():
        nonlocal at
        v = shift = 0
        while True:
            byte = data[at]
            at += 1
            v |= (byte & 127) << shift
            shift += 7
            if byte < 128:
                return v

    def step():
        v = number()
        return v >> 1 ^ -(v & 1)

    colours = []
    for _ in range(number()):
        colours.append([(c / 255) ** 2.2 for c in data[at:at + 3]])
        at += 3
    kinds = [(number() / 10, colours[number()], number()) for _ in range(number())]
    number()
    for piece in range(TOWN + 1):
        number(), number()
        many = number()
        x, y, places, kind, which = 0, 0, [], 0, []
        for _ in range(many):
            x, y = x + step(), y + step()
            places.append((x / 6, y / 6))
        ways = [(step() / 6, step() / 6) for _ in range(many)]
        for _ in range(many):
            kind += step()
            which.append(kinds[kind])
    end = next(k for k, kind in enumerate(which) if kind[0] == LEAVES)
    while which[end][0] == LEAVES:
        end += 1  # then the streets begin
    return [(*place, *way, *kind) for place, way, kind in zip(places[:end], ways, which)]


def needlework(n, tall):
    """The heart in thread, `tall` dots high, in the middle of a clear square of n dots."""
    big = n * 2
    q, light, cover = tall * 2 / HIGH, np.zeros((big, big, 3)), np.zeros((big, big))
    lamp, table = np.array([-0.46, -0.58, 0.67]), np.random.default_rng(4).random(1024)
    half = (lamp + (0, 0, 1)) / np.linalg.norm(lamp + (0, 0, 1))
    for k, (px, py, pu, pv, wide, colour, yarn) in enumerate(heart_stitches()):
        x0, y0, u, v, w = big / 2 + px * q, big / 2 + (py - MIDDLE) * q, pu * q, pv * q, wide * q
        long, r = max(np.hypot(u, v), 0.01), w / 2
        dx, dy, all_, taper = u / long, v / long, long + w, min((long + w) / 2, w * (0.9 if yarn else 1.1))
        far = r * 3 + 2
        xa, xb = int(max(0, min(x0, x0 + u) - far)), int(min(big, max(x0, x0 + u) + far))
        ya, yb = int(max(0, min(y0, y0 + v) - far)), int(min(big, max(y0, y0 + v) + far))
        if xa >= xb or ya >= yb:
            continue
        a, b = np.meshgrid(np.arange(xa, xb) + 0.5 - x0, np.arange(ya, yb) + 0.5 - y0)
        along, side = a * dx + b * dy + r, b * dx - a * dy

        def half_width(t):  # the ends are round
            e = np.clip(np.minimum(t, all_ - t), 0, taper) / taper
            return r * np.sqrt(1 - (1 - e) ** 2)

        part, seen = light[ya:yb, xa:xb], cover[ya:yb, xa:xb]
        # its shadow on what lies below
        su, sv = along - r * (0.55 * dx + 0.95 * dy), np.abs(side + r * (0.55 * dy - 0.95 * dx))
        off = np.maximum(sv - half_width(np.clip(su, 0, all_)), np.maximum(-su, su - all_))
        dim = np.clip(0.5 - off / (r * 1.15), 0, 1)
        dim = dim * dim * (3 - 2 * dim) * 0.34
        part *= (1 - dim)[..., None]
        seen[:] = dim + seen * (1 - dim)
        h = half_width(np.clip(along, 0, all_))
        on = np.clip(h - np.abs(side) + 0.5, 0, 1) * ((along > 0) & (along < all_))
        s, t = np.clip(side / np.maximum(h, 0.3), -1, 1), 2 * along / all_ - 1
        dive = np.clip(t * np.abs(t) * (0.7 if yarn else 0.85), -1, 1)
        nor = np.stack([dx * dive - dy * s, dy * dive + dx * s, np.sqrt(1 - s * s * 0.92)], -1)
        nor /= np.linalg.norm(nor, axis=-1, keepdims=True)
        lit = np.maximum(0, nor @ lamp)
        shine = (1 - (np.sqrt(1 - dive * dive / 2) * (dx * half[0] + dy * half[1]) - dive * 0.7 * half[2]) ** 2) ** 8
        fibre = table[(np.floor(side / q * 2.4 + 64).astype(int) + k * 37) % 1024]
        if yarn:
            turn = along / w * 1.25 + side / w * 1.25
            fine, gloss = 0.7 + 0.42 * np.sin((turn - np.floor(turn)) * np.pi) * (0.86 + 0.28 * fibre), shine**1.5 * nor[..., 2] * 0.13
        else:
            fine, gloss = 0.86 + 0.28 * fibre, shine**3 * nor[..., 2] * 0.3
        tone = (0.4 + 1.02 * lit) * fine * (0.93 + 0.14 * table[k * 37 % 1024])
        part[:] = part * (1 - on[..., None]) + np.clip(tone[..., None] * colour + (gloss * fine)[..., None], 0, 1) * on[..., None]
        seen[:] = on + seen * (1 - on)
    rgb = np.clip(light / np.maximum(cover, 1e-6)[..., None], 0, 1) ** (1 / 2.2)
    dots = (np.dstack([rgb, cover]) * 255 + 0.5).astype("u1")
    return Image.fromarray(dots, "RGBA").convert("RGBa").resize((n, n), Image.LANCZOS).convert("RGBA")


def draw(n):
    if n >= 100:
        return needlework(n, round(n * 0.98))
    return Image.open(io.BytesIO(cairosvg.svg2png(bytestring=(SOLID if n < 28 else PLAIN).encode(), output_width=n, output_height=n))).convert("RGBA")


def png(n):
    b = io.BytesIO()
    draw(n).save(b, "PNG", optimize=True)
    return b.getvalue()


def bitmap(n):  # the older form, which every part of Windows reads
    dots = draw(n).transpose(Image.FLIP_TOP_BOTTOM).tobytes("raw", "BGRA")
    mask = b"\0" * ((n + 31) // 32 * 4 * n)
    return struct.pack("<IiiHHIIiiII", 40, n, n * 2, 1, 32, 0, len(dots) + len(mask), 0, 0, 0, 0) + dots + mask


def write(name, sizes):
    images = [png(n) if n == 256 else bitmap(n) for n in sizes]
    out = struct.pack("<HHH", 0, 1, len(sizes))
    at = 6 + 16 * len(sizes)
    for n, i in zip(sizes, images):
        out += struct.pack("<BBBBHHII", n % 256, n % 256, 0, 0, 1, 32, len(i), at)
        at += len(i)
    (ROOT / name).write_bytes(out + b"".join(images))
    print(name, at, "bytes")


def linen(n):  # iPhones and iPads want no clear dots
    y, x = np.mgrid[0:n, 0:n]
    g = np.random.default_rng(3)
    thread = np.where((x // 2 + y // 2) % 2, g.normal(0, 1, (1, n)), g.normal(0, 1, (n, 1))) * 1.6 + np.where((x + y) % 2, -2.0, 2.0)
    return Image.fromarray(np.clip(np.array([244, 236, 219])[None, None] + thread[..., None], 0, 255).astype("u1")).convert("RGBA")


if __name__ == "__main__":
    write("windows/icon.ico", [16, 20, 24, 32, 40, 48, 64, 256])
    write("web/favicon.ico", [16, 32, 48])
    touch = linen(180)
    touch.alpha_composite(needlework(180, 128))
    touch.convert("RGB").save(ROOT / "web/apple-touch-icon.png", optimize=True)
    print("web/apple-touch-icon.png", (ROOT / "web/apple-touch-icon.png").stat().st_size, "bytes")
