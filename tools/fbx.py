"""Reads what make_people.py needs out of binary FBX files: shapes, skins, skeletons and recorded movements."""

import struct
import zlib

import numpy as np

SECOND = 46186158000.0  # ticks


class Node:
    """A record of the file: its name, its values and the records inside it."""

    def __init__(self, name, values, inside):
        self.name, self.p, self.c = name, values, inside

    def get(self, name):
        return next((x for x in self.c if x.name == name), None)

    def __getitem__(self, name):
        found = self.get(name)
        if found is None:
            raise KeyError(name)
        return found


def read(path):
    with open(path, 'rb') as f:
        b = f.read()
    if b[:18] != b'Kaydara FBX Binary':
        raise ValueError(path + ' is no binary FBX file')
    head = '<QQQB' if struct.unpack_from('<I', b, 23)[0] >= 7500 else '<IIIB'
    size = struct.calcsize(head)
    single = {'Y': '<h', 'C': '<B', 'I': '<i', 'F': '<f', 'D': '<d', 'L': '<q'}
    many = {'f': '<f4', 'd': '<f8', 'l': '<i8', 'i': '<i4', 'b': 'u1'}

    def node(at):
        end, count, length, letters = struct.unpack_from(head, b, at)
        at += size
        if end == 0:
            return None, at
        name = b[at:at + letters].decode('latin1')
        at += letters
        values, q = [], at
        for _ in range(count):
            kind = chr(b[q])
            q += 1
            if kind in single:
                values.append(struct.unpack_from(single[kind], b, q)[0])
                q += struct.calcsize(single[kind])
            elif kind in many:
                n, packed, bytes_ = struct.unpack_from('<III', b, q)
                q += 12
                kept = bytes_ if packed else n * np.dtype(many[kind]).itemsize
                raw = b[q:q + kept]
                values.append(np.frombuffer(zlib.decompress(raw) if packed else raw, many[kind]))
                q += kept
            else:  # a name or raw bytes
                n = struct.unpack_from('<I', b, q)[0]
                values.append(b[q + 4:q + 4 + n])
                q += 4 + n
        at += length
        inside = []
        while at < end:
            child, at = node(at)
            if child is None:
                break
            inside.append(child)
        return Node(name, values, inside), end

    at, top = 27, []
    while at < len(b) - 160:
        found, at = node(at)
        if found is None:
            break
        top.append(found)
    return Node('', [], top)


def turned(degrees):
    """Matrices of turns about x, then y, then z."""
    x, y, z = np.radians(np.moveaxis(np.asarray(degrees, float), -1, 0))
    cx, sx, cy, sy, cz, sz = np.cos(x), np.sin(x), np.cos(y), np.sin(y), np.cos(z), np.sin(z)
    return np.stack([
        np.stack([cy * cz, sx * sy * cz - cx * sz, cx * sy * cz + sx * sz], -1),
        np.stack([cy * sz, sx * sy * sz + cx * cz, cx * sy * sz - sx * cz], -1),
        np.stack([-sy, sx * cy, cx * cy], -1)], -2)


class File:
    def __init__(self, path):
        self.root = read(path)
        self.id = {c.p[0]: c for c in self.root['Objects'].c if c.p and isinstance(c.p[0], int)}
        self.name = {i: c.p[1].split(b'\0')[0].decode('latin1').replace('Bip02', 'Bip01') for i, c in self.id.items() if len(c.p) > 1}
        self.over, self.under, self.role = {}, {}, {}
        for c in self.root['Connections'].c:
            child, parent = c.p[1], c.p[2]
            self.over.setdefault(child, []).append(parent)
            self.under.setdefault(parent, []).append(child)
            if c.p[0] == b'OP':
                self.role[(child, parent)] = c.p[3].decode()
        self.models = {i for i, c in self.id.items() if c.name == 'Model'}
        self.parent = {}
        for i in self.models:
            p = [q for q in self.over.get(i, []) if q in self.models]
            self.parent[self.name[i]] = self.name[p[0]] if p else None
        self.set = {}
        for i in self.models:
            p = self.id[i].get('Properties70')
            self.set[self.name[i]] = {x.p[0].decode(): x.p[4:] for x in p.c} if p else {}

    def bones(self):
        """For every bone of the skin: where it lies while the figure rests, what brings the skin into its own space, and which
        points it holds how firmly."""
        rest, own, held = {}, {}, {}
        for i, c in self.id.items():
            if c.name != 'Deformer' or c.p[2] != b'Cluster':
                continue
            bone = [x for x in self.under.get(i, []) if x in self.models]
            if not bone:
                continue
            name = self.name[bone[0]]
            rest[name] = c['TransformLink'].p[0].reshape(4, 4).T.copy()
            own[name] = c['Transform'].p[0].reshape(4, 4).T.copy()
            if c.get('Indexes'):
                held[name] = (c['Indexes'].p[0], c['Weights'].p[0])
        return rest, own, held

    def curves(self):
        out = {}
        for i, c in self.id.items():
            if c.name != 'AnimationCurveNode':
                continue
            for m in self.over.get(i, []):
                if m not in self.models:
                    continue
                for k in self.under.get(i, []):
                    if self.id[k].name == 'AnimationCurve':
                        out[(self.name[m], self.role.get((i, m), ''), self.role[(k, i)][-1])] = (
                            self.id[k]['KeyTime'].p[0] / SECOND, self.id[k]['KeyValueFloat'].p[0])
        return out

    def moved(self, rate=None, count=None):
        """Every bone in space at even steps from the first to the last picture: `rate` a second, or `count` in all without the last,
        which looks like the first."""
        curves = self.curves()
        first, last = min(t[0] for t, _ in curves.values()), max(t[-1] for t, _ in curves.values())
        n = count or max(2, int(round((last - first) * rate)))
        t = first + np.arange(n) * (last - first) / n
        out = {}

        def value(name, what, usual):
            base = self.set[name].get(what, usual)
            return np.stack([np.interp(t, *curves[(name, what, axis)]) if (name, what, axis) in curves
                             else np.full(n, float(base[k])) for k, axis in enumerate('XYZ')], -1)

        def go(name):
            if name in out:
                return out[name]
            own = self.set[name]
            m = np.zeros((n, 4, 4))
            m[:, 3, 3] = 1
            before, after = (turned(own.get(k, [0, 0, 0])) for k in ('PreRotation', 'PostRotation'))
            m[:, :3, :3] = before @ turned(value(name, 'Lcl Rotation', [0, 0, 0])) @ after.T
            m[:, :3, 3] = value(name, 'Lcl Translation', [0, 0, 0])
            out[name] = go(self.parent[name]) @ m if self.parent[name] else m
            return out[name]

        for name in self.parent:
            go(name)
        return out, last - first
