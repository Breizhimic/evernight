"""Fait un squelette nu (seulement les os) à partir du Minion de KayKit Skeletons.

Les squelettes KayKit portent des habits : cape, capuche, casque (pièces à
part) mais aussi ceinture, short et armure, peints dans le même maillage que
les os. Ce script :
  - retire les capes et les objets d'aide de l'import (Icosphere) ;
  - ne garde, sauf les yeux, que les faces peintes avec la case « os » de la
    texture (skeleton_texture.png : 8 x 4 cases, ligne 1, colonne 1) ;
  - ajoute les fémurs, qui n'existent pas sous le short : copies des humérus
    (faces des bras surtout portées par upperarm.*), placées de la hanche au
    genou et portées par upperleg.* ;
  - ajoute un bassin (anneau aplati porté par hips) ;
  - grossit les yeux (x 1,5) et les avance hors des orbites : le jeu les fait
    briller, et vus d'en haut (caméra à 40°) l'arcade les cachait ;
  - exporte le résultat en .glb (os du rig inchangés : les animations
    Rig_Medium du jeu s'y appliquent comme au Minion).

Usage, depuis la racine du dépôt (Blender en arrière-plan, scène vierge :
aucun fichier .blend n'est ouvert ni modifié) :

  & "C:/Program Files/Blender Foundation/Blender 5.1/blender.exe" --background --factory-startup `
      --python tools/bare_skeleton.py -- assets/models/skeletons/Skeleton_Minion.glb assets/models/skeletons/Skeleton_Bare.glb
"""

import sys

import bmesh
import bpy
from mathutils import Matrix, Vector

BONE_CELL = (1, 1)          # (ligne, colonne) de la case « os » sur 8 x 4, v vers le bas comme en glTF
BONE_UV = ((BONE_CELL[1] + 0.5) / 8.0, 1.0 - (BONE_CELL[0] + 0.5) / 4.0)   # centre de la case, v de Blender
EYE_SCALE = 1.5             # chaque œil grossi autour de son centre (remplit l'orbite)
EYE_PUSH = 0.1              # m (unités du modèle) vers l'avant (-Y dans Blender)


def cell_of(face, uv):
    u = sum(l[uv].uv.x for l in face.loops) / len(face.loops)
    v = 1.0 - sum(l[uv].uv.y for l in face.loops) / len(face.loops)
    return (int(v * 4.0), int(u * 8.0))


def keep_bone_faces(obj):
    bm = bmesh.new()
    bm.from_mesh(obj.data)
    uv = bm.loops.layers.uv.active
    bmesh.ops.delete(bm, geom=[f for f in bm.faces if cell_of(f, uv) != BONE_CELL], context="FACES")
    bm.to_mesh(obj.data)
    bm.free()


def bigger_eyes(obj):
    """Chaque œil (morceau d'un seul tenant) grossi et avancé."""
    bm = bmesh.new()
    bm.from_mesh(obj.data)
    world, local = obj.matrix_world, obj.matrix_world.inverted()
    seen = set()
    for start in bm.verts:
        if start in seen:
            continue
        eye, stack = [], [start]
        while stack:
            v = stack.pop()
            if v in seen:
                continue
            seen.add(v)
            eye.append(v)
            stack += [e.other_vert(v) for e in v.link_edges]
        centre = sum((world @ v.co for v in eye), Vector()) / len(eye)
        for v in eye:
            v.co = local @ (centre + (world @ v.co - centre) * EYE_SCALE + Vector((0.0, -EYE_PUSH, 0.0)))
    bm.to_mesh(obj.data)
    bm.free()


def joint(arm, name):
    return arm.matrix_world @ arm.data.bones[name].head_local


