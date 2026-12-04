"""Builds the Cinder Accord soldier: body, armour sets, first-person arms and the rifle hold pose.

Headless, from the project folder (the rifle's .blend holds the reduced gauntlet, SK_Cinder_Gauntlet):
    blender -b Art/Weapons/Cinder/Rifle/Cinder_Rifle.blend -P Art/Characters/Cinder/build_cinder.py
Then import the result into Unreal with Art/Characters/import_characters.py.

Everything is on the mannequin skeleton (see ../character_kit.py) and is rebuilt from nothing:

    SK_Cinder_Body             undersuit, helmet, boots, belt and the two gauntlets
    SK_Cinder_Armour_<Weight>  the plates a frame of that weight adds: Light, Medium, Heavy
    SK_Cinder_Arms             the gauntlets alone, for first person
    A_Cinder_Arms_RifleHold    the pose that puts the hands on the Cinder rifle; the game also reads
                               the third-person grip from it (where the rifle sits in the right hand)

The body is a blockout: lofted tubes for the undersuit and chamfered boxes for the plates. The
gauntlets are the real ones, bent from their flat modelling pose onto the mannequin's hand. The
hand's bones are moved (never turned) to the gauntlet's joints, because the gauntlet is larger
than the mannequin's hand.

Set CHARACTER_PREVIEW_DIR to also render check images there.
"""
import math
import os
import sys

import bpy
import numpy as np
from mathutils import Matrix

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
import character_kit as kit
from character_kit import about, apply, frame, shortest_arc, smooth, to4, unit

OUT_DIR = os.path.join(kit.PROJECT_DIR, "Content", "Characters", "Cinder")
GAUNTLET_SOURCE = "SK_Cinder_Gauntlet"      # the reduced left gauntlet, in metres
GAUNTLET_MATERIAL = "M_Cinder_Gauntlet"

FRONT = np.array([0.0, -1.0, 0.0])
UP = np.array([0.0, 0.0, 1.0])
LEFT = np.array([1.0, 0.0, 0.0])

COLOURS = {"Undersuit": (0.03, 0.03, 0.035), "Plate": (0.09, 0.095, 0.1), "Accent": (0.95, 0.45, 0.1)}

# ---------------------------------------------------------------- the gauntlet as modelled (cm)
# Its own space: fingers along -X, palm facing +Y, thumb towards +Z, forearm along +X.
WRIST = np.array([3.0, 0.0, 8.0])
ELBOW_END = np.array([21.9, 0.0, 8.0])
PALM = np.array([-4.5, 3.2, 7.5])    # a point on the palm's surface
F_REST = np.array([-1.0, 0.0, 0.0])  # fingers point this way
N_REST = np.array([0.0, 1.0, 0.0])   # out of the palm
T_REST = np.array([0.0, 0.0, 1.0])   # towards the thumb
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
CURL_AXIS = np.cross(F_REST, N_REST)
THUMB_AXIS = np.cross(THUMB_TIP - THUMB_BASE, np.array([0.0, 0.6, -0.8]))


def finger_joints(name):
    _, z, mcp, tip = FINGERS[name]
    length = mcp - tip
    xs = [mcp - f * length for f in JOINT_AT] + [tip]
    mid = (mcp + tip) / 2
    return [np.array([x, -1.5 - 0.2 * (x - mid), z]) for x in xs]


def thumb_joints():
    return [THUMB_BASE + f * (THUMB_TIP - THUMB_BASE) for f in JOINT_AT] + [THUMB_TIP]


CHAINS = {name: finger_joints(name) for name in FINGERS}
CHAINS["thumb"] = thumb_joints()


def chain_weights(s, length):
    """Weights for (parent, bone 1, bone 2, bone 3) at distance s along a finger from its first joint."""
    a = smooth(-0.6, 0.6, s)
    b = smooth(JOINT_AT[1] * length - 0.5, JOINT_AT[1] * length + 0.5, s)
    c = smooth(JOINT_AT[2] * length - 0.5, JOINT_AT[2] * length + 0.5, s)
    return 1 - a, a * (1 - b), b * (1 - c), c


