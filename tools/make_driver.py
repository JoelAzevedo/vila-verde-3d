#!/usr/bin/env python3
"""Makes the arms of the visitor at the steering wheel: data/driver.bin and the pictures data/textures/driver_*.jpg.

    python3 tools/make_driver.py Microsoft-Rocketbox

They belong to one of the figures of tools/make_people.py, which also says how to fetch the library and what to install, but
whoever drives sees them from close by all the time. So this program
  - cuts both arms out of the figure and makes four triangles out of each, which follow the curve of the skin,
  - keeps the joints of the fingers, and lets the forearm twist little by little from the elbow to the wrist,
  - closes the fingers round the rim of a steering wheel until skin meets leather, and lays the thumb along it,
  - keeps the picture of an arm as finely as the library has it. The right arm shows the same one in a mirror.
src/hands.cpp moves them."""

import os
import struct
import sys

import numpy as np

import fbx
import make_people as mp

WHO = 4  # of mp.PEOPLE: somebody with rolled-up sleeves
RIM, PIPE = .185, .0165  # of the steering wheel, see steering() in src/cabin.cpp
SLANT = 16  # degrees: the rim crosses the palm at a slant, from the root of the forefinger to the heel of the hand
MIDDLE = np.array([0, 1.2, 0])  # the arms are stored round this place, which keeps the numbers small
PART = (.7285, .0105, .9915, .5195)  # of the library's picture: left, bottom, right, top
SIZE = (640, 1280)

FINGERS = [f'Finger{d}{j}' for d in range(5) for j in ('', '1', '2')]
SIDE = ['UpperArm', 'Forearm', 'Forearm', 'Forearm', 'Hand'] + FINGERS  # the bones of each arm: the forearm has three


