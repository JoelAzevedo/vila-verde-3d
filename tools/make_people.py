#!/usr/bin/env python3
"""Makes the people in the streets: data/people.bin and the pictures data/textures/folk_*.jpg.

    git clone --depth 1 --filter=blob:none --no-checkout https://github.com/microsoft/Microsoft-Rocketbox
    python3 tools/make_people.py --files | git -C Microsoft-Rocketbox sparse-checkout set --no-cone --stdin
    git -C Microsoft-Rocketbox checkout
    pip install numpy scipy pillow meshoptimizer xatlas
    python3 tools/make_people.py Microsoft-Rocketbox

The figures and their movements come from the Microsoft Rocketbox Avatar Library (MIT licence, see LICENSE-DATA.md): shapes with
a skin over bones, painted from photographs, and movements recorded from real people. This program
  - bends the outstretched fingers and keeps 26 of the 80 bones,
  - lays skin, clothes and hair of a figure out anew on one picture, the face larger than the rest, and marks on a second one where
    there is skin, cloth that may have another colour, or a gap between hairs,
  - makes two simpler models of each, for people farther away,
  - keeps the movements as turns of the bones against each other, so that they fit figures of every size.
src/people.cpp reads the result."""

import argparse
import ctypes
import glob
import os
import struct
import sys

import numpy as np

import fbx

HERE = os.path.dirname(os.path.abspath(__file__))
DATA = os.path.join(HERE, '..', 'data')
EDGE = 1024  # pixels of a figure's picture
GAP = 3  # around every piece

# The bones that stay: name, name in the library, the one that carries it.
BONES = [
    ('pelvis', 'Pelvis', None), ('spine', 'Spine', 'pelvis'), ('spine1', 'Spine1', 'spine'), ('spine2', 'Spine2', 'spine1'),
    ('neck', 'Neck', 'spine2'), ('head', 'Head', 'neck')]
for side in 'LR':
    BONES += [('collar' + side, side + ' Clavicle', 'spine2'), ('arm' + side, side + ' UpperArm', 'collar' + side),
              ('fore' + side, side + ' Forearm', 'arm' + side), ('hand' + side, side + ' Hand', 'fore' + side)]
for side in 'LR':
    BONES += [('thigh' + side, side + ' Thigh', 'pelvis'), ('calf' + side, side + ' Calf', 'thigh' + side),
              ('foot' + side, side + ' Foot', 'calf' + side), ('toe' + side, side + ' Toe0', 'foot' + side)]
RECORDED = len(BONES)  # the movements hold these; the others are turned by the program
BONES += [('jaw', 'MJaw', 'head'), ('lids', 'LEyeBlinkTop', 'head'), ('eyeL', 'LEye', 'head'), ('eyeR', 'REye', 'head')]
NAME = [b[0] for b in BONES]
FROM = ['Bip01 ' + b[1] for b in BONES]
OVER = [NAME.index(b[2]) if b[2] else -1 for b in BONES]
LOWER_FACE = ('MJaw', 'MBottomLip', 'MTongue', 'LMouthBottom', 'RMouthBottom')

# What a piece of the picture shows. The second picture means something else on each: on skin and cloth 0 is skin, 1 cloth that may
# be dyed and the middle neither; on the head 1 is hair; on strands of hair it is how much of them covers what is behind.
PLAIN, TOP, BOTTOM, HEAD, STRANDS, EYE, GLASS, MOUTH = range(8)


def folder(root, who):
    return os.path.join(root, 'Assets', 'Avatars', who)


def srgb(x):
    return np.where(x <= .0031308, x * 12.92, 1.055 * np.maximum(x, 1e-9) ** (1 / 2.4) - .055)


def linear(x):
    return np.where(x <= .04045, x / 12.92, ((x + .055) / 1.055) ** 2.4)


