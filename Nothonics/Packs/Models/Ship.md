# How the ship, boats and harbor models are put into a game

## Ship parts: node → part of ShipModel
Hull nodes are called `p<number>_<what>`, and **the number is the index in `parts.meshes`** after `buildShip()`. Left side first; the right side is +125.

| Numbers | What | File |
|---|---|---|
| 0–84 | planks below the deck, 10 rows | SideLeft (0–124) |
| 85–88 | wales | SideLeft |
| 89–107 | bulwark and band: 89–100 strips, 101–107 between the hatches | SideLeft |
| 108–113, 114–115 | sides of the castles, aft and fore | SideLeft |
| 116–118, 119–120, 121–122 | rails: waist, aft, fore | SideLeft |
| 123–124 | moulding | SideLeft |
| 125–249 | the same on the right | SideRight |
| 250–252, 253–254, 255 | keel, stem, sternpost (`rudderPart`) | Bones |
| 256–285, 286–288 | ribs and deck beams, quarterdeck beams | Bones |
| 289–297, 298–302 | stern boards, stern windows | Stern |
| 303, 304, 305–306 | shelf, taffrail with crest, lanterns | Stern |
| 307–373 | boards of the three decks | Decks |
| 374–379 | cabin walls (376 and 377: the piece above the door) | Rooms |
| 380–384, 385–387 | forecastle walls, stairs | Rooms |
| 388–391 | railings | Rooms |
| 392, 394 | the two deck hatches with grating | Rooms |
| 393 | left side and rail of the companionway | Rooms |
| 395–409 | foot, lower mast, top and topmast for each of 3 masts (lower 396/400/404, upper 398/402/406); bowsprit 407, jibboom 408, flagstaff 409 | Masts |
| 411–425, odd | lids of the side hatches | Fittings |
| 428–431 | barrels and crate | Fittings |
| 432, 433 | wheel stand (`helmPart`), binnacle | Fittings |
| 434–439, 440–445 | left and right: 2 cabin windows, 3 channels, anchor | Fittings |
| 446 | figurehead bracket (`figurePart`) | Fittings |
| 447–455 | boards of the main deck beside the hatches | Decks |
| 456, 457, 458, 459 | companionway: right side, after side, sill, stair | Rooms |
| 460–463, 464–486 | beams and boards of the lower deck | LowerDeck |
| 487–490 | walls at the ends of the lower deck: forward left and right, aft left and right | LowerDeck |
| 491, 492, 493, 494, 495 | bed, chart table, chest, shelves, bench below the windows | Cabin |
| 496–499, 500–502 | barrels and crates on the lower deck | LowerDeck |
| **not made** | 410–424 even (cannons), 426 and 427 (ball racks) | – |

## How the code puts them in place
`ShipShape` of the pack Seafaring does all this (`ShipKit::make` with a library). It is written down here for whoever changes the models.

Use one version number for all files of a ship.

1. **Hull:** call `buildShip(parts, plan)` as now. For each node `p<n>_…`, replace the contents of `*parts.meshes[n]`, and do so **before** `model.build(...)`. The space is the same, with no transform. Plan, skin, strength and repairs stay the code's own. Parts without a node keep the engine's mesh.
2. **What hangs on the ship**, all through the present `hang()`:

| Node (file) | Replaces | Part and place |
|---|---|---|
| `rigging0..2` (Rigging) | `buildRigging(plan, m)` | `plan.masts[m].lower`, `Transform{}` |
| `yard0..3` (Yards) | `buildYard` | `sails[i].part`, at `sails[i].pivot` |
| `spars4` (Yards) | `buildSpars` | `sails[4].part`, at its pivot |
| `bundle0..3` (Yards) | `buildBundle` | child of yard i, `Transform{}` |
| `wheel` (Wheel) | `buildWheel` | `helmPart`, at `plan.helm`, turns around z |
| `rudder` (Rudder) | `buildRudder` | `rudderPart`, at `plan.rudder`, turns around y |
| `figure` (Figure…) | `sculptFigure` | `figurePart`, at `plan.figure`, scale 1.25 as now |
| `door0`, `door1` (Door) | `buildDoor(side)`: left and right half of the cabin's door | `kit.doors[i]`, around the hinge `plan.doors[i]`; closed as they stand |
| `on<part>_…` (Extras) | new: head rails, stern corners, pin rails, stair rails | hang on part `<part>`, `Transform{}` |
| `on<part>_…` (Cabin, LowerDeck) | new: rug, charts, curtains, map, coat, hammocks, lanterns, sacks, ropes | the same; needed only while somebody is near or aboard |

3. **RepairPatch** replaces `buildPatch`. It is 1.2 × 0.5 m, with x along, y across and its back at z = 0. Place it at `repair.patch`. `repair.size` holds **half** sizes, so the scale is about (2·size.x / 1.2, 2·(size.y + 0.09) / 0.56, 1). If `repair.inside`, add a second one at z = -0.09, turned half around x.
4. **Slots → `Stuff`:** `@hull` kHull, `@bottom` kBottom, `@stripe` kBand, `@deck` kDeck, `@timber` kTimber, `@dark` kDark, `@metal` and `@trim` kGold, `@glass` kGlass, `@split` kSplit, `@paint` kPaint, `@figure` kFigure, `@patch` kPatch, `@cloth` (rug, curtains, blankets, cushions, coat: any color; for example a dark red), `Iron` kIron, `Rope` kRope. `@sail` is the cloth of the furled sails. To change the wood, swap the base material (WoodOak, WoodDark, WoodPale, WoodRed, WoodOld) and keep the slot.
5. **Side paint:** the band has its own coordinates in meters. In the files u is the height above the deck and v is 1 − z along the ship. For `paintStripe`: picture u = (1 − v) / 4.0, picture v = u / 1.05.

