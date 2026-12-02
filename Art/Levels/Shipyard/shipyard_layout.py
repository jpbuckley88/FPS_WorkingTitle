"""Shipyard: the 16v16 island map, as pure data.

No Unreal imports, so the same layout feeds build_shipyard.py (which makes the level in the
editor) and render_plan.py (which draws a top-down plan to check it).

Units are centimetres. +X is east, +Y is north, the quay surface is z = 0. Team 0 bases in the
west, team 1 in the east, and the map is mirrored across x = 0 so neither side has an edge:
everything declared with mirror=True is built for the east half and reflected to the west.

Three lanes cross the centre line:
  north   container quay, crossing on top of the dry-dock gate
  middle  the dry dock: over the ship's deck by gangway, or under its hull between the keel blocks
  south   the fabrication hall, and the open alley between it and the dock head
"""

import math
import random

HX, HY = 11000, 7500          # island half extents
SEA_Z = -350
KILL_Z = -1300
DOCK_HW = 1600                # dry dock half width
DOCK_S, DOCK_N = -3600, 6600  # dry dock south head and inner face of the gate
DOCK_Z = -700                 # dock floor
GATE_N = 7100                 # seaward face of the gate
HULL_HW = 800
HULL_S, HULL_N = -2800, 4200
HULL_Z = -450                 # underside of the hull, on its keel blocks
DECK_Z = 400

# name: (linear colour, roughness, metallic)
MATERIALS = {
    "Concrete":     ((0.62, 0.60, 0.56), 0.85, 0.0),
    "ConcreteDark": ((0.30, 0.30, 0.31), 0.90, 0.0),
    "Wall":         ((0.78, 0.77, 0.73), 0.80, 0.0),
    "Roof":         ((0.46, 0.50, 0.54), 0.55, 0.3),
    "Steel":        ((0.10, 0.11, 0.13), 0.45, 0.8),
    "HullRed":      ((0.42, 0.08, 0.04), 0.60, 0.2),
    "Deck":         ((0.22, 0.23, 0.25), 0.70, 0.3),
    "CraneYellow":  ((0.90, 0.58, 0.04), 0.50, 0.2),
    "White":        ((0.86, 0.86, 0.84), 0.60, 0.0),
    "BoxBlue":      ((0.06, 0.17, 0.36), 0.55, 0.2),
    "BoxOchre":     ((0.58, 0.40, 0.09), 0.55, 0.2),
    "BoxRust":      ((0.38, 0.14, 0.07), 0.55, 0.2),
    "BoxGreen":     ((0.10, 0.27, 0.19), 0.55, 0.2),
    "Rock":         ((0.19, 0.18, 0.17), 0.95, 0.0),
    "Water":        ((0.02, 0.14, 0.20), 0.08, 0.0),
}

pieces = []      # static geometry
spawns = []      # dict(team, loc, yaw)
structures = []  # dict(type, team, loc)
objectives = []  # dict(name, loc)


# ---------------------------------------------------------------------------------------------
# Primitives

def _mirrored(piece):
    x, y, z = piece["loc"]
    pitch, yaw, roll = piece["rot"]
    twin = dict(piece)
    twin["loc"] = (-x, y, z)
    twin["rot"] = (pitch, 180.0 - yaw, -roll)
    return twin


def _add(mesh, name, folder, loc, rot, scale, mat, mirror, collide=True, top=None):
    assert mat in MATERIALS, mat
    piece = dict(mesh=mesh, name=name, folder=folder, loc=tuple(loc), rot=tuple(rot), scale=tuple(scale),
                 mat=mat, collide=collide, top=loc[2] + scale[2] * 50.0 if top is None else top)
    if not mirror:
        pieces.append(piece)
        return
    east = dict(piece, name=name + "_E")
    west = dict(_mirrored(piece), name=name + "_W")
    pieces.extend((east, west))


def box(name, folder, x0, x1, y0, y1, z0, z1, mat, mirror=True, collide=True):
    assert x1 > x0 and y1 > y0 and z1 > z0, name
    _add("Cube", name, folder, ((x0 + x1) / 2, (y0 + y1) / 2, (z0 + z1) / 2), (0, 0, 0),
         ((x1 - x0) / 100, (y1 - y0) / 100, (z1 - z0) / 100), mat, mirror, collide)