class Arms:
    """Both arms of a figure that stands with its arms spread, in metres."""

    def __init__(self, root):
        path = mp.PEOPLE[WHO].path
        f = fbx.File(os.path.join(mp.folder(root, path), 'Export', os.path.basename(path) + '.fbx'))
        rest, own, held = f.bones()
        shape = f.root['Objects']['Geometry']
        mesh = next(i for i in f.models if f.id[i].p[2] == b'Mesh')
        P = shape['Vertices'].p[0].reshape(-1, 3) + f.set[f.name[mesh]].get('GeometricTranslation', [0, 0, 0])
        corner = shape['PolygonVertexIndex'].p[0].copy()
        corner[corner < 0] = -corner[corner < 0] - 1
        uv = shape['LayerElementUV']
        uv = uv['UV'].p[0].reshape(-1, 2)[uv['UVIndex'].p[0]]
        N = shape['LayerElementNormal']['Normals'].p[0].reshape(-1, 3)
        V, A, whole = np.zeros((len(P), 3)), np.zeros((len(P), 3, 3)), np.zeros(len(P))
        W = np.zeros((len(P), 2 * len(SIDE)))
        for n, (i, w) in held.items():
            m = rest[n] @ own[n]
            V[i] += w[:, None] * (P[i] @ m[:3, :3].T + m[:3, 3])
            A[i] += w[:, None, None] * m[:3, :3]
            whole[i] += w
            for s in range(2):
                if n[:7] == 'Bip01 ' + 'LR'[s] and n[8:] in SIDE:
                    W[i, s * len(SIDE) + SIDE.index(n[8:])] += w
        origin = np.array([rest['Bip01 Pelvis'][0, 3], (V / whole[:, None])[:, 1].min(), rest['Bip01 Pelvis'][2, 3]])
        V = (V / whole[:, None] - origin) / 100
        W /= whole[:, None]
        N = np.einsum('vij,vj->vi', A[corner], N)
        N /= np.linalg.norm(N, axis=1, keepdims=True)
        keep = np.repeat((W.sum(1) > .5)[corner.reshape(-1, 3)].all(1), 3)  # src/people.cpp takes the others for the body
        corner, uv, N = corner[keep], uv[keep], N[keep]
        # corners are one if they are the same point, at the same place of the picture, and face the same way
        key = np.concatenate([corner[:, None], np.round(uv * 20000).astype(int), np.round(N * 60).astype(int)], 1)
        _, first, back = np.unique(key, axis=0, return_index=True, return_inverse=True)
        self.point = corner[first]
        self.P, self.N, self.uv, self.W = V[self.point], N[first], uv[first], W[self.point]
        self.W /= self.W.sum(1, keepdims=True)
        self.t = back.ravel().reshape(-1, 3)
        right = self.uv[:, 0] < .5
        self.uv[right, 0] = 1 - self.uv[right, 0]
        self.turn = np.array([[rest[f'Bip01 {s} {b}'][:3, :3] for b in SIDE] for s in 'LR'])
        self.pivot = np.array([[(rest[f'Bip01 {s} {b}'][:3, 3] - origin) / 100 for b in SIDE] for s in 'LR'])
        for s in range(2):
            elbow, wrist = self.pivot[s, 1], self.pivot[s, 4]
            along = (self.P - elbow) @ (wrist - elbow) / ((wrist - elbow) @ (wrist - elbow))
            x, k = np.clip((along - .08) / .36, 0, 2), s * len(SIDE)
            fore = self.W[:, k + 1].copy()
            for j in range(3):
                self.W[:, k + 1 + j] = fore * np.clip(1 - np.abs(x - j), 0, 1)

    def finer(self):
        n = np.zeros((self.point.max() + 1, 3))  # one direction for all corners at a point, or seams would open
        np.add.at(n, self.point, self.N)
        n = (n / np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-9))[self.point]
        P, N, uv, W, between, t = list(self.P), list(self.N), list(self.uv), list(self.W), {}, []

        def half(a, b):
            key = (min(a, b), max(a, b))
            if key not in between:
                m = (self.P[a] + self.P[b]) / 2
                lift = -(n[a] * ((m - self.P[a]) @ n[a]) + n[b] * ((m - self.P[b]) @ n[b])) / 2
                between[key] = len(P)
                P.append(m + lift * (.78 if n[a] @ n[b] > .2 else 0))  # not over an edge like the end of a sleeve
                d = self.N[a] + self.N[b]
                N.append(d / max(np.linalg.norm(d), 1e-9))
                uv.append((self.uv[a] + self.uv[b]) / 2)
                W.append((self.W[a] + self.W[b]) / 2)
            return between[key]

        for a, b, c in self.t:
            x, y, z = half(a, b), half(b, c), half(c, a)
            t += [[a, x, z], [x, b, y], [z, y, c], [x, y, z]]
        self.P, self.N, self.uv, self.W, self.t = np.array(P), np.array(N), np.array(uv), np.array(W), np.array(t)


class Hand:
    """The left hand in a frame of its own, in metres: x along the fingers, y out of the palm, z towards the little finger."""

    def __init__(self, arms, root):
        from scipy.spatial.transform import Rotation
        self.Rotation = Rotation
        R, p = arms.turn[0, 4], arms.pivot[0, 4]
        w = arms.W[:, 4:len(SIDE)]
        some = w.sum(1) > .02
        self.P, self.W = (arms.P[some] - p) @ R, w[some]  # the first bone is the hand itself
        self.rest = 1 - self.W.sum(1)
        self.over = [0] + [0 if k % 3 == 0 else k for k in range(15)]
        turn, at = arms.turn[0, 4:], (arms.pivot[0, 4:] - p) @ R
        self.turn = [R.T @ m for m in turn]
        self.at = at
        self.local = [None] + [self.turn[self.over[k]].T @ self.turn[k] for k in range(1, 16)]
        self.step = [None] + [self.turn[self.over[k]].T @ (at[k] - at[self.over[k]]) for k in range(1, 16)]
        lie = mp.relaxed(root)
        self.lie = [None] + [Rotation.from_matrix(lie['Bip01 L ' + n]).as_euler('zyx', degrees=True) for n in FINGERS]
        self.owner = np.argmax(self.W, 1)

    def joints(self, bend):
        """Where every joint is when it is turned by these angles: how far it bends, sideways, about itself."""
        turn, at = [np.eye(3)], [np.zeros(3)]
        for k in range(1, 16):
            o = self.over[k]
            turn.append(turn[o] @ self.Rotation.from_euler('zyx', bend[k], degrees=True).as_matrix())
            at.append(at[o] + turn[o] @ self.step[k])
        return turn, at

    def skin(self, bend, some):
        turn, at = self.joints(bend)
        P, W = self.P[some], self.W[some]
        out = self.rest[some][:, None] * P
        for k in range(16):
            if W[:, k].any():
                m = turn[k] @ self.turn[k].T
                out = out + W[:, k:k + 1] * ((P - self.at[k]) @ m.T + at[k])
        return out


