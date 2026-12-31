#!/usr/bin/env python3
"""Leaves of data/ what a light edition for phones needs: the centre, with smaller pictures of the materials.

    python3 tools/light_data.py data build-phone/data 900

Everything whose nearest point lies beyond that circle (MODEL_RADIUS in src/core.h) and a margin is left out, the textures shrink, and
half of the people stay at home.
Needs `pip install pillow`. Files that have not changed since the last time are left alone.
"""

import json
import math
import os
import shutil
import struct
import sys
import xml.etree.ElementTree as ET

import make_ground

LAT0, LON0 = 41.64925280, -8.43605065  # the library, as in src/osm.h
KX, KY = 83300.4, 111070.6
REACH = float(sys.argv[3]) + 90  # metres
TEXTURE = 256 if REACH < 500 else 512
PEOPLE = (1, 2, 4, 5, 6, 8, 12, 15, 17, 18, 22, 23)  # those of tools/make_people.py who walk about there, FIGURES in src/people.h


def far(lon, lat):
    return math.hypot((lon - LON0) * KX, (lat - LAT0) * KY)


def near_ring(ring, reach):
    """Does an outline come near the centre, or go round it?"""
    p = [((x - LON0) * KX, (y - LAT0) * KY) for x, y in ring]
    if any(math.hypot(*q) < reach for q in p):
        return True
    inside = False
    for (ax, ay), (bx, by) in zip(p, p[1:] + p[:1]):
        dx, dy = bx - ax, by - ay
        length = dx * dx + dy * dy or 1e-9
        t = max(0.0, min(1.0, -(ax * dx + ay * dy) / length))
        if math.hypot(ax + dx * t, ay + dy * t) < reach:
            return True
        if (ay > 0) != (by > 0) and ax - ay * dx / dy > 0:
            inside = not inside
    return inside


def osm(old, new):
    tree = ET.parse(old)
    root = tree.getroot()
    place = {n.get("id"): (float(n.get("lon")), float(n.get("lat"))) for n in root.iter("node")}
    kept = set()
    ways = [w for w in root.findall("way")
            if near_ring([place[r.get("ref")] for r in w.findall("nd") if r.get("ref") in place], REACH)]
    ids = {w.get("id") for w in ways}
    relations = [r for r in root.findall("relation") if any(m.get("ref") in ids for m in r.findall("member"))]
    for r in relations:  # keep them whole
        for m in r.findall("member"):
            if m.get("type") == "way" and m.get("ref") not in ids:
                ids.add(m.get("ref"))
                ways += [w for w in root.findall("way") if w.get("id") == m.get("ref")]
    for w in ways:
        kept |= {r.get("ref") for r in w.findall("nd")}
    for n in root.findall("node"):
        if n.get("id") not in kept and not (n.find("tag") is not None and far(*place[n.get("id")]) < REACH):
            root.remove(n)
    alive = {id(w) for w in ways} | {id(r) for r in relations}
    for kind in ("way", "relation"):
        for e in root.findall(kind):
            if id(e) not in alive:
                root.remove(e)
    tree.write(new, encoding="utf-8", xml_declaration=True)


def rings(geometry):
    c, kind = geometry["coordinates"], geometry["type"]
    if kind == "Point":
        return [[c]]
    if kind == "LineString":
        return [c]
    if kind == "Polygon":
        return c[:1]
    if kind == "MultiPolygon":
        return [p[0] for p in c]
    return c


def geojson(old, new):
    with open(old, encoding="utf-8") as f:
        d = json.load(f)
    d["features"] = [f for f in d["features"] if any(near_ring([q[:2] for q in r], REACH) for r in rings(f["geometry"]))]
    with open(new, "w", encoding="utf-8") as f:
        json.dump(d, f, ensure_ascii=False, separators=(",", ":"))


def heights(old, new):
    with open(old, encoding="utf-8") as f:
        rows = f.read().splitlines()
    keep = [r for k, r in enumerate(rows) if not k or far(*map(float, r.split(",")[:2])) < REACH + 200]
    with open(new, "w", encoding="utf-8") as f:
        f.write("\n".join(keep) + "\n")


def ground(old, new):
    """The heights reach a little farther than the model: its square corners, and the land beyond has to meet them."""
    with open(old, "rb") as f:
        grids, shift = make_ground.unpack(f.read())
    reach, kept = REACH + 170, []
    for cell, radius, hole, unit, z in grids:
        radius = min(radius, reach)
        if radius > hole + 50:
            kept.append((cell, radius, hole, unit, {p: z[p] for p in make_ground.inside(cell, radius, hole)}))
    with open(new, "wb") as f:
        f.write(make_ground.pack(kept, shift))