def gauntlet_weights(source):
    """Per vertex, {bone without its side: weight}, worked out from where the vertex is on the gauntlet."""
    group_name = {g.index: g.name for g in source.vertex_groups}
    part_of = [group_name[v.groups[0].group] for v in source.data.vertices]
    rest = np.array([v.co[:] for v in source.data.vertices]) * 100.0
    thumb_dir = unit(THUMB_TIP - THUMB_BASE)
    thumb_len = float(np.linalg.norm(THUMB_TIP - THUMB_BASE))
    weights = []
    for p, part in zip(rest, part_of):
        w = {}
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
        weights.append({bone: float(value) for bone, value in w.items() if value > 0.001})
    return rest, weights


def fit_gauntlet(sk):
    """Where each part of the left gauntlet goes on the mannequin's left arm at rest.

    Returns {bone without its side: 4x4 from gauntlet space to the body}, and moves the hand's
    bones (both sides) to the gauntlet's joints.
    """
    hand_pos = sk.pos("hand_l")
    fingers = unit(sk.pos("middle_01_l") - hand_pos)
    knuckles = sk.pos("index_01_l") - sk.pos("pinky_01_l")
    thumbward = unit(knuckles - (knuckles @ fingers) * fingers)
    normal = np.cross(fingers, thumbward)
    hand_rot = np.column_stack([fingers, normal, thumbward]) @ np.column_stack([F_REST, N_REST, T_REST]).T
    fit = {"hand": to4(hand_rot, hand_pos) @ to4(np.eye(3), -WRIST)}

    # The cuff follows the forearm, rolled to agree with the hand.
    forearm = unit(sk.pos("lowerarm_l") - hand_pos)
    fit["lowerarm"] = to4(shortest_arc(hand_rot @ unit(ELBOW_END - WRIST), forearm) @ hand_rot, hand_pos) @ to4(np.eye(3), -WRIST)

    moved = {}
    for name, joints in CHAINS.items():
        at = [sk.pos("%s_%02d_l" % (name, k)) for k in (1, 2, 3)]
        along = [unit(at[1] - at[0]), unit(at[2] - at[1])]
        # The last bone has no child to point at, so it uses its own axis, signed like its parent's.
        parent_axis = sk.rest["%s_02_l" % name][:3, 0]
        last_axis = sk.rest["%s_03_l" % name][:3, 0]
        along.append(last_axis * (1.0 if parent_axis @ along[1] > 0 else -1.0))
        if name == "thumb":
            source_axis, target_axis = THUMB_AXIS, np.cross(along[0], along[1])
        else:
            source_axis, target_axis = CURL_AXIS, -thumbward

        position = apply(fit["hand"], joints[0])
        for k in range(3):
            bone = "%s_%02d" % (name, k + 1)
            rot = frame(along[k], target_axis) @ frame(joints[k + 1] - joints[k], source_axis).T
            fit[bone] = to4(rot, position) @ to4(np.eye(3), -joints[k])
            moved[bone] = position
            position = position + rot @ (joints[k + 1] - joints[k])

    for bone, position in moved.items():
        sk.move(bone + "_l", position)
        sk.move(bone + "_r", position * np.array([-1.0, 1.0, 1.0]))
    return fit


def add_gauntlets(builder, source, rest, weights, fit):
    """Both gauntlets, skinned from their modelling pose onto the body's rest pose."""
    homogeneous = np.column_stack([rest, np.ones(len(rest))])
    fitted = np.zeros((len(rest), 3))
    for bone, matrix in fit.items():
        share = np.array([w.get(bone, 0.0) for w in weights])
        fitted += share[:, None] * (homogeneous @ matrix.T)[:, :3]
    total = np.array([sum(w.values()) for w in weights])
    fitted /= total[:, None]
    for side, sign in (("_l", 1.0), ("_r", -1.0)):
        builder.add_mesh(fitted * np.array([sign, 1.0, 1.0]), source.data,
                         [{bone + side: value for bone, value in w.items()} for w in weights],
                         "Gauntlet", flip=sign < 0)


# ---------------------------------------------------------------- the body

# Height, centre (Y), half width, half depth of the torso's cross-section.
TORSO = [
    (82.0, -1.0, 9.0, 8.0),
    (88.0, -1.5, 15.5, 10.0),
    (95.0, -2.0, 17.0, 11.0),
    (104.0, -2.5, 14.5, 10.0),
    (114.0, -3.5, 15.0, 10.5),
    (124.0, -4.0, 17.0, 11.5),
    (135.0, -3.5, 18.5, 12.0),
    (143.0, -1.5, 18.5, 11.0),
    (147.0, -0.5, 16.0, 10.0),
    (150.0, 0.5, 10.0, 8.5),
    (153.0, 0.6, 7.0, 7.0),
    (158.0, 0.0, 6.0, 6.2),
    (164.0, -0.5, 6.0, 6.2),
]
SPINE = ["pelvis", "spine_01", "spine_02", "spine_03", "spine_04", "spine_05", "neck_01", "neck_02", "head"]


