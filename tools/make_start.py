#!/usr/bin/env python3
"""Designs the needlework of the start screen and writes data/start.txt: every stitch of the handkerchiefs, in the order of sewing.

    pip install numpy scipy opencv-python-headless scikit-image shapely pillow fonttools brotli
    npm pack @fontsource/playwrite-pt && tar xzf fontsource-playwrite-pt-*.tgz
    python3 tools/make_start.py package/files/playwrite-pt-latin-200-normal.woff2

The large handkerchief is a map: the streets within about 900 m of the library, from data/vila_verde.osm, sewn as stems with leaves.
A heart marks the library, a flower most of the places of data/stories.json. On the two small ones a bird carries a letter for each
language. They follow the lovers' handkerchiefs of Vila Verde, but the drawings and the verse were made for this model. The words are
in the handwriting that Portuguese schools teach, Playwrite Portugal by TypeTogether: each stroke is followed along its middle.

The page (web/index.html) and the program (src/needle.cpp) lay the same threads themselves, for screens of any size.

data/start.txt is base64. In it, with numbers of 7 bits a byte, the lowest first, and z for a number that may be negative (its
lowest bit is the sign): how many colours, three bytes for each; how many kinds of stitch, for each its width in tenths, its
colour and its thread (0 floss, 1 twisted, 2 crochet yarn); how many pieces. A piece: width, height, how many stitches; then for
each stitch z the step of its start from the start before, x and y, in sixths of a dot; z its length in x and y; z the step of its
kind. Then the pencil lines under the streets: how many; for each 1 if it is a main street, how many points, z steps. At last 65
places of the needle, z steps. Places are counted from the middle of a piece."""

import base64
import heapq
import json
import math
import random
import re
import sys
import tempfile
from pathlib import Path

import cv2
import numpy as np
from fontTools.ttLib import TTFont
from PIL import Image, ImageDraw, ImageFont
from scipy import ndimage
from shapely import affinity
from shapely.geometry import LineString, Point, Polygon, box
from skimage.morphology import skeletonize

ROOT = Path(__file__).resolve().parent.parent
LON, LAT, KX, KY = -8.43605065, 41.6492528, 83300.4, 111070.6  # the library, and metres to a degree there
RED, DARKRED, ORANGE, GOLD, YELLOW, PINK, ROSE = (214, 30, 44), (158, 18, 38), (240, 98, 32), (246, 160, 28), (250, 200, 44), (232, 78, 140), (246, 156, 186)
SKY, BLUE, LIME, GREEN, OLIVE, DARKGREEN, TEAL = (46, 176, 226), (30, 106, 196), (146, 196, 60), (66, 160, 58), (112, 170, 52), (22, 108, 66), (20, 140, 140)
PURPLE, PLUM, VIOLET, WHITE, BLACK = (146, 44, 132), (116, 40, 130), (168, 62, 150), (252, 250, 244), (30, 28, 34)
FLOSS, TWIST, YARN = 0, 1, 2
UP = -math.pi / 2


def resample(points, step):
    """the same line with a point every `step` dots"""
    points = [tuple(map(float, p)) for p in points]
    out, rest = [points[0]], 0.0
    for a, b in zip(points, points[1:]):
        long = math.dist(a, b)
        if long == 0:
            continue
        t = step - rest
        while t <= long:
            out.append((a[0] + (b[0] - a[0]) * t / long, a[1] + (b[1] - a[1]) * t / long))
            t += step
        rest = long - (t - step)
    if math.dist(out[-1], points[-1]) > 0.3:
        out.append(points[-1])
    return out


def bow(p0, p1, p2, p3, n=30):
    """a Bezier curve"""
    return [tuple((1 - t) ** 3 * a + 3 * (1 - t) ** 2 * t * b + 3 * (1 - t) * t * t * c + t**3 * d for a, b, c, d in zip(p0, p1, p2, p3))
            for t in np.linspace(0, 1, n)]


def smooth(points, n=8):
    """a soft curve through the points"""
    q, out = [points[0], *points, points[-1]], []
    for a, b, c, d in zip(q, q[1:], q[2:], q[3:]):
        for t in np.linspace(0, 1, n, endpoint=False):
            out.append(tuple(0.5 * (2 * b[k] + (c[k] - a[k]) * t + (2 * a[k] - 5 * b[k] + 4 * c[k] - d[k]) * t * t
                                    + (3 * b[k] - a[k] - 3 * c[k] + d[k]) * t**3) for k in (0, 1)))
    return [*out, tuple(points[-1])]


def heart_line(x, y, h, tilt=0.0):
    out = []
    for a in np.linspace(0, 2 * math.pi, 121):
        u = 16 * math.sin(a) ** 3 / 33 * h * 1.02
        v = (2.2 - 13 * math.cos(a) + 5 * math.cos(2 * a) + 2 * math.cos(3 * a) + math.cos(4 * a)) / 30 * h
        out.append((x + u * math.cos(tilt) - v * math.sin(tilt), y + u * math.sin(tilt) + v * math.cos(tilt)))
    return out


def leaf_line(t, long, wide):
    return long * t, wide * 0.5 * math.sin(math.pi * t**0.86) ** 0.9 if 0 < t < 1 else 0.0


