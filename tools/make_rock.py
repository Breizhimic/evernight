"""Génère des rochers pour le jeu et les exporte en .glb.

Chaque rocher part d'une sphère, déformée par un bruit, puis simplifiée en
grandes facettes. Il a deux matériaux :
  - « stone » : la pierre ;
  - « moss »  : les faces tournées vers le ciel, en plaques.
Le jeu associe chaque nom de matériau à la recette de même nom dans
assets/data/materials.ini (un emplacement de matériau = une recette).

Usage, depuis la racine du dépôt (Blender en arrière-plan, scène vierge :
aucun fichier .blend n'est ouvert ni modifié) :

  & "C:/Program Files/Blender Foundation/Blender 5.1/blender.exe" --background --factory-startup `
      --python tools/make_rock.py -- --count 3 --seed 1 --out-dir assets/models/rocks

Même graine = mêmes rochers : les fichiers peuvent toujours être régénérés.
"""

import argparse
import os
import random
import sys

import bmesh
import bpy
from mathutils import Vector, noise


def parse_args():
    argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    parser = argparse.ArgumentParser(description="Génère des rochers .glb")
    parser.add_argument("--count", type=int, default=3, help="nombre de rochers")
    parser.add_argument("--seed", type=int, default=1, help="graine du hasard")
    parser.add_argument("--out-dir", default="assets/models/rocks", help="dossier de sortie")
    return parser.parse_args(argv)


def make_material(name, rgba):
    """Matériau simple : seul son nom compte pour le jeu ; la couleur sert à
    l'aperçu dans Blender."""
    mat = bpy.data.materials.new(name)
    mat.diffuse_color = rgba
    if mat.node_tree is not None:
        bsdf = mat.node_tree.nodes.get("Principled BSDF")
        if bsdf is not None:
            bsdf.inputs["Base Color"].default_value = rgba
    return mat


def apply_modifiers(obj):
    """Remplace le maillage par sa version avec les modificateurs appliqués."""
    depsgraph = bpy.context.evaluated_depsgraph_get()
    evaluated = obj.evaluated_get(depsgraph)
    new_mesh = bpy.data.meshes.new_from_object(evaluated)
    old_mesh = obj.data
    obj.modifiers.clear()
    obj.data = new_mesh
    bpy.data.meshes.remove(old_mesh)


def make_rock(index, rng, stone, moss):
    # 1. Sphère fine (2 560 faces), déformée : grosses bosses + détail.
    bm = bmesh.new()
    bmesh.ops.create_icosphere(bm, subdivisions=4, radius=1.0)
    offset = Vector((rng.uniform(-50, 50), rng.uniform(-50, 50), rng.uniform(-50, 50)))
    # Proportions (Blender : Z vers le haut) : plus large que haut.
    sx, sy, sz = rng.uniform(1.0, 1.35), rng.uniform(0.8, 1.1), rng.uniform(0.55, 0.85)
    for v in bm.verts:
        d = v.co.normalized()
        big = noise.fractal(d * 1.2 + offset, 0.6, 2.0, 3)
        detail = noise.noise(d * 3.5 + offset)
        k = 1.0 + 0.30 * big + 0.08 * detail
        v.co = Vector((d.x * k * sx, d.y * k * sy, d.z * k * sz))

    mesh = bpy.data.meshes.new(f"rock_{index:02d}")
    bm.to_mesh(mesh)
    bm.free()
    obj = bpy.data.objects.new(mesh.name, mesh)
    bpy.context.collection.objects.link(obj)

    # 2. Simplification : de grandes facettes, comme une pierre taillée.
    decimate = obj.modifiers.new("decimate", "DECIMATE")
    decimate.ratio = 0.08
    apply_modifiers(obj)
    mesh = obj.data

    # 3. Enfoncé dans le sol : le point le plus bas à -20 % de la hauteur.
    zs = [v.co.z for v in mesh.vertices]
    height = max(zs) - min(zs)
    shift = -0.2 * height - min(zs)
    for v in mesh.vertices:
        v.co.z += shift

    # 4. Matériaux : facettes plates ; « moss » sur les faces tournées vers
    #    le ciel, là où un bruit dessine des plaques.
    mesh.materials.append(stone)
    mesh.materials.append(moss)
    moss_offset = offset * 1.7 + Vector((13.0, 7.0, 3.0))
    for poly in mesh.polygons:
        poly.use_smooth = False
        patch = noise.noise(poly.center * 1.3 + moss_offset)
        poly.material_index = 1 if (poly.normal.z > 0.5 and patch > -0.15) else 0
    return obj


def export_glb(obj, path):
    for other in bpy.context.scene.objects:
        other.select_set(other == obj)
    bpy.context.view_layer.objects.active = obj
    bpy.ops.export_scene.gltf(
        filepath=path,
        export_format="GLB",
        use_selection=True,
        export_yup=True,      # le jeu a Y vers le haut
        export_apply=True,
    )


def main():
    args = parse_args()
    # Scène vide (le cube, la caméra et la lampe par défaut sont retirés).
    bpy.ops.wm.read_factory_settings(use_empty=True)
    stone = make_material("stone", (0.45, 0.47, 0.52, 1.0))
    moss = make_material("moss", (0.25, 0.42, 0.22, 1.0))

    out_dir = os.path.abspath(args.out_dir)
    os.makedirs(out_dir, exist_ok=True)
    for i in range(args.count):
        rng = random.Random(args.seed * 1000 + i)
        obj = make_rock(i + 1, rng, stone, moss)
        path = os.path.join(out_dir, f"rock_{i + 1:02d}.glb")
        export_glb(obj, path)
        faces = len(obj.data.polygons)
        mossy = sum(1 for p in obj.data.polygons if p.material_index == 1)
        print(f"ROCK: {path} ({faces} faces, {mossy} moss)")


if __name__ == "__main__":
    main()
