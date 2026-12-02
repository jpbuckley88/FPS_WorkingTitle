"""Shared by every faction's character build: the skeleton, mesh primitives and the FBX export.

Characters use Epic's UE5 mannequin skeleton (/Game/Characters/Mannequins/Meshes/SK_Mannequin), so
the mannequin's animations play on them. `mannequin_ref_pose.json` is that skeleton's reference
pose, read out of the engine: every bone's position and rotation in Unreal's component space
(centimetres; +X is the character's left, +Y its front, +Z up).

Everything here works in Blender's version of that space: centimetres, Y negated, so the character
faces -Y. A bone keeps the mannequin's own axes, not Blender's head-to-tail convention, because an
animation is only shared if the axes match; the bones therefore look sideways-on in Blender.

A mesh may move a bone (bigger hands, say) but must never turn one: the mannequin skeleton takes
bone translations from the mesh and rotations from the animation.
"""
import json
import math
import os

import bmesh
import bpy
import numpy as np
from mathutils import Matrix

KIT_DIR = os.path.dirname(os.path.abspath(__file__))
PROJECT_DIR = os.path.normpath(os.path.join(KIT_DIR, "..", ".."))
FLIP = np.diag([1.0, -1.0, 1.0])
BONE_LENGTH = 3.0


def unit(v):
    v = np.asarray(v, dtype=float)
    return v / np.linalg.norm(v)


def smooth(edge0, edge1, x):
    t = np.clip((x - edge0) / (edge1 - edge0), 0.0, 1.0)
    return t * t * (3 - 2 * t)


def quat_matrix(x, y, z, w):
    return np.array([
        [1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w)],
        [2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w)],
        [2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)]])


def to4(rot, pos=None):
    m = np.eye(4)
    m[:3, :3] = rot
    if pos is not None:
        m[:3, 3] = pos
    return m


def apply(m, p):
    return (m @ np.append(np.asarray(p, dtype=float), 1.0))[:3]


def about(point, axis, degrees):
    """A turn about an axis through a point."""
    axis = unit(axis)
    a = math.radians(degrees)
    k = np.array([[0, -axis[2], axis[1]], [axis[2], 0, -axis[0]], [-axis[1], axis[0], 0]])
    rot = np.eye(3) + math.sin(a) * k + (1 - math.cos(a)) * (k @ k)
    return to4(np.eye(3), point) @ to4(rot) @ to4(np.eye(3), -np.asarray(point, dtype=float))


def shortest_arc(a, b):
    """The rotation that turns direction a onto direction b by the shortest way."""
    a, b = unit(a), unit(b)
    axis = np.cross(a, b)
    if np.linalg.norm(axis) < 1e-8:
        return np.eye(3)
    return about(np.zeros(3), axis, math.degrees(math.acos(float(np.clip(a @ b, -1, 1)))))[:3, :3]


def frame(x, z):
    """Axes as columns: X along x, Z as near z as it can be, Y to suit."""
    x = unit(x)
    z = unit(np.asarray(z, dtype=float) - (np.asarray(z, dtype=float) @ x) * x)
    return np.column_stack([x, np.cross(z, x), z])


class Skeleton:
    """The mannequin's bones at rest, in Blender's space."""

    def __init__(self):
        with open(os.path.join(KIT_DIR, "mannequin_ref_pose.json")) as f:
            self.bones = json.load(f)
        self.parent = {b["name"]: b["parent"] for b in self.bones}
        self.rest = {}
        for b in self.bones:
            self.rest[b["name"]] = to4(FLIP @ quat_matrix(*b["quat"]) @ FLIP, FLIP @ np.array(b["pos"]))

    def names(self):
        return [b["name"] for b in self.bones]

    def pos(self, name):
        return self.rest[name][:3, 3].copy()

    def move(self, name, position):
        """Moves a bone without turning it. Its children stay where they are."""
        self.rest[name][:3, 3] = position

    def build(self, collection):
        """The armature object. It is named Armature so Unreal does not add it as a bone."""
        for old in [o for o in bpy.data.objects if o.name == "Armature"]:
            old.name = "Armature_old"
        data = bpy.data.armatures.new("Mannequin")
        obj = bpy.data.objects.new("Armature", data)
        collection.objects.link(obj)
        bpy.context.view_layer.objects.active = obj
        bpy.ops.object.mode_set(mode="EDIT")
        for b in self.bones:
            bone = data.edit_bones.new(b["name"])
            bone.head = (0.0, 0.0, 0.0)
            bone.tail = (0.0, BONE_LENGTH, 0.0)
            bone.matrix = Matrix(self.rest[b["name"]].tolist())
            if b["parent"]:
                bone.parent = data.edit_bones[b["parent"]]
        bpy.ops.object.mode_set(mode="OBJECT")
        return obj