def torso_at(z):
    """Centre (Y), half width and half depth of the torso at a height."""
    heights = [k[0] for k in TORSO]
    return tuple(float(np.interp(z, heights, [k[i] for k in TORSO])) for i in (1, 2, 3))


def torso_front(z):
    centre, _, depth = torso_at(z)
    return centre - depth


def torso_back(z):
    centre, _, depth = torso_at(z)
    return centre + depth


def spine_weights(sk):
    heights = [sk.pos(bone)[2] for bone in SPINE]

    def weights(p):
        reached = [1.0] + [float(smooth(h - 2.5, h + 2.5, p[2])) for h in heights[1:]]
        reached.append(0.0)
        return {bone: reached[i] - reached[i + 1] for i, bone in enumerate(SPINE) if reached[i] - reached[i + 1] > 0.001}
    return weights


def limb_stations(points, radii):
    """Stations for a loft along a bent limb: radii is [(distance along, radius)]."""
    lengths = [float(np.linalg.norm(b - a)) for a, b in zip(points, points[1:])]
    stations = []
    for distance, radius in radii:
        d, segment = distance, 0
        while segment < len(lengths) - 1 and d > lengths[segment]:
            d -= lengths[segment]
            segment += 1
        along = unit(points[segment + 1] - points[segment])
        side = unit(np.cross(FRONT, along))
        stations.append((points[segment] + along * d, side, np.cross(along, side), radius, radius))
    return stations


def joint_weights(points, bones, blend):
    """Skin weights along a limb: each bone owns the stretch after its joint, blending across the joint."""
    def weights(p):
        reached = [1.0]
        for joint, before, after in zip(points[1:], points, points[2:] + [None]):
            along = unit(joint - before)
            reached.append(float(smooth(-blend, blend, (p - joint) @ along)))
        reached.append(0.0)
        return {bone: reached[i] - reached[i + 1] for i, bone in enumerate(bones) if reached[i] - reached[i + 1] > 0.001}
    return weights


def limb_axes(start, end, facing):
    """Axes for a plate lying on a limb: X across it, Y out of its surface (towards facing), Z along it."""
    along = unit(end - start)
    out = unit(facing - (facing @ along) * along)
    return np.column_stack([np.cross(out, along), out, along])


