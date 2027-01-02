"""Writes rocket.gltf. Run from this directory: python3 make_rocket.py"""

import base64
import json
import math
import struct
import zlib

SEGMENTS = 32


def png(width, height, pixel):
    """An 8-bit RGB PNG whose pixel (x, y) is pixel(x, y); y counts down from the top."""

    def chunk(kind, data):
        return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data))

    rows = b"".join(b"\0" + b"".join(bytes(pixel(x, y)) for x in range(width)) for y in range(height))
    header = struct.pack(">IIBBBBB", width, height, 8, 2, 0, 0, 0)
    return b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", header) + chunk(b"IDAT", zlib.compress(rows, 9)) + chunk(b"IEND", b"")


def hull_colour(x, y):
    # From the top: a red nose, a white upper body, a blue band and a white lower body.
    if y < 20:
        return (205, 45, 40)
    if 40 <= y < 46:
        return (40, 80, 190)
    return (235, 235, 225)


def lathe(profile):
    """Turns (radius, height, v) rings around the Y axis. Each pair of rings gets its own vertices and flat slope."""
    positions, normals, uvs, indices = [], [], [], []
    for (r0, y0, v0), (r1, y1, v1) in zip(profile, profile[1:]):
        slope = math.hypot(r1 - r0, y1 - y0)
        out, up = (y1 - y0) / slope, (r0 - r1) / slope
        first = len(positions)
        for i in range(SEGMENTS + 1):
            angle = 2 * math.pi * i / SEGMENTS
            s, c = math.sin(angle), math.cos(angle)
            for r, y, v in ((r0, y0, v0), (r1, y1, v1)):
                positions.append((r * s, y, r * c))
                normals.append((out * s, up, out * c))
                uvs.append((i / SEGMENTS, v))
        for i in range(SEGMENTS):
            a, b = first + 2 * i, first + 2 * i + 2
            indices += [a, b, b + 1, b + 1, a + 1, a]
    return positions, normals, uvs, indices


def prism(outline, half):
    """Extrudes a counter-clockwise outline in the XY plane to z = -half..half, with flat faces."""
    positions, normals, uvs, indices = [], [], [], []

    def face(points, normal):
        first = len(positions)
        positions.extend(points)
        normals.extend([normal] * len(points))
        uvs.extend([(0.0, 0.0)] * len(points))
        for i in range(1, len(points) - 1):
            indices.extend([first, first + i, first + i + 1])

    face([(x, y, half) for x, y in outline], (0, 0, 1))
    face([(x, y, -half) for x, y in reversed(outline)], (0, 0, -1))
    for (x0, y0), (x1, y1) in zip(outline, outline[1:] + outline[:1]):
        length = math.hypot(x1 - x0, y1 - y0)
        normal = ((y1 - y0) / length, (x0 - x1) / length, 0)
        face([(x0, y0, -half), (x1, y1, -half), (x1, y1, half), (x0, y0, half)], normal)
    return positions, normals, uvs, indices


buffer = bytearray()
views, accessors = [], []


def accessor(data, fmt, component, kind, target, bounds=False):
    while len(buffer) % 4:
        buffer.append(0)
    packed = b"".join(struct.pack("<" + fmt, *item) for item in data)
    views.append({"buffer": 0, "byteOffset": len(buffer), "byteLength": len(packed), "target": target})
    buffer.extend(packed)
    entry = {"bufferView": len(views) - 1, "componentType": component, "count": len(data), "type": kind}
    if bounds:
        entry["min"] = [min(item[i] for item in data) for i in range(3)]
        entry["max"] = [max(item[i] for item in data) for i in range(3)]
    accessors.append(entry)
    return len(accessors) - 1


def primitive(shape, material):
    positions, normals, uvs, indices = shape
    return {
        "attributes": {
            "POSITION": accessor(positions, "3f", 5126, "VEC3", 34962, bounds=True),
            "NORMAL": accessor(normals, "3f", 5126, "VEC3", 34962),
            "TEXCOORD_0": accessor(uvs, "2f", 5126, "VEC2", 34962),
        },
        "indices": accessor([(i,) for i in indices], "H", 5123, "SCALAR", 34963),
        "material": material,
    }


# Rings from the bottom up, so that the faces point outwards. v runs down the image from the nose.
hull = lathe([(0.25, -0.9, 1.0), (0.45, -0.7, 0.9), (0.45, 0.45, 0.33), (0.34, 0.8, 0.31), (0.0, 1.35, 0.0)])
nozzle = lathe([(0.3, -1.15, 1.0), (0.18, -0.9, 0.0)])
window = prism([(0.16 * math.cos(a * math.pi / 8), 0.16 * math.sin(a * math.pi / 8)) for a in range(16)], 0.03)
fin = prism([(0.4, -0.75), (0.85, -1.15), (0.85, -0.65), (0.42, -0.15)], 0.04)

# Fins at the four quarters. The window sits on the +Z side of the hull.
fins = []
for quarter in range(4):
    half_angle = (quarter * 90 + 45) * math.pi / 360
    fins.append({"mesh": 2, "rotation": [0.0, math.sin(half_angle), 0.0, math.cos(half_angle)]})

image = png(8, 64, hull_colour)
document = {
    "asset": {"version": "2.0", "generator": "Nebulous make_rocket.py"},
    "scene": 0,
    "scenes": [{"nodes": [0]}],
    "nodes": [{"name": "rocket", "children": [1, 2, 3, 4, 5, 6]}, {"mesh": 0}, {"mesh": 1, "translation": [0, 0.2, 0.45]}]
    + fins,
    "meshes": [
        {"name": "hull", "primitives": [primitive(hull, 0), primitive(nozzle, 2)]},
        {"name": "window", "primitives": [primitive(window, 1)]},
        {"name": "fin", "primitives": [primitive(fin, 2)]},
    ],
    "materials": [
        {"name": "hull", "pbrMetallicRoughness": {"baseColorTexture": {"index": 0}}},
        {"name": "glass", "pbrMetallicRoughness": {"baseColorFactor": [0.25, 0.65, 0.95, 1.0]}},
        {"name": "fins", "pbrMetallicRoughness": {"baseColorFactor": [0.85, 0.2, 0.15, 1.0]}},
    ],
    "textures": [{"source": 0}],
    "images": [{"uri": "data:image/png;base64," + base64.b64encode(image).decode()}],
    "accessors": accessors,
    "bufferViews": views,
}
document["buffers"] = [
    {"byteLength": len(buffer), "uri": "data:application/octet-stream;base64," + base64.b64encode(buffer).decode()}
]

with open("rocket.gltf", "w", newline="\n") as out:
    json.dump(document, out, separators=(",", ":"))
    out.write("\n")
