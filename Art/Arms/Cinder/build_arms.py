"""Builds the Cinder first-person arms inside Blender from the reduced left gauntlet.

Run inside Blender with the names below defined first:
    S        scale of the result: 1.0 = metres (to check against the rifle), 100.0 = centimetres (for FBX export)
    SUFFIX   appended to the object names, so a check build and an export build can coexist

It makes one mesh holding the left gauntlet and a mirrored right one, a skeleton using UE mannequin
bone names, computed skin weights, and a two-frame action that holds the Cinder rifle. The root bone
sits on the rifle's root (the top of the pistol grip), so the arms attach to the gun with no offset.

All measurements are centimetres in the rifle's space: +X forward, +Y left, +Z up.
"""
import math

import bpy
import numpy as np
from mathutils import Matrix, Vector

SRC = "SK_Cinder_Gauntlet"          # reduced left gauntlet, in metres
U = S / 100.0                        # centimetres to scene units

# ---------------------------------------------------------------- rest layout of the left gauntlet (cm)
WRIST = np.array([3.0, 0.0, 8.0])
ELBOW_END = np.array([21.9, 0.0, 8.0])
PALM = np.array([-4.5, 3.2, 7.5])    # a point on the palm's surface
F_REST = np.array([-1.0, 0.0, 0.0])  # fingers point this way
N_REST = np.array([0.0, 1.0, 0.0])   # out of the palm
FINGERS = {                           # name: (part, z, knuckle x, tip x)
    "index": ("part_4", 11.0, -9.5, -21.0),
    "middle": ("part_3", 8.0, -9.5, -21.7),
    "ring": ("part_5", 5.3, -9.5, -20.1),
    "pinky": ("part_12", 2.3, -9.3, -16.0),
}
JOINT_AT = (0.0, 0.42, 0.72)         # where each finger bone starts, as a fraction of the finger
THUMB_BASE = np.array([-1.5, 2.5, 15.2])
THUMB_TIP = np.array([-13.0, 3.6, 16.4])
FOREARM_PARTS = {"part_1", "part_2", "part_6", "part_7", "part_8", "part_9", "part_10", "part_13", "part_15"}


def finger_joints(name):
    _, z, mcp, tip = FINGERS[name]
    length = mcp - tip
    xs = [mcp - f * length for f in JOINT_AT] + [tip]
    mid = (mcp + tip) / 2
    return [np.array([x, -1.5 - 0.2 * (x - mid), z]) for x in xs]


def thumb_joints():
    return [THUMB_BASE + f * (THUMB_TIP - THUMB_BASE) for f in JOINT_AT] + [THUMB_TIP]


def smooth(edge0, edge1, x):
    t = np.clip((x - edge0) / (edge1 - edge0), 0.0, 1.0)
    return t * t * (3 - 2 * t)


def chain_weights(s, length):
    """Weights for (parent, bone 1, bone 2, bone 3) at distance s along a finger from its first joint."""
    a = smooth(-0.6, 0.6, s)
    b = smooth(JOINT_AT[1] * length - 0.5, JOINT_AT[1] * length + 0.5, s)
    c = smooth(JOINT_AT[2] * length - 0.5, JOINT_AT[2] * length + 0.5, s)
    return 1 - a, a * (1 - b), b * (1 - c), c


# ---------------------------------------------------------------- mesh
src = bpy.data.objects[SRC]
group_name = {g.index: g.name for g in src.vertex_groups}
part_of = [group_name[v.groups[0].group] for v in src.data.vertices]
rest = np.array([v.co[:] for v in src.data.vertices]) * 100.0
count = len(rest)

weights = [dict() for _ in range(count)]
thumb_dir = (THUMB_TIP - THUMB_BASE) / np.linalg.norm(THUMB_TIP - THUMB_BASE)
thumb_len = float(np.linalg.norm(THUMB_TIP - THUMB_BASE))
for i, (p, part) in enumerate(zip(rest, part_of)):
    w = weights[i]
    finger = next((n for n, d in FINGERS.items() if d[0] == part), None)
    if finger is None and part == "part_0" and p[2] < 4.3 and p[0] < -9.0:
        finger = "pinky"             # the pinky's cloth is part of the glove
    if part in FOREARM_PARTS:
        w["lowerarm"] = 1.0
    elif finger:
        _, _, mcp, tip = FINGERS[finger]
        hand, w1, w2, w3 = chain_weights(mcp - p[0], mcp - tip)
        w.update({"hand": hand, finger + "_01": w1, finger + "_02": w2, finger + "_03": w3})
    elif part == "part_0":
        member = float(smooth(12.8, 14.2, p[2]))
        hand, w1, w2, w3 = chain_weights(float((p - THUMB_BASE) @ thumb_dir), thumb_len)
        w.update({"hand": 1 - member + member * hand, "thumb_01": member * w1, "thumb_02": member * w2, "thumb_03": member * w3})
    else:
        w["hand"] = 1.0