def build_body(builder, sk):
    J = sk.pos
    builder.loft([((0.0, c, z), LEFT, -FRONT, rx, ry)
                  for z in np.arange(82.0, 164.1, 2.0) for c, rx, ry in [torso_at(z)]],
                 spine_weights(sk))

    def left_side():
        hip, knee, ankle = J("thigh_l"), J("calf_l"), J("foot_l")
        builder.loft(limb_stations([hip, knee, ankle], [(0, 10.0), (6, 10.0), (14, 9.5), (24, 8.6), (34, 7.8), (40, 7.3), (43.3, 7.2),
                                                        (47, 7.1), (53, 7.1), (60, 7.3), (68, 6.6), (76, 5.8), (83, 5.3)]),
                     joint_weights([hip, knee, ankle], ["thigh_l", "calf_l", "foot_l"], 4.0))

        shoulder, elbow, wrist = J("upperarm_l"), J("lowerarm_l"), J("hand_l")
        builder.loft(limb_stations([shoulder - unit(elbow - shoulder) * 2.5, elbow, wrist],
                                   [(0, 6.2), (2.5, 6.6), (8, 6.2), (16, 5.6), (24, 5.2), (27, 5.0), (30.3, 5.0), (33.5, 5.0), (37, 4.9), (43, 4.6)]),
                     joint_weights([shoulder, elbow, wrist], ["upperarm_l", "lowerarm_l", "hand_l"], 3.5))

        # Boots: heel block, forefoot and toe, and a shaft up the shin.
        ball = J("ball_l")
        forward = unit((ball - ankle) * np.array([1.0, 1.0, 0.0]))
        axes = np.column_stack([np.cross(forward, UP), forward, UP])
        ground = ankle * np.array([1.0, 1.0, 0.0])
        builder.plate(ground + forward * -1.0 + UP * 6.0, axes, (5.0, 6.5, 6.0), {"foot_l": 1.0}, bevel=1.4)
        builder.plate(ground + forward * 8.5 + UP * 3.8, axes, (5.0, 5.0, 3.8), {"foot_l": 1.0}, bevel=1.2)
        builder.plate(ground + forward * 18.5 + UP * 3.2, axes, (4.9, 5.0, 3.2), {"ball_l": 1.0}, bevel=1.4)
        shin = limb_axes(knee, ankle, FRONT)
        builder.plate(knee + shin[:, 2] * 35.5, shin, (6.4, 6.8, 5.5), {"calf_l": 1.0}, bevel=1.2)

        # Helmet sides: ear blocks and a respirator canister.
        builder.plate((10.6, 0.5, 171.0), np.eye(3), (1.6, 4.2, 4.2), {"head": 1.0}, bevel=0.8)
        builder.plate((5.4, -12.4, 164.6), np.eye(3), (2.3, 2.6, 2.3), {"head": 1.0}, bevel=0.7)

    builder.mirrored(left_side)

    # Helmet: a blocky shell with a face plate, an enamel brow and cooling ribs on top.
    head = {"head": 1.0}
    builder.plate((0.0, 0.5, 173.5), np.eye(3), (10.2, 11.8, 9.8), head, bevel=3.0, taper=(0.86, 0.9))
    builder.plate((0.0, -11.0, 167.5), np.eye(3), (5.2, 2.6, 5.0), head, bevel=1.2, taper=(1.3, 1.0))
    builder.plate((0.0, -11.9, 174.2), np.eye(3), (7.4, 0.9, 1.7), head, "Accent", bevel=0.4)
    builder.plate((0.0, 9.6, 166.0), np.eye(3), (8.0, 2.2, 4.0), head, bevel=1.0)
    for x in (-4.0, 0.0, 4.0):
        builder.plate((x, 2.0, 183.4), np.eye(3), (0.9, 7.0, 1.2), head, bevel=0.3)

    # A collar ring, so the neck does not read as bare.
    builder.loft([((0.0, c, z), LEFT, -FRONT, max(rx, 7.4) + 1.6, max(ry, 7.4) + 1.6) for z in (150.5, 153.5, 157.0) for c, rx, ry in [torso_at(z)]],
                 spine_weights(sk), "Plate", sides=16)

    # Belt and buckle.
    builder.loft([((0.0, c, z), LEFT, -FRONT, rx + 1.3, ry + 1.3) for z in (96.0, 101.0) for c, rx, ry in [torso_at(z)]],
                 {"pelvis": 1.0}, "Plate", sides=20)
    builder.plate((0.0, torso_front(98.5) - 1.7, 98.5), np.eye(3), (3.2, 0.8, 2.8), {"pelvis": 1.0}, "Accent", bevel=0.4)


# What each weight of frame wears. Sizes are half extents in centimetres.
ARMOUR = {
    "Light": dict(chest=(12.0, 1.6, 7.0), back=(11.5, 1.5, 7.5), pack=(6.0, 2.4, 6.0), stacks=False, collar=False,
                  abdomen=False, tassets=None, pauldron=(5.4, 1.6, 5.0), lame=False, upper_arm=False,
                  thigh=None, outer_thigh=False, knee=(4.6, 2.0, 4.6), shin=(4.2, 1.3, 10.0), calf=False),
    "Medium": dict(chest=(14.5, 2.4, 9.0), back=(13.5, 2.0, 9.5), pack=(8.5, 3.6, 9.0), stacks=False, collar=False,
                   abdomen=True, tassets=(1.7, 7.0, 6.5), pauldron=(7.0, 2.2, 7.5), lame=False, upper_arm=True,
                   thigh=(6.0, 1.7, 12.0), outer_thigh=False, knee=(5.2, 2.4, 5.4), shin=(4.8, 1.6, 12.5), calf=False),
    "Heavy": dict(chest=(16.0, 3.4, 10.0), back=(15.0, 2.8, 10.5), pack=(10.5, 4.6, 11.0), stacks=True, collar=True,
                  abdomen=True, tassets=(2.4, 8.5, 8.0), pauldron=(8.6, 3.0, 9.0), lame=True, upper_arm=True,
                  thigh=(7.0, 2.4, 13.5), outer_thigh=True, knee=(6.0, 3.0, 6.2), shin=(5.6, 2.2, 13.5), calf=True),
}