def cyl(name, folder, x, y, z0, z1, radius, mat, mirror=True, collide=True):
    _add("Cylinder", name, folder, (x, y, (z0 + z1) / 2), (0, 0, 0),
         (radius / 50, radius / 50, (z1 - z0) / 100), mat, mirror, collide)


def drum(name, folder, x, y, radius, width, mat, mirror=True):
    """A cylinder lying on its side with its axis along Y (a cable drum, a pipe section)."""
    _add("Cylinder", name, folder, (x, y, radius), (0, 0, 90),
         (radius / 50, radius / 50, width / 100), mat, mirror, top=radius * 2)


def ramp(name, folder, low, high, width, mat, thickness=20, mirror=True):
    """A walkable plank whose top surface runs from the point `low` to the point `high`."""
    dx, dy, dz = (high[i] - low[i] for i in range(3))
    run = math.hypot(dx, dy)
    length = math.hypot(run, dz)
    pitch = math.atan2(dz, run)
    yaw = math.atan2(dy, dx)
    assert math.degrees(pitch) < 35, f"{name} is too steep to walk"
    up = (-math.sin(pitch) * math.cos(yaw), -math.sin(pitch) * math.sin(yaw), math.cos(pitch))
    centre = tuple((low[i] + high[i]) / 2 - up[i] * thickness / 2 for i in range(3))
    _add("Cube", name, folder, centre, (math.degrees(pitch), math.degrees(yaw), 0),
         (length / 100, width / 100, thickness / 100), mat, mirror, top=max(low[2], high[2]))


def wall(name, folder, axis, at, a0, a1, z0, z1, mat, openings=(), thickness=30, mirror=True):
    """A wall along `axis` ('x' or 'y') at the other coordinate `at`, from a0 to a1.
    Each opening is (from, to, bottom z, top z); what is left above and below it is filled in."""
    def segment(tag, s0, s1, bottom, top):
        if s1 - s0 < 1 or top - bottom < 1:
            return
        if axis == "x":
            box(f"{name}_{tag}", folder, s0, s1, at - thickness / 2, at + thickness / 2, bottom, top, mat, mirror)
        else:
            box(f"{name}_{tag}", folder, at - thickness / 2, at + thickness / 2, s0, s1, bottom, top, mat, mirror)

    cursor = a0
    for index, (o0, o1, bottom, top) in enumerate(sorted(openings)):
        segment(f"{index}", cursor, o0, z0, z1)
        segment(f"{index}Sill", o0, o1, z0, bottom)
        segment(f"{index}Head", o0, o1, top, z1)
        cursor = o1
    segment("End", cursor, a1, z0, z1)


def shell(name, folder, x0, x1, y0, y1, z0, z1, mat, west=(), east=(), south=(), north=(),
          roof_mat="Roof", roof=True, mirror=True):
    """Four walls and a roof. Openings are listed per side, as for wall()."""
    wall(name + "_W", folder, "y", x0 + 15, y0, y1, z0, z1, mat, west, mirror=mirror)
    wall(name + "_E", folder, "y", x1 - 15, y0, y1, z0, z1, mat, east, mirror=mirror)
    wall(name + "_S", folder, "x", y0 + 15, x0, x1, z0, z1, mat, south, mirror=mirror)
    wall(name + "_N", folder, "x", y1 - 15, x0, x1, z0, z1, mat, north, mirror=mirror)
    if roof:
        box(name + "_Roof", folder, x0, x1, y0, y1, z1, z1 + 30, roof_mat, mirror)


def tube(name, folder, cx, cy, length, width, height, along, mat="HullRed", mirror=True):
    """A hull section standing on the ground, open at both ends so it can be run through."""
    t = 40
    if along == "x":
        x0, x1, y0, y1 = cx - length / 2, cx + length / 2, cy - width / 2, cy + width / 2
        box(name + "_A", folder, x0, x1, y0, y0 + t, 0, height, mat, mirror)
        box(name + "_B", folder, x0, x1, y1 - t, y1, 0, height, mat, mirror)
    else:
        x0, x1, y0, y1 = cx - width / 2, cx + width / 2, cy - length / 2, cy + length / 2
        box(name + "_A", folder, x0, x0 + t, y0, y1, 0, height, mat, mirror)
        box(name + "_B", folder, x1 - t, x1, y0, y1, 0, height, mat, mirror)
    box(name + "_Top", folder, x0, x1, y0, y1, height, height + t, mat, mirror)


