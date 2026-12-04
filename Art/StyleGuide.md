# Art style guide

The reference every concept image, generated mesh and texture is judged against.

## Overall look

Stylised realism in a clean, high-contrast world.

- **Proportions are real; surfaces are simplified.** Each asset has large, medium and small forms, and most of the surface is left plain.
- **Bevels are wider than in real life**, so edges catch the light and read at range.
- **No fine noise.** No grime, dust or scratch overlays. Wear appears only as large, deliberate shapes on edges and contact points.
- **At most four materials per asset.**
- **Neutrals dominate.** The faction colour is an accent of about a tenth of the surface, always in the same place: a receiver band on guns, a forearm panel on arms.
- **World:** pale architecture, strong sun, crisp shadows, saturated accents.
- **Silhouette first.** A gun or suit must be identifiable as its faction's from its outline alone.

## Factions

Each faction has its own designs and its own weapons. Nothing is shared between them except the arm rig.

### Halcyon Mandate: hard military sci-fi

- **Shapes:** long straight lines, chamfered rectangles, sealed shells, flush panels, almost no visible fasteners.
- **Materials:** pale ceramic composite over a graphite underlayer; small printed serials and survey grid marks.
- **Accent:** teal (linear 0.05, 0.65, 0.6).
- **Weapons:** coil or rail weapons with enclosed barrel shrouds, built-in optics and power cells in place of magazines.
- **Gloves:** sealed, with smooth segmented plates.

### Cinder Accord: industrial

- **Shapes:** thick and blocky; cast and forged mass, cooling ribs, vents, large bolts.
- **Materials:** blackened steel, heat-blued metal, scorched enamel.
- **Accent:** orange (linear 0.95, 0.45, 0.1).
- **Weapons:** ballistic, with exposed heavy barrels, large muzzle brakes and box magazines.
- **Gloves:** a heavy heat-proof foundry gauntlet.

### Veyra Free Holds: worn frontier

- **Shapes:** asymmetric; mismatched parts, strapped-on additions, visible repairs.
- **Materials:** sun-faded paint over bare metal, cloth wrap, hand-painted marks.
- **Accent:** violet (linear 0.55, 0.35, 0.9).
- **Weapons:** old ballistic guns with scavenged upgrades, skeletal stocks and wrapped grips.
- **Gloves:** a fabric glove with mismatched plates and wraps.
- **Keeping it clean:** wear is big paint chips and patches, never dirt.

## Technical conventions

- **Scale:** 1 unit = 1 cm, modelled at real size.
- **Budgets:** about 15–20k triangles for the arms and for each first-person gun; 2k PBR texture sets.
- **Characters:** one skeleton for every faction's body, armour and first-person arms: Epic's UE5 mannequin (`SK_Mannequin`), so its animations fit them all. A mesh may move a bone but never turn one. The first-person arms are the body's own forearms and gloves, cut out.
- **Guns:** separate skeletal meshes with bones for root, bolt (or equivalent), magazine and trigger, and sockets `Muzzle`, `Eject` and `GripLeft`.
- **Files:** sources in `Art/Characters/<Faction>/` (build scripts), `Art/Arms/<Faction>/` (glove models and textures) and `Art/Weapons/<Faction>/<Name>/`; FBX exported to `Content/Characters/<Faction>/` and `Content/Weapons/`.
- **Originality:** every design is our own. Do not use real firearms or another game's weapons as prompts or reference images.

## Pipeline

1. Concept image: orthographic side view, plus front and top where possible.
2. Tripo image-to-3D.
3. Blender cleanup: scale and orientation, separate the moving parts, reduce to budget, add bones and sockets.
4. Retexture with the shared material set; do not keep generated textures.
5. Export FBX and import into Unreal.

## Concept prompts

Shared suffix for every prompt:

> orthographic side view, facing right, full object in frame, plain light grey background, even studio lighting, no hands, no text, no logos, stylised realism, simplified clean surfaces, wide bevels, game asset concept sheet

### Cinder Accord assault rifle

> A heavy industrial science fiction assault rifle built by foundry clans. Thick blocky receiver of blackened cast steel with cooling ribs along the top, an exposed heavy barrel ending in a large slotted muzzle brake, a straight box magazine ahead of the grip, a solid fixed stock, four large hex bolts on the receiver. A single band of scorched orange enamel around the receiver. Heat-blued metal on the barrel.

### Cinder Accord gauntlets

> A pair of heavy heat-proof foundry gauntlets for a science fiction soldier, shown as a left forearm and hand from the outside, fingers straight and slightly spread. Thick dark insulated glove with broad segmented blackened steel plates over the knuckles and back of the hand, a ribbed cuff, one scorched orange enamel panel on the forearm, large rivets.

For the gauntlets, generate a second image of the palm side with the same prompt and "from the palm side".
