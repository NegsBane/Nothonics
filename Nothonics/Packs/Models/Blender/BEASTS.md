# Animals after a sheet

How an animal in `Assets/Models/Beasts` is made from a picture of it. A "sheet" is one picture with six views of the animal on
white (top, front, back, bottom, left, right). The bear (`BeastBears.py`) was made this
way and is the pattern to copy. The tools are in `BeastRef.py`; its head comment lists every command.

```bash
export SHEETS='<the folder with the sheets>'        # not needed if they are in Blender/Sheets/ or in C:/Temp/Model Images
cd Packs/Models/Blender
bash bl.sh BeastRef.py cut bear look.png            # 1  are the six views found and named right?
bash bl.sh BeastRef.py measure bear right           # 2  the outline in numbers
bash bl.sh BeastRef.py grid bear right grid.png     # 2  … and under a grid, to read places off it
bash bl.sh BeastBears.py Bear_1                     # 3  build (18 s)
bash bl.sh BeastRef.py compare bear Beasts/Bear_1 cmp.png views=right,front,back coat=8b6750   # 3  look (12 s), change, again
```

## The steps

1. **Cut.** `cut` shows the views in the order of `LAYOUT` in `BeastRef.py`. If a name is wrong, give your sheet its own line
   there: the views in reading order, `top:180` for one that must be turned so that the head is up, `-` for a blob that is no view.
   `right` is the view in which the animal looks to the right.
2. **Measure, and choose the size.** `measure` gives the side view as columns: upper outline, lower outline, and how many pieces
   (2 = two legs). All in parts of the animal's height in that view. Decide how high the animal is in meters; then every number of
   the sheet is a length. Read the rest off `grid` pictures: where the legs stand, how deep the trunk is, where eye, nose, ear and
   mouth are (`box=… step=.02` shows a head large enough to read to a hundredth).
3. **Bones first.** The skin hangs on the bones of `Breeder::beast`, and no skin hides bones that are too far apart. Work out
   from `Beast.__init__` (`BeastTools.py`) where hips, feet, neck and head come to lie, and compare with step 2.
   - What the model says itself, in its words: `squat`, the kind of tail, `longNeck`, heads, tails, wings. Change freely; then
     `node index.cjs` writes them into `Source/Breeds.inl`.
   - What the breed says (`BREEDS` in `BeastTools.py`, one row for each head): leg, body, chest, length, neck, rise, skull …
     If the sheet's legs stand more than about 15 % closer or wider, change the row, **in both tables**: `BREEDS` and `kBreeds`
     in `Modules/Characters/Source/CreatureShapes.cpp` (same order, same numbers). All kinds with that head get the new bones:
     they must all be made again in the same go, so one agent owns a head. The bear's row was changed (it was 1.05 long on legs
     of 0.37; the sheet's bear is 0.70 long on legs of 0.52). The horse has bones of its own size.
   - `body` also sets how far apart the legs stand (`body * .62 + limb * .4`). A deep, narrow animal (a horse) keeps a small
     `body` and gets its depth from the rows of the trunk.
4. **Shape.** Soft shapes around the bones (`ball`, `cone`, `line`, `loft`; `trunk`, `neck`, `leg_front`, `leg_back`, `paw`,
   `leg_hoof`, `eyes`, `mouth` … in `BeastParts.py`). Take the rows of the trunk from `measure`: top and bottom of each column,
   minus two or three centimeters of hair. Build the head from the places you read in step 2, turned into the frame of the head
   (the joint `head0`, pitched): the bear's head in `BeastBears.py` says in its comment what was read.
   Then `compare`: sheet, model, and both outlines over each other (grey: both, red: only the sheet, blue: only the model), with
   a number for each view (1 = the same). Change the largest red or blue patch, build, look again.
   **Good enough:** side views 0.85 or more for a bare animal (the bear: 0.86, front and back 0.88; legs in a walking pose cost the rest), and no
   patch left that is a part of the body (a hump, a jaw, a thigh) and not a pose. With tack or riders on the sheet the number
   means little (horse with its own tack: 0.75): look at the picture.