def containers(name, x0, y0, along, high, mat):
    """A stack of shipping containers, `high` tall, with its south-west corner at (x0, y0)."""
    length, width, height = 1200, 250, 260
    x1, y1 = (x0 + length, y0 + width) if along == "x" else (x0 + width, y0 + length)
    box(name, "Quay", x0, x1, y0, y1, 0, height * high, mat)


# ---------------------------------------------------------------------------------------------
# The island and the dry dock

def build_ground():
    f = "Ground"
    box("Quay", f, DOCK_HW, HX, -HY, HY, -1500, 0, "Concrete")
    box("QuaySouth", f, -DOCK_HW, DOCK_HW, -HY, DOCK_S, -1500, 0, "Concrete", mirror=False)
    box("DockFloor", f, -DOCK_HW, DOCK_HW, DOCK_S, DOCK_N, -1500, DOCK_Z, "ConcreteDark", mirror=False)
    box("DockGate", f, -DOCK_HW, DOCK_HW, DOCK_N, GATE_N, -1500, 0, "Steel", mirror=False)

    # Sea wall: too high to jump, so the only way into the water is to climb something first.
    h = 130
    box("SeaWallN", f, DOCK_HW, HX, HY - 50, HY, 0, h, "Concrete")
    box("SeaWallE", f, HX - 50, HX, -HY, HY, 0, h, "Concrete")
    box("SeaWallS", f, 0, HX, -HY, -HY + 50, 0, h, "Concrete")
    box("SeaWallInlet", f, DOCK_HW, DOCK_HW + 50, GATE_N, HY, 0, h, "Concrete")
    box("GateRailN", f, -DOCK_HW, DOCK_HW, GATE_N - 50, GATE_N, 0, h, "CraneYellow", mirror=False)
    box("GateRailS", f, -1300, 1300, DOCK_N, DOCK_N + 50, 0, 110, "CraneYellow", mirror=False)
    box("GateWinch", f, 400, 700, DOCK_N + 120, DOCK_N + 320, 0, 130, "Steel")

    box("Water", "Decor", -250000, 250000, -250000, 250000, SEA_Z - 10, SEA_Z, "Water", mirror=False, collide=False)


def build_dock():
    f = "Dock"
    # Ways down to the dock floor: a landing at each corner and a ramp along the wall.
    for tag, landing0, landing1, top_y, bottom_y in (("S", DOCK_S, DOCK_S + 300, DOCK_S + 300, DOCK_S + 2300),
                                                     ("N", DOCK_N - 300, DOCK_N, DOCK_N - 300, DOCK_N - 2300)):
        box(f"DockLanding{tag}", f, 1300, DOCK_HW, landing0, landing1, DOCK_Z, 0, "ConcreteDark")
        ramp(f"DockRamp{tag}", f, (1450, bottom_y, DOCK_Z), (1450, top_y, 0), 300, "Steel")

    # Cover on the dock floor.
    box("DockCrateA", f, 900, 1150, 900, 1300, DOCK_Z, DOCK_Z + 120, "BoxOchre")
    box("DockCrateB", f, 950, 1250, 3000, 3250, DOCK_Z, DOCK_Z + 200, "Steel")
    box("DockCrateC", f, 900, 1200, -1000, -700, DOCK_Z, DOCK_Z + 120, "BoxBlue")
    box("DockBowBlock", f, -250, 250, 5700, 5950, DOCK_Z, DOCK_Z + 150, "Steel", mirror=False)
    box("DockSternBlock", f, 500, 900, -3400, -3150, DOCK_Z, DOCK_Z + 130, "Steel")

    # Goliath crane over the dock: the landmark you can see from everywhere.
    for y in (900, 1700):
        box(f"GantryLeg{y}", f, 1900, 2100, y - 100, y + 100, 0, 3200, "CraneYellow")
    box("GantryBeam", f, -2400, 2400, 1050, 1550, 3200, 3550, "CraneYellow", mirror=False)
    box("GantryTrolley", f, -300, 300, 1100, 1500, 2950, 3200, "Steel", mirror=False)

    for index, y in enumerate(range(-2800, 6200, 900)):
        cyl(f"Bollard{index}", f, 1760, y, 0, 70, 35, "Steel")


