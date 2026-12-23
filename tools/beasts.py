"""Nouvelles bêtes du jeu, taillées dans le cheval et le loup de Quaternius (CC0).

    python tools/beasts.py            toutes
    python tools/beasts.py deer bear  certaines

Le modèle d'origine garde ses os, ses poids et ses animations ; ce script en
change les proportions : longueur des pattes, du tronc, de l'encolure et de la
tête, épaisseur de chaque partie, port de tête. Les os suivent (pose de repos et
translations des animations) : les pieds restent posés au sol, la bête qui broute
touche l'herbe. Il ajoute cornes, bois, défenses et queue (tubes portés par un
os), repeint des faces, ne garde qu'un exemplaire de chaque animation.

Repère de travail (« unités », comme dans le jeu) : x côté, y haut, z vers la
tête ; un cheval mesure 5,7 unités du museau à la queue.
"""

import json
import math
import struct
import sys
from pathlib import Path

import numpy as np

MODELS = Path(__file__).resolve().parent.parent / "assets" / "models"
AXES = np.array([[1.0, 0.0, 0.0], [0.0, 0.0, 1.0], [0.0, -1.0, 0.0]])   # brut -> (côté, haut, avant)
TYPES = {5121: np.uint8, 5123: np.uint16, 5125: np.uint32, 5126: np.float32}
SIZES = {"SCALAR": 1, "VEC2": 2, "VEC3": 3, "VEC4": 4, "MAT4": 16}
TRUNK = ("Back", "Torso", "Torso2", "Torso3")
NECK = ("Neck1", "Neck2", "Neck3")
# Animations : les noms attendus par le jeu (render::AnimalModel::Names).
CALLED = {"Idle_2_HeadLow": "Idle_Headlow", "Attack_Headbutt": "Attack", "Gallop_Jump": "Leap"}


def turn(q):
    x, y, z, w = q
    return np.array([[1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w)],
                     [2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w)],
                     [2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)]])


def quat_mul(a, b):
    ax, ay, az, aw = np.moveaxis(np.asarray(a, float), -1, 0)
    bx, by, bz, bw = b
    return np.stack([aw * bx + ax * bw + ay * bz - az * by, aw * by - ax * bz + ay * bw + az * bx,
                     aw * bz + ax * by - ay * bx + az * bw, aw * bw - ax * bx - ay * by - az * bz], -1)