5. **Surface.** Two ways; see below which.
   - **Baked** (the bear): the sheet's own colors, laid onto the model from the views that see each place, as one picture for
     the kind: `b.fmat[:] = 'Beasts_<Kind>@coat'; b.baked = 'Beasts_<Kind>'; R.atlas(b, fresh=True); V = R.bake(b, kind,
     'Beasts_<Kind>', 1024, USE, wrap=1., marks=…)`. It writes `Assets/Materials/Beasts_<Kind>/` (Color.jpg, Normal.jpg,
     material.json, atlas.json); then `node materials.cjs`. Only version 1 bakes (`fresh=True`); the others call
     `R.atlas(b)` and get the same places in the same picture, whatever their build. Hair cards take `V` as their color
     (`b.color = V` before `fur(…)`, then back to 1 on the baked skin).
   - **Painted**: fur of the library that repeats (`FurShort@coat`, `@light` for white), colored at each point:
     by rule (`coat`, `region`, `marks`, socks, blaze) or from the sheet (`V = R.even(R.paint(b, kind, USE)); b.color = .75 * V`).
     `b.sleek = 2.4` draws the hair finer, for a sleek coat.
   - `marks`: the eye and the tip of the nose on the sheet (grid places) and on the model (`b.eyes[0]`, a point you keep while
     building the head). The head is then laid on exactly, whatever the rest does. Without them a face lands a hand off.
   - The game's color still tints everything: the baked picture is pale (the coat in light is 0.7, hair brighter than that
     comes closer to white), and `b.hue = dict(coat=(…))` darkens one version (the black bear). `bake` prints the tint that
     gives the sheet's own colors, for pictures: `coat=8b6750`.
6. **Versions.** Three or more, different in build: other numbers for the same function (hump, rump, length of the muzzle,
   ears, paws, mane, feet). They share the baked picture.
7. **Finish.** See "Checks". Delete what you used for trials.

## From a sculpture (the bear, and the way for the next ones)

The bear was built of soft shapes twice and never got real paws, shoulders or a face. Now its shape is sculpted in 3D Builds after the sheet,
part by part from places read off the picture, and `BeastShape.py` makes the game's animal of it. `BeastBears.py` is the pattern.

1. **Sculpt** the bare body with the head (no hair), and claws, nose and the like as parts of their own: `Sculpt.cjs` writes and builds them with
   the modeling program of 3D Builds. Compare it with the sheet (`SculptView.py`) before going on: every view 0.9 or more, and look at feet,
   shoulders and face by eye, large. Numbers alone let bad paws pass.
2. **Pack** it: `bash bl.sh BeastShape.py pack bear <folder>` keeps it in `Shapes/bear.npz` (about 300 KB) and cuts the mouth open along its line.
3. **Hang** it on the bones (`hang`): one scale and one move, so that feet, hips and skull lie on the joints within a few centimeters. If they
   do not, give the kind bones of its own size (`Beast(…, row=dict(leg=…, neck=…))`; the file carries them to the engine), not another shape. The mouth is opened while triangles are taken away, or the lips grow together.
4. **Lay the sheet on** (`Fur`): each part is seen flat from the side, front, back, above and below. Give `marks` for the head: eye, nose, ear,
   corner of the mouth and chin from the side; the same and the nostrils from the front. The inside of the mouth is a surface of its own.
5. **Other builds** come last, with `bend`: they move the points of the finished animal, so all share one picture without a seam.
6. No tufts of loose hair on the body: they read as shingles. The picture has the hair.