class Piece:
    """A handkerchief or a word: its stitches, each with the time at which it is sewn."""

    def __init__(self, wide, high, seed):
        self.wide, self.high, self.random, self.stitches, self.time = wide, high, random.Random(seed), [], 0.0

    def stitch(self, a, b, w, colour, thread=FLOSS):
        self.stitches.append((a[0], a[1], b[0], b[1], w, colour, thread, self.time))

    # ---- lines
    def stem(self, line, colour, w=3.2, long=None, tilt=17, thread=TWIST):
        """Stem stitch: each one a little across the line and beside the one before, so that it looks like a cord."""
        p = resample(line, 1.0)
        long = long or w * 3
        t = math.radians(tilt)
        for i in range(0, max(1, len(p) - 1), max(1, round(long * 0.52))):
            a, b = p[i], p[min(i + max(2, int(long * 0.6)), len(p) - 1)]
            if math.dist(a, b) < 0.2:
                continue
            turn = math.atan2(b[1] - a[1], b[0] - a[0]) + t
            h = long * 0.25 * self.random.uniform(0.94, 1.06)
            u, v = math.cos(turn) * h, math.sin(turn) * h
            self.stitch((a[0] - u, a[1] - v), (a[0] + u, a[1] + v), w, colour, thread)

    def chain(self, line, colour, w=2.4):
        """Chain stitch: loops that hold one another."""
        wide, link = w * 1.55, w * 2.9
        p, i = resample(line, 1.0), 0.0
        while i < len(p) - 2:
            a, b = p[int(i)], p[min(len(p) - 1, int(i + link))]
            d = math.dist(a, b)
            if d < link * 0.4:
                break
            dx, dy = (b[0] - a[0]) / d, (b[1] - a[1]) / d
            for side in (-0.5, 0.5):
                m = a[0] + dx * d * 0.5 - dy * wide * side, a[1] + dy * d * 0.5 + dx * wide * side
                self.stitch(a, m, w, colour, TWIST)
                self.stitch(m, b, w, colour, TWIST)
            i += link * 0.8

    def back(self, line, colour, w=2.6, long=8.0):
        """Back stitch: one behind the other."""
        p, i = resample(line, 1.0), 0
        while i < len(p) - 2:
            a, b = p[i], p[min(len(p) - 1, int(i + long))]
            if math.dist(a, b) > long * 0.35:
                self.stitch(a, b, w, colour, TWIST)
            i += int(long + 0.5 + w * 0.2)

    # ---- areas
    def satin(self, area, turn, colour, w=2.4):
        """Satin stitch: long threads side by side, from edge to edge."""
        area = area if isinstance(area, Polygon) else Polygon(area)
        area = area if area.is_valid else area.buffer(0)
        if area.is_empty:
            return
        flat = affinity.rotate(area, -math.degrees(turn), origin=(0, 0))
        x0, y0, x1, y1 = flat.bounds
        c, s, y, any_ = math.cos(turn), math.sin(turn), y0 + w * 0.45, self.random.uniform
        while y < y1:
            g = flat.intersection(LineString([(x0 - 1, y), (x1 + 1, y)]))
            for part in [g] if g.geom_type == "LineString" else getattr(g, "geoms", []):
                if part.geom_type != "LineString" or part.length < w * 0.35:
                    continue
                a, b = sorted((part.coords[0][0], part.coords[-1][0]))
                a, b = a + any_(-0.5, 0.5) + w * 0.35, b + any_(-0.5, 0.5) - w * 0.35
                if b - a < 0.4:
                    a, b = (a + b) / 2 - 0.2, (a + b) / 2 + 0.2
                u, v = (a * c - y * s, a * s + y * c), (b * c - y * s, b * s + y * c)
                if b - a > 46:  # a very long thread is laid in two
                    f = any_(0.38, 0.62)
                    m = u[0] + (v[0] - u[0]) * f, u[1] + (v[1] - u[1]) * f
                    self.stitch(u, m, w, colour)
                    self.stitch(m, v, w, colour)
                else:
                    self.stitch(u, v, w, colour)
            y += w * 0.78

    def cross(self, area, colour, size=6.0, w=1.8, other=None):
        """Cross stitch, in one colour or two."""
        area = (area if isinstance(area, Polygon) else Polygon(area)).buffer(0)
        x0, y0, x1, y1 = area.bounds
        for j in range(math.ceil((y1 - y0) / size)):
            for i in range(math.ceil((x1 - x0) / size)):
                x, y, e = x0 + i * size, y0 + j * size, 0.5
                if area.contains(Point(x + size / 2, y + size / 2)):
                    k = other if other and (i + j) % 2 else colour
                    self.stitch((x + e, y + e), (x + size - e, y + size - e), w, k, TWIST)
                    self.stitch((x + size - e, y + e), (x + e, y + size - e), w, k, TWIST)

    def knot(self, x, y, r, colour, w=None):
        """A small knob of thread wound round itself."""
        w = w or r * 0.75
        n, start = max(5, int(r * 2.2)), self.random.uniform(0, 6.28)
        for i in range(n):
            a = start + 2 * math.pi * i / n
            u, v, f, g = math.cos(a) * r * 0.62, math.sin(a) * r * 0.62, math.sin(a) * r * 0.36, math.cos(a) * r * 0.36
            self.stitch((x + u - f, y + v + g), (x + u + f, y + v - g), w, colour, TWIST)
        self.stitch((x - r * 0.3, y - r * 0.15), (x + r * 0.3, y + r * 0.15), w, colour, TWIST)

    # ---- small things
    def leaf(self, x, y, turn, long, wide, colour, other=None, w=2.2):
        def at(u, v):
            return x + u * math.cos(turn) - v * math.sin(turn), y + u * math.sin(turn) + v * math.cos(turn)

        edge = [leaf_line(t, long, wide) for t in np.linspace(0, 1, 17)]
        self.satin([at(u, v) for u, v in edge] + [at(long, 0), at(0, 0)], turn + math.radians(32), colour, w)
        self.satin([at(u, -v) for u, v in reversed(edge)] + [at(0, 0), at(long, 0)], turn - math.radians(32), other or colour, w)

    def flower(self, x, y, r, colour, middle, w=2.3):
        start, core = self.random.uniform(0, 6.28), 0.24
        for i in range(5):
            a, half = start + 2 * math.pi * i / 5, []
            for t in np.linspace(0, 1, 13):
                half.append((r * core * 0.9 + r * (1 - core * 0.9) * t, r * 0.34 * math.sin(math.pi * min(1, t**0.85)) ** 0.8 if 0 < t < 1 else 0))
            c, s = math.cos(a), math.sin(a)
            self.satin([(x + u * c - v * s, y + u * s + v * c) for u, v in half + [(u, -v) for u, v in half[::-1]]], a, colour, w)
        self.knot(x, y, r * core, middle, w * 1.05)

    def daisy(self, x, y, r, colour, middle, n=7, w=2.6):
        for i in range(n):
            a = 2 * math.pi * i / n
            for d in (-0.16, 0.16, 0):
                self.stitch((x + math.cos(a + d * 0.5) * r * 0.36, y + math.sin(a + d * 0.5) * r * 0.36),
                            (x + math.cos(a + d) * r * 0.93, y + math.sin(a + d) * r * 0.93), w * 1.15, colour)
        self.knot(x, y, r * 0.27, middle, w)

    def pansy(self, x, y, r, colour, middle, w=2.3):
        for i in range(5):
            a = UP + 2 * math.pi * i / 5
            self.satin(Point(x + math.cos(a) * r * 0.56, y + math.sin(a) * r * 0.56).buffer(r * 0.4), a, colour, w)
        self.knot(x, y, r * 0.27, middle, w)

    def curl(self, x, y, turn, r, colour, w=2.4, side=1):
        line = []
        for t in np.linspace(0, 1, 60):
            a, q = t * 1.35 * 2 * math.pi, r * (1 - t) ** 0.75
            u, v = q * math.sin(a), (r - q * math.cos(a)) * side
            line.append((x + u * math.cos(turn) - v * math.sin(turn), y + u * math.sin(turn) + v * math.cos(turn)))
        self.stem(line, colour, w)

    def small_heart(self, x, y, h, colour, rim, tilt=0.0):
        line = heart_line(x, y, h, tilt)
        self.satin(Polygon(line).buffer(-1), tilt + 1.2, colour, 2.2)
        self.stem(line, rim, 2.4)

    def key(self, x, y, k, colour, turn):
        def at(u, v):
            return x + k * (u * math.cos(turn) - v * math.sin(turn)), y + k * (u * math.sin(turn) + v * math.cos(turn))

        for r in (13, 8.2):
            self.stem([at(-26 + r * math.cos(t), r * math.sin(t)) for t in np.linspace(0, 6.4, 40)], colour, 3.0)
        for v in (-2.2, 2.2):
            self.stem([at(-13, v), at(40, v)], colour, 3.0)
        for u in (27, 36):
            self.stitch(at(u, 3), at(u, 15), 4.0, colour, TWIST)

    def grapes(self, x, y, k):
        def at(u, v):
            return x + k * u, y + k * v

        self.stem([at(*p) for p in bow((-74, -34), (-40, -52), (0, -50), (26, -26))], DARKGREEN, 3.4)
        self.stem([at(*p) for p in bow((-2, -46), (0, -34), (-1, -24), (0, -14), 12)], DARKGREEN, 2.8)
        for u, v, a in ((-40, -52, -1.9), (28, -28, 0.35)):  # leaves with five points
            for d, part in ((-1.15, 0.62), (-0.58, 0.86), (0, 1.0), (0.58, 0.86), (1.15, 0.62)):
                self.leaf(*at(u, v), a + d, 30 * part * k, 12 * k, LIME if d else GREEN, GREEN, 1.9)
        n = 0
        for many, v in ((4, -6), (5, 7), (4, 20), (3, 33), (2, 46), (1, 58)):
            for i in range(many):
                n += 1
                self.knot(*at((i - (many - 1) / 2) * 13.5, v), 7 * k, (PURPLE, PLUM, VIOLET)[n % 3], 4.6 * k)
        self.stem([at(*p) for p in smooth([(-74, -34), (-84, -26), (-92, -34), (-84, -42), (-76, -34), (-84, -20)])], LIME, 2.2)

    def sprig(self, x, y, turn, k, petal, middle, berry, side=1):
        """A small branch with leaves, a flower at its end and a berry."""
        def at(u, v):
            v *= side
            return x + k * (u * math.cos(turn) - v * math.sin(turn)), y + k * (u * math.sin(turn) + v * math.cos(turn))

        self.stem([at(*p) for p in bow((0, 0), (34, -16), (70, -12), (112, -34), 40)], DARKGREEN, 3.0)
        for u, v, du, dv, colour in ((26, -10, 8, -13, LIME), (44, -13, 11, 11, GREEN), (68, -15, 6, -14, GREEN), (86, -20, 13, 8, LIME)):
            a, b = at(u, v), at(u + du, v + dv)
            self.leaf(*a, math.atan2(b[1] - a[1], b[0] - a[0]), 27 * k, 12 * k, colour, GREEN if colour == LIME else LIME, 2.0)
        self.flower(*at(120, -38), 24 * k, petal, middle)
        self.stem([at(*p) for p in bow((58, -14), (66, -2), (76, 10), (92, 14), 16)], LIME, 2.4)
        self.knot(*at(96, 15), 5.4 * k, berry)

    def bird(self, x, y, k, face, colours, tilt=0.0):
        """A bird that brings a letter. It looks to the right if `face` is 1, to the left if -1."""
        rim, one, two, three, loop, tail1, tail2, beak = colours
        fine = max(0.8, k)

        def at(u, v):
            return x + face * k * (u * math.cos(tilt) - v * math.sin(tilt)), y + k * (u * math.sin(tilt) + v * math.cos(tilt))

        def line(points):
            return [at(*p) for p in points]

        def way(u, v):
            p, q = at(0, 0), at(u, v)
            return math.atan2(q[1] - p[1], q[0] - p[0])

        def wing(front, rear, tip, lift, drop, waves, rows):
            """rows of feathers from the front edge to the rear one; each row ends in waves, with small loops where two meet"""
            lead = bow(front, (front[0] + lift[0], front[1] + lift[1]), (tip[0] + lift[2], tip[1] + lift[3]), tip, 60)
            trail = bow(rear, (rear[0] + drop[0], rear[1] + drop[1]), (tip[0] + drop[2], tip[1] + drop[3]), tip, 60)

            def there(t, m):
                a, b = lead[round(t * 59)], trail[round(t * 59)]
                return a[0] + (b[0] - a[0]) * m, a[1] + (b[1] - a[1]) * m

            steps, before, last, edges = np.linspace(0, 1, 121), lead_line(there), 0.0, []
            for i, (m, colour) in enumerate(rows):
                high, shift = 0.15 if i == len(rows) - 1 else 0.115, i % 2 / 2
                edge = [there(t, m + high * abs(math.sin(math.pi * (waves * t + shift))) * (1 - 0.55 * t)) for t in steps]
                a, b = at(*there(0.45, last)), at(*there(0.45, m))
                self.satin(Polygon(line(before) + line(edge[::-1])).buffer(0), math.atan2(b[1] - a[1], b[0] - a[0]) + 0.25 * face, colour, 2.3 * fine)
                edges.append(edge)
                before, last = edge, m
            for i, edge in enumerate(edges[:-1]):
                for j in range(3, len(edge) - 16, 6):
                    r = there(steps[j + 1], min(1, rows[i][0] + 0.2))
                    for p in (edge[j], edge[j + 3]):
                        self.stitch(at(*p), at(p[0] * 0.45 + r[0] * 0.55, p[1] * 0.45 + r[1] * 0.55), 1.9 * fine, loop, TWIST)
            self.stem(line(lead), rim, 2.7 * max(0.85, k))
            self.stem(line(edges[-1]), rim, 2.5 * max(0.85, k))

        def lead_line(there):
            return [there(t, 0.0) for t in np.linspace(0, 1, 121)]

        w = max(0.85, k)
        wing((92, -36), (34, -16), (128, -188), (40, -40, 30, 46), (-16, -66, -58, 6), 5, [(0.24, three), (0.5, one), (0.76, two), (1.0, three)])
        tail = [(-34, 8), (-96, 16), (-190, 26), (-166, 46), (-196, 62), (-164, 78), (-184, 102), (-92, 66), (-32, 40)]
        self.cross(Polygon(line(tail)).buffer(-1.5), tail1, 6.4 * fine, 2.1 * fine, tail2)
        self.stem(line([*tail, tail[0]]), rim, 2.8 * w)
        body = smooth([(150, -30), (122, -48), (92, -40), (52, -18), (4, 0), (-36, 8), (-34, 40), (10, 58), (66, 54), (114, 28), (146, -2)], 10)
        self.satin(line([(148, -29), (174, -14), (147, -3)]), way(1, 0.1), beak, 2.2 * fine)
        self.stem(line(body[2:]), rim, 3.0 * w)
        for u, v, colour in ((70, 14, one), (80, 6, two), (58, 24, three), (90, -3, one)):
            self.stem(line(bow((u + 18, v - 6), (u + 14, v + 6), (u + 2, v + 14), (u - 14, v + 16), 12)), colour, 2.6 * w)
        self.satin(line([(112 + 9 * math.cos(t), 6 * math.sin(t) - 6) for t in np.linspace(0, 6.28, 20)]), way(1, 0), ROSE, 2.0 * fine)
        self.knot(*at(124, -24), 6.0 * k, GOLD)
        self.knot(*at(124, -24), 2.6 * k, BLACK, 1.9 * k)
        wing((66, -22), (-22, 4), (-64, -200), (30, -66, 86, 2), (-54, -20, -66, 66), 7,
             [(0.17, one), (0.36, two), (0.56, three), (0.78, two), (1.0, one)])

        def letter(u, v, a=0.16):
            return 214 + u * math.cos(a) - v * math.sin(a), 14 + u * math.sin(a) + v * math.cos(a)

        corners = [letter(-42, -28), letter(42, -28), letter(42, 28), letter(-42, 28)]
        self.back(line([*corners, corners[0]]), rim, 2.8 * w, 9 * k)
        self.back(line([corners[0], letter(0, 6), corners[1]]), rim, 2.4 * w, 8 * k)
        self.satin(line([letter(u, v) for u, v in heart_line(0, 3, 27)]), way(0, 1), RED, 2.1 * fine)
        self.stem(line([(170, -13), letter(-39, -23)]), rim, 2.4 * k)

    # ---- edge, hem, words
    def edge(self, colour, step=25.0, r=13.5):
        """An edge of crochet, held by blanket stitches."""
        w, h, any_ = self.wide / 2, self.high / 2, self.random.uniform
        for (ax, ay), (bx, by), (ox, oy) in (((-w, -h), (w, -h), (0, -1)), ((w, -h), (w, h), (1, 0)), ((w, h), (-w, h), (0, 1)), ((-w, h), (-w, -h), (-1, 0))):
            long = math.dist((ax, ay), (bx, by))
            n, ux, uy = max(1, round(long / step)), (bx - ax) / long, (by - ay) / long
            for i in range(n):
                m = (i + 0.5) * long / n + any_(-1.2, 1.2)
                x, y, deep = ax + ux * m, ay + uy * m, 11 + any_(-1, 2)
                self.stitch((x - ox, y - oy), (x - ox * deep, y - oy * deep), 3.3, colour, TWIST)
            for i in range(n):
                m = (i + 0.5) * long / n
                x, y, tips = ax + ux * m, ay + uy * m, []
                for a in (-78, -47, -16, 16, 47, 78):
                    f, g, k = math.sin(math.radians(a)), math.cos(math.radians(a)), r * (1 if abs(a) < 60 else 0.9)
                    tips.append((x + (ux * f + ox * g) * k, y + (uy * f + oy * g) * k))
                    self.stitch((x + ux * f * 2, y + uy * f * 2), tips[-1], 5.0, colour, YARN)
                for a, b in zip(tips, tips[1:]):
                    self.stitch(a, b, 4.2, colour, YARN)
            self.stem([(ax, ay), (bx, by)], colour, 4.6, thread=YARN)

    def hem(self, colour, inset, high=5.5, step=17.0, w=2.7):
        """Lines of zigzag that cross at the corners."""
        a, b, g = self.wide / 2, self.high / 2, 6

        def zigzag(p, q):
            long = math.dist(p, q)
            n, ux, uy = max(2, round(long / step * 2)), (q[0] - p[0]) / long, (q[1] - p[1]) / long
            line = [(p[0] + ux * long * i / n - uy * high * (i % 2 * 2 - 1), p[1] + uy * long * i / n + ux * high * (i % 2 * 2 - 1)) for i in range(n + 1)]
            for u, v in zip(line, line[1:]):
                self.stitch(u, v, w, colour, TWIST)

        for s in (-1, 1):
            zigzag((g - a, s * (b - inset)), (a - g, s * (b - inset)))
            zigzag((s * (a - inset), g - b), (s * (a - inset), b - g))

    def words(self, words, x, y, size, w):
        """words: (word, colour); x, y: the middle of the line they stand on"""
        lines = [(*strokes(word, size), colour) for word, colour in words]
        u = x - (sum(wide for _, wide, _ in lines) + size * 0.42 * (len(lines) - 1)) / 2
        for parts, wide, colour in lines:
            for part in parts:
                if len(part) == 1:
                    self.knot(u + part[0][0], y + part[0][1], w, colour)
                else:
                    self.stem([(u + a, y + b) for a, b in part], colour, w, w * 2.25 if size > 40 else 7, 13)
            u += wide + size * 0.42


