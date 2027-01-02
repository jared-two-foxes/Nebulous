"""Writes character.gltf, an artist's wooden posing doll that waves. Run from this directory:
python3 make_character.py"""

import base64
import json
import math
import struct
import zlib

SEGMENTS = 20

# The doll is eight heads tall, the usual figure-drawing scale: a head is HEAD high, the feet are at FLOOR, the legs
# are about half the height and the hands reach the middle of the thighs.
FLOOR, HEAD = -1.36, 0.333

# name, parent, position in model space when bound
JOINTS = [
    ("hips", None, (0.0, 0.07, 0.0)),
    ("spine", "hips", (0.0, 0.27, 0.0)),
    ("neck", "spine", (0.0, 0.87, 0.0)),
    ("head", "neck", (0.0, 0.98, 0.0)),
    ("shoulder_l", "spine", (-0.31, 0.75, 0.0)),
    ("elbow_l", "shoulder_l", (-0.31, 0.3, 0.0)),
    ("wrist_l", "elbow_l", (-0.31, -0.08, 0.0)),
    ("shoulder_r", "spine", (0.31, 0.75, 0.0)),
    ("elbow_r", "shoulder_r", (0.31, 0.3, 0.0)),
    ("wrist_r", "elbow_r", (0.31, -0.08, 0.0)),
    ("leg_l", "hips", (-0.125, -0.03, 0.0)),
    ("knee_l", "leg_l", (-0.125, -0.64, 0.0)),
    ("ankle_l", "knee_l", (-0.125, -1.25, 0.0)),
    ("leg_r", "hips", (0.125, -0.03, 0.0)),
    ("knee_r", "leg_r", (0.125, -0.64, 0.0)),
    ("ankle_r", "knee_r", (0.125, -1.25, 0.0)),
]
INDEX = {name: i for i, (name, _, _) in enumerate(JOINTS)}


class Shape:
    """Rigid wooden parts, each moved by one joint."""

    def __init__(self):
        self.positions, self.normals, self.uvs, self.joints, self.weights, self.indices = [], [], [], [], [], []

    def turned(self, joint, profile, x=0.0, z=0.0, wide=1.0, deep=1.0):
        """A lathed part: rings of (y, radius) from the bottom up around a vertical axis at (x, z), with the
        cross-section stretched by wide along X and deep along Z."""
        first = len(self.positions)
        for k, (y, r) in enumerate(profile):
            (y0, r0), (y1, r1) = profile[max(k - 1, 0)], profile[min(k + 1, len(profile) - 1)]
            length = math.hypot(y1 - y0, r1 - r0)
            out, up = (y1 - y0) / length, (r0 - r1) / length
            for i in range(SEGMENTS + 1):
                angle = 2 * math.pi * i / SEGMENTS
                s, c = math.sin(angle), math.cos(angle)
                normal = (out * s / wide, up, out * c / deep)
                size = math.hypot(*normal)
                self.positions.append((x + wide * r * s, y, z + deep * r * c))
                self.normals.append(tuple(v / size for v in normal))
                self.uvs.append((i / SEGMENTS, y * 0.8))
                self.joints.append((INDEX[joint], 0, 0, 0))
                self.weights.append((1.0, 0.0, 0.0, 0.0))
        row = SEGMENTS + 1
        for k in range(len(profile) - 1):
            for i in range(SEGMENTS):
                p = first + k * row + i
                q = p + row
                self.indices += [p, p + 1, q + 1, q + 1, q, p]

    def ball(self, joint, centre, rx, ry=None, rz=None):
        """An ellipsoid, round by default."""
        x, y, z = centre
        ry, rz = ry or rx, rz or rx
        rings = 10
        profile = [
            (y - ry * math.cos(math.pi * k / rings), max(math.sin(math.pi * k / rings), 0.001)) for k in range(rings + 1)
        ]
        self.turned(joint, profile, x, z, rx, rz)