def build_armour(builder, sk, spec):
    J = sk.pos
    chest = {"spine_04": 1.0}
    half = spec["chest"]
    builder.plate((0.0, torso_front(132.5) - half[1] * 0.55, 132.5), np.eye(3), half, chest, bevel=1.2, taper=(1.12, 1.0))
    half = spec["back"]
    back = torso_back(132.0) + half[1] * 0.55
    builder.plate((0.0, back, 132.0), np.eye(3), half, chest, bevel=1.2, taper=(1.1, 1.0))

    # The pack, with cooling ribs down its back.
    pack = spec["pack"]
    pack_y = back + half[1] + pack[1] - 0.6
    builder.plate((0.0, pack_y, 131.0), np.eye(3), pack, chest, bevel=1.2)
    ribs = 4
    for i in range(ribs):
        x = (i - (ribs - 1) / 2) * pack[0] * 0.5
        builder.plate((x, pack_y + pack[1] + 0.5, 131.0), np.eye(3), (0.8, 1.0, pack[2] * 0.82), chest, bevel=0.3)
    if spec["stacks"]:
        for x in (-6.8, 6.8):
            builder.plate((x, pack_y + 0.5, 131.0 + pack[2] + 4.5), np.eye(3), (2.2, 2.2, 5.5), chest, bevel=0.6)
            builder.plate((x, pack_y + 0.5, 131.0 + pack[2] + 10.4), np.eye(3), (2.5, 2.5, 0.7), chest, "Accent", bevel=0.25)
    if spec["collar"]:
        collar = {"spine_05": 1.0}
        builder.plate((0.0, torso_front(147.0) - 1.6, 148.0), np.eye(3), (9.5, 1.8, 3.6), collar, bevel=0.9)
        builder.plate((0.0, torso_back(147.0) + 1.8, 149.5), np.eye(3), (9.5, 1.8, 5.0), collar, bevel=0.9)
    if spec["abdomen"]:
        builder.plate((0.0, torso_front(109.5) - 1.0, 109.5), np.eye(3), (9.5, 1.6, 3.6), {"spine_02": 1.0})
        builder.plate((0.0, torso_front(117.5) - 1.0, 117.5), np.eye(3), (11.0, 1.6, 3.8), {"spine_03": 1.0})
    if spec["tassets"]:
        builder.plate((0.0, torso_front(89.5) - 1.0, 89.5), np.eye(3), (5.5, 1.6, 5.0), {"pelvis": 1.0}, taper=(1.25, 1.0))

    def left_side():
        shoulder, elbow, wrist = J("upperarm_l"), J("lowerarm_l"), J("hand_l")
        outward = unit(np.array([1.0, 0.0, 0.7]))
        arm = limb_axes(shoulder, elbow, outward)
        along, out = arm[:, 2], arm[:, 1]
        half = spec["pauldron"]
        upper = {"upperarm_l": 1.0}
        builder.plate(shoulder + along * (half[2] - 4.0) + out * (4.8 + half[1]), arm, half, upper, bevel=1.5, taper=(0.85, 1.0))
        builder.plate(shoulder + along * (half[2] + 1.0) + out * (4.8 + 2 * half[1] + 0.2), arm, (half[0] + 0.1, 0.5, 1.4), upper, "Accent", bevel=0.2)
        if spec["lame"]:
            builder.plate(shoulder + along * (2 * half[2] - 1.0) + out * 7.2, arm, (7.0, 2.0, 5.0), upper, bevel=1.2, taper=(0.85, 1.0))
        if spec["upper_arm"]:
            builder.plate(shoulder + along * 18.5 + out * 6.2, arm, (4.2, 1.5, 5.5), upper)
            # A cop on the outside of the elbow.
            outside = -unit(unit(shoulder - elbow) + unit(wrist - elbow))
            builder.plate(elbow + outside * 3.6, limb_axes(elbow, wrist, outside), (3.8, 2.6, 3.8), {"lowerarm_l": 1.0}, bevel=1.2)

        hip, knee, ankle = J("thigh_l"), J("calf_l"), J("foot_l")
        thigh = limb_axes(hip, knee, FRONT)
        if spec["tassets"]:
            half = spec["tassets"]
            _, width, _ = torso_at(90.0)
            builder.plate((width + 1.6 + half[0] * 0.4, -2.0, 90.0), np.eye(3), half, {"pelvis": 1.0}, bevel=0.9)
        if spec["thigh"]:
            half = spec["thigh"]
            builder.plate(hip + thigh[:, 2] * 22.0 + thigh[:, 1] * (8.8 + half[1] * 0.6), thigh, half, {"thigh_l": 1.0}, taper=(0.85, 1.0))
        if spec["outer_thigh"]:
            side = limb_axes(hip, knee, LEFT)
            builder.plate(hip + side[:, 2] * 22.0 + side[:, 1] * 10.2, side, (6.0, 2.0, 12.0), {"thigh_l": 1.0}, taper=(0.85, 1.0))

        shin = limb_axes(knee, ankle, FRONT)
        calf = {"calf_l": 1.0}
        half = spec["knee"]
        builder.plate(knee + shin[:, 1] * (6.4 + half[1] * 0.5) + shin[:, 2] * 0.5, shin, half, calf, bevel=1.4)
        half = spec["shin"]
        builder.plate(knee + shin[:, 2] * 19.0 + shin[:, 1] * (6.6 + half[1] * 0.6), shin, half, calf, taper=(0.8, 1.0))
        if spec["calf"]:
            rear = limb_axes(knee, ankle, -FRONT)
            builder.plate(knee + rear[:, 2] * 17.0 + rear[:, 1] * 8.0, rear, (5.0, 1.8, 9.0), calf, taper=(0.8, 1.0))

    builder.mirrored(left_side)