def build_ship():
    f = "Ship"
    box("Hull", f, -HULL_HW, HULL_HW, HULL_S, HULL_N, HULL_Z, DECK_Z, "HullRed", mirror=False)
    box("BowA", f, -550, 550, HULL_N, HULL_N + 600, HULL_Z, DECK_Z, "HullRed", mirror=False)
    box("BowB", f, -300, 300, HULL_N + 600, HULL_N + 1100, HULL_Z, DECK_Z, "HullRed", mirror=False)
    box("Rudder", f, -20, 20, HULL_S - 300, HULL_S, HULL_Z, 0, "Steel", mirror=False)

    # Keel blocks: the hull stands 2.5 m off the floor, so you can cross underneath it.
    for index, y in enumerate(range(HULL_S + 200, HULL_N + 900, 600)):
        box(f"KeelBlock{index}", f, -120, 120, y - 100, y + 100, DOCK_Z, HULL_Z, "ConcreteDark", mirror=False)
    for index, y in enumerate(range(HULL_S + 500, HULL_N, 1200)):
        box(f"BilgeBlock{index}", f, 450, 650, y - 100, y + 100, DOCK_Z, HULL_Z, "ConcreteDark")

    # Deck: bulwarks with gaps where the gangways land.
    gangways = (-600, 2800)
    edges = [HULL_S] + [y + offset for y in gangways for offset in (-150, 150)] + [HULL_N]
    for index in range(0, len(edges), 2):
        box(f"Bulwark{index}", f, HULL_HW - 30, HULL_HW, edges[index], edges[index + 1], DECK_Z, DECK_Z + 100, "HullRed")
    box("Transom", f, -HULL_HW, HULL_HW, HULL_S, HULL_S + 30, DECK_Z, DECK_Z + 100, "HullRed", mirror=False)
    for index, y in enumerate(gangways):
        ramp(f"Gangway{index}", f, (2200, y, 0), (HULL_HW, y, DECK_Z), 300, "Steel")

    box("Superstructure", f, -500, 500, -2500, -1300, DECK_Z, DECK_Z + 600, "White", mirror=False)
    box("HatchA", f, -350, 350, 100, 600, DECK_Z, DECK_Z + 120, "Deck", mirror=False)
    box("HatchB", f, -350, 350, 1800, 2300, DECK_Z, DECK_Z + 120, "Deck", mirror=False)
    box("Winch", f, -200, 200, 3300, 3550, DECK_Z, DECK_Z + 150, "Steel", mirror=False)
    box("Mast", f, -40, 40, 3760, 3840, DECK_Z, DECK_Z + 900, "Steel", mirror=False)
    box("DeckCrate", f, 420, 620, 1100, 1300, DECK_Z, DECK_Z + 110, "BoxOchre")


# ---------------------------------------------------------------------------------------------
# Lanes

def build_quay():
    """North lane: container stacks in rows, with cross aisles."""
    containers("ContA1", 3300, 4450, "x", 2, "BoxBlue")
    containers("ContA2", 5000, 4450, "x", 1, "BoxOchre")
    containers("ContB1", 2500, 5200, "x", 1, "BoxRust")
    containers("ContB2", 4200, 5200, "x", 3, "White")
    containers("ContB3", 6000, 5200, "x", 2, "BoxGreen")
    containers("ContC1", 3300, 5950, "x", 2, "BoxOchre")
    containers("ContC2", 5000, 5950, "x", 2, "BoxBlue")
    containers("ContD1", 2500, 6700, "x", 1, "BoxGreen")
    containers("ContD2", 4200, 6700, "x", 1, "BoxRust")
    containers("ContD3", 6200, 6700, "x", 2, "White")
    containers("ContX1", 7500, 5700, "y", 2, "BoxBlue")
    containers("ContX2", 1900, 4600, "y", 1, "White")
    box("PipeRack", "Quay", 3200, 5200, 3850, 4050, 0, 260, "Steel")