class MeshBuilder:
    """Collects geometry, materials and skin weights, then makes one skinned mesh of it."""

    def __init__(self, materials):
        self.materials = list(materials)
        self.bm = bmesh.new()
        self.uv = self.bm.loops.layers.uv.new("UVMap")
        self.weights = []            # one {bone: weight} per vertex, in vertex order

    def material(self, name):
        return self.materials.index(name)

    def add_mesh(self, positions, source, weights, material, flip=False):
        """A copy of an existing mesh's faces and UVs with its vertices at new positions."""
        base = len(self.bm.verts)
        verts = [self.bm.verts.new(p) for p in positions]
        self.weights.extend(weights)
        index = self.material(material)
        uvs = source.uv_layers.active.data if source.uv_layers.active else None
        for poly in source.polygons:
            loops = list(poly.loop_indices)
            if flip:
                loops.reverse()
            try:
                face = self.bm.faces.new([verts[source.loops[i].vertex_index] for i in loops])
            except ValueError:
                continue             # a duplicate face in the source
            face.material_index = index
            face.smooth = True
            if uvs:
                for loop, i in zip(face.loops, loops):
                    loop[self.uv].uv = uvs[i].uv
        return base

    def _append(self, part, transform, weights, material, smooth_faces):
        """Moves a temporary bmesh into the mesh. weights is one dict, or a function of the final position."""
        index = self.material(material)
        made = {}
        for v in part.verts:
            p = apply(transform, v.co)
            made[v] = self.bm.verts.new(p)
            self.weights.append(weights(p) if callable(weights) else dict(weights))
        for f in part.faces:
            face = self.bm.faces.new([made[v] for v in f.verts])
            face.material_index = index
            face.smooth = smooth_faces
        part.free()

    def plate(self, centre, axes, half, weights, material="Plate", bevel=0.8, taper=(1.0, 1.0)):
        """A chamfered box. axes are its X, Y, Z as columns; taper scales its X and Y at the +Z end."""
        part = bmesh.new()
        bmesh.ops.create_cube(part, size=2.0)
        for v in part.verts:
            t = (v.co.z + 1.0) / 2.0
            v.co.x *= half[0] * (1 + (taper[0] - 1) * t)
            v.co.y *= half[1] * (1 + (taper[1] - 1) * t)
            v.co.z *= half[2]
        if bevel > 0:
            bmesh.ops.bevel(part, geom=list(part.edges), offset=min(bevel, 0.9 * min(half)), segments=1, affect="EDGES")
        self._append(part, to4(np.asarray(axes, dtype=float), centre), weights, material, False)

    def loft(self, stations, weights, material="Undersuit", sides=14, caps=(True, True)):
        """A tube through elliptical stations: (centre, X axis, Y axis, X radius, Y radius)."""
        part = bmesh.new()
        rings = []
        for centre, ax, ay, rx, ry in stations:
            ring = []
            for k in range(sides):
                a = 2 * math.pi * k / sides
                ring.append(part.verts.new(np.asarray(centre) + math.cos(a) * rx * unit(ax) + math.sin(a) * ry * unit(ay)))
            rings.append(ring)
        for lower, upper in zip(rings, rings[1:]):
            for k in range(sides):
                n = (k + 1) % sides
                part.faces.new([lower[k], lower[n], upper[n], upper[k]])
        if caps[0]:
            part.faces.new(list(reversed(rings[0])))
        if caps[1]:
            part.faces.new(rings[-1])
        bmesh.ops.recalc_face_normals(part, faces=list(part.faces))
        self._append(part, np.eye(4), weights, material, True)

    def mirrored(self, build):
        """Runs build(side, flip) for the left, then mirrors what it made onto the right."""
        first_vert, first_face = len(self.bm.verts), len(self.bm.faces)
        build()
        self.bm.verts.ensure_lookup_table()
        self.bm.faces.ensure_lookup_table()
        verts = self.bm.verts[first_vert:]
        faces = self.bm.faces[first_face:]
        twin = {}
        # By position in the list, not v.index: a new vertex has no index until the next index_update.
        for index, v in enumerate(verts, first_vert):
            twin[v] = self.bm.verts.new((-v.co.x, v.co.y, v.co.z))
            self.weights.append({other_side(bone): w for bone, w in self.weights[index].items()})
        for f in faces:
            face = self.bm.faces.new([twin[v] for v in reversed(f.verts)])
            face.material_index = f.material_index
            face.smooth = f.smooth
            for loop, source in zip(face.loops, reversed(f.loops)):
                loop[self.uv].uv = source[self.uv].uv
        self.bm.verts.index_update()

    def finish(self, name, armature, collection, material_lookup):
        mesh = bpy.data.meshes.new(name)
        self.bm.verts.index_update()
        # A mesh that is right at rest can still be skinned to the wrong bones, which only shows
        # once it moves. The cheap check: nothing well to one side follows the other side's bones
        # (+X is the character's left).
        for v, weights in zip(self.bm.verts, self.weights):
            wrong = "_r" if v.co.x > 3.0 else "_l" if v.co.x < -3.0 else None
            if wrong and any(bone.endswith(wrong) and w > 0.001 for bone, w in weights.items()):
                raise RuntimeError(f"{name}: a vertex at x={v.co.x:.1f} is skinned to {sorted(weights)}")
        self.bm.to_mesh(mesh)
        self.bm.free()
        for material in self.materials:
            mesh.materials.append(material_lookup(material))
        obj = bpy.data.objects.new(name, mesh)
        collection.objects.link(obj)
        for i, weights in enumerate(self.weights):
            total = sum(w for w in weights.values() if w > 0.001)
            for bone, w in weights.items():
                if w > 0.001:
                    group = obj.vertex_groups.get(bone) or obj.vertex_groups.new(name=bone)
                    group.add([i], float(w / total), "REPLACE")
        obj.parent = armature
        obj.modifiers.new("Armature", "ARMATURE").object = armature
        return obj