## Below the deck and in the cabin
- **Heights:** main deck 1.3, quarterdeck 3.6, forecastle 2.15, lower deck -1.05. There is room for people of 2.1 m on the lower deck and in the cabin.
- **Way in:** the cabin's door is 1.6 m wide and 2.12 m high (z 4.52). `ship.orders.door` opens it, `door()` tells how far it is open (0 to 1), and `nearDoor(feet, reach)` tells whether somebody can reach it. The stair to the lower deck is always open: it begins at z -4.45 and goes down toward the stern. A rail stands around the other three sides.
- **Below the forecastle** there is no room: its walls are low and have no door.
- **Loading:** the hull parts in `Cabin_n` and `LowerDeck_n` (nodes `p491…`, `p460…`) are parts like all others, so their meshes must be there before `model.build(...)`. Without the files the code's own, simpler meshes stay. The `on…` nodes can come later, and go when nobody is near.
- **Lights** (empties, in the space of the ship): `light` in Cabin; `light1` to `light3` in LowerDeck. Light also falls through the two gratings, the companionway and the windows, if their glass lets light in.
- **Windows** have panes on both sides of the wall, so they are seen from inside.

## Nodes and places the game's code needs
- **Boats:** bow at +z, keel at y = 0; the empty `water` is the height of the waterline.
  - Moving parts: `oar1`, `oar2`, `paddle1`, `paddle2`, `rudder`, `ramp1`, `ramp2`, `crank`, `door` (Barge 2: turns around y, closed as it stands).
  - **Barge 2** has a house that people of 1.9 m can walk into: floor at 0.45, door 0.8 × 1.95 m at the stern side, two steps down from the after deck, `light` and `seat2` inside. The floors of both barges lie as high as the water.
  - Whatever else is closed stays closed: a locker in the bow of the fishing boats, walls below the end decks of the barges, sand up to the deck in Wreck 2 and 4.
  - Places: `seat1…`, `stand`, `steer`, `light`, `smoke`.
- **Capstan** has `drum`, which turns around y. **Bell** has `bell`.
- **Seagull:** set `coat` to gray for its wings.

## Good to know
Normals and shadow colors are stored as bytes (`KHR_mesh_quantization`).

## Known weak points
- A few joints are weaker than with the code's own meshes: 253, 254 and 401 (stem, a mast top) and 393, 456 and 457 (sides of the companionway), 3 to 6 of them in each version. They hold, but break sooner. Raise their strength if that shows in play.
- Bulwark parts 103, 104, 228 and 229 are 10 cm thicker inside because of posts. The side lids' boxes reach 18 cm higher because of their ropes.
- Side hatch lids are modeled standing open.
- Rigging and yards were cut to 3–5 sided ropes. That looks good from the deck, but shows if the camera touches them.
- Library glass is opaque, so the ship's windows look like pale panes unless they are lit.

# The smaller vessels

`Ship/FishingBoat…`, `Ship/Cog…`, `Ship/Unireme…` and `Ship/Bireme…` (`Blender/Vessels.py`, with its tools in `Blender/VesselKit.py`) are made of
files alone: `ShipKit::make(engine, &library, version, ShipKind::Cog)`. The program has no numbers of their parts. It reads them from the names,
which the head of `VesselKit.py` lists, and `VesselShape.cpp` of Seafaring makes a `ShipPlan` of them.

- **Files:** `<Kind>Hull_n`, `<Kind>Deck_n`, `<Kind>Rig_n`, for the decks below `<Kind>Lower_n` and `BiremeHold_n`, `BiremeRail_n`, and `<Kind>Hull_n_solid`: the lines of the hull as one closed body, for floating, for
  what is dry inside, and for how wide she is. Two versions each: 1 well kept, 2 old and mended.
- **Parts** `p<n>_<what>` are hit as their convex hull: whatever is curved is made of short pieces, and what only looks good (ribs, brackets,
  nails, ropes) hangs on a part as `on<n>_<what>`.
- **No ledges inside of a hull.** People climb steps of 35 cm, and strakes that overlap inside, too, are a ladder.
- **Places** are empties: where whoever steers stands, the hands, and those who come over the rail. The way between them has to be free:
  the test `SmallerVesselsCarryAParty` walks it, with people of 1.8 and 2.1 m.
- **Decks below** are walked on by everybody: `deck1`, `deck2` and `stair<n>_a`, `_b` say where they are and how one gets there (`Ship::way`), and the
  test `EveryDeckOfAVesselIsWalkedOn` measures them and walks them. Along the middle nothing hangs lower than 2.1 m: beams end at the carlings.
  Planks and keel are short where the bottom rises, since their hulls without dents would reach up through the floor. Day comes in
  through gratings, hatches and the oar ports, which are real holes; `light<n>` are lanterns. The benches of the rowers stay empty.
- **Measures:** the fishing boat 9 m, open, floor 12 cm below the water at rest; the cog 18 m, hold -1.1, deck 1.25, cabin under the castle, which
  is at 3.57; the unireme 27 m with its ram, rowing deck -0.62, deck 1.65; the bireme 35 m, rowing decks -1.02 and 1.24, deck 3.5.