def build_yard():
    """Middle lane, between the base and the dock."""
    f = "Yard"
    tube("HullSectionA", f, 4300, 2500, 900, 900, 550, "x")
    tube("HullSectionB", f, 5600, 300, 900, 800, 500, "y")

    # Dock office: ground floor with a firing slit over the dock, and a roof level with the ship's deck.
    x0, x1, y0, y1, top = 3400, 4600, -2200, -1000, 380
    shell("Office", f, x0, x1, y0, y1, 0, top, "Wall",
          west=[(-1900, -1300, 110, 250)], east=[(-1750, -1450, 0, 240)],
          south=[(3850, 4150, 0, 240)], north=[(3850, 4150, 0, 240)])
    roof = top + 30
    box("OfficeParapetW", f, x0, x0 + 30, y0, y1, roof, roof + 110, "Wall")
    box("OfficeParapetS", f, x0, x1, y0, y0 + 30, roof, roof + 110, "Wall")
    box("OfficeParapetN", f, x0, x1, y1 - 30, y1, roof, roof + 110, "Wall")
    box("OfficeParapetE", f, x1 - 30, x1, y0, y1 - 250, roof, roof + 110, "Wall")
    box("OfficeStairLanding", f, x1, x1 + 300, y1 - 250, y1, 0, roof, "Wall")
    ramp("OfficeStair", f, (x1 + 150, y0 - 100, 0), (x1 + 150, y1 - 250, roof), 300, "Steel")

    # Dockside apron.
    box("PlatesA", f, 2500, 2900, 3500, 3800, 0, 120, "Steel")
    box("PlatesB", f, 2400, 2700, -100, 400, 0, 200, "Steel")
    box("PlatesC", f, 2500, 2900, -3100, -2800, 0, 120, "Steel")
    box("PlatesD", f, 2300, 2600, 1950, 2300, 0, 220, "Steel")

    # Mid field.
    drum("DrumA", f, 3300, 1500, 110, 130, "BoxOchre")
    drum("DrumB", f, 3480, 1220, 110, 130, "BoxOchre")
    box("BarrierA", f, 4700, 5300, 1950, 2000, 0, 110, "Concrete")
    box("BarrierB", f, 5450, 5500, 1200, 1800, 0, 110, "Concrete")
    box("CrateA", f, 4500, 4700, 1000, 1200, 0, 150, "BoxGreen")
    box("PropellerStand", f, 6050, 6550, 1850, 2350, 0, 60, "Steel")
    cyl("PropellerHub", f, 6300, 2100, 60, 330, 110, "BoxOchre")
    cyl("PropellerDisc", f, 6300, 2100, 150, 190, 300, "BoxOchre")
    box("RackA", f, 5700, 6500, -1300, -1100, 0, 300, "Steel")
    box("RackB", f, 5700, 6500, -2000, -1800, 0, 300, "Steel")
    box("CratesB", f, 4900, 5300, -600, -200, 0, 220, "BoxBlue")
    box("CratesC", f, 5300, 5500, -600, -400, 0, 110, "BoxRust")
    box("CratesD", f, 3600, 4000, -3300, -2900, 0, 150, "BoxOchre")
    box("CratesE", f, 6000, 6400, -3900, -3500, 0, 220, "BoxGreen")
    box("CratesF", f, 7000, 7300, 2700, 3100, 0, 150, "BoxRust")
    box("CratesG", f, 7100, 7400, -1000, -600, 0, 220, "White")

    box("BarrierC", f, 7300, 7360, -2400, -1600, 0, 200, "Concrete")
    box("BarrierD", f, 3050, 3110, 600, 1100, 0, 130, "Concrete")
    box("BarrierE", f, 6900, 7500, 1500, 1560, 0, 130, "Concrete")
    box("CratesH", f, 6600, 6900, 3300, 3600, 0, 220, "BoxBlue")
    box("CratesI", f, 4300, 4600, -300, 0, 0, 130, "BoxOchre")

    # The alley between the hall and the dock head.
    box("AlleyBlock", f, -200, 200, -4200, -3950, 0, 130, "Steel", mirror=False)
    box("AlleyPlates", f, 1900, 2300, -4250, -3900, 0, 120, "Steel")