mesh = bpy.data.meshes.new("SK_Cinder_Arms" + SUFFIX)
left = src.data.copy()
left.transform(Matrix.Scale(S, 4))
right = left.copy()
right.transform(Matrix.Scale(-1.0, 4, Vector((0, 0, 1))))
right.flip_normals()
import bmesh
bm = bmesh.new()
bm.from_mesh(left)
bm.from_mesh(right)
# The source mesh carries its old per-part weights; left in, they would be read as weights for the new bones.
for layer in list(bm.verts.layers.deform.values()):
    bm.verts.layers.deform.remove(layer)
bm.to_mesh(mesh)
bm.free()
bpy.data.meshes.remove(left)
bpy.data.meshes.remove(right)
for poly in mesh.polygons:
    poly.use_smooth = True
mesh.materials.clear()
mesh.materials.append(bpy.data.materials["M_Cinder_Gauntlet"])

coll = bpy.data.collections.get("Cinder_Arms") or bpy.data.collections.new("Cinder_Arms")
if coll.name not in bpy.context.scene.collection.children:
    bpy.context.scene.collection.children.link(coll)
obj = bpy.data.objects.new("SK_Cinder_Arms" + SUFFIX, mesh)
coll.objects.link(obj)
for side, offset in (("_l", 0), ("_r", count)):
    for i, w in enumerate(weights):
        for bone, value in w.items():
            if value > 0.001:
                name = bone + side
                group = obj.vertex_groups.get(name) or obj.vertex_groups.new(name=name)
                group.add([i + offset], float(value), "REPLACE")

# ---------------------------------------------------------------- skeleton


def mirror(p):
    return np.array([p[0], p[1], -p[2]])


rest_bones = {"root": (np.zeros(3), np.array([0.0, 0.0, 5.0]), None)}
for side, flip in (("_l", lambda p: p), ("_r", mirror)):
    rest_bones["lowerarm" + side] = (flip(ELBOW_END), flip(WRIST), "root")
    rest_bones["hand" + side] = (flip(WRIST), flip(np.array([-9.5, -1.0, 7.5])), "lowerarm" + side)
    chains = {name: finger_joints(name) for name in FINGERS}
    chains["thumb"] = thumb_joints()
    for name, joints in chains.items():
        parent = "hand" + side
        for k in range(3):
            bone = "%s_%02d%s" % (name, k + 1, side)
            rest_bones[bone] = (flip(joints[k]), flip(joints[k + 1]), parent)
            parent = bone

arm = bpy.data.armatures.new("Cinder_Arms_Skeleton" + SUFFIX)
aobj = bpy.data.objects.new("Armature" if S == 100.0 else "Cinder_Arms_Rig" + SUFFIX, arm)
coll.objects.link(aobj)
for o in bpy.context.scene.objects:
    o.select_set(False)
aobj.select_set(True)
bpy.context.view_layer.objects.active = aobj
win = bpy.context.window_manager.windows[0]
area = [a for a in win.screen.areas if a.type == "VIEW_3D"][0]
region = [r for r in area.regions if r.type == "WINDOW"][0]
ctx = dict(window=win, area=area, region=region, active_object=aobj, object=aobj)
with bpy.context.temp_override(**ctx):
    bpy.ops.object.mode_set(mode="EDIT")
    for name, (head, tail, parent) in rest_bones.items():
        b = arm.edit_bones.new(name)
        b.head = Vector(head * U)
        b.tail = Vector(tail * U)
        b.roll = 0.0
        if parent:
            b.parent = arm.edit_bones[parent]
    bpy.ops.object.mode_set(mode="OBJECT")
obj.parent = aobj
obj.modifiers.new("Armature", "ARMATURE").object = aobj

# ---------------------------------------------------------------- the rifle hold pose


def unit(v):
    v = np.asarray(v, dtype=float)
    return v / np.linalg.norm(v)