def copy_segment(arm, src_obj, src_bone, src_end, dst_bone, dst_end, name):
    """Copie les faces de src_obj portées surtout par src_bone, posées de dst_bone à dst_end."""
    group = src_obj.vertex_groups[src_bone].index
    bm = bmesh.new()
    bm.from_mesh(src_obj.data)
    deform = bm.verts.layers.deform.active

    def weight(v):
        return v[deform].get(group, 0.0) if deform else 0.0

    bmesh.ops.delete(bm, geom=[f for f in bm.faces if sum(weight(v) for v in f.verts) / len(f.verts) < 0.5], context="FACES")
    # Du segment source (articulation, articulation suivante) au segment cible.
    a0, a1 = joint(arm, src_bone), joint(arm, src_end)
    b0, b1 = joint(arm, dst_bone), joint(arm, dst_end)
    turn = (a1 - a0).rotation_difference(b1 - b0).to_matrix().to_4x4()
    stretch = (b1 - b0).length / (a1 - a0).length
    axis = (b1 - b0).normalized()
    along = Matrix.Identity(4) + (stretch - 1.0) * Matrix(
        [[axis.x * axis.x, axis.x * axis.y, axis.x * axis.z, 0], [axis.y * axis.x, axis.y * axis.y, axis.y * axis.z, 0],
         [axis.z * axis.x, axis.z * axis.y, axis.z * axis.z, 0], [0, 0, 0, 0]])
    place = Matrix.Translation(b0) @ along @ turn @ Matrix.Translation(-a0)
    bmesh.ops.transform(bm, matrix=src_obj.matrix_world.inverted() @ place @ src_obj.matrix_world, verts=bm.verts)
    mesh = bpy.data.meshes.new(name)
    bm.to_mesh(mesh)
    bm.free()
    obj = bpy.data.objects.new(name, mesh)
    bpy.context.scene.collection.objects.link(obj)
    obj.matrix_world = src_obj.matrix_world.copy()
    for m in src_obj.data.materials:
        mesh.materials.append(m)
    bind(obj, arm, dst_bone)
    return obj


def bind(obj, arm, bone):
    """Tout le maillage porté par un seul os de l'armature."""
    obj.vertex_groups.clear()
    g = obj.vertex_groups.new(name=bone)
    g.add(range(len(obj.data.vertices)), 1.0, "REPLACE")
    obj.parent = arm
    obj.matrix_parent_inverse = arm.matrix_world.inverted()
    mod = obj.modifiers.new("Armature", "ARMATURE")
    mod.object = arm


def pelvis(arm, material):
    """Anneau aplati entre les hanches, couleur d'os."""
    left, right = joint(arm, "upperleg.l"), joint(arm, "upperleg.r")
    centre = (left + right) / 2.0
    width = (left - right).length
    bpy.ops.mesh.primitive_torus_add(major_segments=10, minor_segments=5, major_radius=0.55 * width,
                                     minor_radius=0.16 * width, location=centre + Vector((0.0, 0.0, 0.08 * width)))
    obj = bpy.context.active_object
    obj.name = obj.data.name = "Skeleton_Bare_Pelvis"
    obj.scale = (1.0, 0.65, 0.8)
    bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
    obj.data.materials.append(material)
    uv = obj.data.uv_layers.active or obj.data.uv_layers.new(name="UVMap")   # le tore a déjà ses UV
    for d in uv.data:
        d.uv = BONE_UV
    bind(obj, arm, "hips")
    return obj


def main():
    src, out = sys.argv[sys.argv.index("--") + 1:][:2]
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.import_scene.gltf(filepath=src)
    arm = next(o for o in bpy.data.objects if o.type == "ARMATURE")
    for o in list(bpy.data.objects):
        if o.name.startswith("Icosphere") or o.name.endswith(("_Cloak", "_Cape", "_Hood", "_Helmet")):
            bpy.data.objects.remove(o)
    meshes = [o for o in bpy.data.objects if o.type == "MESH"]
    arms = {o.name.rsplit("_", 1)[-1]: o for o in meshes}
    added = [
        copy_segment(arm, arms["ArmLeft"], "upperarm.l", "lowerarm.l", "upperleg.l", "lowerleg.l", "Skeleton_Bare_ThighLeft"),
        copy_segment(arm, arms["ArmRight"], "upperarm.r", "lowerarm.r", "upperleg.r", "lowerleg.r", "Skeleton_Bare_ThighRight"),
    ]
    for o in meshes:
        if o.name.endswith("_Eyes"):
            bigger_eyes(o)
        else:
            keep_bone_faces(o)
        o.name = o.name.replace("Skeleton_Minion_", "Skeleton_Bare_")
        o.data.name = o.name
    added.append(pelvis(arm, arms["Body"].data.materials[0]))

    bpy.ops.object.select_all(action="DESELECT")
    for o in [arm] + meshes + added:
        o.select_set(True)
    bpy.ops.export_scene.gltf(filepath=out, export_format="GLB", use_selection=True, export_yup=True,
                              export_animations=False, export_skins=True)


main()
