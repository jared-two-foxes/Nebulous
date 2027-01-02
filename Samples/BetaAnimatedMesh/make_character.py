"""Writes character.gltf, a skinned figure that waves. Run from this directory: python3 make_character.py"""

import base64
import json
import math
import struct

SEGMENTS = 20

# name, parent, position in model space when bound
JOINTS = [
    ("hips", None, (0.0, -0.25, 0.0)),
    ("spine", "hips", (0.0, 0.1, 0.0)),
    ("head", "spine", (0.0, 0.7, 0.0)),
    ("shoulder_l", "spine", (-0.36, 0.52, 0.0)),
    ("elbow_l", "shoulder_l", (-0.36, 0.12, 0.0)),
    ("shoulder_r", "spine", (0.36, 0.52, 0.0)),
    ("elbow_r", "shoulder_r", (0.36, 0.12, 0.0)),
    ("leg_l", "hips", (-0.17, -0.3, 0.0)),
    ("knee_l", "leg_l", (-0.17, -0.78, 0.0)),
    ("leg_r", "hips", (0.17, -0.3, 0.0)),
    ("knee_r", "leg_r", (0.17, -0.78, 0.0)),
]
INDEX = {name: i for i, (name, _, _) in enumerate(JOINTS)}


class Shape:
    def __init__(self):
        self.positions, self.normals, self.joints, self.weights, self.indices = [], [], [], [], []

    def tube(self, x, profile, bind):
        """Rings of (y, radius) from the bottom up around a vertical axis at x. bind(y) gives two joints and the
        weight of the second."""
        first = len(self.positions)
        for k, (y, r) in enumerate(profile):
            (y0, r0), (y1, r1) = profile[max(k - 1, 0)], profile[min(k + 1, len(profile) - 1)]
            length = math.hypot(y1 - y0, r1 - r0)
            out, up = (y1 - y0) / length, (r0 - r1) / length
            a, b, w = bind(y)
            for i in range(SEGMENTS + 1):
                angle = 2 * math.pi * i / SEGMENTS
                s, c = math.sin(angle), math.cos(angle)
                self.positions.append((x + r * s, y, r * c))
                self.normals.append((out * s, up, out * c))
                self.joints.append((INDEX[a], INDEX[b], 0, 0))
                self.weights.append((1.0 - w, w, 0.0, 0.0))
        row = SEGMENTS + 1
        for k in range(len(profile) - 1):
            for i in range(SEGMENTS):
                p = first + k * row + i
                q = p + row
                self.indices += [p, p + 1, q + 1, q + 1, q, p]


def rigid(joint):
    return lambda y: (joint, joint, 0.0)


def bending(upper, lower, at, reach=0.12):
    """Upper above the joint, lower below, blended over reach to either side."""

    def bind(y):
        t = min(max((at + reach - y) / (2 * reach), 0.0), 1.0)
        return upper, lower, t * t * (3 - 2 * t)

    return bind


def capsule(bottom, top, radius, rings=14):
    """A profile with rounded ends."""
    profile = []
    for k in range(5):
        a = math.pi / 2 * k / 4
        profile.append((bottom + radius - radius * math.cos(a), max(radius * math.sin(a), 0.001)))
    inner_bottom, inner_top = bottom + radius, top - radius
    for k in range(1, rings):
        profile.append((inner_bottom + (inner_top - inner_bottom) * k / rings, radius))
    for k in range(5):
        a = math.pi / 2 * k / 4
        profile.append((top - radius + radius * math.sin(a), max(radius * math.cos(a), 0.001)))
    # A sphere has no straight part, which would otherwise repeat the middle ring.
    return [point for k, point in enumerate(profile) if k == 0 or math.dist(point, profile[k - 1]) > 1e-6]


skin, shirt, trousers = Shape(), Shape(), Shape()
shirt.tube(0.0, capsule(-0.36, 0.68, 0.29), bending("spine", "hips", -0.05, 0.18))
skin.tube(0.0, capsule(0.66, 1.22, 0.28, 4), rigid("head"))
for side, x in (("l", -0.36), ("r", 0.36)):
    shirt.tube(x, capsule(0.06, 0.6, 0.11), bending("shoulder_" + side, "elbow_" + side, 0.12))
    skin.tube(x, capsule(-0.36, 0.16, 0.095), rigid("elbow_" + side))
for side, x in (("l", -0.17), ("r", 0.17)):
    trousers.tube(x, capsule(-1.28, -0.22, 0.13, 24), bending("leg_" + side, "knee_" + side, -0.78))

buffer = bytearray()
views, accessors = [], []


def accessor(data, fmt, component, kind, bounds=False):
    while len(buffer) % 4:
        buffer.append(0)
    packed = b"".join(struct.pack("<" + fmt, *item) for item in data)
    views.append({"buffer": 0, "byteOffset": len(buffer), "byteLength": len(packed)})
    buffer.extend(packed)
    entry = {"bufferView": len(views) - 1, "componentType": component, "count": len(data), "type": kind}
    if bounds:
        entry["min"] = [min(item[i] for item in data) for i in range(len(data[0]))]
        entry["max"] = [max(item[i] for item in data) for i in range(len(data[0]))]
    accessors.append(entry)
    return len(accessors) - 1