def gaps(old, new):
    """Paving up to the walls, written by tools/gaps.py: pieces of so many points."""
    with open(old, "rb") as f:
        d = f.read()
    at, kept = 4, [d[:4]]
    while at < len(d):
        n, x, y = struct.unpack_from("<2xHii", d, at)
        end = at + 12 + 4 * (n - 1)
        if math.hypot(x, y) / 100 < REACH + 60:
            kept.append(d[at:end])
        at = end
    with open(new, "wb") as f:
        f.write(b"".join(kept))


def people(old, new):
    """Half of the people. The file is written by tools/make_people.py: how many of what there is, the movements, the figures."""
    with open(old, "rb") as f:
        d = f.read()
    count, moves, bones, recorded = struct.unpack_from("<4I", d, 4)
    at = 20 + bones
    for _ in range(moves):
        at += 16 + struct.unpack_from("<H", d, at + 2)[0] * (6 + 8 * recorded)
    head, own = struct.pack("<4s4I", d[:4], len(PEOPLE), moves, bones, recorded) + d[20:at], []
    for _ in range(count):
        start = at
        at += 28 + 12 * bones + 16 * recorded
        for _ in range(3):
            corners, triangles, _ = struct.unpack_from("<3I", d, at)
            at += 12 + 22 * corners + 6 * triangles
        own.append(d[start:at])
    if at != len(d):
        sys.exit(f"{old} is not what tools/make_people.py writes")
    with open(new, "wb") as f:
        f.write(head + b"".join(own[k] for k in PEOPLE))


def measured(old, new):
    """The measured corners, widths and roofs of data/photo.txt, as far as that part of the map is kept"""
    root = ET.parse(os.path.join(os.path.dirname(old), "vila_verde.osm")).getroot()
    near = {n.get("id") for n in root.iter("node") if far(float(n.get("lon")), float(n.get("lat"))) < REACH + 200}
    near_ways = {w.get("id") for w in root.iter("way") if any(r.get("ref") in near for r in w.findall("nd"))}
    with open(old, encoding="utf-8") as f:
        lines = [line for line in f if line.split()[1] in (near if line[0] == "n" else near_ways)]
    with open(new, "w", encoding="utf-8") as f:
        f.writelines(lines)


def seen_ground(old, new):
    """What the aerial photo shows on the ground, a cell of a metre each: nothing beyond the circle"""
    from PIL import Image, ImageDraw
    im = Image.open(old)
    disc = Image.new("L", im.size, 0)
    c, r = im.width / 2, REACH
    ImageDraw.Draw(disc).ellipse((c - r, c - r, c + r, c + r), fill=255)
    Image.composite(im, Image.new("L", im.size, 0), disc).save(new, optimize=True)


def texture(old, new):
    from PIL import Image
    im = Image.open(old)
    name = os.path.basename(old)  # sizes as in Quality::of and Renderer::init
    edge = min(TEXTURE, 384 if name.startswith("folk_") else 256 if name.startswith("leaf_") and name.endswith("_n.jpg") else 512)
    if name.startswith("driver_"):  # one's own hands, right before one's eyes
        edge = 640 if TEXTURE < 512 else 1280
    if max(im.size) > edge:
        im = im.resize((im.width * edge // max(im.size), im.height * edge // max(im.size)), Image.LANCZOS)
        im.save(new, quality=84, subsampling=0 if old.endswith(("_n.jpg", "_h.jpg")) else 2)
    else:
        shutil.copy(old, new)


def main():
    source, target = sys.argv[1], sys.argv[2]
    for folder, _, files in os.walk(source):
        to = os.path.join(target, os.path.relpath(folder, source))
        os.makedirs(to, exist_ok=True)
        for name in files:
            old, new = os.path.join(folder, name), os.path.join(to, name)
            if name.startswith("folk_"):  # the picture of a person: they get other numbers, and have no relief
                who, what = name[5:-4].split("_")
                if int(who) not in PEOPLE or what == "n":
                    continue
                new = os.path.join(to, f"folk_{PEOPLE.index(int(who))}_{what}.jpg")
            newest = max(os.path.getmtime(old), os.path.getmtime(__file__))
            if os.path.exists(new) and os.path.getmtime(new) >= newest:
                continue
            if name.endswith(".osm"):
                osm(old, new)
            elif name.endswith(".geojson"):
                geojson(old, new)
            elif name == "heights.csv":
                heights(old, new)
            elif name == "ground.bin":
                ground(old, new)
            elif name == "gaps.bin":
                gaps(old, new)
            elif name == "photo.txt":
                measured(old, new)
            elif name == "ground_near.png":
                seen_ground(old, new)
            elif name == "ground_wide.png" and REACH < 1000:  # the near one reaches as far
                continue
            elif name == "people.bin":
                people(old, new)
            elif name.endswith(".jpg"):
                texture(old, new)
            else:
                shutil.copy(old, new)


if __name__ == "__main__":
    main()