def strokes(text, size, big=6):
    """The middle of every stroke of a word, as lines in dots from its base line, and the width of the word."""
    font = ImageFont.truetype(FONT, int(size * big))
    right, pad = font.getbbox(text)[2], 20
    base = int(size * big * 1.55)
    sheet = Image.new("L", (right + 2 * pad + int(size * big * 0.4), int(size * big * 2.4)), 0)
    ImageDraw.Draw(sheet).text((pad, base), text, fill=255, font=font, anchor="ls")
    full = np.asarray(sheet) > 127
    thin = skeletonize(full)
    beside = ndimage.convolve(thin.astype(int), np.ones((3, 3), int), mode="constant") - 1
    thick, todo, paths = ndimage.distance_transform_edt(full), thin.copy(), []

    def follow(p):
        path = [p]
        todo[p] = False
        while True:
            y, x = path[-1]
            near = [(y + a, x + b) for a, b in ((-1, 0), (0, 1), (1, 0), (0, -1), (-1, 1), (1, 1), (1, -1), (-1, -1)) if todo[y + a, x + b]]
            if not near:
                return path
            if len(path) > 6 and len(near) > 1:  # straight on where lines cross
                dy, dx = y - path[-7][0], x - path[-7][1]
                near.sort(key=lambda q: -((q[0] - y) * dy + (q[1] - x) * dx) / math.hypot(q[0] - y, q[1] - x))
            path.append(near[0])
            todo[near[0]] = False

    for p in sorted(zip(*np.nonzero(thin & (beside == 1))), key=lambda q: q[1]):
        if todo[p]:
            paths.append(follow(p))
    while todo.any():
        ys, xs = np.nonzero(todo)
        paths.append(follow((ys[xs.argmin()], xs[xs.argmin()])))
    lines = []
    for p in paths:
        if len(p) < size * big * 0.035:
            alone = not any(math.dist(p[0], r) < size * big * 0.12 for q in paths if q is not p for r in q[::4])
            if (thick[p[0]] > size * big * 0.03 or len(p) < 3) and beside[p[0]] <= 2 and alone:  # the dot of an i
                lines.append([((p[0][1] - pad) / big, (p[0][0] - base) / big)])
            continue
        a, k = np.array(p, float), max(3, int(size * big * 0.03))
        even = np.stack([ndimage.uniform_filter1d(a[:, i], k, mode="nearest") for i in (0, 1)], 1)
        even[0], even[-1] = a[0], a[-1]
        lines.append([((x - pad) / big, (y - base) / big) for y, x in [*even[::big], even[-1]]])
    return lines, right / big