def build_hall():
    """South lane: the fabrication hall, with a mezzanine along its back wall."""
    f = "Hall"
    x1, y0, y1, top = 3600, -7100, -4500, 1000
    wall("HallEnd", f, "y", x1 - 15, y0, y1, 0, top, "Wall", [(-6300, -5300, 0, 500)])
    wall("HallNorth", f, "x", y1 - 15, 500, x1, 0, top, "Wall", [(2300, 2700, 0, 300)])
    box("HallNorthHead", f, -500, 500, y1 - 30, y1, 500, top, "Wall", mirror=False)
    wall("HallSouth", f, "x", y0 + 15, 0, x1, 0, top, "Wall", [(1000, 3000, 600, 850)])
    # Roof in three strips; the gaps let the sun in.
    for index, (r0, r1) in enumerate(((y0, -6500), (-6000, -5600), (-5100, y1))):
        box(f"HallRoof{index}", f, 0, x1, r0, r1, top, top + 40, "Roof")
    for index, (x, y) in enumerate(((1200, -5200), (1200, -6400), (2400, -5200), (2400, -6400))):
        box(f"HallColumn{index}", f, x - 30, x + 30, y - 30, y + 30, 0, top, "Steel")
    box("HallCrane", f, 800, 1000, y0, y1, 800, 880, "CraneYellow")

    box("Mezzanine", f, 0, 3100, y0, -6700, 320, 350, "Steel")
    box("MezzanineRail", f, 0, 2800, -6720, -6700, 350, 450, "CraneYellow")
    box("MezzanineLanding", f, 2800, 3100, -6700, -6400, 320, 350, "Steel")
    ramp("MezzanineStair", f, (1800, -6550, 0), (2800, -6550, 350), 300, "Steel")
    for index, x in enumerate((600, 1700, 2900)):
        box(f"MezzaninePost{index}", f, x - 15, x + 15, -6730, -6700, 0, 320, "Steel")

    tube("HallHullSection", f, 0, -5700, 700, 800, 450, "x", mirror=False)
    box("MachineA", f, 700, 1000, -6300, -5900, 0, 220, "BoxGreen")
    box("Workbench", f, 1500, 2100, -5550, -5450, 0, 110, "Steel")
    box("MachineB", f, 2600, 3100, -5950, -5650, 0, 250, "BoxGreen")
    box("HallPlates", f, 1700, 2100, -6250, -6050, 0, 110, "Steel")

    # Tank farm between the hall and the base.
    cyl("TankA", f, 5300, -5050, 0, 700, 350, "White")
    cyl("TankB", f, 5300, -6550, 0, 700, 350, "White")
    cyl("TankC", f, 6400, -5800, 0, 800, 400, "White")
    box("TankPipe", f, 5300, 6400, -5080, -5020, 250, 310, "Steel")


