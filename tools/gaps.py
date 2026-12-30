#!/usr/bin/env python3
"""Paves the ground between a street and the wall beside it: data/gaps.bin.

    python3 tools/gaps.py build/vila_verde [PHOTO]

The program says which ground is left over between a carriageway or a pavement and the next wall, fence or house (World::leftOver in
src/roads.cpp). In a town such a strip is paved up to the wall, unless something really grows there. PHOTO is a folder with the aerial
photo of 2025 (docs/DATA.md) in tiles of 2000 x 2000 pixels, true colours in rgb25 and rgb50, infrared in irg25 and irg50, each named
x<west>_y<south>_<side>m.jpg after its place in EPSG:3763. Plants shine in the infrared: where they do, the strip stays green. Without
PHOTO everything is paved.
Run it again whenever streets, walls or houses change. Needs `pip install shapely`, for the photo also numpy, opencv-python, pillow and
pyproj.
"""
import os
import re
import struct
import subprocess
import sys
import tempfile

from shapely.geometry import Polygon, box
from shapely.ops import unary_union

HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
LON, LAT, KX, KY = -8.43605065, 41.6492528, 83300.4, 111070.6  # the library, and metres a degree, as in src/osm.h
CELL = 3.0  # metres; the photo is asked about pieces of this size
PLANTS, DARK = .18, 88  # vegetation index of what grows, and green value of what lies in the shade or under a tree


class Photo:
    def __init__(self, folder):
        from pyproj import Transformer
        self.tiles, self.open = {}, {}
        self.to = Transformer.from_crs(4326, 3763, always_xy=True).transform  # its north is not the model's north
        for kind in ("rgb25", "rgb50", "irg25", "irg50"):
            for name in os.listdir(os.path.join(folder, kind)):
                m = re.fullmatch(r"x(-?[\d.]+)_y([\d.]+)_(\d+)m\.jpg", name)
                if m:
                    self.tiles.setdefault(kind, []).append((float(m[1]), float(m[2]), int(m[3]), os.path.join(folder, kind, name)))

    def place(self, e, n):
        return self.to(LON + e / KX, LAT + n / KY)

    def at(self, kind, x, y):
        """the tile round a place, as an array, with its north-west corner and its pixels a metre"""
        import numpy
        from PIL import Image
        for fine in ("25", "50"):
            for west, south, side, path in self.tiles[kind + fine]:
                if west <= x < west + side and south <= y < south + side:
                    if path not in self.open:
                        if len(self.open) > 12:
                            self.open.pop(next(iter(self.open)))
                        self.open[path] = numpy.asarray(Image.open(path).convert("RGB")).astype("int16")
                    return self.open[path], west, south + side, 2000 / side
        return None

    def grows(self, piece, narrow):
        """1 where plants stand, 0 where none do, None where it is too dark to say"""
        import cv2
        import numpy
        c = piece.representative_point()
        got = self.at("irg", *self.place(c.x, c.y))
        if not got:
            return 0
        ir, west, north, r = got
        rgb = self.at("rgb", *self.place(c.x, c.y))[0]
        ring = [self.place(e, n) for e, n in piece.exterior.coords]
        a, b = max(0, int((min(x for x, y in ring) - west) * r)), max(0, int((north - max(y for x, y in ring)) * r))
        w = min(2000, int((max(x for x, y in ring) - west) * r) + 2) - a
        h = min(2000, int((north - min(y for x, y in ring)) * r) + 2) - b
        if w < 1 or h < 1:
            return 0
        mask = numpy.zeros((h, w), numpy.uint8)
        spots = [((x - west) * r * 16 - 8 - a * 16, (north - y) * r * 16 - 8 - b * 16) for x, y in ring]
        cv2.fillPoly(mask, [numpy.round(numpy.array(spots)).astype(numpy.int32)], 1, shift=4)
        v = ir[b:b + h, a:a + w][mask > 0].astype(float)
        if not len(v):
            return 0
        index = (v[:, 0] - v[:, 1]) / (v[:, 0] + v[:, 1] + 1)
        if narrow:  # what hangs over the wall is not a lawn
            return int((index > 2 * PLANTS).mean() > .8)
        if (index > PLANTS).mean() <= .5:
            return 0
        return 1 if rgb[b:b + h, a:a + w][mask > 0][:, 1].mean() >= DARK else None


def parts(shape):
    return [p for p in getattr(shape, "geoms", [shape]) if p.geom_type == "Polygon" and not p.is_empty]


def bare(strip, photo):
    """the strip without what is green in the photo"""
    wide = 2 * strip.area / strip.length
    if wide < .4:  # no room for a lawn
        return strip
    x0, y0, x1, y1 = strip.bounds
    cells = []
    for i in range(int((x1 - x0) / CELL) + 1):
        for j in range(int((y1 - y0) / CELL) + 1):
            here = strip.intersection(box(x0 + i * CELL, y0 + j * CELL, x0 + (i + 1) * CELL, y0 + (j + 1) * CELL))
            cells += [(p, photo.grows(p, wide < 1)) for p in parts(here)]
    sure = [g for p, g in cells if g is not None and p.area > .5]
    dark = 1 if sure and sum(sure) * 2 > len(sure) else 0  # as most of the rest of it
    return unary_union([p.buffer(.01, join_style=2) for p, g in cells if not (dark if g is None else g)])


def main():
    photo = Photo(sys.argv[2]) if len(sys.argv) > 2 else None
    with tempfile.TemporaryDirectory() as tmp:
        name = os.path.join(tmp, "gaps.txt")
        subprocess.run([os.path.abspath(sys.argv[1]), "--gaps", name], cwd=HERE, check=True)
        lines = [[int(v) for v in line.split()] for line in open(name)]
    rings = {}
    for line in lines:
        p = Polygon([(line[k] / 1000, line[k + 1] / 1000) for k in range(1, len(line), 2)]) if len(line) > 6 else None
        if p and p.area > .01:
            rings.setdefault((line[0], p.exterior.is_ccw), []).append(p.buffer(0))
    out, before, after, points = [], 0, 0, 0
    for kind in range(3):
        whole = unary_union(rings.get((kind, True), []))
        if rings.get((kind, False)):
            whole = whole.difference(unary_union(rings[kind, False]))
        for strip in parts(whole):
            before += strip.area
            for p in parts(bare(strip, photo) if photo else strip):
                p = p.simplify(.05)
                if p.area < .15 or p.geom_type != "Polygon":
                    continue
                after += p.area
                for ring, ccw in [(p.exterior, True)] + [(h, False) for h in p.interiors]:
                    q = [(round(x * 100), round(y * 100)) for x, y in ring.coords[:-1]]
                    if len(q) < 3:
                        continue
                    if ring.is_ccw != ccw:
                        q.reverse()
                    points += len(q)
                    out.append(struct.pack("<HHii", kind, len(q), *q[0]) +
                               b"".join(struct.pack("<hh", b[0] - a[0], b[1] - a[1]) for a, b in zip(q, q[1:])))
    with open(os.path.join(HERE, "data", "gaps.bin"), "wb") as f:
        f.write(b"GAP1" + b"".join(out))
    print(f"{len(out)} strips, {points} points, {after:.0f} m² paved, {before - after:.0f} m² left as they are")


if __name__ == "__main__":
    main()
