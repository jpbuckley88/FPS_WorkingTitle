"""Models the shells and bombs in Blender and exports them as FBX for Unreal.

    blender -b -P Art/Effects/Ordnance/build_ordnance.py

Each is a body turned on a lathe from a profile, plus fins, at real size with the nose along +X
and the origin at the middle. Two material slots: Body and Band (the marking stripe). Run
Art/Effects/build_effects.py in Unreal afterwards to import them.

Profiles are (distance from the tail, radius) in centimetres.
"""
import math
import os

import bmesh
import bpy

HERE = os.path.dirname(os.path.abspath(__file__))
OUT_DIR = os.path.normpath(os.path.join(HERE, "..", "..", "..", "Content", "Effects", "Ordnance"))
SEGMENTS = 20
CM = 0.01  # Blender works in metres


def ogive(x_start, x_tip, radius, tip_radius, steps=6):
    """A rounded nose from full radius at x_start to a blunt tip at x_tip."""
    points = []
    for i in range(1, steps + 1):
        t = i / steps
        points.append((x_start + (x_tip - x_start) * t, tip_radius + (radius - tip_radius) * math.cos(t * math.pi / 2) ** 0.8))
    return points


ORDNANCE = {
    # A finned teardrop: fuse, swollen body, thin tail boom.
    "SM_MortarShell": dict(
        profile=[(0, 0), (0, 1.3), (11, 1.3), (11, 1.6), (13, 1.6), (15, 2.6), (22, 4.3), (27, 4.5), (30, 4.5)]
                + ogive(30, 41, 4.5, 1.4) + [(41, 1.1), (45, 0.9), (45, 0)],
        band=(27, 30),
        fins=dict(count=6, x0=0.5, x1=9, r0=1.2, r1=4.3, thick=0.35, sweep=2.5),
    ),
    # A plain heavy shell: boat tail, driving band, long nose.
    "SM_ArtilleryShell": dict(
        profile=[(0, 0), (0, 6.2), (6, 7.6), (9, 7.6), (9, 8.0), (12, 8.0), (12, 7.6), (42, 7.6)]
                + ogive(42, 70, 7.6, 2.2, steps=8) + [(70, 1.9), (75, 1.4), (75, 0)],
        band=(36, 42),
        fins=None,
    ),
    # A blunt bomb with a tail cone and four fins inside a ring.
    "SM_Bomb": dict(
        profile=[(0, 0), (0, 4.5), (4, 5), (44, 16), (52, 16), (120, 16)]
                + ogive(120, 156, 16, 3.5, steps=8) + [(156, 3), (160, 2.2), (160, 0)],
        band=(104, 116),
        fins=dict(count=4, x0=0, x1=38, r0=4, r1=17, thick=1.2, sweep=10),
    ),
}


def cut_at(profile, x):
    """The profile with a point added at x, so that a band can start or end there."""
    result = []
    for (x0, r0), (x1, r1) in zip(profile, profile[1:]):
        result.append((x0, r0))
        if x0 < x < x1:
            result.append((x, r0 + (r1 - r0) * (x - x0) / (x1 - x0)))
    return result + [profile[-1]]


def lathe(bm, profile, band):
    """Turns the profile about the X axis. Faces inside the band get material 1."""
    profile = cut_at(cut_at(profile, band[0]), band[1])
    rings = []
    for x, r in profile:
        if r <= 0:
            rings.append([bm.verts.new((x * CM, 0, 0))])
        else:
            rings.append([bm.verts.new((x * CM, r * CM * math.cos(a), r * CM * math.sin(a)))
                          for a in (2 * math.pi * s / SEGMENTS for s in range(SEGMENTS))])
    for (x0, _), (x1, _), a, b in zip(profile, profile[1:], rings, rings[1:]):
        for s in range(SEGMENTS):
            n = (s + 1) % SEGMENTS
            if len(a) == 1 and len(b) == 1:
                continue
            if len(a) == 1:
                face = bm.faces.new((a[0], b[n], b[s]))
            elif len(b) == 1:
                face = bm.faces.new((a[s], a[n], b[0]))
            else:
                face = bm.faces.new((a[s], a[n], b[n], b[s]))
            face.smooth = True
            mid = (x0 + x1) / 2
            face.material_index = 1 if band[0] <= mid <= band[1] else 0