class Beast:
    def __init__(self, source):
        data = (MODELS / source).read_bytes()
        n = struct.unpack_from("<I", data, 12)[0]
        self.gltf, self.bin = json.loads(data[20:20 + n]), data[28 + n:]
        g = self.gltf
        self.joints = g["skins"][0]["joints"]
        self.names = [g["nodes"][i]["name"] for i in self.joints]
        self.parent = {c: i for i, node in enumerate(g["nodes"]) for c in node.get("children", [])}
        binds = np.linalg.inv(self.read(g["skins"][0]["inverseBindMatrices"]).astype(float).reshape(-1, 4, 4).transpose(0, 2, 1))
        self.turns = binds[:, :3, :3]
        self.heads = 100.0 * binds[:, :3, 3] @ AXES.T
        self.parts = []   # matière, couleur, sommets, os, poids, triangles
        for p in g["meshes"][0]["primitives"]:
            a = p["attributes"]
            weights = self.read(a["WEIGHTS_0"]).astype(float)
            material = g["materials"][p["material"]]
            self.parts.append({"material": material["name"], "color": material["pbrMetallicRoughness"]["baseColorFactor"][:3],
                               "at": 100.0 * self.read(a["POSITION"]).astype(float) @ AXES.T, "joints": self.read(a["JOINTS_0"]).astype(int),
                               "weights": weights / weights.sum(1, keepdims=True), "faces": self.read(p["indices"]).reshape(-1, 3).astype(int)})
        self.carriage = []   # (os, degrés vers le bas, animations épargnées)

    def read(self, index):
        a = self.gltf["accessors"][index]
        v = self.gltf["bufferViews"][a["bufferView"]]
        kind, size = TYPES[a["componentType"]], SIZES[a["type"]]
        start = v.get("byteOffset", 0) + a.get("byteOffset", 0)
        return np.frombuffer(self.bin, kind, a["count"] * size, start).reshape(-1, size)

    def bone(self, name):
        return self.names.index(name)

    def weight(self, part, test):
        """Part de chaque sommet portée par les os dont le nom passe `test`."""
        chosen = np.array([bool(test(n)) for n in self.names])
        return (part["weights"] * chosen[part["joints"]]).sum(1)

    def reshape(self, legs=1.0, thigh=(1.0, 1.0), shin=(1.0, 1.0), trunk=(1.0, 1.0, 1.0), chest=1.0, neck=(1.0, 1.0, 1.0), head=(1.0, 1.0, 1.0),
                ears=(1.0, 1.0), tail=(1.0, 1.0), tuft=None, stance=1.0):
        """Proportions : (longueur, largeur, épaisseur) de chaque partie ;
        pattes : longueur `legs`, puis (largeur, épaisseur) de la cuisse et du
        bas ; chest : le poitrail par rapport à la croupe ; tuft : épaisseur du bout
        de la queue ; stance : écart des pattes gauche et droite."""
        old, new = self.heads, self.heads.copy()
        scale = np.ones(len(self.names))      # allongement de l'os qui mène à chacun
        shape = []                            # déformation des sommets portés par chacun
        for i, name in enumerate(self.names):
            up = self.parent.get(self.joints[i])
            up = self.joints.index(up) if up in self.joints else None
            leg = any(k in name for k in ("Leg", "Shoulder", "FF"))
            along, axis = (legs, (0.0, 1.0, 0.0))
            if name in TRUNK:
                grow = chest if name in ("Torso2", "Torso3") else 1.0
                along, axis, side, deep = trunk[0], (0.0, 0.0, 1.0), trunk[1] * grow, trunk[2] * grow
            elif name in NECK:
                along, side, deep = neck
                after = old[self.bone("Head" if name == "Neck3" else "Neck%d" % (int(name[4]) + 1))]
                axis = after - old[i]
            elif name == "Head":
                along, side, deep = head
                axis = (0.0, -0.45, 0.9)
            elif name.startswith("Ear"):
                along, side, deep = ears[0], ears[1], ears[1]
            elif name.startswith("Tail"):
                thick = tuft if tuft and int(name[4]) > 5 else tail[1]
                along, side, deep = tail[0], thick, thick
                following = "Tail%d" % (int(name[4]) + 1)
                axis = (old[self.bone(following)] - old[i]) if following in self.names else old[i] - old[self.bone("Tail%d" % (int(name[4]) - 1))]
            elif leg:
                side, deep = thigh if any(k in name for k in ("Upper", "Shoulder", "BackLeg.")) and "IK" not in name else shin
            else:   # racine du corps, repères
                side = deep = 1.0
            axis = np.array([0.0, axis[1], axis[2]]) / math.hypot(axis[1], axis[2])
            across = np.array([1.0, 0.0, 0.0])
            shape.append(along * np.outer(axis, axis) + side * np.outer(across, across)
                         + deep * (np.eye(3) - np.outer(axis, axis) - np.outer(across, across)))
            if name.startswith(("IK", "Pole")) or up is None:   # à terre, ou racine : tout le monde à l'échelle des pattes
                scale[i] = legs
                new[i] = legs * old[i]
                continue
            step = old[i] - old[up]
            if name == "Head" or name in NECK[1:]:
                scale[i] = neck[0]
            elif name.startswith("Ear"):
                scale[i] = head[0] if name.startswith("Ear1") else ears[0]
            elif name.startswith("Tail") and name != "Tail1":
                scale[i] = tail[0]
            elif name in TRUNK[1:] or name in ("Neck1", "Tail1"):
                scale[i] = trunk[0]
            else:
                scale[i] = legs
            new[i] = new[up] + scale[i] * step
            if name.endswith((".L", ".R")) and "Shoulder" in name:   # hanches et épaules : à hauteur de pattes, écartées
                new[i] = [stance * old[i][0], legs * old[i][1], new[up][2] + trunk[0] * step[2]]
        # Pieds : sous le bas de patte, comme avant.
        for i, name in enumerate(self.names):
            if name.startswith("IK"):
                lower = self.bone(name[2:-5] + "LowerLeg" + name[-2:])
                new[i] = new[lower] + legs * (old[i] - old[lower])
            elif name.startswith("FF"):
                foot = self.bone(("IKBackLeg" if name.startswith("FFB") else "IKFrontLeg") + name[-2:])
                new[i] = new[foot] + legs * (old[i] - old[foot])
        for part in self.parts:
            at = np.zeros_like(part["at"])
            for k in range(4):
                j = part["joints"][:, k]
                moved = new[j] + np.einsum("nij,nj->ni", np.array(shape)[j], part["at"] - old[j])
                at += part["weights"][:, k:k + 1] * moved
            part["at"] = at
        # Translation de chaque os dans le repère de son parent : t -> échelle x t + décalage.
        self.shifts = {}
        for i, name in enumerate(self.names):
            up = self.parent.get(self.joints[i])
            up = self.joints.index(up) if up in self.joints else None
            frame = self.turns[up] if up is not None else np.eye(3)
            local = lambda heads: frame.T @ (AXES.T @ (heads[i] - (heads[up] if up is not None else 0.0))) / 100.0
            self.shifts[self.joints[i]] = (scale[i], local(new) - scale[i] * local(old))
        self.heads = new

    def carry(self, name, degrees, spare=("Eating", "Death")):
        """Penche un os vers le bas (tête, encolure) dans toutes les animations sauf `spare`."""
        self.carriage.append((self.joints[self.bone(name)], degrees, spare))

    def shave(self, tail=True):
        """Rase la crinière (peinte comme le corps : elle ferme le haut de
        l'encolure) et, si `tail`, coupe la queue."""
        for part in [p for p in self.parts if p["material"] == "Hair"]:
            hangs = self.weight(part, lambda n: n.startswith("Tail"))[part["faces"]].mean(1) > 0.5
            body = next(p for p in self.parts if p["material"] == "Main")
            self.parts.append({**part, "material": "Main", "color": body["color"], "faces": part["faces"][~hangs]})
            part["faces"] = part["faces"][hangs]
            if tail:
                self.parts.remove(part)

    def repaint(self, source, target, color, test):
        """Faces de `source` données à la matière `target` : `test` reçoit leur
        centre, leur normale et leur part portée par la tête et la queue."""
        for part in [p for p in self.parts if p["material"] == source]:
            head, tail = self.weight(part, lambda n: n == "Head" or n.startswith("Ear")), self.weight(part, lambda n: n.startswith("Tail"))
            corners = part["at"][part["faces"]]
            normal = np.cross(corners[:, 1] - corners[:, 0], corners[:, 2] - corners[:, 0])
            normal /= np.linalg.norm(normal, axis=1, keepdims=True) + 1e-12
            chosen = np.array([bool(test(c.mean(0), n, head[f].mean(), tail[f].mean())) for c, n, f in zip(corners, normal, part["faces"])])
            if not chosen.any():
                continue
            self.parts.append({**part, "material": target, "color": color, "faces": part["faces"][chosen]})
            part["faces"] = part["faces"][~chosen]

    def puff(self, amount, size, test):
        """Toison : gonfle les sommets vers l'extérieur, par bosses de `size`."""
        for part in self.parts:
            w = self.weight(part, test)[:, None]
            axis = np.interp(part["at"][:, 2], [h[2] for h in sorted(self.heads[[self.bone(b) for b in TRUNK]], key=lambda h: h[2])],
                             [h[1] for h in sorted(self.heads[[self.bone(b) for b in TRUNK]], key=lambda h: h[2])]) - 0.25
            out = part["at"] - np.stack([np.zeros(len(w)), axis, part["at"][:, 2]], 1)
            out /= np.linalg.norm(out, axis=1, keepdims=True) + 1e-9
            bumps = np.sin(part["at"] @ np.array([5.1, 3.7, 4.3]) / size) * np.sin(part["at"] @ np.array([-3.3, 4.9, 5.7]) / size + 1.7)
            part["at"] = part["at"] + w * amount * (1.0 + 0.6 * bumps[:, None]) * out

    def tube(self, material, color, path, radii, bone="Head", sides=6, mirror=True, bones=None):
        """Corne, bois, défense, queue : un tube le long de `path` (points
        relatifs à la tête de l'os), porté par cet os (ou par `bones`, un par point)."""
        path, origin = np.array(path, float), self.heads[self.bone(bone)]
        for flip in ((1.0, -1.0) if mirror else (1.0,)):
            points = path * [flip, 1.0, 1.0] + origin
            rings = []
            for k, r in enumerate(radii):
                ahead = points[min(k + 1, len(points) - 1)] - points[max(k - 1, 0)]
                ahead /= np.linalg.norm(ahead)
                u = np.cross(ahead, [0.0, 0.0, 1.0] if abs(ahead[2]) < 0.9 else [0.0, 1.0, 0.0])
                u /= np.linalg.norm(u)
                v = np.cross(ahead, u)
                a = 2.0 * np.pi * np.arange(sides) / sides
                rings.append(points[k] + r * (np.cos(a)[:, None] * u + np.sin(a)[:, None] * v))
            at, owner = [], []
            carried = [self.bone(b) for b in (bones or [bone] * len(path))]
            for k in range(len(rings) - 1):
                for s in range(sides):
                    n = (s + 1) % sides
                    quad = [(k, s), (k, n), (k + 1, n), (k, s), (k + 1, n), (k + 1, s)]
                    at += [rings[a][b] for a, b in quad]
                    owner += [carried[a] for a, _ in quad]
            for end, order in ((0, -1), (len(rings) - 1, 1)):   # bouts fermés
                for s in range(sides):
                    corner = [points[end], rings[end][s], rings[end][(s + 1) % sides]][::order]
                    at += corner
                    owner += [carried[end]] * 3
            at = np.array(at)
            joints = np.zeros((len(at), 4), int)
            joints[:, 0] = owner
            weights = np.zeros((len(at), 4))
            weights[:, 0] = 1.0
            faces = np.arange(len(at)).reshape(-1, 3)
            # Faces tournées vers l'extérieur du tube.
            corners = at[faces]
            middle = corners.mean(1)
            core = points[np.argmin(np.linalg.norm(middle[:, None] - points[None], axis=2), axis=1)]
            inward = np.einsum("ij,ij->i", np.cross(corners[:, 1] - corners[:, 0], corners[:, 2] - corners[:, 0]), middle - core) < 0.0
            faces[inward] = faces[inward][:, ::-1]
            self.parts.append({"material": material, "color": color, "at": at, "joints": joints, "weights": weights, "faces": faces})

    def save(self, target, clips):
        g, blob = self.gltf, bytearray()
        views, accessors = [], []

        def put(rows, kind, shape, bounds=False, usage=None):
            rows = np.ascontiguousarray(rows)
            blob.extend(b"\0" * (-len(blob) % 4))
            view = {"buffer": 0, "byteOffset": len(blob), "byteLength": rows.nbytes}
            views.append({**view, "target": usage} if usage else view)
            blob.extend(rows.tobytes())
            a = {"bufferView": len(views) - 1, "componentType": kind, "count": len(rows), "type": shape}
            if bounds:
                flat = rows.reshape(len(rows), -1)
                a.update(min=[float(x) for x in flat.min(0)], max=[float(x) for x in flat.max(0)])
            accessors.append(a)
            return len(accessors) - 1

        materials, primitives = {}, []
        for part in self.parts:
            used, faces = np.unique(part["faces"], return_inverse=True)
            faces = faces.reshape(-1, 3)
            at = part["at"][used]
            corners = at[faces]
            flat = np.cross(corners[:, 1] - corners[:, 0], corners[:, 2] - corners[:, 0])
            normals = np.zeros_like(at)
            for k in range(3):
                np.add.at(normals, faces[:, k], flat)
            normals /= np.linalg.norm(normals, axis=1, keepdims=True) + 1e-12
            weights = part["weights"][used]
            attributes = {"POSITION": put((at @ AXES / 100.0).astype(np.float32), 5126, "VEC3", True, 34962),
                          "NORMAL": put((normals @ AXES).astype(np.float32), 5126, "VEC3", False, 34962),
                          "JOINTS_0": put(part["joints"][used].astype(np.uint8), 5121, "VEC4", False, 34962),
                          "WEIGHTS_0": put(weights.astype(np.float32), 5126, "VEC4", False, 34962)}
            material = materials.setdefault(part["material"], (len(materials), part["color"]))[0]
            primitives.append({"attributes": attributes, "indices": put(faces.reshape(-1).astype(np.uint16), 5123, "SCALAR", False, 34963), "material": material})
        # Pose de repos.
        nodes = json.loads(json.dumps(g["nodes"]))
        for node, (s, c) in self.shifts.items():
            nodes[node]["translation"] = [float(x) for x in s * np.array(nodes[node].get("translation", [0, 0, 0])) + c]
        for i, node in enumerate(nodes):
            if "mesh" in node:
                node["name"] = Path(target).stem
        binds = np.tile(np.eye(4), (len(self.names), 1, 1))
        binds[:, :3, :3] = self.turns
        binds[:, :3, 3] = self.heads @ AXES / 100.0
        inverse = put(np.linalg.inv(binds).transpose(0, 2, 1).reshape(-1, 16).astype(np.float32), 5126, "MAT4")
        animations = []
        for clip in clips:
            source = next(a for a in g["animations"] if a["name"] == clip)
            times, samplers, channels = {}, [], []
            for channel in source["channels"]:
                node, path = channel["target"]["node"], channel["target"]["path"]
                sampler = source["samplers"][channel["sampler"]]
                values = self.read(sampler["output"]).astype(float)
                if path == "translation" and node in self.shifts:
                    values = self.shifts[node][0] * values + self.shifts[node][1]
                if path == "rotation":
                    for bone, degrees, spare in self.carriage:
                        if bone == node and clip not in spare:
                            axis = self.turns[self.joints.index(bone)].T @ [1.0, 0.0, 0.0]
                            half = math.radians(degrees) / 2.0
                            values = quat_mul(values, [*(axis * math.sin(half)), math.cos(half)])
                if sampler["input"] not in times:
                    times[sampler["input"]] = put(self.read(sampler["input"]).astype(np.float32), 5126, "SCALAR", True)
                samplers.append({"input": times[sampler["input"]], "interpolation": "LINEAR", "output": put(values.astype(np.float32), 5126, "VEC4" if path == "rotation" else "VEC3")})
                channels.append({"sampler": len(samplers) - 1, "target": channel["target"]})
            animations.append({"name": CALLED.get(clip, clip), "channels": channels, "samplers": samplers})
        out = {"asset": {"version": "2.0", "generator": "tools/beasts.py"}, "scene": 0, "scenes": g["scenes"], "nodes": nodes,
               "meshes": [{"name": Path(target).stem, "primitives": primitives}],
               "skins": [{**g["skins"][0], "inverseBindMatrices": inverse}], "animations": animations,
               "materials": [{"name": n, "pbrMetallicRoughness": {"baseColorFactor": [*map(float, c), 1.0], "metallicFactor": 0.0}} for n, (_, c) in materials.items()],
               "buffers": [{"byteLength": len(blob)}], "bufferViews": views, "accessors": accessors}
        blob.extend(b"\0" * (-len(blob) % 4))
        text = json.dumps(out, separators=(",", ":")).encode()
        text += b" " * (-len(text) % 4)
        path = MODELS / target
        path.write_bytes(struct.pack("<4sII", b"glTF", 2, 28 + len(text) + len(blob)) + struct.pack("<I4s", len(text), b"JSON") + text
                         + struct.pack("<I4s", len(blob), b"BIN\0") + bytes(blob))
        print(f"{target} : {sum(len(p['faces']) for p in self.parts)} triangles, {path.stat().st_size // 1024} Ko")