class Figure:
    """One person of the library, standing with arms spread, in metres."""

    def __init__(self, root, who, fingers):
        self.who = who
        base = os.path.basename(who)
        f = fbx.File(os.path.join(folder(root, who), 'Export', base + '.fbx'))
        shape = f.root['Objects']['Geometry']
        rest, own, held = f.bones()
        mesh = next(i for i in f.models if f.id[i].p[2] == b'Mesh')
        P = shape['Vertices'].p[0].reshape(-1, 3) + f.set[f.name[mesh]].get('GeometricTranslation', [0, 0, 0])
        corner = shape['PolygonVertexIndex'].p[0].copy()
        corner[corner < 0] = -corner[corner < 0] - 1
        N = shape['LayerElementNormal']['Normals'].p[0].reshape(-1, 3)
        uv = shape['LayerElementUV']
        self.material = shape['LayerElementMaterial']['Materials'].p[0].astype(int)
        self.materials = [f.name[i] for i in f.under[mesh] if f.id[i].name == 'Material']
        # the hands: a relaxed one instead of stretched fingers
        bent = dict(rest)
        for side in 'LR':
            for n in sorted(n for n in rest if n.startswith(f'Bip01 {side} Finger')):  # every joint after the one before
                bent[n] = bent[f.parent[n]] @ np.linalg.inv(rest[f.parent[n]]) @ rest[n]
                if n in fingers:
                    bent[n] = bent[n].copy()
                    bent[n][:3, :3] = bent[f.parent[n]][:3, :3] @ fingers[n]
        V, A, sum_ = np.zeros((len(P), 3)), np.zeros((len(P), 3, 3)), np.zeros(len(P))
        W = np.zeros((len(P), len(BONES)))
        for n, (i, w) in held.items():
            m = bent[n] @ own[n]
            V[i] += w[:, None] * (P[i] @ m[:3, :3].T + m[:3, 3])
            A[i] += w[:, None, None] * m[:3, :3]
            sum_[i] += w
            short = n.replace('Bip01 ', '')
            W[i, self.keeper(short)] += w
        V /= sum_[:, None]
        W /= W.sum(1, keepdims=True)
        N = np.einsum('vij,vj->vi', A[corner], N)
        N /= np.maximum(np.linalg.norm(N, axis=1, keepdims=True), 1e-9)
        # on the ground, over the middle of the hips, in metres
        origin = np.array([rest[FROM[0]][0, 3], V[:, 1].min(), rest[FROM[0]][2, 3]])
        self.P, self.N, self.W = (V[corner] - origin) / 100, N, W[corner]
        self.uv = uv['UV'].p[0].reshape(-1, 2)[uv['UVIndex'].p[0]]
        self.weld = uv['UVIndex'].p[0].astype(np.int64)  # corners that share a point of the picture
        self.point = corner.astype(np.int64)
        self.pivot = np.array([(rest[n][:3, 3] - origin) / 100 for n in FROM])
        self.turn = np.array([rest[n][:3, :3] for n in FROM])
        self.eyes = (self.pivot[NAME.index('eyeL')] + self.pivot[NAME.index('eyeR')]) / 2
        self.pivot[NAME.index('lids')] = self.eyes
        self.leg = sum(np.linalg.norm(self.pivot[NAME.index(a)] - self.pivot[NAME.index(b)])
                       for a, b in (('thighL', 'calfL'), ('calfL', 'footL')))
        self.height = self.P[:, 1].max()
        self.pictures = os.path.join(folder(root, who), 'Textures', '')

    @staticmethod
    def keeper(n):
        """Which of the bones that stay moves what this one moved."""
        if n in ('REyeBlinkTop', 'LEyeBlinkTop'):
            return NAME.index('lids')
        if n in LOWER_FACE:
            return NAME.index('jaw')
        if 'Finger' in n:
            return NAME.index('hand' + n[0])
        if 'Bip01 ' + n in FROM:
            return FROM.index('Bip01 ' + n)
        return NAME.index('head')

    def kind(self, m):
        n = self.materials[m]
        return 'glasses' if 'glass' in n else 'strands' if 'opacity' in n else 'head' if 'head' in n else 'body'

    def picture(self, name):
        from PIL import Image
        found = [p for p in glob.glob(self.pictures + '*.tga') if os.path.basename(p).split('_', 1)[1] == name + '.tga']
        if not found:
            return None
        im = np.asarray(Image.open(found[0])).astype('f4') / 255
        return im


def charts(uv, weld):
    """Numbers the pieces of the picture that triangles hang together on."""
    from scipy.sparse import coo_matrix
    from scipy.sparse.csgraph import connected_components
    t = weld.reshape(-1, 3)
    n = weld.max() + 1
    a = np.concatenate([t[:, 0], t[:, 1]])
    b = np.concatenate([t[:, 1], t[:, 2]])
    _, label = connected_components(coo_matrix((np.ones(len(a)), (a, b)), (n, n)), directed=False)
    return np.unique(label[t[:, 0]], return_inverse=True)[1]


def area(P, U):
    """Of triangles in space, and on the picture."""
    p, u = P.reshape(-1, 3, 3), U.reshape(-1, 3, 2)
    a, b = u[:, 1] - u[:, 0], u[:, 2] - u[:, 0]
    return np.linalg.norm(np.cross(p[:, 1] - p[:, 0], p[:, 2] - p[:, 0]), axis=1) / 2, (a[:, 0] * b[:, 1] - a[:, 1] * b[:, 0]) / 2


def twins(f, chart):
    """Pieces that show the same part of the picture, like the two sides of a strand of hair, or both eyes: the first of them."""
    corner = np.repeat(chart, 3)
    kind = np.repeat(f.material, 3)
    seen, out = {}, []
    for k in range(chart.max() + 1):
        m = corner == k
        u = f.uv[m]
        key = (kind[m][0], *np.round(np.concatenate([u.min(0), u.max(0)]) / .002).astype(int))
        out.append(seen.setdefault(key, k))
    return np.array(out)