def to4(rot, pos=None):
    m = np.eye(4)
    m[:3, :3] = rot
    if pos is not None:
        m[:3, 3] = pos
    return m


def about(point, axis, degrees):
    axis = unit(axis)
    a = math.radians(degrees)
    k = np.array([[0, -axis[2], axis[1]], [axis[2], 0, -axis[0]], [-axis[1], axis[0], 0]])
    rot = np.eye(3) + math.sin(a) * k + (1 - math.cos(a)) * (k @ k)
    return to4(np.eye(3), point) @ to4(rot) @ to4(np.eye(3), -np.asarray(point))


def shortest_arc(point, a, b):
    a, b = unit(a), unit(b)
    axis = np.cross(a, b)
    if np.linalg.norm(axis) < 1e-6:
        return np.eye(4)
    return about(point, axis, math.degrees(math.acos(float(np.clip(a @ b, -1, 1)))))


def frame(f, n, right_hand):
    f, n = unit(f), unit(n)
    n = unit(n - (n @ f) * f)
    t = np.cross(f, n) if right_hand else np.cross(n, f)
    return np.column_stack([f, n, t])


# Each hand: where the palm point goes, which way the fingers and the palm face, where the forearm
# comes from, and how far each joint of each finger curls (degrees).
POSES = {
    "_r": dict(palm=[-3.6, -3.0, -5.2], fingers=[0.80, 0.50, -0.33], normal=[-0.45, 0.87, -0.10], forearm=[-0.82, -0.30, -0.48],
               curl={"index": (52, 72, 35), "middle": (62, 82, 42), "ring": (64, 84, 44), "pinky": (66, 80, 40), "thumb": (12, 18, 12)}),
    "_l": dict(palm=[26.5, 1.4, -3.0], fingers=[0.35, -0.94, 0.0], normal=[0.0, 0.0, 1.0], forearm=[-0.80, 0.25, -0.55],
               curl={"index": (62, 55, 30), "middle": (66, 58, 30), "ring": (66, 58, 30), "pinky": (64, 55, 28), "thumb": (10, 15, 10)}),
}

deform = {"root": np.eye(4)}
for side, flip in (("_l", lambda p: p), ("_r", mirror)):
    pose = POSES[side]
    right_hand = side == "_r"
    rest_frame = frame(F_REST, N_REST, right_hand)
    target_frame = frame(pose["fingers"], pose["normal"], right_hand)
    rot = target_frame @ rest_frame.T
    hand = to4(rot, np.asarray(pose["palm"], dtype=float) - rot @ flip(PALM))
    wrist_now = (hand @ np.append(flip(WRIST), 1.0))[:3]
    forearm_now = rot @ unit(ELBOW_END - WRIST)
    deform["lowerarm" + side] = shortest_arc(wrist_now, forearm_now, pose["forearm"]) @ hand
    deform["hand" + side] = hand
    curl_axis = np.cross(F_REST, N_REST)
    thumb_axis = np.cross(flip(THUMB_TIP - THUMB_BASE), flip(np.array([0.0, 0.6, -0.8])))
    chains = {name: finger_joints(name) for name in FINGERS}
    chains["thumb"] = thumb_joints()
    for name, joints in chains.items():
        current = hand
        for k in range(3):
            axis = thumb_axis if name == "thumb" else curl_axis
            current = current @ about(flip(joints[k]), axis, pose["curl"][name][k])
            deform["%s_%02d%s" % (name, k + 1, side)] = current


def depth(name):
    d = 0
    while rest_bones[name][2]:
        name = rest_bones[name][2]
        d += 1
    return d


for name in sorted(rest_bones, key=depth):
    pb = aobj.pose.bones[name]
    pb.rotation_mode = "QUATERNION"
    d = deform[name].copy()
    d[:3, 3] *= U
    pb.matrix = Matrix(d.tolist()) @ arm.bones[name].matrix_local
    bpy.context.view_layer.update()
for frame_number in (1, 2):
    for pb in aobj.pose.bones:
        pb.keyframe_insert("location", frame=frame_number)
        pb.keyframe_insert("rotation_quaternion", frame=frame_number)
aobj.animation_data.action.name = "A_Cinder_Arms_RifleHold" + SUFFIX
bpy.context.scene.frame_start = 1
bpy.context.scene.frame_end = 2
print("built", obj.name, "tris", sum(len(p.vertices) - 2 for p in mesh.polygons), "bones", len(rest_bones))