# --- Les bêtes ----------------------------------------------------------------

LIGHT, DARK, HORN = (0.45, 0.38, 0.28), (0.06, 0.045, 0.035), (0.42, 0.34, 0.22)
GRAZER = ("Idle", "Idle_Headlow", "Eating", "Walk", "Gallop")
HUNTER = ("Idle", "Idle_2_HeadLow", "Eating", "Walk", "Gallop", "Attack", "Idle_HitReact_Left", "Death")


def deer():
    """Cerf et biche : fin, haut sur pattes, tête petite, miroir clair ; la
    ramure (« Antler ») et des cornes droites (« Horn », antilope) au choix de la robe."""
    b = Beast("animals/Horse.glb")
    b.shave()
    b.reshape(legs=0.98, thigh=(0.78, 0.8), shin=(0.66, 0.66), trunk=(0.80, 0.74, 0.80), chest=1.04, neck=(0.98, 0.72, 0.66),
              head=(0.72, 0.80, 0.74), ears=(1.15, 1.25), stance=0.8)
    b.repaint("Main", "Main_Light", LIGHT, lambda at, n, head, tail: head < 0.3 and (n[1] < -0.55 and at[1] > 1.6 or at[2] < -1.35 and n[2] < -0.45 and 2.2 < at[1] < 3.3))
    b.tube("Main_Light", LIGHT, [(0, 0.05, -0.05), (0, -0.10, -0.22), (0, -0.38, -0.28)], [0.10, 0.12, 0.03], "Tail1", mirror=False)
    crown = [(0.10, 0.34, -0.06), (0.22, 0.70, -0.24), (0.42, 1.12, -0.36), (0.50, 1.52, -0.20), (0.42, 1.86, 0.04)]
    b.tube("Antler", HORN, crown, [0.075, 0.07, 0.06, 0.05, 0.02], sides=5)
    b.tube("Antler", HORN, [(0.13, 0.42, -0.10), (0.20, 0.56, 0.18), (0.24, 0.80, 0.36)], [0.055, 0.045, 0.015], sides=5)
    b.tube("Antler", HORN, [(0.32, 0.92, -0.30), (0.56, 1.06, -0.12), (0.70, 1.30, 0.02)], [0.05, 0.04, 0.015], sides=5)
    b.tube("Antler", HORN, [(0.47, 1.34, -0.30), (0.66, 1.56, -0.42), (0.74, 1.84, -0.40)], [0.045, 0.04, 0.015], sides=5)
    b.tube("Horn", DARK, [(0.11, 0.34, -0.06), (0.17, 0.74, -0.24), (0.21, 1.12, -0.52), (0.20, 1.46, -0.70)], [0.07, 0.065, 0.05, 0.015], sides=5)
    b.save("animals/Deer.glb", GRAZER)