def limb(bottom, top, low, belly, high):
    """A tapered segment from bottom to top: its radius at each end and at the swell between, with rounded ends."""
    profile = [(bottom, 0.001), (bottom + 0.006, low * 0.7), (bottom + 0.025, low)]
    for k in range(1, 6):
        t = k / 6
        radius = (1 - t) ** 2 * low + 2 * t * (1 - t) * (2 * belly - (low + high) / 2) + t ** 2 * high
        profile.append((bottom + 0.025 + (top - bottom - 0.05) * t, radius))
    return profile + [(top - 0.025, high), (top - 0.006, high * 0.7), (top, 0.001)]


body, balls = Shape(), Shape()

# Torso, neck and head.
body.turned("hips", limb(-0.07, 0.21, 0.09, 0.17, 0.125), deep=0.7)
balls.ball("spine", (0.0, 0.27, 0.0), 0.095, 0.08, 0.08)
body.turned("spine", [(0.325, 0.001), (0.335, 0.085), (0.38, 0.118), (0.47, 0.14), (0.57, 0.18), (0.67, 0.222),
                      (0.75, 0.237), (0.8, 0.218), (0.835, 0.165), (0.857, 0.085), (0.862, 0.001)], deep=0.64)
balls.ball("neck", (0.0, 0.87, 0.0), 0.048)
body.turned("neck", limb(0.875, 0.995, 0.046, 0.042, 0.046))
top = FLOOR + 8 * HEAD
chin = top - HEAD
body.turned("head", [(chin + HEAD * h, r) for h, r in [(0.0, 0.001), (0.04, 0.045), (0.15, 0.08), (0.33, 0.108),
                                                       (0.55, 0.124), (0.73, 0.118), (0.87, 0.09), (0.96, 0.048),
                                                       (1.0, 0.001)]], deep=1.1)

for side, sign in (("l", -1), ("r", 1)):
    arm = 0.31 * sign
    balls.ball("spine", (arm - 0.035 * sign, 0.75, 0.0), 0.075)
    body.turned("shoulder_" + side, limb(0.33, 0.74, 0.042, 0.063, 0.052), arm)
    balls.ball("elbow_" + side, (arm, 0.3, 0.0), 0.046)
    body.turned("elbow_" + side, limb(-0.052, 0.268, 0.029, 0.054, 0.044), arm)
    balls.ball("wrist_" + side, (arm, -0.08, 0.0), 0.032)
    body.ball("wrist_" + side, (arm, -0.205, 0.0), 0.046, 0.105, 0.025)
    body.ball("wrist_" + side, (arm - 0.042 * sign, -0.17, 0.01), 0.018, 0.048, 0.018)

    leg = 0.125 * sign
    balls.ball("leg_" + side, (leg, -0.03, 0.0), 0.08)
    body.turned("leg_" + side, limb(-0.59, -0.09, 0.058, 0.094, 0.102), leg)
    balls.ball("knee_" + side, (leg, -0.64, 0.0), 0.058)
    body.turned("knee_" + side, limb(-1.215, -0.69, 0.036, 0.072, 0.056), leg)
    balls.ball("ankle_" + side, (leg, -1.25, 0.0), 0.037)
    body.ball("ankle_" + side, (leg, FLOOR + 0.048, 0.06), 0.068, 0.048, 0.15)


def wood(width, height):
    """A PNG of pale wood whose grain runs up the parts and joins up around them."""

    def chunk(kind, data):
        return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data))

    rows = bytearray()
    for y in range(height):
        rows.append(0)
        for x in range(width):
            u, v = 2 * math.pi * x / width, 2 * math.pi * y / height
            grain = 0.5 + 0.5 * math.sin(11 * u + 2.2 * math.sin(2 * u + v) + 1.3 * math.sin(3 * u - v))
            fine = 0.5 + 0.5 * math.sin(47 * u + 1.5 * math.sin(5 * u + 2 * v))
            shade = 1.0 - 0.09 * grain ** 3 - 0.025 * fine
            rows.extend(round(c * shade) for c in (236, 196, 142))
    header = struct.pack(">IIBBBBB", width, height, 8, 2, 0, 0, 0)
    return b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", header) + chunk(b"IDAT", zlib.compress(bytes(rows), 9)) + chunk(b"IEND", b"")