Dogs, foxes, the hound of hell, the one with three heads, the nine-tailed fox, rat, hares and porcupine: `AnimalsDogs.py`, one `Kind(...)` each (its places are
written as on the sheet's right view, in thousandths of the height) and `build(...)` for the other builds. What it adds to the bear's way:
- **White parts** (`light=`): a white belly under an orange coat would come out orange. The skin is cut along the border of the white, which gets the game's
  `@light` color and a picture of its own (`Beasts_FoxLight`). `under=` says where the belly is white that the sheet shows only from below.
- **Several heads**: one is sculpted and turned about its joint; the side heads take the middle one's place while the sheet is laid on (`Turned`).
- **Several tails**: one lies in the sculpture along the middle chain of bones; `fan` copies it onto the others.
- **A tail that lies about on the ground** (the rat's) is a part of its own; `CROP` in `BeastRef.py` leaves it out of the sheet.
- **Quills** are cones that the script sets; `tall=` says how high the sheet's animal is with them.
- **Paws** (`paw` in `Shapes/canine.cjs`): long toes that begin where the leg ends, the outer ones further back so that they hide the heel, claws set into them. A ball with
  short toes in front reads as a boot.
- **Black must stay black**: `dark=` deepens what is darker than the middle of the coat, `lay=dict(high=…)` says how bright the picture is. Look at sheet and model side by side.
- **Builds that one can tell apart**: `build(...)` with large steps, `tone=shade(...)` for the coat, `hang_=` for hanging ears, `horns=`, `quill=`, `fan_=` (tails), `less=` (parts left out).
- **Beside the outline** of the sheet the fur is mirrored outwards (`Coat`); stretched, it gives bars on legs and hocks.

Horses, deer and centaurs (`AnimalsHorses.py`, `AnimalsDeer.py`, `AnimalsCentaur.py`):
- **The sculptures** are written in `Shapes/<kind>.cjs`; each says in its second line how to build and pack it.
- **A relative needs no sculpture**: pony and mule are the horse, the peryton is the stag, moved onto places read off their own sheets (`PLACES`, `STAGS` in
  `HorseBare.py`; class `Kin`). After a change to the horse or the stag: `AnimalsHorses.py shape pony mule`, `AnimalsDeer.py shape`, then all of them again. Tack moves along.
- **Tack on the sheet** is taken off first (`HorseBare.py`): what is under a strap gets the coat beside it, the back comes from the centaur's sheet. `HorseBare.py show horse out.png`.
- **Bones of its own size** also say how high the saddle lies (`seat`) and where the tail begins (`dock`), in `row=`.
- **The centaur's upper body** is made of the pack's `People` parts, moved onto the bones of neck and head (`person`). Change those parts, and make centaurs again.
- `BeastHorse.py` is only the hoof that other animals use.

Lessons of the herd (`AnimalsHerd.py`: hoofed animals, elephant, mammoth, rhino):
- A sculpture made in the places of the side view needs no fitting: `exact` lays that view on by its numbers. Without it the far legs of a walking pose pull
  the picture a hand's width aside. `exact_top` does the same for the view from above.
- The sheet shows ears, trunk, horns and hooves in front of the body, and all of them would be painted on it: `throat`, `body_hidden`, `behind`, `calm`, `socks`.
- Two parts of the head that look the same way, one behind the other, share one place in the picture (a lower lip behind a trunk): give one another look (`lip_aside`).
- White animals need a lower limit between animal and paper: `PALE` in `BeastRef.py`. `:mirror` in `LAYOUT` turns a side view around.
- Sculptures: `Shapes/<kind>.cjs` with the helpers in `Shapes/herd.cjs`, whose head says how to build and pack one (`SHORN=1` for the shorn sheep, packed as `sheepshorn`).
- **Hooves** (`hoof`, `toes`): the upper rim of the hoof is as wide as the skin above it, or a cuff shows. Dewclaws are small, dark, half sunk into the back of the pastern and point down.
- **The game multiplies the picture with the creature's color.** `lay(own='76543f')` makes the picture so that both together give the sheet's color; without it brown under brown turns
  orange. `deep` deepens what is darker than the coat (black patches), `crisp` brings out single hairs.
- **Second color**: `@light` parts are the bull's muzzle and mane (the mane shows only when the creature has a light color: bonnacon, khalkotauros), beard and tail of the goat (yale), the sheep's wool.
- **Long hair** (mammoth, the goat's beard) is sculpted as locks with blunt ends, about 1 cm at the least: sharper ones lose their faces and show black. `thin_ears` takes every thin sheet for
  an ear: give it `low`, or hanging locks move with the head. `lit_hair` keeps their ends out of the baked shadow.
- **An ear that hangs** is bent along an arc (`curled`) and only where `thin` finds ear; a mere turn folds its two sides into each other.
- Any animal in the Bestiary: `+sandbox.bestiaryPage=2 +sandbox.bestiaryOne=1 +sandbox.bestiaryModel=Cow`.

Cats and what has a cat's body or a face of its own (`AnimalsCats.py`: lion, cat, lynx, sabre-toothed cat, griffin, manticore, sphinx, lamassu, chimera):
- **Places** are `Sheet(height, u0)(x, u, v)`, in heights, as the sculptures in `Shapes/` have them. A plain cat is a table (`LYNX`, `SABRE`) for `feline`.
- **`Coat`** is `Fur` with parts that have other colors of the game: `b.region(how surely, 'x@mane')` before it. Each part gets hair as pale as the coat's and runs into it at
  the border (`run`). `x@own…` keeps the sheet's own color, on the points (a headdress, a crown, a beard). What lies in front of something else gets a place of its own (`apart`, `ears`, `pits`).
- **A sheet with wings** has another outline than the model: `sheet=` and `middle=` lay every view on by measure, and `under_wing` takes what the wing hides from a clean place.
- **A human face** is a head of the game's `People` parts (`person`), set into the sculpted headdress or hair. Change those parts, and make sphinx and lamassu again.
- **The chimera's goat** is the head of the game's goat (`other_head`), as another head on the bones, with its mouth and a smaller copy of its picture (`Beasts_ChimeraGoat`): the goat may be made again without harm.
  To take over a new goat, make `Chimera_1` to `_3` together after it.
- **Versions**: `shade=` multiplies the color of a part, besides another build by `bend`.

Scaled and smooth-skinned animals (`AnimalsScaled.py`; one script each: `BeastCroc.py`, `BeastLizard.py`, `BeastDragon.py`, `BeastDrake.py`, `BeastHydra.py`, `BeastApe.py`, `BeastTortoise.py`,
`BeastToad.py`, `BeastSeal.py`):
- **Two colors**: `split` cuts the skin along a border given as a formula, `TwoTone` gives the belly the game's `@light` and lets both come towards each other there. Where the sheet has
  a soft change (the seal), leave the belly in the coat's picture: a cut would be a hard line.
- **`Exact`** lays a view on by numbers; `other=` says where to look instead for what the sheet hides (skin under a shell, hair behind an ear). `allow` and `allow_top` keep a view away
  from where it shows something else (the shell above the shoulders, eyes drawn as lines from above). `legs_top`: thighs that lie flat take the view from above.
- **`Mouth`** closes the slit of the sculpture, colors its inside and sets teeth. Call `close` even for a beak that never opens, or one sees through it.
- **Parts that would be painted on each other** (three necks, a shell over a back) stand far away (`FAR`) while the picture is made, and go home before `write`.
- **Wings** (`AnimalsWings.py`) have a picture of their own from the sheet's top view. The engine folds them 64 degrees at the root and 14 at the hand: what trails behind them hangs on the body.
- **The seal** lies on its belly: its front flippers are the front legs, its hind flippers the tail, and the hind legs' bones move nothing.
- **Hidden parts**: `Serpent` (ape), `Growth` (tortoise), `Tusks` (seal), `Horns` and `Spines` (lizard, drake): the game shows them on those that have them.

Look at it with the mouth open too, and walking and fighting in the Bestiary. The bear: 12,000 triangles, 340 KB, and 240 KB of picture for the kind.

## Creatures from a sculpture

Birds, the whale, the ray, the flying head: what stands on no four legs is sculpted in 3D Builds as the bear is, and `CreatureShape.py` puts it on the creature's own bones
(`Creatures_bones.json`) and lays the sheet on. `Creatures_crow.py` with `Shapes/crow.cjs` is the pattern; `Shapes/bird.cjs` and `BirdWing.py` hold what all birds share.

```bash
export CAD='<the script that starts the modeling program>' SHAPES='<a folder for the pieces>' SHEETS='<the folder with the sheets>'
bash bl.sh CreatureShape.py grid crow out.png view=left box=-560,-20,620,1010 k=5   # places in thousandths of the sheet's height: they are the sculpture's millimeters
node Shapes/crow.cjs [parts]                                                        # sculpt (seconds a part)
bash bl.sh CreatureShape.py look crow $SHAPES/crow out.png                          # sheet | sculpture | both outlines, with numbers; box= for a head large
bash bl.sh CreatureShape.py pack crow $SHAPES/crow && bash bl.sh Creatures_crow.py && node materials.cjs && node index.cjs
bash bl.sh Creatures_crow.py compare out.png 1                                      # the finished model beside the sheet
bash bl.sh Creatures_show.py out.png open=1 turns=180 tilt=80 Creatures/Crow_1      # open=1: with spread wings
```

- **The program**: `CAD` names a script that runs `cli.mjs` of a 3D Builds artifact, as the instructions of that artifact type say how to make it ("The SDK"); it needs Node, and beside `cli.mjs` the files
  `v3/kernel/cad.mjs` and `piece-1.txt` to `piece-4.txt`. `Sculpt.cjs` calls `design.start` and `model.export`.
- **Colors**: `tint=None` keeps the sheet's own, so the model is the picture's animal whatever the game says. A tint (`coat`) lets the game color it; then give `bake(own=…)` the usual color.
  A part that something else covers on the sheet is left out there and filled from beside it. `paper=` keeps white paper out of dark animals (never for white ones), `marks=` lays a face on exactly.
- **Bones of its own size**: `Body(…, own={joint: place})`. The file carries them, `index.cjs` writes them into `Source/Joints.inl`, and the engine builds the skeleton with them (`CreatureLook::places`).
- **Birds have two pairs of wings**: the sheets show them folded, and a folded wing is no spread one turned back. `tucks=True` gives the folded ones two joints of their own. Standing (also in the Gallery) they are
  seen and the spread ones are as small as a grain; in the air it is the other way around (`CreatureRig::Wing::tucked`). `BirdWing.py` makes the spread wing feather by feather and paints it from patches of the sheet.
- **A swarm** is the same animal with fewer triangles (`Creatures_crowswarm.py`): make it again after the crow.
- **Without its sheet** a finished animal can still get its other versions: pictures of version 1 from six sides, laid out as `LAYOUT` says, stand in for it as long as nothing is baked.

## Which surface

Bake where the sheet shows the bare animal: fur, face and markings come out as drawn, and a tiling coat cannot do that (the
bear was tried both ways side by side: the tiling one is clean but has no face and no life in its coat). Paint where the sheet
shows the animal under tack, armor or a rider, or where the views do not agree at all. A mix is fine: bake, and give parts that the
sheet does not show (`after=` of `bake`, or other materials by `region`) their own.

## Heads

A face must read as that animal's at 3 m, from the front, the side and three quarters. The bear's first face was a pale flat disc
with two dots, for four reasons, and each has its cure:

1. **Too little shape under the picture.** The head was fitted with the body, at the body's scale. Fit it alone, larger:
   `grid <kind> right box=… step=.02` and the same for `front`, and read off the side view: the top line from the ears to the nose
   (four or five places), eye, tip and top of the nose, corner and front end of the mouth, chin, throat, middle of the ear. Turn each
   into the frame of the head: `where` gives meters; subtract the joint `head0`, divide by `skull`, turn by the pitch (the pitch is
   the line from the joint to the nose, less the 3 degrees the nose lies above the axis). Build from those numbers, not by eye:
   skull and muzzle as one `loft`, the jaw as another on its bone, then brows, cheeks, the nose with its holes, lips, ears
   (`reg='ear'`), and `eyes()`, which makes socket, lids and ball. Widths come from the front view, divided by what `marks`
   reports for it ("1.21 times larger": perspective).
2. **The mouth.** Its line is seldom along the head: the bear's rises from its corner to the nose by 0.46 (`mouth(… slope)`,
   `inside(… slope)`), and muzzle and jaw must end on that line. Make the muzzle widest low and the jaw widest high (the fifth
   number of a row of a `loft`) with `square=2.5`: two round shapes meet only in the middle and the mouth gapes at its sides.
   Teeth stay behind the lips. Give every corner of the slit's faces the dark color: one left white shows as a tooth.
3. **The sheet lights the face from the front**: it was 3 times as bright as the coat, so all of it landed near white, without
   shades. `bake(… face=.6, top=5.)` takes most of that difference out and leaves the bright half its shades.
4. **Views that disagree.** Front and side views show the ears a few centimeters apart, so the front view painted dark ears
   onto the brow. Give `marks` three places from each side (eye, tip of the nose, middle of the ear) and five from the front
   (both eyes, nose, both ears): each view is then stretched to the built head. And build eyes, nose and ears where the side
   view has them; the picture follows.

Also: no hair cards on the face; `atlas(b, dense={'head': 3.2, 'ear': 3.2}, fresh=…)` gives the head three times the body's
sharpness; `paint_lids` after the skin's colors are set to 1 keeps dark rims around the built eyeballs.

**Check:** `bash bl.sh BeastRef.py head <kind> Beasts/<Kind>_1 out.png front=u0,v0,u1,v1 side=u0,v0,u1,v1 coat=…` shows the
sheet's head from the front, the model's, the sheet's from the side, the model's at the same size, and the model from three
quarters. Look before baking (shape: profile, depth of the jaw, where the eye sits under the brow, ears clear of the skull)
and after (muzzle, nose, eyes and ears read; nothing white at the mouth). The bear's side view passes; from the front its
muzzle is still darker and its eyes smaller than the sheet's.

## Feet

Claws, toes and hooves are sized from the sheet like everything else: read the length of a claw, its thickness at the root
and how far the toes spread off the side and front views of a foot (`grid … box=` around it).
- `paw(b, leg, r, toes, claw, …)`: `claw` is the length in half widths of the paw (the bear: 0.52 in front, 0.36 behind; it
  had 0.95, which gave rakes); `cthick=1.3` and `csides=5` make them thick and round, `chook=1.5` bends them down,
  `splay=-.16` lays the toes side by side instead of fanned out.
- Hooves: `leg_hoof(… size, tall, lean)`, and `hoof(… flat=True)` for horn that passes `check.cjs`.
- **Check:** `bash bl.sh BeastRef.py head <kind> Beasts/<Kind>_1 out.png of=Fr.foot big=.62` shows a forefoot from the
  front, the side and three quarters; hold it beside the sheet's. Also look at the top view of `compare`: claws that
  stand out beyond the paw like a rake are too long or too fanned.

## Traps

- **Front and back views are drawn with perspective.** The head is a quarter larger and higher than from the side, the body
  behind it narrower. Take widths of the body from the top view or from what such an animal measures, the face from the front
  view, everything else from the sides. `marks` cures it for the picture.
- **Top and bottom views often show another pose** (the bear lies with its arms out). Leave them out of `USE`; `wrap=1.` then
  lays the side views around the back, and `floor` in `seen` lets them count there.
- **The sheets are lit from above.** `bake` takes most of that out (`unlit`), or a white back comes out of a brown bear.
- **Hair in the sheets has strong contrast** (bright hair is 4 times the middle). Do not divide by the middle color and clip:
  `pale` does it right.
- **Check that a view is not hidden by the skin's own bumps**: `seen` starts its rays a little outside. If a baked picture
  shows smooth patches, nobody saw that place: look at `DEBUG=<prefix>` pictures (the model's edge on each view).
- **Skin that no view looks at straight** is where a laid-on picture smears into streaks. Three things keep it clean, and all
  three are needed: a view counts only where it shows the animal and not paper (`inside`); `wrap=1.` lays the side views around
  the back and the belly; and the two ends of the trunk (rump, breast) have flat places of their own in the picture (`atlas`
  does that). What is left: the underside between the legs is soft and plain, and the top of the back is a little stretched.
- **Bake last**, after every `region()`: new points move the borders of the parts. Paint (`R.paint`) after them too.
- **Teeth behind the lips.** Rows of teeth near the outline of the muzzle stand out through a closed mouth.
- **Cards of hair** only where they break the outline (belly, back of the legs, neck, cheeks) once the skin has a baked
  picture. Flat cards all over it look like scales.
- **Tack is cut for one horse.** `BeastTack.py` lays most pieces on the skin by itself; the saddle seat and the bags have
  fixed heights and are lifted by `lift_of` and `wide_of`. After a change to the horse: `bash bl.sh BeastTack.py` (all of
  `Mounts/`), and look.
- **The gait is the engine's.** A short body on long legs (the new bear) crosses its feet in a fast walk. That is
  `characters::Creature`, not the model.
- Never write a folder of this computer into a script. `SHEETS` and `DEBUG` come from the environment.

## Budgets

| | before | now |
|---|---|---|
| Bear, triangles | 5,500 to 6,450 | 12,400 |
| Bear, file | 212 to 265 KB | 340 KB, and 240 KB of pictures once for the kind |
| Horse with saddle and bags, triangles | 12,400 to 15,400 | up to 17,000 |
| Horse, file | 446 to 577 KB | up to 630 KB |

A kind's own pictures: Color 1024 x 1024 at quality 78 (about 245 KB) and Normal 512 x 512 (about 50 KB); stay under 400 KB.
Triangles as the kind had them (`tris=` of `Beast`), no `_far` files.

## Checks

```bash
node index.cjs && node materials.cjs && node check.cjs Beasts/<Kind>      # 0 problems
# build ModelsPackTests, CharactersTests and Sandbox (after a change to kBreeds or Breeds.inl), and run both test programs
bash bl.sh BeastRef.py compare <kind> Beasts/<Kind>_1 out.png              # all views beside the sheet
bash bl.sh BeastShow.py out.png pose=stand turn=-120 coat=… 'Beasts/<Kind>_*'   # all versions, posed as the game does
```
In the engine, walking and attacking (the Bestiary has wolf, bear, horse, lion, tiger, dragon, griffin, elephant as 0 to 7 of
page 2; mood 1 walks, 2 fights): `Sandbox --demo=Bestiary --smoke=150 --hidden --size=1200x800 --pictures=<folder>
+sandbox.bestiaryPage=2 +sandbox.bestiaryOne=1 +sandbox.bestiaryMood=1 +sandbox.pictureEvery=6 +sandbox.bestiaryNear=3.2`, then
look at every fourth picture for skin that tears at shoulders, hips, neck and jaw. Any kind, from all sides: the Gallery.

## Who may change what

- Your own family's script, and a new one for a kind you take out of a shared script (take its lines out of the old `MAKE`).
- `BeastTools.py`, `BeastParts.py`, `BeastHair.py`, `BeastRef.py`, `kit.py`: only by adding (a new function, a new parameter
  whose default keeps the old result). Colors of a version go into `b.hue`, not into `HUES`.
- `BREEDS` and `kBreeds`: only the rows of heads that are yours.
- `LAYOUT` in `BeastRef.py`: your own sheets' lines.

## How long

The bear took about 30 builds and as many pictures once the tools worked; reckon two hours for a bare animal with three
versions, and half of that for a second kind on the same bones.

## Fur in drawn art styles

`bl.sh DrawnFur.py Beasts_<Kind>`, then `node materials.cjs`: paints `Tufts.png` beside the kind's `Color.jpg`, for `ArtStyle::Anime`: tufts that overlap like
shingles, along the hairs and as dark as the coat is there. Do it again after a new bake. Without that picture a coat is drawn like wood or stone, in
blots. `HIDES` in the script says for each material how it is painted: long or short hair, scales, feathers, bare skin; a new kind needs a line there
(`SHAGGY`, `SLEEK`, `SCALY`, `PLUMED`, `NAKED` are the starting points, `class Hide` explains the numbers). Manes and feathers that are cut out, and the
furs and scales that repeat, have theirs too. To look at it: `Sandbox --demo=Gallery +sandbox.galleryShow=Beasts/<Kind> +sandbox.galleryStyle=Anime +sandbox.galleryCoat=<color>`.