def cow():
    """Vache : tronc profond et large, pattes courtes, tête basse et large, cornes, pis, queue fine à toupet."""
    b = Beast("animals/Horse.glb")
    b.shave(tail=False)
    b.reshape(legs=0.76, thigh=(1.25, 1.12), shin=(1.12, 1.0), trunk=(1.10, 1.42, 1.34), chest=0.98, neck=(0.74, 1.35, 1.05),
              head=(0.92, 1.35, 1.12), ears=(0.72, 1.5), tail=(0.92, 0.34), tuft=0.8, stance=1.25)
    b.tube("Horn", LIGHT, [(0.16, 0.42, -0.02), (0.44, 0.52, 0.00), (0.66, 0.66, 0.10), (0.70, 0.90, 0.16)], [0.09, 0.085, 0.06, 0.02], sides=6)
    b.tube("Udder", (0.42, 0.22, 0.18), [(0, -1.00, 0.10), (0, -1.45, 0.05), (0, -1.70, 0.12)], [0.44, 0.38, 0.10], "Back", sides=8, mirror=False)
    b.carry("Neck1", 34)
    b.carry("Head", -14)
    b.save("animals/Cow.glb", GRAZER)


def sheep():
    """Mouton : toison ronde sur des pattes courtes et fines, tête nue ; cornes en volute du bélier (« Horn »)."""
    b = Beast("animals/Horse.glb")
    b.shave()
    b.reshape(legs=0.60, thigh=(1.10, 1.0), shin=(0.82, 0.82), trunk=(0.72, 1.18, 0.98), neck=(0.50, 1.10, 0.92), head=(0.62, 0.80, 0.76),
              ears=(0.55, 1.2), stance=0.95)
    b.repaint("Main", "Muzzle", DARK, lambda at, n, head, tail: head > 0.45)
    wool = lambda n: n in TRUNK + NECK or "Shoulder" in n or n.startswith("BackLeg.")
    b.puff(0.24, 1.6, wool)
    b.tube("Main", LIGHT, [(0, 0.10, 0.05), (0, 0.02, -0.28), (0, -0.30, -0.42)], [0.20, 0.17, 0.06], "Tail1", mirror=False)
    curl = [(0.15 + 0.045 * a, 0.02 + 0.24 * math.sin(1.2 + a), 0.02 + 0.24 * math.cos(1.2 + a)) for a in np.linspace(0.0, 4.6, 9)]
    b.tube("Horn", HORN, curl, list(np.linspace(0.10, 0.025, 9)), sides=6)
    b.carry("Neck1", 22)
    b.carry("Head", -10)
    b.save("animals/Sheep.glb", GRAZER)