# ---------------------------------------------------------------- the rifle hold pose
# In the rifle's space: +X along the barrel, +Y left, +Z up, origin at the top of the pistol grip.
# Each hand: where the palm point goes, which way the fingers and the palm face, where the forearm
# comes from, and how far each joint of each finger curls (degrees).
POSES = {
    "_r": dict(palm=[-3.6, -3.0, -5.2], fingers=[0.80, 0.50, -0.33], normal=[-0.45, 0.87, -0.10], forearm=[-0.82, -0.30, -0.48],
               curl={"index": (52, 72, 35), "middle": (62, 82, 42), "ring": (64, 84, 44), "pinky": (66, 80, 40), "thumb": (12, 18, 12)}),
    "_l": dict(palm=[26.5, 1.4, -3.0], fingers=[0.35, -0.94, 0.0], normal=[0.0, 0.0, 1.0], forearm=[-0.80, 0.25, -0.55],
               curl={"index": (62, 55, 30), "middle": (66, 58, 30), "ring": (66, 58, 30), "pinky": (64, 55, 28), "thumb": (10, 15, 10)}),
}
# The eye in the rifle's space when the gun is at the hip (UFPSWeaponDef::ViewOffset, the other way
# round), and the shoulders below it. Only the forearms are drawn, so this just has to be plausible.
EYE = np.array([-32.0, 12.0, 18.0])
SHOULDERS = {"_l": EYE + np.array([-8.0, 19.0, -22.0]), "_r": EYE + np.array([-8.0, -19.0, -22.0])}
MIRROR_X = np.diag([-1.0, 1.0, 1.0, 1.0])
MIRROR_Z = np.diag([1.0, 1.0, -1.0, 1.0])


def hold_frame(fingers, normal, right_hand):
    f, n = unit(fingers), unit(normal)
    n = unit(n - (n @ f) * f)
    t = np.cross(f, n) if right_hand else np.cross(n, f)
    return np.column_stack([f, n, t])


def gauntlet_hold():
    """{bone: 4x4 taking that gauntlet's modelling space (the right one mirrored in Z) into the rifle's space}."""
    deform = {}
    for side in ("_l", "_r"):
        right = side == "_r"
        flip = (lambda p: np.array([p[0], p[1], -p[2]])) if right else (lambda p: np.asarray(p, dtype=float))
        pose = POSES[side]
        rot = hold_frame(pose["fingers"], pose["normal"], right) @ hold_frame(F_REST, N_REST, right).T
        hand = to4(rot, np.asarray(pose["palm"], dtype=float) - rot @ flip(PALM))
        wrist = apply(hand, flip(WRIST))
        swing = to4(shortest_arc(rot @ unit(ELBOW_END - WRIST), pose["forearm"]))
        deform["lowerarm" + side] = to4(np.eye(3), wrist) @ swing @ to4(np.eye(3), -wrist) @ hand
        deform["hand" + side] = hand
        thumb_axis = np.cross(flip(THUMB_TIP - THUMB_BASE), flip(np.array([0.0, 0.6, -0.8])))
        for name, joints in CHAINS.items():
            current = hand
            for k in range(3):
                current = current @ about(flip(joints[k]), thumb_axis if name == "thumb" else CURL_AXIS, pose["curl"][name][k])
                deform["%s_%02d%s" % (name, k + 1, side)] = current
    return deform