class Wheel:
    """The rim as the left hand sees it. `roll`: how far, in degrees, the palm lies on the side of the driver."""

    def __init__(self, middle, roll):
        s, r = np.radians(SLANT), np.radians(roll)
        self.along = np.array([np.sin(s), 0, -np.cos(s)])  # to the side of the thumb
        ahead = np.cross([0, 1, 0], -self.along)
        self.out = np.array([0, -np.cos(r), 0]) + ahead * np.sin(r)
        self.near = np.cross(self.along, self.out)
        self.middle = np.asarray(middle, float)

    def places(self, P):
        """For points: how far from the leather, and where round the pipe, 0 on the outside and 90 on the side of the driver."""
        q = P - (self.middle - self.out * RIM)
        up = q @ self.near
        r = np.linalg.norm(q - np.outer(up, self.near), axis=1) - RIM
        return np.hypot(r, up) - PIPE, np.degrees(np.arctan2(up, r))


NATURAL = {1: (48, 66, 34), 2: (52, 70, 36), 3: (54, 72, 38), 4: (52, 70, 38)}  # how fingers like to bend when they hold on


def closed(h, roll=14, along=.08, beside=.008, soft=.0015):
    """The angles of all joints when the hand holds the rim, and where the middle of the rim is then."""
    from scipy.optimize import brentq, minimize
    bend = [None] + [np.array(a) for a in h.lie[1:]]
    palm = np.nonzero((h.W[:, 0] > .6) & (h.P[:, 1] > 0) & (h.P[:, 0] > .045) & (np.abs(h.P[:, 2] - beside) < .03))[0]
    high = brentq(lambda y: Wheel([along, y, beside], roll).places(h.P[palm])[0].min() + soft, .005, .08)
    rim = Wheel([along, high, beside], roll)

    def groups(first):
        g = [np.nonzero(h.owner == first + j)[0] for j in range(3)]
        return np.concatenate(g), np.cumsum([0] + [len(x) for x in g])

    for d in range(1, 5):
        k, like = 1 + 3 * d, np.array(NATURAL[d])
        some, cut = groups(k)

        def cost(x):
            bend[k] = np.array([x[0], h.lie[k][1] + x[3], h.lie[k][2]])
            bend[k + 1], bend[k + 2] = np.array([x[1], 0, 0]), np.array([x[2], 0, 0])
            off = rim.places(h.skin(bend, some))[0] + soft
            a = np.array(x[:3])
            touch = sum((max(off[cut[j]:cut[j + 1]].min(), 0) * w) ** 2 for j, w in enumerate((150, 260, 320)))
            return (touch + (np.minimum(off, 0) ** 2).sum() * 1.2e6 + (((a - like) / 26) ** 2).sum() * .35 + (x[3] / 8) ** 2 * .3
                    + (np.maximum(a - (82, 102, 62), 0) ** 2).sum() * .02 + (np.minimum(a, 0) ** 2).sum() * .02)

        tries = [minimize(cost, np.array([*like, 0.0]) * (.55 + .15 * s), method='Nelder-Mead',
                          options=dict(maxiter=900, xatol=.05, fatol=1e-6)) for s in range(5)]
        cost(min(tries, key=lambda r: r.fun).x)
    some, cut = groups(1)

    def cost(x):
        bend[1] = np.array(h.lie[1]) + x[:3]
        bend[2], bend[3] = np.array([x[3], 0, 0]), np.array([x[4], 0, 0])
        P = h.skin(bend, some)
        off = rim.places(P)[0] + soft
        way = h.joints(bend)[0][3][:, 0] @ rim.along
        where = rim.places(np.array([P[cut[1]:cut[2]].mean(0), P[cut[2]:].mean(0)]))[1]
        return ((np.minimum(off, 0) ** 2).sum() * 8e5 + (max(off[cut[1]:cut[2]].min(), 0) * 250) ** 2 + (max(off[cut[2]:].min(), 0) * 300) ** 2
                + (1 - way) * 3 + ((where[0] - 78) / 50) ** 2 + ((where[1] - 94) / 50) ** 2 + ((x[:3] / [22, 22, 26]) ** 2).sum() * .3
                + sum(max(a - 40, 0) ** 2 * .02 + max(-b - a, 0) ** 2 * .02 + (a / 30) ** 2 * .2 for a, b in ((x[3], 0), (x[4], 10))))

    tries = [minimize(cost, np.random.default_rng(s).uniform([-20, -20, -25, 0, 0], [20, 20, 25, 30, 30]), method='Nelder-Mead',
                      options=dict(maxiter=1500, xatol=.05, fatol=1e-6)) for s in range(24)]
    cost(min(tries, key=lambda r: r.fun).x)
    return bend, rim.middle


