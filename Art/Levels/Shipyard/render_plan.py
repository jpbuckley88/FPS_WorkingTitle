"""Draws a top-down plan of the Shipyard layout, to check it without opening the editor.

    python Art/Levels/Shipyard/render_plan.py [out.png]

Needs Pillow. Higher pieces are drawn lighter and on top; T0/T1 dots are spawns, squares are
command structures, rings are the objectives.
"""

import math
import os
import sys

from PIL import Image, ImageDraw

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import shipyard_layout as L

SCALE = 0.06   # pixels per centimetre
MARGIN = 2200  # centimetres of sea drawn around the island
W = int((L.HX + MARGIN) * 2 * SCALE)
H = int((L.HY + MARGIN) * 2 * SCALE)


def to_px(x, y):
    return ((x + L.HX + MARGIN) * SCALE, (L.HY + MARGIN - y) * SCALE)


def colour(mat, top):
    rgb = L.MATERIALS[mat][0]
    lift = 0.75 + 0.25 * max(0.0, min(1.0, (top + 700) / 1700))
    return tuple(int(255 * min(1.0, (c ** (1 / 2.2)) * lift)) for c in rgb)


def footprint(piece):
    x, y, _ = piece["loc"]
    pitch, yaw, roll = piece["rot"]
    sx, sy, sz = piece["scale"]
    half_x = sx * 50 * abs(math.cos(math.radians(pitch)))
    half_y = (sz if abs(roll) > 45 else sy) * 50
    c, s = math.cos(math.radians(yaw)), math.sin(math.radians(yaw))
    if piece["mesh"] in ("Cylinder", "Sphere") and abs(roll) < 45:
        steps = 20
        local = [(half_x * math.cos(2 * math.pi * i / steps), half_y * math.sin(2 * math.pi * i / steps)) for i in range(steps)]
    else:
        local = [(-half_x, -half_y), (half_x, -half_y), (half_x, half_y), (-half_x, half_y)]
    return [to_px(x + lx * c - ly * s, y + lx * s + ly * c) for lx, ly in local]


def main():
    out = sys.argv[1] if len(sys.argv) > 1 else "shipyard_plan.png"
    image = Image.new("RGB", (W, H), colour("Water", 0))
    draw = ImageDraw.Draw(image)

    for piece in sorted(L.pieces, key=lambda p: p["top"]):
        if piece["name"] == "Water" or piece["name"].startswith("Islet"):
            continue
        draw.polygon(footprint(piece), fill=colour(piece["mat"], piece["top"]), outline=(20, 20, 20))

    team_colours = ((40, 200, 190), (240, 130, 30))
    for spawn in L.spawns:
        px, py = to_px(*spawn["loc"][:2])
        draw.ellipse((px - 3, py - 3, px + 3, py + 3), fill=team_colours[spawn["team"]])
    for structure in L.structures:
        px, py = to_px(*structure["loc"][:2])
        half = 150 * SCALE
        draw.rectangle((px - half, py - half, px + half, py + half), fill=team_colours[structure["team"]], outline=(0, 0, 0))
        draw.text((px + half + 3, py - 6), structure["type"], fill=(0, 0, 0))
    for objective in L.objectives:
        px, py = to_px(*objective["loc"][:2])
        radius = 800 * SCALE
        draw.ellipse((px - radius, py - radius, px + radius, py + radius), outline=(255, 255, 255), width=2)
        draw.text((px - 3, py - 6), objective["name"], fill=(255, 255, 255))

    # 50 m scale bar.
    x0, y0 = to_px(-L.HX, -L.HY - 1200)
    draw.line((x0, y0, x0 + 5000 * SCALE, y0), fill=(255, 255, 255), width=3)
    draw.text((x0, y0 + 6), "50 m", fill=(255, 255, 255))
    draw.text((x0 + 400, y0 - 40), f"{len(L.pieces)} pieces", fill=(255, 255, 255))

    image.save(out)
    print(out, image.size)


if __name__ == "__main__":
    main()
