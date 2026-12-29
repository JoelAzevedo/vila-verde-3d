#!/usr/bin/env python3
"""Draws data/arms.png, the coat of arms of Vila Verde, from the drawing that Wikipedia shows.

    pip install numpy scipy opencv-python-headless scikit-image pillow imagequant
    python3 tools/make_arms.py "Crest of Vila Verde municipality (Portugal).png"

The file is by Sergio Horta, CC BY-SA 3.0, and comes from Wikimedia Commons:
https://commons.wikimedia.org/wiki/File:Crest_of_Vila_Verde_municipality_(Portugal).png
It has only 413 x 434 dots. Here the same lines and colours are drawn again at more than twice that size: how much ink a dot holds
says where the edge of a line runs, and what lies between the lines keeps its colour or its soft shade of grey. data/arms.png has
the same licence as the file it is made from."""

import sys
from pathlib import Path

import cv2
import imagequant
import numpy as np
from PIL import Image
from scipy import ndimage
from skimage.segmentation import watershed

WIDE, FINE = 960, 2  # how wide the result is, and how much finer the drawing board
INK = np.array([22, 21.5, 21.5])
RED, GREEN, BLUE, PURPLE = (220, 55, 50), (65, 121, 72), (0, 80, 151), (107, 72, 113)
CLEAR = 5  # besides grey (0) and the four colours


def ellipse(n):
    return cv2.getStructuringElement(cv2.MORPH_ELLIPSE, (n, n))


def ink_of(picture, light):
    """For every dot how much of it is ink, and which colour lies beside the ink: 0 is a grey or white."""
    ink, kind, best = np.zeros(light.shape), np.zeros(light.shape, int), np.full(light.shape, 1e9)
    for number, colour in enumerate((RED, GREEN, BLUE, PURPLE), 1):
        way = np.array(colour, "f8") - 22
        share = np.clip((picture - 22) @ way / (way @ way), 0, 1.02)
        off = np.linalg.norm(picture - 22 - share[..., None] * way, axis=2)
        nearer = off < best
        best[nearer], ink[nearer], kind[nearer] = off[nearer], 1 - share[nearer], number
    grey = (picture.std(2) * 1.7 < best) | (picture.max(2) - picture.min(2) < 9)
    beside = cv2.dilate(np.where(grey, light, 0).astype("f4"), ellipse(5))  # the grey that the line was drawn on
    beside = np.maximum(cv2.erode(beside, ellipse(3)), 150)
    ink = np.where(grey, (beside - light) / (beside - 22), ink).clip(0, 1)
    kind[grey] = 0
    ink[light < 34] = 1
    ink[ink < 0.03] = 0
    return ink, kind


def even(ink, s, far=4.2, step=0.42):
    """Evens out the ink along each line, so that a thin curve does not look like a row of beads. Corners stay as they are."""
    h, w = ink.shape
    soft = cv2.GaussianBlur(ink, (0, 0), s * 0.45)
    gx, gy = cv2.Sobel(soft, cv2.CV_32F, 1, 0, ksize=3), cv2.Sobel(soft, cv2.CV_32F, 0, 1, ksize=3)
    a, b, c = (cv2.GaussianBlur(q, (0, 0), s * 1.1) for q in (gx * gx, gx * gy, gy * gy))
    turn = 0.5 * np.arctan2(2 * b, a - c) + np.pi / 2
    tx, ty = np.cos(turn).astype("f4"), np.sin(turn).astype("f4")
    sure = ((((a - c) ** 2 + 4 * b * b) / np.maximum((a + c) ** 2, 1e-12) - 0.55) / 0.35).clip(0, 1)
    total, weight = ink.copy(), 1.0
    for side in (1, -1):
        y, x = np.mgrid[0:h, 0:w].astype("f4")
        ux, uy = side * tx, side * ty
        for k in range(1, int(far / step) + 1):
            x, y = x + ux * step * s, y + uy * step * s
            q = np.exp(-0.5 * (k * step / (far * 0.5)) ** 2)
            total += q * cv2.remap(ink, x, y, cv2.INTER_LINEAR, borderMode=cv2.BORDER_REPLICATE)
            weight += q
            vx, vy = cv2.remap(tx, x, y, cv2.INTER_NEAREST), cv2.remap(ty, x, y, cv2.INTER_NEAREST)
            same = np.where(vx * ux + vy * uy < 0, -1, 1).astype("f4")
            ux, uy = vx * same, vy * same
    return (ink + (total / weight - ink) * sure).clip(0, 1)


