# Models

Models for games with castles, forests, villages, caves and what lives there: several versions of everything, so that no two
places look alike. They are made in Blender by the scripts in `Blender/`, which are their source: change a script and run it
again, and never edit a finished file.

```bash
cd Blender
bash bl.sh Hall.py                                    # makes its models; runs a few at a time, others wait
bash bl.sh shots.py tables.png turns=-35,145 'Furniture/Table_*'   # pictures of the finished files
node check.cjs Furniture/Table                        # what the rules forbid
```

## In a game

```
nt_add_game(MyGame PACKS Models SOURCES ...)
```
```cpp
#include <Nothonics/Packs/Models/ModelLibrary.h>

packs::models::ModelLibrary models;
models.create(engine);
models.place("Trees/Oak", luck, Transform::fromTranslation({4, 0, -6}));   // the same luck: always the same tree
models.update(whereThePlayerIs);                                           // each frame
```

- **`ModelLibrary`** places models and makes materials. Nothing waits for files: what is placed is seen as soon as it has arrived, and
  `waiting()` says how many have not, for a loading screen. A `Wish` has the colors and more. In the distance, simpler ones take over.
  `placeBreakable` makes things that break into their boards and shards, `open` lifts the lid of a chest, `frost` puts snow on leaves, and `shine` says how bright a
  material glows: `shine("Works_Pane", 1)` lights the windows at night.
- **`Houses`** adds buildings that people go into: doors open for them, ladders can be climbed, and `way` leads to every floor. `inside` says
  whether somebody has a roof over their head.
- **`Wardrobe`** dresses people and shapes animals by the words of `FolkLook` and `CreatureLook`, from the heads, hair, clothes and bodies here.
  The word `helmet` is one of four kinds of them (`SkullCap`, `Helmet`, `Sallet`, `CrestedHelm`): light caps with light clothes, closed ones with
  armor, now and then one that marks a leader, and only what fits the face. `Blender/People_Helmets.py` makes them.

**What is held.** The group `Arms` has one model for each weapon, shield and tool, by its name (`Arms/Katana`, `Arms/KiteShield`), and not versions of a kind: `check.cjs`
says "only one version" of them, and that is right here. How they lie in a hand is at the top of `Blender/ArmsKit.py`; `bash bl.sh Arms_show.py out.png Katana KiteShield`
takes their pictures. `medieval::Armory` puts them into hands.

**Heads for people with a configuration** (`People/HeadOwn<Race><F|M>`) are one net of triangles, laid over the clay of each face by `Blender/PeopleOwn.py`:
every point has the same meaning in all of them, so they share one picture (`People_FaceOwn`), lids and lips can open, and each file carries a list of landmarks.
`Blender/PeopleVisage.py` is that clay: a table says how far forward the skin is at each height and each distance from the middle, one for women and one for men, and
`Blender/PeopleLooks.py` has the numbers of each head. `bl.sh People_Clay.py out.png 0.27 0,35,90 HeadOwnElfF_1` shows clay in gray from several sides within seconds, before anything is built.
`bl.sh People_OwnHeads.py HeadOwn…` makes the heads, `OwnFaces.py` their picture, `node index.cjs` collects the landmarks (`Source/People/Faces.inl`). After
`People_OwnHeads.py net` all heads and the picture have to be made again. `Source/People/Head.h` says what others can ask: places, landmarks, where things are in the picture.
The shade of a face is painted into that picture (sockets, the sides of the nose, below lips and chin, blush) and shown in all styles by `paintedFace()` in `Shaders/PersonSkin.slang`,
which also draws the lids, the line between the lips and the brows from distances (`Tufts.png`): they get broader and darker the smaller the face is. Halflings have the heads of humans.

**What is worn by name.** Suits of armor, and what goes with them, are single models too, among `People`: `ScaleMailM` and `ScaleMailF`, `Morion`, `Sollerets`, `ShadowCloak`.
`FolkLook::wears` asks for them, without M and F. `Blender/ArmorKit.py` has what they are made of (rows of scales and lames, hoops, splints, plates for arms),
`Armor_Suits.py` and `Armor_Pieces.py` make them, and `bash bl.sh ArmorShots.py out.png ScaleMailM FullPlateF` takes their pictures.

Other packs use these when a game has them: Medieval for what breaks, Places for dungeons, towns and open country, Seafaring for its ship.