def primitive(shape, material):
    return {
        "attributes": {
            "POSITION": accessor(shape.positions, "3f", 5126, "VEC3", True),
            "NORMAL": accessor(shape.normals, "3f", 5126, "VEC3"),
            "JOINTS_0": accessor(shape.joints, "4B", 5121, "VEC4"),
            "WEIGHTS_0": accessor(shape.weights, "4f", 5126, "VEC4"),
        },
        "indices": accessor([(i,) for i in shape.indices], "H", 5123, "SCALAR"),
        "material": material,
    }


primitives = [primitive(skin, 0), primitive(shirt, 1), primitive(trousers, 2)]

# Nodes: the mesh first, then one per joint, in the skin's order.
nodes = [{"name": "character", "mesh": 0, "skin": 0}]
for name, parent, position in JOINTS:
    above = JOINTS[INDEX[parent]][2] if parent else (0.0, 0.0, 0.0)
    nodes.append({"name": name, "translation": [round(position[k] - above[k], 6) for k in range(3)]})
for i, (_, parent, _) in enumerate(JOINTS):
    if parent:
        nodes[INDEX[parent] + 1].setdefault("children", []).append(i + 1)

binds = [(1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, -x, -y, -z, 1) for _, _, (x, y, z) in JOINTS]
inverse_bind = accessor(binds, "16f", 5126, "MAT4")


def turn(axis, degrees):
    half = math.radians(degrees) / 2
    s = math.sin(half)
    return (axis[0] * s, axis[1] * s, axis[2] * s, math.cos(half))


X, Z = (1, 0, 0), (0, 0, 1)


def animation(name, length, rotations, translations):
    """rotations and translations map a joint to a function of the phase, 0 to 1."""
    steps = 16
    phases = [k / steps for k in range(steps + 1)]
    times = accessor([(length * p,) for p in phases], "f", 5126, "SCALAR", True)
    samplers, channels = [], []
    for path, tracks, fmt, kind in (("rotation", rotations, "4f", "VEC4"), ("translation", translations, "3f", "VEC3")):
        for joint, value in tracks.items():
            output = accessor([value(p) for p in phases], fmt, 5126, kind)
            channels.append({"sampler": len(samplers), "target": {"node": INDEX[joint] + 1, "path": path}})
            samplers.append({"input": times, "output": output, "interpolation": "LINEAR"})
    return {"name": name, "samplers": samplers, "channels": channels}


def sway(p, turns=1):
    return math.sin(2 * math.pi * turns * p)


hips = nodes[INDEX["hips"] + 1]["translation"]
wave = animation(
    "wave",
    2.0,
    {
        "shoulder_r": lambda p: turn(Z, 135 + 8 * sway(p, 2)),
        "elbow_r": lambda p: turn(Z, 25 + 35 * sway(p, 2)),
        "shoulder_l": lambda p: turn(Z, -12 - 5 * sway(p)),
        "spine": lambda p: turn(Z, 4 * sway(p)),
        "head": lambda p: turn(Z, -8 * sway(p)),
    },
    {"hips": lambda p: (hips[0], hips[1] + 0.03 * sway(p, 2), hips[2])},
)
march = animation(
    "march",
    1.2,
    {
        "leg_l": lambda p: turn(X, -30 * max(sway(p), 0.0)),
        "knee_l": lambda p: turn(X, 55 * max(sway(p), 0.0)),
        "leg_r": lambda p: turn(X, -30 * max(-sway(p), 0.0)),
        "knee_r": lambda p: turn(X, 55 * max(-sway(p), 0.0)),
        "shoulder_l": lambda p: turn(X, 30 * sway(p)),
        "shoulder_r": lambda p: turn(X, -30 * sway(p)),
    },
    {"hips": lambda p: (hips[0], hips[1] + 0.04 * abs(sway(p)), hips[2])},
)

document = {
    "asset": {"version": "2.0", "generator": "Nebulous make_character.py"},
    "scene": 0,
    "scenes": [{"nodes": [0, 1]}],
    "nodes": nodes,
    "meshes": [{"name": "character", "primitives": primitives}],
    "skins": [{"joints": list(range(1, len(JOINTS) + 1)), "inverseBindMatrices": inverse_bind}],
    "animations": [wave, march],
    "materials": [
        {"name": "skin", "pbrMetallicRoughness": {"baseColorFactor": [0.9, 0.68, 0.52, 1.0]}},
        {"name": "shirt", "pbrMetallicRoughness": {"baseColorFactor": [0.2, 0.55, 0.85, 1.0]}},
        {"name": "trousers", "pbrMetallicRoughness": {"baseColorFactor": [0.3, 0.3, 0.38, 1.0]}},
    ],
    "accessors": accessors,
    "bufferViews": views,
}
document["buffers"] = [
    {"byteLength": len(buffer), "uri": "data:application/octet-stream;base64," + base64.b64encode(buffer).decode()}
]

with open("character.gltf", "w", newline="\n") as out:
    json.dump(document, out, separators=(",", ":"))
    out.write("\n")