def other_side(bone):
    if bone.endswith("_l"):
        return bone[:-2] + "_r"
    if bone.endswith("_r"):
        return bone[:-2] + "_l"
    return bone


def flat_material(name, colour):
    """A stand-in material: Unreal's importer keeps only the slot name."""
    material = bpy.data.materials.get(name) or bpy.data.materials.new(name)
    material.diffuse_color = (*colour, 1.0)
    return material


def prepare_scene():
    """One Blender unit is a centimetre, which is what makes the FBX come out at Unreal's scale."""
    scene = bpy.context.scene
    scene.unit_settings.system = "METRIC"
    scene.unit_settings.scale_length = 0.01
    collection = bpy.data.collections.new("CharacterBuild")
    scene.collection.children.link(collection)
    return collection


def export_fbx(path, objects, animation=False):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    for o in bpy.context.view_layer.objects:
        o.select_set(False)
    for o in objects:
        o.select_set(True)
    bpy.context.view_layer.objects.active = objects[0]
    bpy.ops.export_scene.fbx(
        filepath=path, use_selection=True, object_types={"ARMATURE", "MESH"},
        add_leaf_bones=False, primary_bone_axis="Y", secondary_bone_axis="X",
        mesh_smooth_type="FACE", use_armature_deform_only=False,
        bake_anim=animation, bake_anim_use_all_bones=True, bake_anim_use_nla_strips=False,
        bake_anim_use_all_actions=False, bake_anim_force_startend_keying=True, bake_anim_simplify_factor=0.0)
    print("exported", path)