def add_fins(bm, count, x0, x1, r0, r1, thick, sweep):
    """Flat fins at the tail, swept back at the tip."""
    for i in range(count):
        angle = 2 * math.pi * i / count
        cos_a, sin_a = math.cos(angle), math.sin(angle)
        corners = [(x0, r0), (x1, r0), (x1 - sweep, r1), (x0, r1)]
        sides = []
        for side in (-thick / 2, thick / 2):
            ring = []
            for x, r in corners:
                # (r, side) in the fin's own plane, turned about X by the fin's angle
                ring.append(bm.verts.new((x * CM, (r * cos_a - side * sin_a) * CM, (r * sin_a + side * cos_a) * CM)))
            sides.append(ring)
        lower, upper = sides
        bm.faces.new(lower)
        bm.faces.new(list(reversed(upper)))
        for j in range(4):
            k = (j + 1) % 4
            bm.faces.new((lower[k], lower[j], upper[j], upper[k]))


def add_ring(bm, x0, x1, radius, thick):
    """The hoop around a bomb's fins."""
    outer, inner = radius, radius - thick
    loops = []
    for x, r in ((x0, outer), (x1, outer), (x1, inner), (x0, inner)):
        loops.append([bm.verts.new((x * CM, r * CM * math.cos(a), r * CM * math.sin(a)))
                      for a in (2 * math.pi * s / SEGMENTS for s in range(SEGMENTS))])
    for a, b in zip(loops, loops[1:] + loops[:1]):
        for s in range(SEGMENTS):
            n = (s + 1) % SEGMENTS
            bm.faces.new((a[s], a[n], b[n], b[s])).smooth = True


def build(name, spec):
    mesh = bpy.data.meshes.new(name)
    bm = bmesh.new()
    lathe(bm, spec["profile"], spec["band"])
    if spec["fins"]:
        add_fins(bm, **spec["fins"])
    if name == "SM_Bomb":
        add_ring(bm, 1, 14, 17.5, 1.2)

    # Origin at the middle of the length, so the shell turns about its centre in flight.
    length = max(x for x, _ in spec["profile"])
    bmesh.ops.translate(bm, verts=bm.verts, vec=(-length / 2 * CM, 0, 0))
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    bm.to_mesh(mesh)
    bm.free()

    for material_name in ("Body", "Band"):
        mesh.materials.append(bpy.data.materials.get(material_name) or bpy.data.materials.new(material_name))
    mesh.set_sharp_from_angle(angle=math.radians(35))

    obj = bpy.data.objects.new(name, mesh)
    bpy.context.scene.collection.objects.link(obj)
    return obj


def export(obj):
    bpy.ops.object.select_all(action="DESELECT")
    obj.select_set(True)
    bpy.context.view_layer.objects.active = obj
    path = os.path.join(OUT_DIR, obj.name + ".fbx")
    bpy.ops.export_scene.fbx(filepath=path, use_selection=True, object_types={"MESH"}, mesh_smooth_type="EDGE",
                             axis_forward="-Z", axis_up="Y", bake_space_transform=True, add_leaf_bones=False)
    tris = sum(len(p.vertices) - 2 for p in obj.data.polygons)
    print(f"[Ordnance] {obj.name}: {tris} triangles, {tuple(round(d * 100, 1) for d in obj.dimensions)} cm -> {path}")


def main():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    os.makedirs(OUT_DIR, exist_ok=True)
    for name, spec in ORDNANCE.items():
        export(build(name, spec))


main()
