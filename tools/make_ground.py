#!/usr/bin/env python3
"""Makes data/ground.bin: how high the ground lies, from the laser survey of mainland Portugal.

    pip install numpy pillow
    python3 tools/make_ground.py FOLDER data/ground.bin

Direção-Geral do Território measured the whole country from the air with laser (Digital Elevation Models of mainland Portugal,
2025, licence CC BY 4.0). Trees, houses and cars are taken out of these heights, only the bare earth is left.
https://mapterhorn.com offers them as map tiles whose colours are heights. The script loads the tiles of the model's circle
(zoom 16, .89 m from one pixel to the next) into FOLDER, unless they are there already, and reads them on two grids:

    every 2.5 m up to 900 m from the library, evened out over .8 m and rounded to a centimetre,
    every 5 m from 880 m to 2,800 m, evened out over 1.6 m and rounded to five centimetres.

All heights are lowered by 16 cm. So much, in the middle, does the survey lie above the 787 points of the council's map in
data/heights.csv; the levels that were worked out on street pictures hang on these points.

The file begins with the line "ground 1 SHIFT". A line "CELL RADIUS HOLE UNIT" follows for each grid: metres, and centimetres for
UNIT; an empty line ends the list. Then come the grids, row after row from south to north, each from west to east, only the points that
lie between HOLE and RADIUS. What is stored is the difference to the guess left + below - below left (left or below alone where
the others are missing), as 2d or -2d-1, first the low bytes of all points and then the high ones.
"""
import math
import os
import sys
import urllib.request

LAT0, LON0, KX, KY = 41.64925280, -8.43605065, 83300.4, 111070.6  # the library, and metres in a degree
ZOOM, SIZE, SHIFT = 16, 512, -.16
GRIDS = [(2.5, 900, 0, 1, .9, 2), (5.0, 2800, 880, 5, 1.8, 4)]  # cell, radius, hole, unit; width of the filter in pixels


# ---------------------------------------------------------------- the file, without numpy: tools/light_data.py uses it too
def inside(cell, radius, hole):
    """The points of a grid, in the order of the file."""
    n = int(radius // cell)
    for j in range(-n, n + 1):
        for i in range(-n, n + 1):
            if hole <= math.hypot(i * cell, j * cell) <= radius:
                yield i, j


def guess(z, i, j):
    left, below, corner = z.get((i - 1, j)), z.get((i, j - 1)), z.get((i - 1, j - 1))
    if left is not None and below is not None and corner is not None:
        return left + below - corner
    return left if left is not None else below if below is not None else 0


def pack(grids, shift):
    """grids: a list of (cell, radius, hole, unit, {(i, j): height in units})"""
    head = "ground 1 %g\n" % shift + "".join("%g %g %g %g\n" % g[:4] for g in grids) + "\n"
    body = b""
    for cell, radius, hole, _, z in grids:
        low, high, known = bytearray(), bytearray(), {}
        for i, j in inside(cell, radius, hole):
            d = z[i, j] - guess(known, i, j)
            known[i, j] = z[i, j]
            d = 2 * d if d >= 0 else -2 * d - 1
            low.append(d & 255)
            high.append(d >> 8)
        body += bytes(low) + bytes(high)
    return head.encode() + body


def unpack(data):
    head, body = data.split(b"\n\n", 1)
    lines = head.decode().split("\n")
    grids, at = [], 0
    for line in lines[1:]:
        cell, radius, hole, unit = map(float, line.split())
        points = list(inside(cell, radius, hole))
        n, z = len(points), {}
        for k, (i, j) in enumerate(points):
            d = body[at + k] | body[at + n + k] << 8
            z[i, j] = guess(z, i, j) + (d >> 1 if not d & 1 else -(d + 1 >> 1))
        at += 2 * n
        grids.append((cell, radius, hole, unit, z))
    return grids, float(lines[0].split()[2])


# ---------------------------------------------------------------- the survey
def pixel(east, north):
    lon, lat = LON0 + east / KX, math.radians(LAT0 + north / KY)
    n = 2 ** ZOOM * SIZE
    return (lon + 180) / 360 * n, (1 - math.asinh(math.tan(lat)) / math.pi) / 2 * n


def main():
    import numpy as np
    from PIL import Image

    folder, target = sys.argv[1], sys.argv[2]
    os.makedirs(folder, exist_ok=True)
    reach = max(g[1] for g in GRIDS) + 30
    (x0, y0), (x1, y1) = pixel(-reach, reach), pixel(reach, -reach)
    tx, ty = range(int(x0 // SIZE), int(x1 // SIZE) + 1), range(int(y0 // SIZE), int(y1 // SIZE) + 1)
    seen = np.empty((len(ty) * SIZE, len(tx) * SIZE), np.float32)
    for b, y in enumerate(ty):
        for a, x in enumerate(tx):
            path = os.path.join(folder, "%d-%d-%d.webp" % (ZOOM, x, y))
            if not os.path.exists(path):
                urllib.request.urlretrieve("https://tiles.mapterhorn.com/%d/%d/%d.webp" % (ZOOM, x, y), path)
            c = np.asarray(Image.open(path).convert("RGB"), np.float32)
            seen[b * SIZE : (b + 1) * SIZE, a * SIZE : (a + 1) * SIZE] = c[..., 0] * 256 + c[..., 1] + c[..., 2] / 256 - 32768
    out = []
    for cell, radius, hole, unit, wide, far in GRIDS:
        points = np.array(list(inside(cell, radius, hole)))
        p = np.array([pixel(i * cell, j * cell) for i, j in points]) - (tx[0] * SIZE + .5, ty[0] * SIZE + .5)
        near, total, weight = np.floor(p + .5).astype(int), 0, 0
        for v in range(-far, far + 1):
            for u in range(-far, far + 1):
                q = near + (u, v)
                w = np.exp(-((q - p) ** 2).sum(1) / (2 * wide * wide))
                total, weight = total + w * seen[q[:, 1], q[:, 0]], weight + w
        z = np.floor((total / weight + SHIFT) * 100 / unit + .5).astype(int)
        out.append((cell, radius, hole, unit, {(int(i), int(j)): int(h) for (i, j), h in zip(points, z)}))
    with open(target, "wb") as f:
        f.write(pack(out, SHIFT))


if __name__ == "__main__":
    main()