buffer = bytearray()
views, accessors = [], []


def accessor(data, fmt, component, kind, bounds=False, normalized=False):
    while len(buffer) % 4:
        buffer.append(0)
    packed = b"".join(struct.pack("<" + fmt, *item) for item in data)
    views.append({"buffer": 0, "byteOffset": len(buffer), "byteLength": len(packed)})
    buffer.extend(packed)
    entry = {"bufferView": len(views) - 1, "componentType": component, "count": len(data), "type": kind}
    if normalized:
        entry["normalized"] = True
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
            "TEXCOORD_0": accessor(shape.uvs, "2f", 5126, "VEC2"),
            "JOINTS_0": accessor(shape.joints, "4B", 5121, "VEC4"),
            "WEIGHTS_0": accessor([tuple(round(255 * w) for w in item) for item in shape.weights], "4B", 5121, "VEC4", normalized=True),
        },
        "indices": accessor([(i,) for i in shape.indices], "H", 5123, "SCALAR"),
        "material": material,
    }


primitives = [primitive(body, 0), primitive(balls, 1)]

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
        "shoulder_r": lambda p: turn(Z, 112 + 8 * sway(p, 2)),
        "elbow_r": lambda p: turn(Z, 58 + 30 * sway(p, 2)),
        "wrist_r": lambda p: turn(Z, 20 * math.sin(4 * math.pi * p - 0.9)),
        "shoulder_l": lambda p: turn(Z, -16 - 4 * sway(p)),
        "elbow_l": lambda p: turn(Z, 8 + 3 * sway(p)),
        "spine": lambda p: turn(Z, 4 * sway(p)),
        "neck": lambda p: turn(Z, -6 * sway(p)),
        "head": lambda p: turn(Z, -7 - 5 * sway(p)),
        "leg_l": lambda p: turn(Z, -4),
        "leg_r": lambda p: turn(Z, 4),
        "ankle_l": lambda p: turn(Z, 4),
        "ankle_r": lambda p: turn(Z, -4),
    },
    {"hips": lambda p: (hips[0], hips[1] + 0.015 * sway(p, 2), hips[2])},
)
march = animation(
    "march",
    1.2,
    {
        "leg_l": lambda p: turn(X, -35 * max(sway(p), 0.0)),
        "knee_l": lambda p: turn(X, 60 * max(sway(p), 0.0)),
        "ankle_l": lambda p: turn(X, -20 * max(sway(p), 0.0)),
        "leg_r": lambda p: turn(X, -35 * max(-sway(p), 0.0)),
        "knee_r": lambda p: turn(X, 60 * max(-sway(p), 0.0)),
        "ankle_r": lambda p: turn(X, -20 * max(-sway(p), 0.0)),
        "shoulder_l": lambda p: turn(X, 30 * sway(p)),
        "elbow_l": lambda p: turn(X, -15 - 12 * sway(p)),
        "shoulder_r": lambda p: turn(X, -30 * sway(p)),
        "elbow_r": lambda p: turn(X, -15 + 12 * sway(p)),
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
        {"name": "wood", "pbrMetallicRoughness": {"baseColorTexture": {"index": 0}}},
        {
            "name": "joints",
            "pbrMetallicRoughness": {"baseColorTexture": {"index": 0}, "baseColorFactor": [0.66, 0.5, 0.38, 1.0]},
        },
    ],
    "textures": [{"source": 0}],
    "images": [
        {"mimeType": "image/png", "uri": "data:image/png;base64," + base64.b64encode(wood(256, 128)).decode()}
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