def side_fit(fit, bone):
    """The gauntlet-to-body fit for a sided bone; the right is the left's mirror image."""
    base, side = bone[:-2], bone[-2:]
    return fit[base] if side == "_l" else MIRROR_X @ fit[base] @ MIRROR_Z


def hold_pose(sk, fit):
    """{bone: 4x4 pose in the rifle's space} for every bone the hold moves. The rest follow their parents."""
    deform = gauntlet_hold()
    pose = {bone: matrix @ np.linalg.inv(side_fit(fit, bone)) @ sk.rest[bone] for bone, matrix in deform.items()}

    # Shoulders an upper arm's length from each elbow, a chest's width apart: the right one towards
    # where a shoulder would be, the left wherever on what is then possible comes nearest.
    upper = float(np.linalg.norm(sk.pos("lowerarm_l") - sk.pos("upperarm_l")))
    across = float(np.linalg.norm(sk.pos("upperarm_l") - sk.pos("upperarm_r")))
    elbow = {side: pose["lowerarm" + side][:3, 3] for side in ("_l", "_r")}
    wrist = {side: pose["hand" + side][:3, 3] for side in ("_l", "_r")}
    shoulder = {"_r": elbow["_r"] + upper * unit(SHOULDERS["_r"] - elbow["_r"])}
    between = shoulder["_r"] - elbow["_l"]
    distance = float(np.linalg.norm(between))
    if not abs(upper - across) < distance < upper + across:
        raise RuntimeError("The hold pose puts the elbows where no pair of shoulders can reach them.")
    a = (upper * upper - across * across + distance * distance) / (2 * distance)
    centre = elbow["_l"] + a * unit(between)
    towards = SHOULDERS["_l"] - centre
    towards = towards - (towards @ unit(between)) * unit(between)
    shoulder["_l"] = centre + math.sqrt(upper * upper - a * a) * unit(towards)

    # The whole body turns and moves to put its shoulders there.
    x = unit(shoulder["_l"] - shoulder["_r"])
    z = unit(UP - (UP @ x) * x)
    rot = np.column_stack([x, np.cross(z, x), z])
    middle = (sk.pos("upperarm_l") + sk.pos("upperarm_r")) / 2
    pose["root"] = to4(rot, (shoulder["_l"] + shoulder["_r"]) / 2 - rot @ middle) @ sk.rest["root"]

    for side in ("_l", "_r"):
        rest_shoulder, rest_elbow, rest_wrist = sk.pos("upperarm" + side), sk.pos("lowerarm" + side), sk.pos("hand" + side)
        before = frame(rest_elbow - rest_shoulder, np.cross(rest_elbow - rest_shoulder, rest_wrist - rest_elbow))
        after = frame(elbow[side] - shoulder[side], np.cross(elbow[side] - shoulder[side], wrist[side] - elbow[side]))
        pose["upperarm" + side] = to4(after @ before.T, shoulder[side]) @ to4(np.eye(3), -rest_shoulder) @ sk.rest["upperarm" + side]
    return pose


def key_pose(sk, armature, pose, action_name):
    """Poses the armature and keys it on two frames. Only the root is allowed to move; the rest only turn."""
    depth = {}
    for bone in sk.names():
        depth[bone] = 0 if not sk.parent[bone] else depth[sk.parent[bone]] + 1
    for bone in sorted(pose, key=lambda b: depth[b]):
        pb = armature.pose.bones[bone]
        pb.rotation_mode = "QUATERNION"
        pb.matrix = Matrix(pose[bone].tolist())
        bpy.context.view_layer.update()
        if bone != "root":
            if pb.location.length > 0.05:
                raise RuntimeError("%s would have to leave its joint by %.2f cm" % (bone, pb.location.length))
            pb.location = (0.0, 0.0, 0.0)
    for frame_number in (1, 2):
        for pb in armature.pose.bones:
            pb.rotation_mode = "QUATERNION"
            pb.keyframe_insert("rotation_quaternion", frame=frame_number)
        armature.pose.bones["root"].keyframe_insert("location", frame=frame_number)
    armature.animation_data.action.name = action_name
    bpy.context.scene.frame_start = 1
    bpy.context.scene.frame_end = 2
    bpy.context.view_layer.update()


# ---------------------------------------------------------------- check renders