# -------------------------------------------------------------------------------------------------------------- the town
def streets(reach=1000):
    """The streets round the library as single soft lines: both sides of a wide road and small roundabouts become one. A list of
    (main street or not, points east and north in metres, how far each point is from the library along the streets), the ends of
    the streets that lead nowhere, and the brook."""
    text = (ROOT / "data/vila_verde.osm").read_text(encoding="utf-8")
    nodes = {m[1]: ((float(m[3]) - LON) * KX, (float(m[2]) - LAT) * KY)
             for m in re.finditer(r'<node id="(-?\d+)"[^>]*?lat="([-\d.]+)" lon="([-\d.]+)"', text)}
    ways, water = [], []
    for m in re.finditer(r"<way [^>]*>(.*?)</way>", text, re.S):
        tag = dict(re.findall(r'k="([^"]+)" v="([^"]*)"', m[1]))
        line = [nodes[i] for i in re.findall(r'nd ref="(-?\d+)"', m[1]) if i in nodes]
        kind = tag.get("highway", "").removesuffix("_link")
        if len(line) > 1 and kind in ("trunk", "primary", "secondary", "tertiary"):
            ways.append((0, line))
        elif len(line) > 1 and kind in ("residential", "living_street"):
            ways.append((1, line))
        elif len(line) > 1 and tag.get("waterway") in ("stream", "river") and "Pedome" in tag.get("name", ""):
            water.append(line)
    n = 2 * reach
    roads, small = np.zeros((n, n), "u1"), np.ones((n, n), "u1")

    def on(line):
        return [np.array([(round((x + reach) * 16), round((reach - y) * 16)) for x, y in line], "i4").reshape(-1, 1, 2)]

    for _, line in ways:
        cv2.polylines(roads, on(line), False, 1, 9, cv2.LINE_8, 4)
    for kind, line in sorted(ways, key=lambda w: -w[0]):
        cv2.polylines(small, on(line), False, kind, 15, cv2.LINE_8, 4)
    holes, many = ndimage.label(roads == 0)
    size = ndimage.sum_labels(np.ones_like(roads), holes, np.arange(many + 1))
    roads[(size[holes] < 1500) & (roads == 0)] = 1
    thin = skeletonize(cv2.morphologyEx(roads, cv2.MORPH_CLOSE, cv2.getStructuringElement(cv2.MORPH_ELLIPSE, (13, 13))) > 0)
    beside = ndimage.convolve(thin.astype(int), np.ones((3, 3), int), mode="constant") - 1
    knot = thin & ((beside >= 3) | (beside == 1))
    name, count = ndimage.label(knot, np.ones((3, 3)))
    middle = ndimage.center_of_mass(knot, name, np.arange(1, count + 1))
    seen, around = np.zeros_like(thin), [(a, b) for a in (-1, 0, 1) for b in (-1, 0, 1) if a or b]
    around.sort(key=lambda d: abs(d[0]) + abs(d[1]))

    def steps(p):
        return [(p[0] + a, p[1] + b) for a, b in around if 0 <= p[0] + a < n and 0 <= p[1] + b < n and thin[p[0] + a, p[1] + b]]

    lines, use = [], {}
    for p in zip(*np.nonzero(knot)):
        for q in steps(p):
            if knot[q] or seen[q]:
                continue
            path = [p, q]
            seen[q] = True
            while not knot[path[-1]]:
                near = [r for r in steps(path[-1]) if r not in path[-3:]]
                near = [r for r in near if knot[r]] or [r for r in near if not seen[r]]
                if not near:
                    break
                path.append(near[0])
                seen[near[0]] = True
            a, b = name[path[0]], name[path[-1]]
            dots = [middle[a - 1], *path[4:-4:6], middle[b - 1] if b else path[-1]]
            line = [(x - reach + 0.5, reach - y - 0.5) for y, x in dots]
            blind = (beside[path[0]] == 1) + (beside[path[-1]] == 1)
            if len(path) <= 6 or blind and sum(map(math.dist, line, line[1:])) < 28:
                continue
            lines.append((int(np.bincount([small[r] for r in path]).argmax()), line, a, b))
            for k in (a, b):
                use[k] = use.get(k, 0) + 1
    # the way to every junction along the streets, from those beside the library
    links, far, queue = {}, {}, []
    for _, line, a, b in lines:
        long = sum(map(math.dist, line, line[1:]))
        links.setdefault(a, []).append((b, long))
        links.setdefault(b, []).append((a, long))
        for k, p in ((a, line[0]), (b, line[-1])):
            if math.hypot(*p) < 230:
                heapq.heappush(queue, (math.hypot(*p), k))
    while queue:
        d, k = heapq.heappop(queue)
        if d < far.get(k, 1e9):
            far[k] = d
            for other, long in links.get(k, []):
                heapq.heappush(queue, (d + long, other))
    out, ends = [], []
    for kind, line, a, b in lines:
        along = np.concatenate([[0], np.cumsum([math.dist(p, q) for p, q in zip(line, line[1:])])])
        guess = [math.hypot(*p) * 1.25 for p in line]
        out.append((kind, line, [min(far.get(a, 1e9) + s, far.get(b, 1e9) + along[-1] - s, 1e8 if a in far or b in far else g) for s, g in zip(along, guess)]))
        for k, p, q, d in ((a, line[0], line[1], out[-1][2][0]), (b, line[-1], line[-2], out[-1][2][-1])):
            if use[k] == 1 and max(abs(p[0]), abs(p[1])) < reach - 6:
                ends.append((p, math.atan2(p[1] - q[1], p[0] - q[0]), d))
    return out, ends, water