def lay_out(f, chart, same, wish):
    """New places for all pieces on one square picture. `wish`: how much finer than the rest each one is drawn. Gives for every
    piece the matrix that leads from the new place (pixels) to the old one, and the new places of all corners."""
    import xatlas
    n = chart.max() + 1
    inside, flat = area(f.P, f.uv)
    grow = np.array([np.sqrt(inside[chart == k].sum() / max(np.abs(flat[chart == k]).sum(), 1e-12)) for k in range(n)])
    corner = np.repeat(chart, 3)
    used = same[chart] == chart
    kept = np.repeat(used, 3)
    old = f.uv[kept] * (grow * wish)[corner[kept], None]
    # points that belong together on the picture have to be one
    _, first, back = np.unique(f.weld[kept], return_index=True, return_inverse=True)
    faces = back.ravel().reshape(-1, 3).astype('u4')
    number = np.unique(chart[used], return_inverse=True)[1].astype('u4')[:, None]

    def packed(density):
        a = xatlas.Atlas()
        a.add_uv_mesh((old[first] * density).astype('f4'), faces, number)
        o = xatlas.PackOptions()
        o.resolution, o.padding, o.texels_per_unit, o.rotate_charts, o.rotate_charts_to_axis = EDGE, GAP, 1.0, True, False
        o.bilinear, o.bruteForce = True, False
        a.generate(xatlas.ChartOptions(), o)
        return a

    lo, hi, best = 100.0, 1500.0, None
    for _ in range(11):
        mid = (lo + hi) / 2
        a = packed(mid)
        if a.atlas_count == 1 and max(a.width, a.height) <= EDGE:
            lo, best = mid, a
        else:
            hi = mid
    mapping, out, uv = best.get_mesh(0)
    place = np.zeros((len(first), 2))
    place[mapping] = uv * [best.width, best.height]
    place = place[back.ravel()]
    lead = np.zeros((n, 2, 3))
    for k in np.unique(chart[used]):
        m = corner[kept] == k
        a = np.hstack([place[m], np.ones((m.sum(), 1))])
        lead[k] = np.linalg.lstsq(a, f.uv[kept][m], rcond=None)[0].T
        off = np.abs(a @ lead[k].T - f.uv[kept][m]).max()
        if off > 1e-3:
            print('  piece', k, 'was bent by', off)
    lead = lead[same]
    new = np.einsum('nij,nj->ni', np.linalg.inv(lead[:, :, :2])[corner], f.uv - lead[corner, :, 2])
    return lead, new, lo


def painted(new, chart, values):
    """Draws triangles on the new picture: which piece every pixel belongs to, and values blended from the corners."""
    T = new.reshape(-1, 3, 2)
    piece = np.full((EDGE, EDGE), -1)
    out = np.zeros((EDGE, EDGE, values.shape[1]), 'f4')
    v = values.reshape(-1, 3, values.shape[1])
    for k, t in enumerate(T):
        lo, hi = np.floor(t.min(0) - 1).astype(int), np.ceil(t.max(0) + 1).astype(int)
        lo, hi = np.maximum(lo, 0), np.minimum(hi, EDGE)
        d = (t[1, 0] - t[0, 0]) * (t[2, 1] - t[0, 1]) - (t[2, 0] - t[0, 0]) * (t[1, 1] - t[0, 1])
        if abs(d) < 1e-9 or (hi <= lo).any():
            continue
        x, y = np.meshgrid(np.arange(lo[0], hi[0]) + .5, np.arange(lo[1], hi[1]) + .5)
        b = ((x - t[0, 0]) * (t[2, 1] - t[0, 1]) - (t[2, 0] - t[0, 0]) * (y - t[0, 1])) / d
        c = ((t[1, 0] - t[0, 0]) * (y - t[0, 1]) - (x - t[0, 0]) * (t[1, 1] - t[0, 1])) / d
        a = 1 - b - c
        e = -.6 / max(np.sqrt(abs(d)), 1e-3)
        m = (a >= e) & (b >= e) & (c >= e)
        j, i = np.nonzero(m)
        piece[lo[1] + j, lo[0] + i] = chart[k]
        out[lo[1] + j, lo[0] + i] = a[m][:, None] * v[k, 0] + b[m][:, None] * v[k, 1] + c[m][:, None] * v[k, 2]
    return piece, out


def sampled(im, uv, step):
    """The picture at places (0..1, from the bottom), each the mean over a square that is `step` of the picture wide."""
    h, w = im.shape[:2]
    out = 0
    K = 4
    for a in range(K):
        for b in range(K):
            x = (uv[:, 0] + ((a + .5) / K - .5) * step) * w - .5
            y = (1 - uv[:, 1] + ((b + .5) / K - .5) * step) * h - .5
            x0, y0 = np.floor(x).astype(int), np.floor(y).astype(int)
            fx, fy = (x - x0)[:, None], (y - y0)[:, None]
            g = lambda j, i: im[np.clip(j, 0, h - 1), np.clip(i, 0, w - 1)]
            out = out + (g(y0, x0) * (1 - fx) + g(y0, x0 + 1) * fx) * (1 - fy) + (g(y0 + 1, x0) * (1 - fx) + g(y0 + 1, x0 + 1) * fx) * fy
    return out / (K * K)


# Who walks about. bare: where else than on hands and face skin may show. top, bottom: how far (in the units of the Lab colour space)
# a spot may be from the main colour of the garment and still belong to it, 0 if its colour never changes. suit: both have one colour.
# hair: 'loose' falls beside the face and on the shoulders, '' cannot be dyed, 'none' is none.
class Who:
    def __init__(self, path, sex, bare='', top=12, bottom=9, suit=False, hair='short'):
        self.path, self.sex, self.bare, self.top, self.bottom, self.suit, self.hair = path, sex, bare, top, bottom, suit, hair