def build_base():
    f = "Base"
    # A wall across the island with three gaps, one per lane.
    for index, (y0, y1) in enumerate(((1500, 4300), (-4700, -1500), (-6400, -5700))):
        box(f"BaseWall{index}", f, 7900, 7950, y0, y1, 0, 400, "Concrete")

    # Headquarters, with the spawn court behind it.
    door = 240
    shell("HQ", f, 8700, 9900, -1100, 1100, 0, 450, "Wall",
          west=[(-150, 150, 0, door)], east=[(-150, 150, 0, door)],
          south=[(9150, 9450, 0, door)], north=[(9150, 9450, 0, door)])
    for sign, tag in ((1, "N"), (-1, "S")):
        y = 1500 * sign
        box(f"CourtWall{tag}", f, 9300, HX - 50, y - 25, y + 25, 0, 300, "Concrete")
        y0, y1 = sorted((3200 * sign, 3900 * sign))
        box(f"Barracks{tag}", f, 8800, 9800, y0, y1, 0, 350, "Wall")
    box("BaseCrateA", f, 8150, 8450, 600, 900, 0, 150, "BoxOchre")
    box("BaseCrateB", f, 8200, 8400, -1000, -700, 0, 110, "BoxBlue")
    for sign, tag in ((1, "N"), (-1, "S")):
        y0, y1 = sorted((4800 * sign, 5500 * sign))
        box(f"BaseTruck{tag}", f, 8250, 8500, y0, y1, 0, 280, "BoxGreen")
        y0, y1 = sorted((2200 * sign, 2500 * sign))
        box(f"BaseStack{tag}", f, 9900, 10300, y0, y1, 0, 200, "Steel")
    cyl("Helipad", f, 9000, 6300, 0, 6, 550, "ConcreteDark", collide=False)
    cyl("HelipadMark", f, 9000, 6300, 6, 8, 180, "CraneYellow", collide=False)

    for index in range(16):
        x = 10300 + 350 * (index // 8)
        y = -875 + 250 * (index % 8)
        spawns.append(dict(team=1, loc=(x, y, 100), yaw=180.0))
        spawns.append(dict(team=0, loc=(-x, y, 100), yaw=0.0))

    # What each side's leaders depend on. The first four sit behind the base wall; the bunker
    # and the sensor array are out in the yard where a raid can reach them.
    for kind, x, y in (("Airfield", 9800, 5200), ("AntiAirBattery", 9800, -5200),
                       ("MortarBattery", 8600, 2800), ("SupplyDepot", 8600, -2800),
                       ("Bunker", 6700, 800), ("SensorArray", 6900, -3000)):
        structures.append(dict(type=kind, team=1, loc=(x, y, 150)))
        structures.append(dict(type=kind, team=0, loc=(-x, y, 150)))


def build_objectives():
    """Not used in team deathmatch; they make ?Mode=Domination and ?Mode=KOTH playable here."""
    objectives.append(dict(name="A", loc=(-5000, 1500, 0)))
    objectives.append(dict(name="B", loc=(0, 1200, DECK_Z)))
    objectives.append(dict(name="C", loc=(5000, 1500, 0)))


def build_decor():
    """Rocks around the shore, a lighthouse off the south side, islets on the horizon. No collision."""
    f = "Decor"
    rng = random.Random(16)

    def rock(name, x, y, size):
        scale = tuple(size * rng.uniform(0.6, 1.3) / 100 for _ in range(3))
        rot = (rng.uniform(-25, 25), rng.uniform(0, 180), rng.uniform(-25, 25))
        _add("Cube", name, f, (x, y, SEA_Z + rng.uniform(-120, 60)), rot, scale, "Rock", mirror=True, collide=False)

    index = 0
    shore = [(x, HY) for x in range(2400, HX, 700)] + [(HX, y) for y in range(-HY, HY, 700)] \
        + [(x, -HY) for x in range(400, HX, 700)]
    for x, y in shore:
        # Far enough out that no rock pokes through the quay.
        size = rng.uniform(400, 1100)
        out = size * 0.95 + rng.uniform(50, 450)
        along = rng.uniform(-200, 200)
        if x >= HX:
            rock(f"Rock{index}", x + out, y + along, size)
        else:
            rock(f"Rock{index}", x + along, y + (out if y > 0 else -out), size)
        index += 1

    for i, (x, y, size) in enumerate(((150, -8700, 1300), (500, -9100, 900), (350, -8450, 500))):
        rock(f"LighthouseRock{i}", x, y, size)
    cyl("Lighthouse", f, 0, -8800, SEA_Z, 1900, 200, "White", mirror=False, collide=False)
    cyl("LighthouseBand", f, 0, -8800, 900, 1250, 205, "HullRed", mirror=False, collide=False)
    cyl("LighthouseLamp", f, 0, -8800, 1900, 2150, 140, "Steel", mirror=False, collide=False)

    for i, (x, y, sx, sy, sz) in enumerate(((60000, 110000, 500, 300, 40), (-90000, 70000, 700, 350, 55),
                                           (120000, -60000, 600, 400, 50), (-50000, -120000, 450, 300, 35))):
        _add("Sphere", f"Islet{i}", f, (x, y, SEA_Z), (0, rng.uniform(0, 180), 0), (sx, sy, sz), "Rock",
             mirror=False, collide=False)


build_ground()
build_dock()
build_ship()
build_quay()
build_yard()
build_hall()
build_base()
build_objectives()
build_decor()

assert len({p["name"] for p in pieces}) == len(pieces), "piece names must be unique"