def draw(file):
    source = np.pad(np.asarray(Image.open(file).convert("RGBA")), ((3, 3), (3, 3), (0, 0))).astype("f8")  # with a margin
    H, W = source.shape[:2]
    clear = source[..., 3] < 128
    picture = np.where(clear[..., None], 254, source[..., :3])
    light = picture.mean(2)
    ink, kind = ink_of(picture, light)
    # inside and outside are to meet under the middle of the outline
    deep = ndimage.distance_transform_edt(~clear)
    clear = watershed(ink, np.where(clear, 1, np.where((deep > 2.3) & (ink < 0.15), 2, 0))) == 1

    # the edges of the lines, much finer than the dots
    s = WIDE / W * FINE
    h, w = round(H * s), round(W * s)

    def larger(a, how=cv2.INTER_CUBIC):
        return cv2.resize(a.astype("f4"), (w, h), interpolation=how)

    fine = even(larger(ink).clip(0, 1), s)
    ridge = cv2.GaussianBlur(cv2.dilate(fine, ellipse(int(s * 1.6) | 1)), (0, 0), s * 0.35).clip(0.12, 1)
    level = ridge * 2 ** (-1.13 * ridge**2)  # so that a faint line becomes a thin one
    gy, gx = np.gradient(fine)
    line = ((fine - level) / (np.hypot(gx, gy) + 1e-3) + 0.5).clip(0, 1)
    line[fine < 0.05] = 0

    # the areas between the lines, parted where the ink is deepest
    share = [cv2.GaussianBlur(larger(a, cv2.INTER_LINEAR), (0, 0), s * 0.5) for a in [(kind == k) & ~clear for k in range(5)] + [clear]]
    which = np.stack(share).argmax(0)
    seeds, n = np.zeros((h, w), int), 0
    for k in range(6):
        part, m = ndimage.label((fine < np.minimum(0.32, level * 0.6)) & (which == k))
        seeds[part > 0] = part[part > 0] + n
        n += m
    size = ndimage.sum_labels(np.ones_like(fine), seeds, np.arange(n + 1))
    area = watershed(fine, np.where(size[seeds] >= s * s * 0.5, seeds, 0))
    kinds, blank, inks, lights = (larger(a, cv2.INTER_NEAREST) for a in (kind, clear, ink, light))
    lights = larger(light)
    colour, seen = np.zeros((h, w, 3), "f4"), np.zeros((h, w), bool)
    for i, box in enumerate(ndimage.find_objects(area), 1):
        if box is None:
            continue
        here = area[box] == i
        pure = here & (inks[box] < 0.10)
        if pure.sum() < s * s * 0.5:
            pure = here & (inks[box] <= np.quantile(inks[box][here], 0.3) + 1e-6)
        if blank[box][pure].mean() > 0.5:
            continue
        seen[box] |= here
        k = np.bincount(kinds[box][pure].astype(int), minlength=5).argmax()
        if k:
            colour[box][here] = (RED, GREEN, BLUE, PURPLE)[k - 1]
        elif np.median(lights[box][pure]) > 246:
            colour[box][here] = 254
        else:  # a grey that changes softly across the area
            sums, count = (cv2.GaussianBlur(q.astype("f4"), (0, 0), s * 2.2) for q in (np.where(pure, lights[box], 0), pure))
            grey = np.where(count > 1e-3, sums / np.maximum(count, 1e-3), lights[box][pure].mean())
            colour[box][here] = np.stack([grey + 0.4, grey, grey - 0.4], 2)[here]
    body = (cv2.GaussianBlur(seen.astype("f4"), (0, 0), s * 0.4) > 0.5).astype("u1")  # the outline goes all the way round
    away = cv2.distanceTransform(body, cv2.DIST_L2, 5) + cv2.distanceTransform(1 - body, cv2.DIST_L2, 5)
    line = np.maximum(line, (s * 0.42 - away + 0.5).clip(0, 1))

    colour = np.where(body[..., None] > 0, colour * (1 - line[..., None]) + INK * line[..., None], INK)
    cover = np.maximum(body, line).astype("f4")
    tall = round(h / FINE)
    colour = cv2.resize((colour * cover[..., None]).astype("f4"), (WIDE, tall), interpolation=cv2.INTER_AREA)
    cover = cv2.resize(cover, (WIDE, tall), interpolation=cv2.INTER_AREA)
    # a soft shadow on the linen
    shade = cv2.GaussianBlur(np.roll(cover, 3, axis=0), (0, 0), 3.2) * 0.4 * (1 - cover)
    alpha = cover + shade
    colour = (colour + shade[..., None] * np.array([40, 28, 16])) / np.maximum(alpha[..., None], 1e-3)
    out = np.dstack([colour, alpha * 255]).clip(0, 255).round().astype("u1")
    out[alpha < 0.008] = 0
    return Image.fromarray(out, "RGBA")


if len(sys.argv) != 2:
    sys.exit(__doc__)
arms = draw(sys.argv[1])
target = Path(__file__).resolve().parent.parent / "data" / "arms.png"
imagequant.quantize_pil_image(arms, dithering_level=0.6, max_colors=256, min_quality=80, max_quality=100).save(target, optimize=True)
print(target, arms.size, target.stat().st_size, "bytes")