def render_checks(directory, shots):
    """shots: [(name, camera position, look at, orthographic height or None for a 90 degree lens)]"""
    scene = bpy.context.scene
    scene.render.engine = "BLENDER_WORKBENCH"
    scene.display.shading.light = "STUDIO"
    scene.display.shading.color_type = "MATERIAL"
    scene.display.shading.show_cavity = True
    scene.render.resolution_x, scene.render.resolution_y = 900, 1100
    scene.world = scene.world or bpy.data.worlds.new("World")
    data = bpy.data.cameras.new("CheckCamera")
    camera = bpy.data.objects.new("CheckCamera", data)
    scene.collection.objects.link(camera)
    scene.camera = camera
    data.clip_start, data.clip_end = 1.0, 5000.0
    for name, position, target, height in shots:
        position, target = np.asarray(position, dtype=float), np.asarray(target, dtype=float)
        back = unit(position - target)
        right = unit(np.cross(UP, back))
        camera.matrix_world = Matrix(to4(np.column_stack([right, np.cross(back, right), back]), position).tolist())
        if height:
            data.type, data.ortho_scale = "ORTHO", height
        else:
            data.type, data.angle = "PERSP", math.radians(90.0)
            scene.render.resolution_x, scene.render.resolution_y = 1280, 720
        scene.render.filepath = os.path.join(directory, name + ".png")
        bpy.ops.render.render(write_still=True)
    bpy.data.objects.remove(camera)


def main():
    source = bpy.data.objects[GAUNTLET_SOURCE]
    for obj in list(bpy.context.scene.objects):
        obj.hide_render = True
    collection = kit.prepare_scene()
    sk = kit.Skeleton()
    rest, weights = gauntlet_weights(source)
    fit = fit_gauntlet(sk)
    armature = sk.build(collection)

    def material(name):
        return bpy.data.materials[GAUNTLET_MATERIAL] if name == "Gauntlet" else kit.flat_material("MI_Cinder_" + name, COLOURS[name])

    body = kit.MeshBuilder(["Gauntlet", "Undersuit", "Plate", "Accent"])
    add_gauntlets(body, source, rest, weights, fit)
    build_body(body, sk)
    meshes = [body.finish("SK_Cinder_Body", armature, collection, material)]

    arms = kit.MeshBuilder(["Gauntlet"])
    add_gauntlets(arms, source, rest, weights, fit)
    meshes.append(arms.finish("SK_Cinder_Arms", armature, collection, material))

    for weight, spec in ARMOUR.items():
        armour = kit.MeshBuilder(["Plate", "Accent"])
        build_armour(armour, sk, spec)
        meshes.append(armour.finish("SK_Cinder_Armour_" + weight, armature, collection, material))

    for mesh in meshes:
        triangles = sum(len(p.vertices) - 2 for p in mesh.data.polygons)
        print("built", mesh.name, "triangles", triangles)
        kit.export_fbx(os.path.join(OUT_DIR, mesh.name + ".fbx"), [armature, mesh])

    preview = os.environ.get("CHARACTER_PREVIEW_DIR")
    if preview:
        for weight in ARMOUR:
            for mesh in meshes:
                mesh.hide_render = mesh.name not in ("SK_Cinder_Body", "SK_Cinder_Armour_" + weight)
            render_checks(preview, [("body_%s_front" % weight, (0, -600, 95), (0, 0, 95), 200),
                                    ("body_%s_side" % weight, (600, 0, 95), (0, 0, 95), 200),
                                    ("body_%s_back" % weight, (-250, 500, 140), (0, 0, 95), 200)])
        render_checks(preview, [("hand_rest", (75, -60, 125), (50, -20, 100), 45)])

    key_pose(sk, armature, hold_pose(sk, fit), "A_Cinder_Arms_RifleHold")
    kit.export_fbx(os.path.join(OUT_DIR, "A_Cinder_Arms_RifleHold.fbx"), [armature], animation=True)

    if preview:
        for mesh in meshes:
            mesh.hide_render = mesh.name != "SK_Cinder_Arms"
        rifle = bpy.data.objects.get("SK_Cinder_Rifle")
        if rifle:
            rifle.hide_render = False
            rifle.parent = None
            rifle.matrix_world = Matrix.Scale(100.0, 4)      # it is modelled in metres
        render_checks(preview, [("hold_first_person", EYE, EYE + np.array([100.0, 0.0, 0.0]), None),
                                ("hold_side", (10, -120, 0), (10, 0, -5), 110)])


main()
