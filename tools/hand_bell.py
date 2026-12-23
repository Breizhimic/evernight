"""Cloche à main du joueur : assets/models/props/hand_bell.glb.

    python tools/hand_bell.py

Un profil tourné autour de l'axe y (bronze) et un manche (bois), sans
texture : l'origine est là où la main serre, la bouche de la cloche en bas.
Grossie d'environ deux fois, pour se lire une fois convertie en symboles.
"""

import json
import math
import struct
from pathlib import Path

OUT = Path(__file__).resolve().parent.parent / "assets" / "models" / "props" / "hand_bell.glb"
SIDES = 20
# (rayon, hauteur), de haut en bas.
HANDLE = [(0.0, 0.16), (0.06, 0.13), (0.045, 0.05), (0.045, -0.08), (0.07, -0.12)]
BELL = [(0.0, -0.10), (0.10, -0.12), (0.16, -0.18), (0.18, -0.30), (0.21, -0.42), (0.28, -0.52), (0.31, -0.58), (0.27, -0.58), (0.0, -0.50)]
MATERIALS = [("bois", (0.30, 0.17, 0.09)), ("bronze", (0.95, 0.66, 0.24))]


def lathe(profile):
    """Sommets à facettes (une normale par face), prêts en triangles."""
    points, normals = [], []
    for (r0, y0), (r1, y1) in zip(profile, profile[1:]):
        length = math.hypot(r1 - r0, y1 - y0)
        nr, ny = (y0 - y1) / length, (r1 - r0) / length   # vers l'extérieur
        for i in range(SIDES):
            a, b = 2 * math.pi * i / SIDES, 2 * math.pi * (i + 1) / SIDES
            corner = lambda r, y, t: (r * math.sin(t), y, r * math.cos(t))
            quad = [(r0, y0, a), (r1, y1, a), (r1, y1, b), (r0, y0, a), (r1, y1, b), (r0, y0, b)]
            for r, y, t in quad:
                points.append(corner(r, y, t))
                normals.append((nr * math.sin(t), ny, nr * math.cos(t)))
    return points, normals


def main():
    blob, views, accessors, primitives = b"", [], [], []
    for material, profile in enumerate((HANDLE, BELL)):
        attributes = {}
        for name, rows in zip(("POSITION", "NORMAL"), lathe(profile)):
            data = b"".join(struct.pack("<3f", *row) for row in rows)
            views.append({"buffer": 0, "byteOffset": len(blob), "byteLength": len(data), "target": 34962})
            accessors.append({"bufferView": len(views) - 1, "componentType": 5126, "count": len(rows), "type": "VEC3",
                              "min": [min(r[k] for r in rows) for k in range(3)], "max": [max(r[k] for r in rows) for k in range(3)]})
            attributes[name] = len(accessors) - 1
            blob += data
        primitives.append({"attributes": attributes, "material": material})
    gltf = {
        "asset": {"version": "2.0", "generator": "tools/hand_bell.py"}, "scene": 0, "scenes": [{"nodes": [0]}],
        "nodes": [{"name": "hand_bell", "mesh": 0}], "meshes": [{"primitives": primitives}],
        "materials": [{"name": n, "pbrMetallicRoughness": {"baseColorFactor": [*c, 1.0], "metallicFactor": 0.0}} for n, c in MATERIALS],
        "buffers": [{"byteLength": len(blob)}], "bufferViews": views, "accessors": accessors,
    }
    text = json.dumps(gltf, separators=(",", ":")).encode()
    text += b" " * (-len(text) % 4)
    OUT.parent.mkdir(parents=True, exist_ok=True)
    OUT.write_bytes(struct.pack("<4sII", b"glTF", 2, 28 + len(text) + len(blob)) + struct.pack("<I4s", len(text), b"JSON") + text
                    + struct.pack("<I4s", len(blob), b"BIN\0") + blob)
    print("écrit", OUT.name, OUT.stat().st_size, "octets")


if __name__ == "__main__":
    main()