def town(piece):
    """The map in the middle of the large handkerchief."""
    lines, ends, water = streets()
    k, cy, any_ = 0.545, -14, random.Random(5)  # dots to a metre, and where the library lies
    region = box(-496, -494, 496, 384).buffer(-26).buffer(26)
    heart = heart_line(0, cy, 104)
    free = region.difference(Polygon(heart).buffer(5))
    busy = np.zeros((piece.high + 8, piece.wide + 8), "u1")

    def dot(p):
        return round(p[0] + piece.wide / 2), round(p[1] + piece.high / 2)

    def take(p, r):
        cv2.circle(busy, dot(p), int(r), 255, -1)

    def room(p, r):
        x, y, r = *dot(p), int(r)
        if not region.contains(Point(p).buffer(r * 0.7)):
            return False
        part, (yy, xx) = busy[max(0, y - r):y + r + 1, max(0, x - r):x + r + 1], np.mgrid[-r:r + 1, -r:r + 1]
        return part.shape == yy.shape and not part[yy**2 + xx**2 <= r * r].any()

    def parts(shape):
        return [g for g in ([shape] if shape.geom_type == "LineString" else getattr(shape, "geoms", [])) if g.geom_type == "LineString"]

    def away(p):  # in metres
        return math.hypot(p[0], p[1] - cy) / k

    sewn, tips, pencil = [], [], []
    for line in water:
        for part in parts(LineString([(e * k, cy - n * k) for e, n in line]).intersection(region)):
            if part.length > 60:
                soft = smooth(list(part.simplify(3).coords))
                sewn.append((2, soft, None))
                pencil.append((1, soft))
                cv2.polylines(busy, [np.array([dot(p) for p in soft], "i4")], False, 255, 9)
    for kind, line, far in lines:
        shape = LineString([(e * k, cy - n * k) for e, n in line])
        soft = LineString(smooth(list(shape.simplify(1.2).coords), 6)) if len(shape.coords) > 2 else shape
        for part in parts(soft.intersection(free)):
            dots = list(part.coords)
            if len(dots) < 2 or part.length < (45 if min(region.exterior.distance(Point(p)) for p in (dots[0], dots[-1])) < 1.5 else 7):
                continue  # a stump at the edge says nothing
            when = [far[int(np.argmin([math.dist(p, (e * k, cy - n * k)) for e, n in line]))] for p in dots]
            sewn.append((kind, dots, when))
            pencil.append((kind == 0, dots))
            cv2.polylines(busy, [np.array([dot(p) for p in dots], "i4")], False, 255, 7 if kind == 0 else 5)
            for e, o, d in ((dots[0], dots[min(3, len(dots) - 1)], when[0]), (dots[-1], dots[max(0, len(dots) - 4)], when[-1])):
                if region.exterior.distance(Point(e)) < 1.5:
                    tips.append((e, math.atan2(e[1] - o[1], e[0] - o[0]), d))
    for (e, n), a, d in ends:
        if free.contains(Point(e * k, cy - n * k)):
            tips.append(((e * k, cy - n * k), -a, d))
    take((0, cy), 64)

    # the brook under the streets, small streets under the main ones
    for kind, dots, when in sorted(sewn, key=lambda s: -s[0]):
        if kind == 2:
            p = resample(dots, 2)
            q = [((a[1] - b[1]) / max(0.1, math.dist(a, b)), (b[0] - a[0]) / max(0.1, math.dist(a, b))) for a, b in zip([p[0], *p[:-1]], [*p[1:], p[-1]])]
            for off, shift, colour in ((-2.6, 0, SKY), (3.0, 1.2, BLUE)):
                line = [(x + u * (off + 1.6 * math.sin(i * 0.16 + shift)), y + v * (off + 1.6 * math.sin(i * 0.16 + shift))) for i, ((x, y), (u, v)) in enumerate(zip(p, q))]
                first = len(piece.stitches)
                piece.chain(line, colour, 2.0) if colour == SKY else piece.stem(line, colour, 2.6)
                piece.stitches[first:] = [(*s[:7], max(0, away(s) - 60)) for s in piece.stitches[first:]]
            continue
        first, p = len(piece.stitches), dots[0]
        if kind == 0:
            piece.stem(dots, DARKGREEN, 5.4, 14, 20)
        else:
            piece.stem(dots, GREEN if (int(p[0] + 565) // 90 + int(p[1] + 551) // 90) % 3 else OLIVE, 3.1)
        for i in range(first, len(piece.stitches)):
            s = piece.stitches[i]
            piece.stitches[i] = (*s[:7], when[int(np.argmin([math.dist(s[:2], p) for p in dots]))] + (15 if kind == 0 else 0))

    # a flower for the places with a story
    pairs = [(RED, YELLOW), (ORANGE, RED), (SKY, RED), (YELLOW, ORANGE), (PINK, YELLOW), (BLUE, GOLD), (ROSE, RED), (PURPLE, YELLOW)]
    flowers = []
    for story in json.loads((ROOT / "data/stories.json").read_text(encoding="utf-8")):
        x, y = story["at"][0] * k, cy - story["at"][1] * k
        if math.hypot(x, y - cy) < 86 or not region.contains(Point(x, y).buffer(12)):
            continue
        best = None
        for a in np.linspace(0, 2 * math.pi, 24, endpoint=False):
            for d in (0, 8, 15, 22):
                p = x + math.cos(a) * d, y + math.sin(a) * d
                gap = min([math.dist(p, q) - 42 for q in flowers] + [99]) - 4
                if best is None or (gap if gap < 0 else -d * 0.4) > best[0]:
                    best = gap if gap < 0 else -d * 0.4, p
        if best[0] < -12:
            continue
        flowers.append(best[1])
        piece.time = away(best[1]) * 1.2 + 20
        piece.flower(*best[1], 24, *pairs[len(flowers) % len(pairs)])
        take(best[1], 26)

    # what grows at the ends of the streets
    any_.shuffle(tips)
    n = 0
    for p, a, d in tips:
        if any(math.dist(p, q) < 30 for q in flowers):
            continue
        pair, kind = pairs[n % len(pairs)], n % 7
        n += 1
        piece.time = d + 20

        def ahead(m):
            return p[0] + math.cos(a) * m, p[1] + math.sin(a) * m

        if kind in (0, 2, 5) and room(ahead(22), 16):
            piece.flower(*ahead(15), 22, *pair)
            take(ahead(15), 25)
            flowers.append(p)
        elif kind == 1 and room(ahead(18), 14):
            piece.pansy(*ahead(12), 18, *pair)
            take(ahead(12), 20)
            flowers.append(p)
        elif kind == 3 and room(ahead(16), 12):
            piece.daisy(*ahead(11), 17, *pair)
            take(ahead(11), 18)
            flowers.append(p)
        elif kind == 6 and room(ahead(9), 8):
            piece.knot(*ahead(5), 6.2, pair[0])
            take(ahead(6), 10)
        elif room(ahead(17), 9):
            piece.leaf(*p, a + 0.55, 26, 11, LIME, GREEN, 2.0)
            piece.leaf(*p, a - 0.55, 26, 11, GREEN, LIME, 2.0)
            take(ahead(15), 15)

    # in the open fields: grapes, a key, hearts, a bird
    for p, r, sew in (((-186, -398), 96, lambda: piece.grapes(-186, -398, 1.24)), ((-282, 92), 44, lambda: piece.key(-282, 92, 0.95, BLUE, -0.35)),
                      ((-196, -250), 26, lambda: piece.small_heart(-196, -250, 34, RED, DARKRED, -0.3)),
                      ((-166, -272), 20, lambda: piece.small_heart(-166, -272, 24, PINK, RED, 0.35)),
                      ((-418, -186), 86, lambda: piece.bird(-418, -186, 0.36, 1, SEA, -0.12)),
                      ((-263, 326), 26, lambda: piece.small_heart(-263, 326, 30, ORANGE, RED, 0.2)),
                      ((140, 56), 26, lambda: piece.small_heart(140, 56, 28, RED, DARKRED, -0.2))):
        piece.time = away(p) * 1.2
        sew()
        take(p, r)

    # leaves, berries and curls along the streets, where there is room
    for kind, dots, when in sorted((s for s in sewn if s[0] < 2), key=lambda s: s[0]):
        p = resample(dots, 1)
        i, side = any_.randint(8, 18), 1
        while i < len(p) - 10:
            a, hit = math.atan2(p[i + 3][1] - p[i - 3][1], p[i + 3][0] - p[i - 3][0]), False
            for s in (side, -side):
                t = a + s * (0.95 + any_.uniform(-0.15, 0.15))
                long = any_.uniform(21, 27) if kind == 0 else any_.uniform(17, 23)
                if not room((p[i][0] + math.cos(t) * (long * 0.62 + 3), p[i][1] + math.sin(t) * (long * 0.62 + 3)), long * 0.42):
                    continue
                piece.time = when[int(np.argmin([math.dist(p[i], q) for q in dots]))] + 24
                what, beside = any_.random(), a + s * math.pi / 2
                if what < 0.09 and room((p[i][0] + math.cos(beside) * 16, p[i][1] + math.sin(beside) * 16), 13):
                    piece.curl(*p[i], a, 11, any_.choice((PINK, SKY, ORANGE, GOLD, BLUE)), 2.2, s)
                    take((p[i][0] + math.cos(beside) * 12, p[i][1] + math.sin(beside) * 12), 14)
                elif what < 0.17:
                    berry = p[i][0] + math.cos(t) * 15, p[i][1] + math.sin(t) * 15
                    piece.stem([p[i], berry], LIME, 2.0)
                    piece.knot(*berry, 4.6, any_.choice((RED, PINK, BLUE, GOLD, ORANGE, PURPLE)))
                    take(berry, 8)
                else:
                    pair = (LIME, GREEN) if any_.random() < 0.55 else (GREEN, DARKGREEN)
                    piece.leaf(p[i][0] + math.cos(t) * 2.5, p[i][1] + math.sin(t) * 2.5, t, long, long * 0.44, *pair, 1.9)
                    cv2.line(busy, dot(p[i]), dot((p[i][0] + math.cos(t) * long, p[i][1] + math.sin(t) * long)), 255, int(long * 0.42))
                side, hit = -s, True
                break
            i += (30 if kind == 0 else 25) + any_.randint(-4, 8) if hit else 7

    # the heart: the library, where all streets begin
    piece.time = -1
    inner = heart_line(0, cy + 0.5, 104 * 0.7)
    piece.satin(Polygon(heart).buffer(3), 0.4, WHITE, 2.4)
    piece.cross(Polygon(heart).buffer(-3).difference(Polygon(inner).buffer(2)), GOLD, 5.6, 1.9)
    piece.chain([*heart, heart[1]], RED, 3.1)
    piece.stem(inner, RED, 2.8)
    piece.pansy(-13.5, cy - 10.4, 15.6, YELLOW, RED)
    piece.pansy(13.5, cy - 2, 15.6, ORANGE, YELLOW)
    for u, v, a in ((-12.5, 9.4, 2.0), (-2, 11.4, 1.1), (10.4, 15.6, 1.3)):
        piece.leaf(u, cy + v, a, 15.6, 7.8, GREEN, DARKGREEN, 1.7)
    piece.stitches.sort(key=lambda s: s[7])
    return pencil


def needle(piece):
    """Where the needle is while the town is sewn: always at a stitch that is just being made, on a slow round of the edge."""
    many, out = len(piece.stitches), []
    for i in range(65):
        n, turn = i * (many - 1) / 64, UP + i / 64 * 2 * math.pi * 1.6
        near = piece.stitches[max(0, int(n - many * 0.012)):int(n + many * 0.004) + 1]
        out.append(min(near, key=lambda s: abs((math.atan2(s[1] + 14, s[0]) - turn + math.pi) % (2 * math.pi) - math.pi))[:2])
    return out


# -------------------------------------------------------------------------------------------------------------- all pieces
FIRE = (SKY, ORANGE, GOLD, RED, SKY, ORANGE, YELLOW, GOLD)
SEA = (BLUE, TEAL, SKY, PINK, YELLOW, BLUE, SKY, ORANGE)


def rainbow(text, start):
    colours = (RED, ORANGE, GOLD, GREEN, SKY, BLUE, PURPLE, PINK)
    return [(word, colours[(i * 3 + start) % 8]) for i, word in enumerate(text.split())]


def card(portuguese):
    p, s = Piece(560, 600, 22 + portuguese), 1 if portuguese else -1
    p.edge(RED if portuguese else BLUE, 24, 12.5)
    p.hem(ORANGE if portuguese else SKY, 38, 4.6, 15, 2.4)
    p.bird(-20 * s, -6, 1.02, s, FIRE if portuguese else SEA, -0.05)
    p.words([("Português", RED)] if portuguese else [("English", BLUE)], 0, 222 if portuguese else 214, 74, 6.4)
    first, second = ((PINK, YELLOW, RED), (GOLD, RED, BLUE)) if portuguese else ((YELLOW, RED, PINK), (ORANGE, YELLOW, SKY))
    p.sprig(-214 * s, -172, -0.25 if portuguese else math.pi + 0.25, 1.0, *first, s)
    p.sprig(212 * s, -120, math.pi + 0.75 if portuguese else -0.75, 0.92, *second, -s)
    p.small_heart(150 * s, 82, 26, RED if portuguese else PINK, DARKRED if portuguese else RED, 0.25 * s)
    return p


def sheet(wide, high):
    """for the facts while the model loads"""
    p = Piece(wide, high, 31)
    p.edge(RED, 24, 12.5)
    p.hem(ORANGE, 38, 4.6, 15, 2.4)
    p.sprig(wide / 2 - 75, high / 2 - 64, math.pi + 0.12, 0.95, SKY, RED, GOLD, -1)  # the last line of a fact is short
    p.sprig(wide / 2 - 70, 76 - high / 2, math.pi - 0.12, 1.0 if wide > 800 else 0.84, GOLD, RED, PINK)
    return p


def name(words):
    p = Piece(700, 200, 41)
    p.words([(w, DARKRED) for w in words], 0, 40, 104, 8.6)
    return p


def loading(words):
    """what the sheet with the facts says at its top; 20 dots of cloth to the left of it"""
    wide = round(sum(strokes(word, 56)[1] for word in words) + 56 * 0.42 * (len(words) - 1)) + 40
    p = Piece(wide, 130, 51)
    p.words([(w, RED) for w in words], 0, 24, 56, 5.2)
    return p


def main():
    large = Piece(1130, 1130, 21)
    large.edge(RED)
    large.hem(GOLD, 50)
    large.words(rainbow("Em ruas de linha e cor bordei a vila inteirinha;", 0), 0, 440, 29, 2.7)
    large.words(rainbow("guarda-a contigo, meu bem, que é tão tua como é minha.", 2), 0, 486, 29, 2.7)
    map_ = Piece(1130, 1130, 11)
    pencil = town(map_)
    pieces = [large, map_, card(1), card(0), sheet(640, 660), sheet(1130, 830), name(["Vila", "Verde"]), name(["3D", "render"]),
              loading(["A", "carregar"]), loading(["Loading"])]

    out = bytearray()

    def number(v):
        while v > 127:
            out.append(v & 127 | 128)
            v >>= 7
        out.append(v)

    def signed(v):
        number(v * 2 if v >= 0 else -v * 2 - 1)

    def steps(points, unit):
        x = y = 0
        for p in points:
            u, v = round(p[0] * unit), round(p[1] * unit)
            signed(u - x)
            signed(v - y)
            x, y = u, v

    kinds = sorted({(round(s[4] * 10), s[5], s[6]) for p in pieces for s in p.stitches})
    colours = sorted({k[1] for k in kinds})
    number(len(colours))
    for c in colours:
        out.extend(c)
    number(len(kinds))
    for w, c, thread in kinds:
        number(w)
        number(colours.index(c))
        number(thread)
    number(len(pieces))
    for p in pieces:
        number(p.wide)
        number(p.high)
        number(len(p.stitches))
        steps([s[:2] for s in p.stitches], 6)
        for s in p.stitches:
            signed(round((s[2] - s[0]) * 6))
            signed(round((s[3] - s[1]) * 6))
        last = 0
        for s in p.stitches:
            k = kinds.index((round(s[4] * 10), s[5], s[6]))
            signed(k - last)
            last = k
    number(len(pencil))
    for main_, line in pencil:
        line = list(LineString(line).simplify(0.4).coords)
        number(int(main_))
        number(len(line))
        steps(line, 6)
    steps(needle(map_), 6)
    text = base64.b64encode(bytes(out)).decode()
    target = ROOT / "data/start.txt"
    target.write_text("\n".join(text[i:i + 120] for i in range(0, len(text), 120)) + "\n")
    print(target, [len(p.stitches) for p in pieces], "stitches,", len(out), "bytes, as text", len(text))


if len(sys.argv) != 2:
    sys.exit(__doc__)
with tempfile.TemporaryDirectory() as folder:
    FONT = f"{folder}/letters.ttf"
    letters = TTFont(sys.argv[1])
    letters.flavor = None
    letters.save(FONT)
    main()