def held(h, fingers, thumb):
    """A hand with its fingers bent by so much: `fingers` says how far at the three joints, `thumb` by how much more than at rest."""
    bend = [None] + [np.array(a) for a in h.lie[1:]]
    for d in range(1, 5):
        for j in range(3):
            bend[1 + 3 * d + j][0] = fingers[j] * (.94 + .04 * d)
    for j in range(3):
        bend[1 + j] = bend[1 + j] + np.array(thumb[j])
    return bend


def pictures(root, uv, t):
    from PIL import Image, ImageDraw, ImageFilter
    from scipy.ndimage import distance_transform_edt
    folder = os.path.join(mp.folder(root, mp.PEOPLE[WHO].path), 'Textures')

    def part(name):
        im = Image.open(next(os.path.join(folder, n) for n in os.listdir(folder) if n.endswith(name + '.tga'))).convert('RGB')
        w, h = im.size
        return im.crop((round(PART[0] * w), round((1 - PART[3]) * h), round(PART[2] * w), round((1 - PART[1]) * h)))

    # beside the arm goes on what lies nearest on it, or shoes and shadows would show at its edges
    colour, relief = part('body_color'), part('body_normal')
    shown = Image.new('L', colour.size, 0)
    for corners in uv[t] * [1, -1] + [0, 1]:
        ImageDraw.Draw(shown).polygon([tuple(q) for q in corners * colour.size], fill=255, outline=255)
    j, i = distance_transform_edt(np.asarray(shown) == 0, return_distances=False, return_indices=True)
    colour, relief = (Image.fromarray(np.asarray(im)[j, i]) for im in (colour, relief))
    x = np.asarray(colour).astype('f4') / 255
    rows = np.arange(len(x))[:, None] / len(x)
    cloth = (x[..., 2] > x[..., 0]) & (rows < .52) | (rows < .478)
    mask = np.where(cloth, .5, 0).astype('f4')
    big = np.asarray(colour.resize(SIZE, Image.LANCZOS)).astype('f4') / 255
    soft = np.asarray(colour.resize(SIZE, Image.LANCZOS).filter(ImageFilter.GaussianBlur(1.6))).astype('f4') / 255
    skin = np.asarray(Image.fromarray(np.uint8(cloth) * 255).resize(SIZE, Image.BILINEAR)) < 128
    # the pores and fine lines that no photograph of a whole person shows
    rng = np.random.default_rng(7)
    grain = np.zeros(SIZE[::-1])
    for size, much in ((1, .5), (2, .8), (3, .5)):
        g = np.asarray(Image.fromarray(rng.normal(0, 1, (SIZE[1] // size + 1, SIZE[0] // size + 1)).astype('f4')).resize(SIZE, Image.BICUBIC))
        grain += g * much
    big = big + (big - soft) * .7 + (grain * np.where(skin, .012, .006))[..., None]
    out = 0
    to = os.path.join(mp.DATA, 'textures')
    for name, im, quality, fine in (('c', Image.fromarray((np.clip(big, 0, 1) * 255 + .5).astype('u1')), 88, False),
                                    ('a', Image.fromarray((mask * 255 + .5).astype('u1')).resize(SIZE, Image.BILINEAR), 85, True),
                                    ('n', relief.resize(SIZE, Image.LANCZOS), 86, True)):
        path = os.path.join(to, f'driver_{name}.jpg')
        im.save(path, quality=quality, subsampling=0 if fine else 2, optimize=True)
        out += os.path.getsize(path)
    return out


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    root = sys.argv[1]
    a = Arms(root)
    h = Hand(a, root)
    rim, middle = closed(h)
    free = held(h, (20, 24, 12), ((4, -6, 0), (-8, 0, 0), (-6, 0, 0)))  # on the way to another place
    knob = held(h, (40, 50, 26), ((-2, 6, 0), (6, 0, 0), (12, 0, 0)))  # on the gear lever
    a.finer()
    best = np.argsort(-a.W, 1)[:, :4]
    w = np.take_along_axis(a.W, best, 1)
    w = np.round(w / w.sum(1, keepdims=True) * 255).astype(int)
    w[:, 0] += 255 - w.sum(1)
    best = np.where(w > 0, best, 0)
    P = np.round((a.P - MIDDLE) / 2 * 32767).astype(int)
    uv = (a.uv - PART[:2]) / np.subtract(PART[2:], PART[:2])
    rows = np.concatenate([P, np.round(a.N * 127).astype(int), np.round(np.clip(uv, 0, 1) * 65535).astype(int),
                           np.full((len(P), 1), mp.TOP), best, w], 1)
    path = os.path.join(mp.DATA, 'driver.bin')
    with open(path, 'wb') as f:
        f.write(struct.pack('<4s3I', b'VVD1', len(SIDE), len(rows), len(a.t)))
        f.write(struct.pack('<4f', *middle, np.radians(SLANT)))
        f.write((a.pivot[0] - MIDDLE).astype('<f4').tobytes())  # of the left arm: the right one is its mirror
        f.write(mp.quaternion(a.turn[0]).astype('<f4').tobytes())
        for pose in (rim, free, knob):
            f.write(h.Rotation.from_euler('zyx', np.array(pose[1:]), degrees=True).as_quat().astype('<f4').tobytes())
        f.write(mp.planes(rows[:, :3], 2) + mp.planes(rows[:, 3:6], 1) + mp.planes(rows[:, 6:8], 2) + mp.planes(rows[:, 8:9], 1))
        f.write(mp.planes(rows[:, 9:13], 1) + mp.planes(rows[:, 13:17], 1) + mp.planes(a.t, 2))
    print(os.path.normpath(path), os.path.getsize(path) // 1024, 'KB,', len(a.t), 'triangles, pictures', pictures(root, uv, a.t) // 1024, 'KB; the rim lies at', np.round(middle, 4))


if __name__ == '__main__':
    main()