Animals are made after pictures of them where there are such: [Blender/BEASTS.md](Blender/BEASTS.md) says how, and `Blender/BeastRef.py` has the
tools (cutting a sheet of six views, comparing outlines, laying its colors onto the model as the kind's own picture `Beasts_<Kind>`).
Creatures that are no four-legged beasts have tools of their own in `Blender/Creatures_ref.py` (its head comment lists them): a body from the outlines
of its side and top views (`Loft`), fins, tubes and half shells with a place in the kind's picture (`fan`, `pipe`, `shell`), and that picture itself
(`Atlas`: charts that each belong to one tint, or to none and keep the sheet's colors). `Creatures_catfish.py` is the pattern for a fish,
`Creatures_crab.py` for jointed legs, `Creatures_cockatrice.py` for a body around a bent line. `bl.sh Creatures_ref.py compare Crab out.png` shows
all versions in the sheet's views under the sheet.

To look at any of them from all sides, with its size and its versions: the Sandbox's demo Gallery (`Sandbox --demo=Gallery +sandbox.galleryShow=Trees/Oak`).

**Small and many.** `Plants/Meadow`, `WildFlowers`, `Sapling`, `YoungPine` and `DeadWood` (`Blender/Wild.py`) cover open country by the
thousand (`places::Cover`), and the animals in `Wildlife/` (`Blender/Wildlife.py`: `Songbird`, `Rook`, `Gull`, `Raptor`, `Butterfly`,
`Firefly`, `Frog`, `Minnow`) are seen from some steps away: 8 to 400 triangles each, and nothing to bump into. What flies has the nodes
`body`, `wingL` (at -x) and `wingR`, with the wings spread flat and their origin at the shoulder: `places::Wildlife` turns them.

## Hair of people with a configuration
It is not modeled but made while somebody is dressed: locks grow out of the scalp as a list of pieces says (`Source/People/HairWeaver.h` has all words, `Assets/Customization/hair.json` all styles). So length, volume, waves, curls, partings, hats and colors come to bear on every style, and a new one is only data. A game adds its own with `Wardrobe::extend`:

    {"lists": {"hairstyles": [{"id": "mine", "name": "My style", "hair": {"scalp": 0.004, "parting": null, "pieces": [
        {"what": "locks", "rows": [0, 0.3, 0.7], "count": 30, "gather": [180, 0.4], "lift": [0.004, 0.009], "width": 0.021},
        {"what": "braid", "at": [180, 0.4], "radius": 0.02, "length": 0.3}]}}]}}

The lists `bangs`, `beards`, `mustaches` and `goatees` take the same. Lengths are meters, for a head of 1.8 m tall people; angles are degrees around the head from the front. Fine hairs at the forehead, strands beside the face and what stands off come by themselves (`"wisps": 0` turns them off); `"loose": true` makes a piece of single hairs, `"spike": 1` thick locks that taper like horns, and `"slides": 1` lets a braid hang before the shoulder. `Blender/skull.cjs` writes the shape of the head that hair lies on (`HairSkull.inl`): once more when the models HeadM, HeadF, BodyM or BodyF change.

## Skin, tattoos and scales

People with a configuration (`Wardrobe::dress` with JSON) have skin and eyes of their own: `Shaders/PersonSkin.slang` and `PersonEye.slang`, with everything that is a number (tone,
oil, scales and their colors, iris and pupil) as constants, and up to three small pictures that are painted for this person alone, by jobs: marks, their relief and glow, and where scales
are (`Source/People/SkinPaint.h`). Whoever has no marks has no pictures, and what does not change is not painted again. `FolkLook::detail` says how fine they are: 2 for the hero, 1 for
people one talks to, less for a crowd.

Marks are painted onto the body as it was modeled, in meters, before it gets its shape: so they are right on every body. Scales are not in a picture: the shader lays many small ones around
each limb, and they close behind it without a seam. What is measured around a body and down it is moved a little on each body model, once, until a scale is about as large everywhere (`Evened` in
`Source/People/SkinChart.h`), shoulders included.

Dressing and painting hold up no frame: `Wardrobe::update` sews one part after the other for about two milliseconds a frame, on a kit of its own, and whoever is there stays as they are until all is done. Painting
is a job; without threads it is done bit by bit (`Easel`). While somebody drags a slider pictures are half as fine, and the fine ones come when it rests.

Drawn skin is shaded softly (`Surface::tender` and `shadeTender` in `Shaders/Render`), and has no lines but the one around it. Skin that lies well below underclothes is left out (`skin::cover`).

**Designs** for tattoos, paint and scars are lines and areas in `Assets/Customization/shapes.json`, drawn in any size. `node Designs/make.cjs` writes it from `Designs/tattoos.cjs`, `signs.cjs`
and `paint.cjs`, and `node Designs/make.cjs all out.png` makes a picture of all of them. A game adds its own with `Wardrobe::extend`: the name in the list `designs` of the catalog, and the
shape in `designs` beside it (`Source/People/Stamps.h` says how one is written).

## Motions

People whom the `Wardrobe` dresses also get recorded motion (`PersonKit::motions`): they walk, run, back away, step aside,
crouch, jump and roll as people do, instead of taking computed steps. It is one small file, `Assets/Motions/Human.motions`,
made by the tools in [Motions](Motions/README.md), which also says where the motion comes from and under which licenses.
`Wardrobe::motions()` gives it to whoever makes people without the wardrobe.

## Files

- `Assets/Models/<Group>/<Kind>_<n>.glb`: n = 1, 2, 3 … are versions of the same thing. A game picks one by chance, so all of
  them have the same purpose, about the same size, the same origin and front, and the same named parts.
- `Assets/Models/<Group>/<Kind>_<n>_far.glb`: only for plants and very large things: what is shown in the distance.
- `Assets/Materials/<Name>/`: `material.json`, `Color.jpg` (`.png` if it has holes), `Normal.jpg` (OpenGL, green up) and `ORM.jpg`
  (occlusion, roughness, metal in red, green, blue).

`material.json`: `meters` (how much of the world the picture covers), and only where needed `tintable`, `alphaTest`, `doubleSided`,
`emissive` (r, g, b), `normalScale`, `atlas` (many pictures in one: stays larger on the Web). A material that glows only in places also has `Emissive.jpg`,
which is multiplied by `emissive`.

After a change in `Blender/`: `node index.cjs` writes the list of all kinds (`Source/Index.inl`) and the shapes to bump into, `node materials.cjs` the
materials for the engine, `bash bl.sh Shards.py` what breakable things fall into, `node rooms.cjs <Kind>` walks through a building, and
`node holes.cjs <Kind>` walks around it and looks for holes.

**Plants in winter.** Leaves become white by a color (`ModelLibrary::frost`). What blooms, stands dry in winter or is a mixture of colors
cannot: whatever makes green leaves white makes lavender glow. Those sheets (`ModelLibrary::kWintered`) have a second picture,
`Plants_<Name>Winter`, laid out exactly as the first and shown from half of the snow on: `bash bl.sh Foliage.py HerbWinter …`, then
`node materials.cjs`. After a change to a sheet, or to the trees in the distance, make its winter again too.

**What gives way.** `Wish::yields` is for what stands about in a place, as tents, arches, posts and trees: a camera that follows somebody
(`Engine::seeThrough`; `characters::Leader` does it) passes it, and it is seen through where it hides them. Walls and rock stop the camera.

## Rules for models

1. **Meters.** In Blender z is up and **-y is the front**, which becomes +z in the engine. The origin is on the ground, in the middle.
   What stands against a wall has its back to +y. What lies in the ground may go a little below 0.
2. **No textures in the files.** Materials are named, as `WoodOak`; the library has the pictures. `Cloth@main` means: the pale
   library material `Cloth`, multiplied by the color that the game calls `main`.
3. **Texture coordinates are in meters**, so that grain and stones have the right size everywhere. Only a material that was made for one
   model alone uses 0 to 1 (`meters` is then 1). A texture must move both ways across every face: where it stands still one way, one
   row of the picture is drawn out into stripes. That happens when a mirrored texture turns back inside a face instead of at a point
   (`mirrored()` in `PlantKit.py` turns at points), and when a texture is laid on from the side along a face. `node check.cjs` finds
   it without anybody looking (`stripes.cjs`, which says what it can and cannot see; `node stripes.cjs --test` tries it out).
4. **Vertex colors** hold soft shadows in corners and gaps (`shade()`, which `export()` calls).
5. **Parts that move are nodes of their own**, with the origin where they turn: `lid`, `door`, `wheel`. All that never moves is one node.
   What breaks is made of closed solid pieces, each a node (`board1`, `hoop2`), at most about 30.
   A chest has its whole lid as one node `lid`, with the origin on the line of its hinges, which runs along x at the back: `ModelLibrary::open`
   turns its front up. What lies in the chest is one node `loot`, and is gone when it stands open.
   **What fills a thing and has no shape of its own is no piece of it.** Water, wine or oil is a node named `liquid…` or `water…`, or any
   node that is all of the material `Water` or `Works_Water`; the bed that apples, cabbages and jars lie on is a node named `straw…` or
   `hay…`. Both are seen while the thing is whole. When the first piece comes off they are gone, the water with a splash and the straw in
   a puff of chaff, and what lay on them (smaller than the filling, over it, with its foot on its upper half) falls, each for itself. So
   no lump of the barrel's shape stays behind, and a filling costs no body. Apples, jars and gold are pieces like any other.
   A lever (`Works/Lever` on the floor, `Works/WallLever` on a wall) has its handle as the node `handle`, straight up or straight out, with the
   origin where it turns around x: `places::Place` leans it to one side, and to the other when it has been pulled.
6. **Empty nodes mark places:** `fire`, `smoke`, `light`, `seat`, `grip`.
   **Smoke never passes through a floor.** A `smoke` node is where smoke comes into the open: the top of a chimney, a pipe or a hood, or
   just over a fire that has none. Under the sky it makes a plume. Under a ceiling (`Wish::ceiling`; in the rooms of a building always) it
   is a wisp that is gone 1.1 m over the node, or nothing where the ceiling is nearer than that, and a `fire` burns small, with sparks
   that stay in the fireplace and no smoke of its own. So a building with a hearth has its `fire` in the `_inside` file and its `smoke` at
   the top of the chimney in the file that is seen from outside, never a `smoke` in a room (`ModelLibraryTests.cpp` looks).
7. **Triangles:** small things 200 to 2,000, furniture 1,000 to 5,000, large works 3,000 to 12,000, landmarks and bodies up to 25,000.
   Spend them on the outline and on what is close to the eye. The engine makes levels of detail by itself.
8. **At least three versions of each kind**, which differ in shape, not only in a number: another way to build it, more worn,
   richer, repaired, with other things on it.

## Rooms: what looks as if one could go in, one can

This holds for buildings, towers, barns, tents, ships and everything else with a door, a stair, a loft or windows of an upper floor.
Everything is made for people of 1.8 m, and lets those of 2.1 m pass (0.35 m from their middle to each side). What nobody can enter
must not look like it: then it is plainly too low, or shut for good (a locker, a cover, a wall).

- **Measures.** Doors are open for at least 1.0 × 2.1 m. Rooms are 2.3 m high or more, and 2.1 m under beams and over stairs; under a
  roof this is needed along the way, not up to its edge. Ways between things are at least 0.9 m wide. As many floors inside as the windows show outside.
- **Stairs** are at least 0.9 m wide and at most 40 degrees steep (45 in towers), and end on a floor with room to stand. **Ladders** only
  where no stair fits: lofts, hatches, watchtowers.
- **`<Kind>_<n>.glb`** is what is seen from outside. Each door is a hole in the wall with a leaf of its own: a node `leaf1`, `leaf2` …,
  origin at the hinge, which has room to swing.
- **Whole from the street.** That file alone is closed for whoever walks around it, since the rooms come later: whatever juts out (an upper
  floor, a bay, a gallery, the cap of a mill, eaves) has its underside in it, and a wall goes up to the floor that lies on it. Nothing of
  the inside is seen from outside or reaches through a wall or a roof. A room opens the outside only between its own floor and
  ceiling (`UNDER` in `RoomKit.py`). `node holes.cjs` finds what is open, and says at its top what it cannot see.
- **`<Kind>_<n>_inside.glb`**, loaded only when somebody is near: inner walls, floors, ceilings, stairs, posts, hearth. Nodes `floor0`,
  `floor1` … so that a game can hide what is above.
- **`<Kind>_<n>_solid.glb`**, never seen: what people bump into and walk on, both outside and inside, as few closed boxes and wedges as
  possible (at most about 150). A stair is a wedge here. Doorways are open: the leaves are not in it.
- **Furniture is not modeled again.** Empty nodes `put_Table`, `put_Bed`, `put_Chest` (`put_<Kind>`, further ones `put_<Kind>.001`) say what
  stands where, so that no two houses look alike: the game takes any version of that kind.
- Further empty nodes: `ladder1_a` where one stands at its foot and `ladder1_b` where one stands at its top, both turned the way one looks
  while climbing. The hands of whoever climbs hold the ladder that is modeled there: two upright rails and round rungs across, each a piece
  of its own, are found in the file (`findRungs` in `Houses.cpp`). There are no rungs above the upper floor: there one steps through between the
  rails, which go on for 0.9 m as something to hold (`ladder_to` in `RoomKit.py`). `light`, `fire`, `smoke` as everywhere; `door` in front of the main door.

## Look

Weathered, solid and believable, a little larger than life: thick wood, uneven edges, hand-made joints, iron that somebody
hammered. Rich but natural colors. Things show how they were made and what they are used for: pegs, nails, ropes, chips, soot,
patches. Nothing is perfectly straight or new. Everything is original; there are no signs, letters or designs from anywhere else.

How the parts of the ship replace those that the engine draws, and how the smaller vessels are made (fishing boat, cog, unireme, bireme): [Ship.md](Ship.md).