def fox():
    """Renard : fin et bas sur pattes, museau pointu, grandes oreilles, queue en panache."""
    b = Beast("beasts/Wolf.glb")
    b.reshape(legs=0.86, thigh=(0.84, 0.84), shin=(0.74, 0.74), trunk=(1.0, 0.86, 0.84), neck=(0.84, 0.98, 0.95), head=(0.98, 0.90, 0.82),
              ears=(1.45, 1.35), tail=(1.30, 1.55), tuft=1.75, stance=0.85)
    b.repaint("Main", "Main_Light", LIGHT, lambda at, n, head, tail: tail > 0.5 and at[2] < -2.55)   # bout de la queue clair
    b.save("animals/Fox.glb", ("Idle", "Idle_2_HeadLow", "Eating", "Walk", "Gallop"))


def boar():
    """Sanglier : garrot haut, croupe basse, hure longue en coin, soies dressées sur le dos, défenses."""
    b = Beast("animals/Horse.glb")
    b.shave()
    b.reshape(legs=0.55, thigh=(1.30, 1.15), shin=(0.80, 0.78), trunk=(0.80, 1.20, 1.10), chest=1.22, neck=(0.42, 1.70, 1.50), head=(1.16, 1.05, 1.18),
              ears=(0.62, 1.3), stance=0.95)
    spine = [b.heads[b.bone(n)] for n in ("Back", "Torso", "Torso2", "Torso3", "Neck2")]
    ridge = [np.array([0.0, y, p[2]]) - b.heads[b.bone("Torso")] for p, y in zip(spine, (p[1] + lift for p, lift in zip(spine, (0.50, 0.66, 0.86, 0.92, 0.80))))]
    b.tube("Hair", DARK, ridge, [0.06, 0.16, 0.22, 0.20, 0.08], "Torso", sides=4, mirror=False, bones=["Back", "Torso", "Torso2", "Torso3", "Neck2"])
    b.tube("Hair", DARK, [(0, 0.0, -0.02), (0, -0.25, -0.16), (0, -0.62, -0.18)], [0.06, 0.05, 0.07], "Tail1", mirror=False)
    b.tube("Tusk", (0.80, 0.76, 0.62), [(0.16, -0.62, 0.80), (0.27, -0.60, 0.88), (0.33, -0.42, 0.90), (0.31, -0.22, 0.86)], [0.055, 0.055, 0.045, 0.012], sides=5)
    b.carry("Neck1", 30)
    b.carry("Head", -22)
    b.save("beasts/Boar.glb", ("Idle", "Idle_Headlow", "Eating", "Walk", "Gallop", "Attack_Headbutt", "Idle_HitReact_Left", "Death"))