PEOPLE = [
    Who('Adults/Male_Adult_01', 'm', 'arms legs', top=70),
    Who('Adults/Male_Adult_02', 'm'),
    Who('Adults/Male_Adult_03', 'm', top=16),
    Who('Adults/Male_Adult_05', 'm'),
    Who('Adults/Male_Adult_08', 'm', 'arms', top=8),
    Who('Adults/Male_Adult_11', 'm', 'arms'),
    Who('Adults/Male_Adult_14', 'm'),
    Who('Adults/Male_Adult_16', 'm', 'arms', top=70),
    Who('Adults/Male_Adult_20', 'm'),
    Who('Professions/Business_Male_07', 'm', top=5, hair='none'),
    Who('Professions/Wood_Male_01', 'm', hair=''),
    Who('Professions/Delivery_Male_01', 'm', top=90, hair=''),
    Who('Adults/Female_Adult_01', 'f', 'arms'),
    Who('Adults/Female_Adult_02', 'f', 'legs', top=5),
    Who('Adults/Female_Adult_05', 'f', top=16, hair='loose'),
    Who('Adults/Female_Adult_09', 'f', 'feet', top=9),
    Who('Adults/Female_Adult_13', 'f', 'arms', top=5),
    Who('Adults/Female_Adult_14', 'f', hair='loose'),
    Who('Adults/Female_Adult_15', 'f', 'legs', bottom=0, hair='loose'),
    Who('Adults/Female_Adult_17', 'f', 'arms feet'),
    Who('Professions/Business_Female_02', 'f', hair=''),
    Who('Professions/Business_Female_03', 'f', 'legs feet', suit=True, hair='loose'),
    Who('Children/Female_Child_01', 'f', top=30),
    Who('Children/Male_Child_01', 'm', top=16),
]


def lab(rgb):
    x = linear(np.clip(rgb, 0, 1)) @ np.array([[.4124, .2126, .0193], [.3576, .7152, .1192], [.1805, .0722, .9505]]) / [.9505, 1, 1.089]
    x = np.where(x > .008856, np.cbrt(x), 7.787 * x + 16 / 116)
    return np.stack([116 * x[..., 1] - 16, 500 * (x[..., 0] - x[..., 1]), 200 * (x[..., 1] - x[..., 2])], -1)