def bear():
    """Ours : masse énorme, pattes épaisses, bosse aux épaules, tête large, oreilles rondes, moignon de queue."""
    b = Beast("beasts/Wolf.glb")
    b.reshape(legs=0.92, thigh=(1.95, 1.65), shin=(1.90, 1.55), trunk=(1.02, 1.95, 1.62), chest=1.02, neck=(0.80, 1.75, 1.55), head=(1.10, 1.45, 1.28),
              ears=(0.50, 1.7), tail=(0.14, 0.9), stance=1.65)
    b.carry("Neck1", 16)
    b.save("beasts/Bear.glb", HUNTER)


def panther():
    """Panthère : corps long et souple, museau court, oreilles rondes, longue queue mince."""
    b = Beast("beasts/Wolf.glb")
    b.reshape(legs=0.92, thigh=(1.12, 1.05), shin=(1.12, 1.05), trunk=(1.12, 1.10, 0.94), chest=0.92, neck=(0.92, 0.98, 0.86), head=(0.76, 1.02, 0.90),
              ears=(0.45, 1.15), tail=(1.12, 0.40), stance=1.0)
    b.carry("Neck1", 12)
    b.save("beasts/Panther.glb", HUNTER + ("Gallop_Jump",))


BEASTS = {f.__name__: f for f in (deer, cow, sheep, fox, boar, bear, panther)}

if __name__ == "__main__":
    for wanted in sys.argv[1:] or BEASTS:
        BEASTS[wanted]()