def ss(a, b, x):
    t = np.clip((x - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


def marked(who, f, chart, piece, where, colour, cover):
    """The second picture (0..1), what every piece shows, and the brightness of top, bottom and hair."""
    L = lab(colour)
    corner = np.repeat(chart, 3)
    n = chart.max() + 1
    shows = np.zeros(n, int)
    out = np.full(piece.shape, .5, 'f4')
    inside, _ = area(f.P, f.uv)
    share = np.array([f.W[corner == k].mean(0) for k in range(n)])
    part = lambda k, *b: sum(share[k, NAME.index(x + s)] for x in b for s in 'LR')
    kind = [f.kind(f.material[chart == k][0]) for k in range(n)]
    size = np.array([inside[chart == k].sum() for k in range(n)])
    middle = np.array([np.median(L[piece == k], 0) if (piece == k).any() else np.zeros(3) for k in range(n)])
    skin = np.median(np.concatenate([L[piece == k] for k in range(n) if kind[k] == 'body' and part(k, 'hand') > .75]), 0)
    off = np.linalg.norm(middle - skin, axis=1)
    for k in range(n):
        if kind[k] == 'strands':
            shows[k] = STRANDS
        elif kind[k] == 'glasses':
            shows[k] = GLASS
        elif kind[k] == 'head':
            u = f.uv[corner == k]
            shows[k] = EYE if share[k, NAME.index('eyeL')] + share[k, NAME.index('eyeR')] > .9 else (
                MOUTH if u[:, 0].max() < .2 and u[:, 1].max() < .4 else HEAD)
        elif part(k, 'foot', 'toe') > .45 or part(k, 'hand') > .75:
            shows[k] = PLAIN
        elif part(k, 'thigh', 'calf', 'foot', 'toe') > .45:
            shows[k] = TOP if who.suit else BOTTOM
        else:
            shows[k] = TOP
        if kind[k] == 'body':
            arm, leg = part(k, 'arm', 'fore'), part(k, 'thigh', 'calf')
            if ('arms' in who.bare and arm > .6 and off[k] < 10) or ('legs' in who.bare and (leg > .95 and off[k] < 32 or leg > .84 and off[k] < 20)) or (
                    size[k] < .012 and part(k, 'arm', 'fore', 'thigh', 'calf') < .2 and off[k] < 14):
                shows[k] = PLAIN
    # skin: hands, bare arms and legs, and what shows of a foot in its shoe
    away = np.linalg.norm((L - skin) * [.55, 1, 1], axis=-1)
    for k in range(n):
        if shows[k] == PLAIN and kind[k] == 'body' and (part(k, 'foot', 'toe') < .45 or 'feet' in who.bare or off[k] < 22):
            m = piece == k
            out[m] = .5 * ss(14, 22, away[m])
    # cloth that can be dyed
    mean = []
    for what, limit in ((TOP, who.top), (BOTTOM, who.bottom)):
        some = [k for k in range(n) if shows[k] == what]
        if not some or not limit:
            mean.append(0.0)
            continue
        main = middle[max(some, key=lambda k: size[k])]
        m = np.isin(piece, some)
        d = np.linalg.norm((L[m] - main) * [.35, 1, 1], axis=-1)
        w = 1 - ss(limit, limit * 1.6, d)
        out[m] = .5 + .5 * w
        mean.append(float((linear(colour[m]) @ [.2126, .7152, .0722] * w).sum() / max(w.sum(), 1)))
    # hair: on the head everything that is less like the cheeks than like the crown
    from scipy.ndimage import gaussian_filter
    heads = [k for k in range(n) if shows[k] == HEAD]
    main = max(heads, key=lambda k: size[k])
    out[np.isin(piece, heads)] = 1  # plaits, fringes and caps
    m = piece == main
    at = where[m] - f.eyes  # metres from between the eyes: left, up, ahead
    face = (np.abs(at[:, 0]) < .045) & (at[:, 1] > -.05) & (at[:, 1] < -.015) & (at[:, 2] > -.03)
    crown = (at[:, 1] > (f.height - f.eyes[1]) * .55) & (at[:, 2] < -.03)
    front = (np.abs(at[:, 0]) < .058) & (at[:, 1] < .03) & (at[:, 2] > -.045)  # eyes, lips and beards
    neck = at[:, 1] < -.075 if who.hair == 'loose' else at[:, 1] < -.03
    neck = neck & (at[:, 2] > (-.04 - .4 * np.maximum(0, np.abs(at[:, 0]) - .05) if who.hair == 'loose' else -.09))
    h = L[m]
    cheek = np.median(h[face], 0)
    a = np.linalg.norm(h - cheek, axis=1)
    if crown.any():
        b = np.linalg.norm(h - np.median(h[crown], 0), axis=1)
        r = np.zeros(piece.shape)
        r[m] = a / (a + b + 1e-6)
        r = (gaussian_filter(r, 3.5) / np.maximum(gaussian_filter(m.astype(float), 3.5), .01))[m]
        w = ss(.32, .68, r)
        if who.hair == 'short':  # where it is thin at the back the skin shines through, but it is hair all the same
            w = np.maximum(w, .85 * ss(.03, .05, at[:, 1]) * ss(-.085, -.105, at[:, 2]))
    else:
        w = ss(16, 26, a)
    w[front | neck] = 0
    if who.hair == 'none':
        w[:] = 0
    out[m] = w
    full = np.zeros(piece.shape, bool)
    full[m] = w > .6
    mean.append(float(np.median(linear(colour[full]) @ [.2126, .7152, .0722])) if who.hair in ('short', 'loose') else 0.0)
    strands = np.isin(piece, [k for k in range(n) if shows[k] in (STRANDS, GLASS)])
    out[strands] = cover[strands]
    out[np.isin(piece, [k for k in range(n) if shows[k] == MOUTH])] = .5
    return out, shows, mean


PICTURE = {'body': 'body', 'head': 'head', 'strands': 'opacity', 'glasses': 'glasses_opacity'}


def paint(f, chart, lead, piece):
    """Colour, cover and the direction of the surface on the new picture."""
    colour = np.zeros((EDGE, EDGE, 3), 'f4')
    cover = np.ones((EDGE, EDGE), 'f4')
    bump = np.zeros((EDGE, EDGE, 3), 'f4')
    bump[..., 2] = 1
    have = {}
    for k in np.unique(piece[piece >= 0]):
        kind = f.kind(f.material[chart == k][0])
        if kind not in have:
            have[kind] = f.picture(PICTURE[kind] + '_color'), f.picture(PICTURE[kind] + '_normal')
        old, relief = have[kind]
        j, i = np.nonzero(piece == k)
        uv = np.stack([i + .5, j + .5, np.ones(len(i))], 1) @ lead[k].T
        turn = lead[k][:, :2]
        step = np.sqrt(abs(np.linalg.det(turn)))
        c = sampled(np.concatenate([linear(old[..., :3]), old[..., 3:]], 2), uv, step)
        colour[j, i] = srgb(c[:, :3])
        if c.shape[1] > 3:
            cover[j, i] = c[:, 3]
        if relief is not None:
            v = sampled(relief[..., :3] * 2 - 1, uv, step)
            # directions along the old picture, seen from the new one, whose rows run downwards
            v[:, :2] = v[:, :2] @ (turn / step) * [1, -1]
            bump[j, i] = v / np.maximum(np.linalg.norm(v, axis=1, keepdims=True), 1e-6)
    return colour, cover, bump


def spread(piece, *layers):
    """Fills the gaps between the pieces with what lies nearest, so that nothing foreign shows at their edges."""
    from scipy.ndimage import distance_transform_edt
    at = distance_transform_edt(piece < 0, return_distances=False, return_indices=True)
    return [x[at[0], at[1]] for x in layers]


def save(name, x, size, quality, fine=False):
    from PIL import Image
    im = Image.fromarray((np.clip(x, 0, 1) * 255 + .5).astype('u1'))
    if im.width != size:
        im = im.resize((size, size), Image.BOX)
    path = os.path.join(DATA, 'textures', name + '.jpg')
    im.save(path, quality=quality, subsampling=0 if fine else 2, optimize=True)
    return os.path.getsize(path)


def simpler():
    """The library that takes triangles away, with the kinds of its values, which it does not tell Python by itself."""
    import meshoptimizer as mo
    size, some, reals, whole = ctypes.c_size_t, ctypes.c_float, ctypes.POINTER(ctypes.c_float), ctypes.POINTER(ctypes.c_uint)
    call = mo.simplifier.lib.meshopt_simplifyWithAttributes
    call.restype = size
    call.argtypes = [whole, whole, size, reals, size, size, reals, size, reals, size, ctypes.POINTER(ctypes.c_ubyte), size, some,
                     ctypes.c_uint, reals]
    return mo


def models(f, chart, shows, new):
    """Three models: all of it, a third for some distance, and an eighth for far away."""
    mo = simpler()
    corner = np.repeat(chart, 3)
    middle = np.array([f.P[corner == k].mean(0) for k in range(chart.max() + 1)])
    drop, seen = set(), []
    for k in range(chart.max() + 1):  # strands lie there twice, once for each side
        if shows[k] in (STRANDS, GLASS):
            key = (np.round(middle[k] / .0008).astype(int).tolist(), int((chart == k).sum()))
            if key in seen:
                drop.add(k)
            seen.append(key)
    W = f.W.copy()
    best = np.argsort(-W, 1)[:, :4]
    w = np.take_along_axis(W, best, 1)
    w = np.round(w / w.sum(1, keepdims=True) * 255).astype(int)
    w[:, 0] += 255 - w.sum(1)
    best = np.where(w > 0, best, 0)
    uv = np.round(np.clip(new / EDGE * [1, -1] + [0, 1], 0, 1) * 65535).astype(int)  # from the bottom, as the program reads it
    P, N = np.round(f.P / 2 * 32767).astype(int), np.round(np.clip(f.N, -1, 1) * 127).astype(int)
    part = shows[corner]
    out = []
    for level, goal in ((0, None), (1, 2300), (2, 900)):
        left = np.array([k for k in range(chart.max() + 1) if k not in drop and not (level and shows[k] == MOUTH) and not (
            level > 1 and shows[k] == GLASS)])
        keep = np.isin(chart, left)
        m = np.repeat(keep, 3)
        row = np.concatenate([P[m], N[m], uv[m], part[m][:, None], best[m], w[m]], 1)
        # equal corners are one point; from afar small differences of direction do not count
        look = row.copy()
        if level:
            look[:, 3:6] = np.round(look[:, 3:6] / 32)
            look[:, 6:8] //= 24
        _, first, back = np.unique(look, axis=0, return_index=True, return_inverse=True)
        rows, index = row[first], back.ravel().astype('u4')
        if goal:
            pos, near = (rows[:, :3] / 32767 * 2).astype('f4'), (rows[:, 3:6] / 127).astype('f4')
            soft = np.concatenate([near * .5, (rows[:, 6:8] / 65535).astype('f4') * 1.5], 1).astype('f4')
            soft = np.ascontiguousarray(soft)

            def fewer(some, goal):
                for error in (.01, .03, .08, .2):
                    to = np.zeros(len(some), 'u4')
                    n = mo.simplify_with_attributes(to, some, np.ascontiguousarray(pos), soft, np.ones(5, 'f4'),
                                                    target_index_count=goal * 3, target_error=error, options=mo.SIMPLIFY_PRUNE)
                    if n <= goal * 3 * 1.05:
                        break
                return to[:n]
            # the eyes by themselves: they would be lost, and leave holes
            eye = np.repeat(rows[index[::3], 8] == EYE, 3)
            index = np.concatenate([fewer(index[~eye], goal), fewer(index[eye], 260 if level == 1 else 40)])
        t = index.reshape(-1, 3)
        t = t[(t[:, 0] != t[:, 1]) & (t[:, 1] != t[:, 2]) & (t[:, 0] != t[:, 2])]
        thin = np.isin(rows[t[:, 0], 8], (STRANDS, GLASS))
        solid, thin = t[~thin], t[thin]
        parts = []
        for q in (solid, thin):
            if len(q):
                to = np.zeros(q.size, 'u4')
                mo.optimize_vertex_cache(to, q.ravel().astype('u4'), q.size, len(rows))
                q = to.reshape(-1, 3)
            parts.append(q)
        t = np.concatenate(parts)
        order = list(dict.fromkeys(t.ravel().tolist()))
        to = np.zeros(len(rows), int)
        to[order] = np.arange(len(order))
        out.append((rows[order], to[t], len(parts[0])))
    return out


# ---- movements
WALK, STAND, TALK, LISTEN, SIT, PHONE = range(6)
MOVES = [  # sex, what, recording, pictures: a number for one round, or so many a second
    ('m', WALK, 'xy/m_walk_neutral', 30), ('m', WALK, 'xy/m_walk_neutral_01', 32), ('m', WALK, 'xy/m_walk_slow_01', 36),
    ('f', WALK, 'xy/f_walk_neutral_02', 32), ('f', WALK, 'xy/f_walk_neutral_01', 32), ('f', WALK, 'xy/f_walk_neutral_03', 36),
    ('m', STAND, 'static/m_idle_neutral_02', 8.), ('m', STAND, 'static/m_idle_neutral_07', 10.),
    ('m', STAND, 'static/m_idle_look_around_01', 10.),
    ('f', STAND, 'static/f_idle_neutral_01', 8.), ('f', STAND, 'static/f_idle_neutral_05', 10.),
    ('f', STAND, 'static/f_idle_look_around_01', 10.),
    ('m', TALK, 'static/m_gestic_talk_neutral_01', 12.), ('m', TALK, 'static/m_gestic_talk_relaxed_01', 12.),
    ('f', TALK, 'static/f_gestic_talk_neutral_01', 12.), ('f', TALK, 'static/f_gestic_talk_relaxed_01', 12.),
    ('m', LISTEN, 'static/m_gestic_listen_neutral_01', 8.), ('f', LISTEN, 'static/f_gestic_listen_neutral_01', 8.),
    ('m', SIT, 'static/m_sit_chair_idle_neutral_01', 8.), ('m', SIT, 'static/m_sit_chair_idle_relaxed_01', 8.),
    ('f', SIT, 'static/f_sit_chair_idle_neutral_02', 8.), ('f', SIT, 'static/f_sit_chair_idle_relaxed_01', 8.),
    ('m', PHONE, 'static/m_cell_phone_talk_01', 8.)]


def recording(root, name):
    return os.path.join(root, 'Assets', 'Animations', 'all_animations_max_motextr_' + name + '.max.fbx')


def quaternion(m):
    from scipy.spatial.transform import Rotation
    return Rotation.from_matrix(m).as_quat()


# How far a hand at rest bends its fingers at their three joints, in degrees, from the forefinger to the little one. In the
# recordings they stay nearly straight.
CURL = {'1': (28, 30, 14), '2': (33, 37, 18), '3': (36, 43, 22), '4': (37, 42, 24)}


def relaxed(root):
    """How the fingers lie against each other while somebody walks."""
    from scipy.spatial.transform import Rotation
    f = fbx.File(recording(root, 'xy/m_walk_neutral_01'))
    g, _ = f.moved(count=8)
    out = {}
    for n in g:
        if 'Finger' in n and 'Nub' not in n:
            q = np.swapaxes(g[f.parent[n]][:, :3, :3], 1, 2) @ g[n][:, :3, :3]
            u, _, v = np.linalg.svd(q.mean(0))
            out[n] = u @ v
            digit, joint = n.split('Finger')[1][0], int(n.split('Finger')[1][1:] or 0)
            if digit in CURL:
                e = Rotation.from_matrix(out[n]).as_euler('zyx', degrees=True)
                e[0] = np.copysign(CURL[digit][joint], e[0])
                out[n] = Rotation.from_euler('zyx', e, degrees=True).as_matrix()
    return out


def movement(root, name, rate):
    """Turns of the bones against the ones that carry them, the way of the hips, how long it takes and how far it leads."""
    f = fbx.File(recording(root, name))
    g, seconds = f.moved(count=rate) if isinstance(rate, int) else f.moved(rate=rate)
    q = []
    for k in range(RECORDED):
        m = g[FROM[k]][:, :3, :3]
        if OVER[k] >= 0:
            m = np.swapaxes(g[FROM[OVER[k]]][:, :3, :3], 1, 2) @ m
        a = quaternion(m)
        for t in range(1, len(a)):  # the short way from one to the next
            if a[t] @ a[t - 1] < 0:
                a[t] = -a[t]
        q.append(a)
    hips = g[FROM[0]][:, :3, 3] / 100
    way = 0.0
    if isinstance(rate, int):  # the walk leads straight on: what is left are the sways
        way = float(fit(hips[:, 2]))
        hips = hips - np.outer(np.arange(len(hips)) / len(hips) * way, [0, 0, 1])
    hips = hips - [hips[:, 0].mean(), 0, hips[:, 2].mean()]
    leg = sum(np.linalg.norm(g[FROM[NAME.index(a)]][0, :3, 3] - g[FROM[NAME.index(b)]][0, :3, 3])
              for a, b in (('thighL', 'calfL'), ('calfL', 'footL'))) / 100
    return np.stack(q, 1), hips, seconds, way, leg


def fit(z):
    """How far one round of a walk leads, from its pictures without the last one."""
    n = len(z)
    t = np.arange(n) / n
    a = np.stack([t, np.ones(n)] + [h(2 * np.pi * k * t) for k in (1, 2, 3) for h in (np.sin, np.cos)], 1)
    return np.linalg.lstsq(a, z, rcond=None)[0][0]


def soles(f, q, hips, leg):
    """How high the soles of a figure are above the ground, on average, while it moves like a recording."""
    held = f.W[:, [NAME.index(b + s) for b in ('foot', 'toe') for s in 'LR']].sum(1) > .5
    _, first = np.unique(f.P[held], axis=0, return_index=True)
    P, W = f.P[held][first], f.W[held][first]
    from scipy.spatial.transform import Rotation
    low = []
    for k in range(0, len(q), 3):
        turn, at, skin = [], [], 0
        for b in range(RECORDED):
            r, o = Rotation.from_quat(q[k, b]).as_matrix(), OVER[b]
            turn.append(r if o < 0 else turn[o] @ r)
            at.append(hips[k] * f.leg / leg if o < 0 else at[o] + turn[o] @ f.turn[o].T @ (f.pivot[b] - f.pivot[o]))
            m = turn[b] @ f.turn[b].T
            skin = skin + W[:, b, None] * (P @ m.T + at[b] - m @ f.pivot[b])
        low.append(skin[:, 1].min())
    return float(np.mean(low))


# ---- the file
def planes(x, kind):
    """Columns of whole numbers, each as the steps from one row to the next, low bytes first, then high ones: that packs well."""
    x = np.asarray(x).astype(np.int64)
    step = np.diff(x, axis=0, prepend=np.zeros((1, x.shape[1]), np.int64)).T.ravel()
    if kind == 1:
        return (step & 255).astype('u1').tobytes()
    return (step & 255).astype('u1').tobytes() + (step >> 8 & 255).astype('u1').tobytes()


def write(path, figures, moves):
    """src/people.cpp reads this."""
    with open(path, 'wb') as f:
        f.write(struct.pack('<4s4I', b'VVP2', len(figures), len(moves), len(BONES), RECORDED))
        f.write(bytes(x & 255 for x in OVER))
        for (sex, what, _, _), (q, hips, seconds, way, leg) in moves:
            f.write(struct.pack('<2B H 3f', sex == 'f', what, len(q), seconds, way, leg))
            f.write(planes(np.round(hips * 8192), 2))
            f.write(planes(np.round(q.reshape(len(q), -1) * 8191), 2))
        for number, (who, f_, levels, mean) in enumerate(figures):
            f.write(struct.pack('<2B H 6f', who.sex == 'f', 'Child' in who.path, number, f_.height, f_.leg, f_.ground, *mean))
            f.write(f_.pivot.astype('<f4').tobytes())
            f.write(quaternion(f_.turn[:RECORDED]).astype('<f4').tobytes())
            for rows, t, solid in levels:
                assert len(rows) < 65536
                f.write(struct.pack('<3I', len(rows), len(t), solid))
                f.write(planes(rows[:, :3], 2) + planes(rows[:, 3:6], 1) + planes(rows[:, 6:8], 2) + planes(rows[:, 8:9], 1))
                f.write(planes(rows[:, 9:13], 1) + planes(rows[:, 13:17], 1))
                f.write(planes(t, 2))
    return os.path.getsize(path)


def make(job):
    """One figure from the library to the finished pictures and models."""
    root, number, who, fingers, walks = job
    f = Figure(root, who.path, fingers)
    f.ground = -np.mean([soles(f, *w) for w in walks[who.sex]])
    f.weld = np.unique(f.weld + np.repeat(f.material, 3) * 1000000, return_inverse=True)[1].ravel()
    chart = charts(f.uv, f.weld)
    same = twins(f, chart)
    corner = np.repeat(chart, 3)
    wish = np.ones(chart.max() + 1)  # the face is drawn finer, and what nobody sees coarser
    for k in range(len(wish)):
        kind, m = f.kind(f.material[chart == k][0]), corner == k
        if kind == 'head':
            eye = f.W[m][:, [NAME.index('eyeL'), NAME.index('eyeR')]].sum(1).mean() > .9
            mouth = f.uv[m][:, 0].max() < .2 and f.uv[m][:, 1].max() < .4
            wish[k] = 3.5 if eye else .6 if mouth else 1.7
        elif kind == 'strands':
            wish[k] = 1.1
        elif f.P[m][:, 1].max() < .05:
            wish[k] = .55
    lead, new, density = lay_out(f, chart, same, wish)
    piece, where = painted(new, chart, f.P)
    colour, cover, bump = paint(f, chart, lead, piece)
    marks, shows, mean = marked(who, f, chart, piece, where, colour, cover)
    colour, marks, bump = spread(piece, colour, marks, bump)
    name = f'folk_{number}'
    size = (save(name + '_c', colour, EDGE, 80) + save(name + '_a', marks, EDGE, 76)
            + save(name + '_n', bump * .5 + .5, EDGE // 2, 80, fine=True))
    levels = models(f, chart, shows, new)
    print(f'{number:2} {who.path}: {density:.0f} dots a metre, {size // 1024} KB,', *(len(t) for _, t, _ in levels), 'triangles', flush=True)
    for unused in ('uv', 'weld', 'point', 'P', 'N', 'W', 'material'):
        delattr(f, unused)
    return who, f, levels, mean


def main():
    a = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    a.add_argument('library', nargs='?', help='folder of Microsoft-Rocketbox')
    a.add_argument('--files', action='store_true', help='names the files of the library that are needed')
    a = a.parse_args()
    if a.files:
        for w in PEOPLE:
            print(f'/Assets/Avatars/{w.path}/Export/{os.path.basename(w.path)}.fbx')
            for t in ('body_color', 'head_color', 'opacity_color', 'body_normal', 'head_normal'):
                print(f'/Assets/Avatars/{w.path}/Textures/*_{t}.tga')
        for m in MOVES:
            print('/Assets/Animations/all_animations_max_motextr_' + m[2] + '.max.fbx')
        print('/LICENSE.md')
        return
    if not a.library:
        sys.exit('give the folder of Microsoft-Rocketbox, see the top of this file')
    from concurrent.futures import ProcessPoolExecutor
    fingers = relaxed(a.library)
    moves = [(m, movement(a.library, m[2], m[3])) for m in MOVES]
    with ProcessPoolExecutor(min(os.cpu_count() or 1, 4)) as pool:
        walks = {s: [(q, hips, leg) for m, (q, hips, _, _, leg) in moves if m[:2] == (s, WALK)] for s in 'mf'}
        figures = list(pool.map(make, [(a.library, k, w, fingers, walks) for k, w in enumerate(PEOPLE)]))
    path = os.path.normpath(os.path.join(DATA, 'people.bin'))
    print(path, write(path, figures, moves) // 1024, 'KB,', len(moves), 'recordings')


if __name__ == '__main__':
    main()
