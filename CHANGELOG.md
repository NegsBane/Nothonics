# Changelog

All notable changes to Nothonics are recorded here, newest first.

## Not released yet

### Added
- **Customization:** a new module for characters that players make themselves. What can be changed is data, by species and sex: sliders, choices, colors, switches and layers, with ranges, conditions and rules. With presets, people by chance that go by rules, locks, undo and redo, checking and repair, and a configuration as JSON. A game turns things off, changes them and adds its own. The same in TypeScript for web pages (`Modules/Customization/Web`), checked against the engine.
- **Creator:** a new module with an editor panel that builds itself from the catalog, and the Sandbox demos "Creator" and "People".
- **Models:** people with a configuration (`Wardrobe::dress` with JSON): eight races with 407 adjustments of body, face, hair, skin, eyes, teeth, makeup, tattoos, jewelry and what only some have (`Assets/Customization`, `Source/People`). Clothes, armor, hats and capes follow the body.
- **Models:** 58 heads on one net of triangles, with landmarks; ears, brows, lashes, teeth and a tongue that are made for each face, sixteen expressions, and faces that age.
- **Models:** hair is woven of locks as lists of pieces say: 37 styles, beards, braids, with colors from root to tip and a shader that draws the strands (`HairStrands.slang`). Hats press it down, and what is long comes out behind, below a helmet.
- **Models:** skin of its own (`PersonSkin.slang`, `PersonEye.slang`): tone, freckles to scars, dirt to wounds, makeup, 120 designs for tattoos and paint as vector shapes, many small scales, glowing markings, and skin of stone, ember or ice.
- **Models:** horns, antlers, tails, wings, claws, hooves, paws, fur, feathers, scutes and piercings that are grown from numbers, and clothes that make room for them.
- **Characters:** people of any proportion (`Proportions`): lengths, girths, animal legs and posture, with all motion, ragdolls and hands going by the skeleton that is there. `Person::atEase` lets somebody stand calmly. A kit can be dressed anew while it is worn (`PersonKit::revision`).
- **Characters:** `SwayChain`: tails, hair and wings swing by themselves, with `Person::wind`. `Auras`: fire, frost, lightning, runes and lights around somebody.
- **Render:** `Surface::tender`: drawn skin is lit softly, with blended tones and a warm edge, and without lines inside. The lines around people get finer and fainter the smaller they are, and a face keeps its eyes, brows and mouth across a street.
- **Models:** somebody with a configuration is put together over several frames, and changes only when all is done. Robes, dresses and coats swing around the legs and lie on the lap (`SwayChain::around`).
- **Render:** a `MaterialDesc` has four vectors and four textures for its own shader, and material shaders get the second places in pictures and the tangent. `Scene::setGhostly` draws somebody see-through or as a spirit.
- **Runtime:** `SkinnedMeshRenderer::revision`: a mesh that has become another one at the same address is uploaded again, with its materials in the same frame. Fixed: bodies that differ only in colors or pictures no longer share the first one's.
- **Seafaring:** `ShipKind::RowBoat` and `Canoe`, for two: no mast and no sail. Those in them sit (`ShipPlan::seats`), row or paddle themselves, and steer with the stick as long as it is held.
- **Characters:** `Rower`: hands on a pair of oars or a paddle through the whole stroke, with the trunk going along. `Person::sitIn()` seats somebody in a boat.
- **Physics:** `VesselDesc::calms` takes the rolling out of hulls so light that they would roll more with every wave.
- **Characters, Models:** `FolkLook::wears` names what somebody wears by its model, piece by piece: `ScaleMail`, or `Sallet_2` for that version of a kind. `FolkLook::cape` is its color.
- **Models:** 42 suits of armor for both bodies, eight helmets, and gauntlets, arm plates, shin plates, shoes and three cloaks (`Blender/ArmorKit.py`, `Armor_Suits.py`, `Armor_Pieces.py`).
- **Places:** the cells `trap`, `sprung_trap` and `disarmed_trap`: a plate in the floor whose spikes shoot up when it goes off, and which wedges can jam (`Place::spikes`).
- **Characters:** `Climber`: hands and feet on the rungs and rails of a ladder, hand over hand, up to the floor above; what they hold is put away meanwhile. `forearmInward` for whoever walks or runs.
- **Places:** heights and steps also in places under a roof, with one ceiling for a room, and 34 new words for what stands and lies in halls, caves, mines and cells.
- **Places:** where two grounds meet the line wanders, and stones break off along it (`GroundSeam.slang`); walls have worn corners, dirt and moss at their foot, and cap stones (`Seams`, `Walls`).
- **Render:** a material can choose for each pixel which of two it is: `NT_MATERIAL_CHOICE` in `Mesh.slang`.
- **Characters:** `Fighter::looses()` tells an arrow from a spell. Whoever is led with a bow shoots at `wish.attack` and casts only at `wish.cast`.
- **Characters:** `Arms::point`: a pole strikes with its shaft whoever is too near for the point, for half (`Strike::shaft`). The step into a blow goes as near as the weapon needs, and follows a foe who gets away: a dagger lands.
- **Models:** the group `Arms`: 176 weapons, shields and tools, each a model of its own (`Blender/ArmsKit.py`, `Arms_*.py`).
- **Medieval:** `Armory` takes what is held from the models by name (`InHand`), in its colors, and a weapon reaches as far as its model is long. Until a file has come a simple shape is in the hand.
- **Characters:** a shield with a top stays upright on an arm that hangs, and leans away from the shoulder (`Arms::upright`).
- **Characters:** `Fray::forgives`: a blow of whoever is led that has met nobody halfway is for whoever is in a cone before them, and not behind a wall.
- **Characters:** whoever shoots or casts turns to where it is meant to fly, and lets go only then.
- **Places:** webs hang from wall to wall, in corners and on walls (`Place::webOn`).
- **Places:** the leaves of a door hang on their hinges from the moment they are made (`Place::leafOf`).
- **Render:** water in the country and in buildings (`WaterSheet.slang`): any mesh whose material is `render::waterSheet()` shows its bed, mirrors what is in the picture, and runs with the current that lies in its vertices. In all art styles, with ice along its shore. `Engine::ripple()` makes a ring.
- **Render, Runtime:** thin things between the camera and whom it follows are cut open there: tents, awnings, posts, trees, furniture. Their shadows stay.
- **Characters:** `Leader::look()` finds a direction to look with room behind and a view ahead. The camera feels for what is about to come between, and glides in and out.
- **Models:** plants have a second picture for snow: dry stalks, seed heads and caps of snow (`Foliage.py`).
- **Seafaring:** `ShipKind`: a fishing boat, a cog, a unireme and a bireme beside the great ship, each made from its files alone (`Vessels.py`), with a plan, a manner of sailing and rowing of its own, and lower decks that can be walked. `Ship::way()` leads people over stairs and decks.
- **Physics:** a wall that leans is no step (`Character`). `VesselDesc::steady`.
- **Geometry:** a closed mesh is still closed after `encodeModel` has rounded it: its grid gets finer where corners would fall together. A ship was not there in the browser because of it.
- **Places:** rivers of `Land`, ponds, canals, basins and flooded halls are such water. A river runs down its real course.
- **Characters:** `Towed`: a cart or a wagon behind an animal. It follows on its axle, cuts corners and lies on the ground as it is. `Leader::lift` raises the camera over it.
- **Characters:** `Leader::sought()`: whom a spell is for that somebody sends without a bow in their hands. `Fray::makeWay()`: whoever stands where something solid is about to be steps aside, and not through a wall.
- **Render:** `RenderSettings::plantClearing`: leaves and grass this near to the camera dissolve. Their shadows stay. Off by default.
- **Render:** `MeshPool::census()` says what fills the pool, by name. Models have the name of their file there. `MeshPool` and the index buffer are never made larger than the GPU lets a shader see (`rhi::Limits::maxStorageBufferSize`).
- **Render:** bodies of the same shape share their rest pose and weights (`SkinningSystem`): a crowd has them once.
- **Places:** `node_mushrooms`, `node_berries`, `node_game`, `node_fish` and `node_pool`: what is gathered in open country, besides herbs, wood and ore.
- **Render:** `RenderSettings::plantAisle`: the same along the view, up to this far from the camera, for a camera high behind a rider or a wagon.
- **Places:** `daylightAt(hour, 2)` is the light of a storm: darker than under other clouds, also after the automatic exposure, with lamps in the windows.
- **Characters:** `FolkLook::suit` says what a suit of armor is made of: leather, mail, brigandine or plate.
- **Seafaring:** the crew of a `Voyage` takes in the sails while whoever is led is in the water, and `hail()` has them fished out.
- **Seafaring:** `Voyage` rows astern when the sails are down and the stick is pulled, says when the ship is `aground()`, and takes others aboard: `rail()`, `receive()`.
- **Places:** a place under the sky with `around` = water stands in the sea, with waves and a bed below. `PlacePlan::east` and `south` say where a place that grows lies, so that its houses keep their looks. `Land::harbor` and `landing` know towns that stand in the sea.
- **Render:** art styles (`Render/ArtStyle.h`): how a picture is drawn, apart from shapes and materials, for the whole world at once and at any time: `RenderSettings::style`. `Realistic` is the standard and looks as before. `Anime` is new: ink lines around things and along their inner edges (`Ink.slang`), light in a few flat tones with hard borders (`Anime.slang`), and textures as shapes of a few flat colors (`AnimeTexture.slang`). Models, textures and sizes stay as they are. `AnimeLook` has the widths, tones and strengths. It works in every render path.
- **Render:** the art style `PixelArt`: the picture is built of visible squares of one size, about 250 of them high, with dark lines one square wide, light in clear steps, shadows that lean to purple, and few colors (a palette laid out in Oklab). It takes how things are laid down from Anime, and leaves out anti-aliasing. `PixelLook` says how large the squares are and how many shades and hues there are.
  - Trees have full crowns of round clumps, light above and dark below, with one line around the crown. Tall grass is calm patches with single tufts. Plants too small to be read are left out.
  - Walls, roofs and paving are laid down stone by stone in flat colors, with fewer and larger stones far away. Lamps light rooms in clear rings, and dark corners keep their color.
  - People and creatures read at any size: patches of skin, hair and clothes with a line around them, and eyes that stay visible from afar. `Scene::setFigure` and `MeshRenderer::figure` say what belongs to somebody; what bones move is marked by itself.
  - Ropes, chains, bars and strings are connected lines instead of dots. They are found when a mesh is loaded (about 0.14 s for a million vertices, whatever the style), and what is far too thin is left out.
  - The sky has calm steps with a fine pattern between them, single steady stars and a clear moon. Water lies in clean patches with foam and shorelines. Sparks, trails, rain and snow are whole squares and connected lines.
  - Outlines of marked instances lie on the same squares, and a game's passes before tonemapping work on the squares.
- **Render:** `RenderSettings::exposureRest`: how many stops a picture may be off before the automatic exposure follows. Pixel art uses it, so that large areas do not jump by a shade again and again.
- **Render:** the style Anime for a whole world: a painted sky with cumulus clouds that take the sun's color, a plain sun, a moon and stars at night (`AnimeLook::clouds`; light and reflections stay as they are, and a skybox is left alone); water in flat bands with hard foam lines at shores and hulls and the sun as strokes of light (`glitter`); fog in flat layers (`hazeLayers`); trees and bushes as clumps of light and shadow with a line only around the crown; grass in three flat greens; ground in broad, calm patches with hand-drawn borders; walls, roofs and paving that calm down with distance; rooms lit by lamps with a warm, readable dark; flames, smoke, sparks and explosions in flat shapes with hard, lumpy borders. Lines get thinner and lighter on what is small or thin.
- **Render:** materials say what a drawn style takes them for: `MaterialDesc::drawn` (`"drawn": "plain" | "skin" | "eye" | "hair"` in a .material), `plant` and `ground`.
- **Runtime:** `+render.style=Anime` shows any game in a style, whatever it has set. `addEngineOptions` has the option `artStyle`.
- **Render:** fur in the style Anime: a material can have a picture of tufts (`MaterialDesc::tuftTexture`, `"tuftTexture"` in a .material), each in one tone and with points that make the borders of light and dark. Realistic does not use it.
- **Asset pack Models:** drawn pictures for the style Anime: coats, scales, feathers and bare skin of all beasts and creatures (`Blender/DrawnFur.py`), faces of people with clear eyes, brows and mouth (`DrawnFaces.py`), their hair in flat locks and cloth with drawn folds (`DrawnPeople.py`).
- **Render:** `Tonemapper::Flat` leaves colors as they are, and brings back only what is too bright for the display, in its own hue.
- **Sandbox:** `+sandbox.hour=18.5` and `+sandbox.dull=1` show any demo in a world at another time of day or under clouds.
- **Sandbox:** the Gallery shows its models in any art style: key **6**, the switch in the view, or `+sandbox.galleryStyle=Anime` or `PixelArt`. Beasts and creatures have their usual colors there, as games give them (`+sandbox.galleryCoat=76543f` for another).
- **Asset pack Models:** crow, eagle, two-headed eagle, owl, vulture, phoenix, whale, ray and flying head are new: sculpted after sheets of six views and with the sheets' own colors (`Blender/CreatureShape.py`; `BEASTS.md`, "Creatures from a sculpture"). Birds stand with folded wings and fly with spread ones (`Blender/BirdWing.py`). The swarm of crows is made of the new crow. `Creatures/GhostWhale` is new: the skeleton that was one version of the whale is a kind of its own. So is `Beasts/Zmey`, a dragon with three heads, for beasts of its kind with two or three.
- **Characters:** a model can have bones of its own size also where it is no beast: `CreatureLook::places` says where its joints lie. `CreatureLook::tucks`: a bird's folded wings are a shape of their own, on two joints more (`CreatureRig::Wing::tucked`), which gives way to the spread ones in the air.
- **Asset pack Models:** animals can be made after a picture of them (a sheet of six views): `Blender/BeastRef.py` cuts the sheet, compares outlines with the model in numbers and pictures, and lays the sheet's colors onto the model as the kind's own material `Beasts_<Kind>`, which all versions of the kind share and the game still tints. `Blender/BEASTS.md` says how.
- **Asset pack Medieval:** `knightLook`: the knights of `makeKnight` in the words of a `FolkLook`, for the `Wardrobe` of the Models pack.
- **Asset pack Seafaring:** `sailorLook` and `addSailorGear`: captain, officer and deckhand in the words of a `FolkLook`, and their tricorn, cutlass, patch and pistol for a kit that the `Wardrobe` dresses.
- **Sandbox:** `WorldDemo::wardrobe()` and `models()`: every demo with a world can dress people and place models of the Models pack; smoke runs wait until they have arrived.
- **Asset pack Places:** `Backdrop`: the far country around a place under the sky. Beyond the level ground of a town the land rolls on, rises into hills with woods and into mountains at the horizon, or falls to a beach and the sea, as a `BackdropPlan` says the country is in eight directions nearby, farther away and at the horizon. It has no bodies and is three things to draw: the ground (the materials of open country, with a hole where the place is), all its trees in one mesh from the pictures of the distant trees, and the sea. The same plan gives the same country; `snow` turns it white. `Tools/FarTrees.cjs` writes what it knows of the trees.
- **Asset pack Places:** `PlacePlan::beyond`: how far the ground around a place under the sky goes on (400 m), for where a `Backdrop` takes over.
- **Asset pack Places:** `Land::coming` and `Cover::growing` say how much of the country that is seen is still on its way (chunks of ground, blocks of trees, patches of plants), for a curtain that goes when there is something to see.
- **Asset pack Models:** `ModelLibrary::painting`: how many materials still wait for their pictures.
- **Asset pack Places:** `Land::stand` says what stands on a tile and how (where, turned which way, how far its model reaches), `Land::foundation` how deep the wall under it goes, `Land::door` where "go in" is to be offered (before the gate of a town or a dungeon, in the middle of everything else), and `Land::flow` how far the next river is from a point and how high its water stands there.
- **Asset pack Models:** `Landmarks/City` and `Landmarks/Dungeon` have shapes to bump into (`_solid`): a town is a block with its gateway open as deep as one sees into it, a dungeon's hill is made of hulls around the mouth of its cave, which stays open, with its steps, jambs, columns and the rocks before it (`Blender/Landmarks.py`).
- **Render:** auto exposure can be held between two exposures (`RenderSettings::exposureLowest` and `exposureHighest`, EV100), has a time for a brighter and one for a darker picture (`exposureBrighter`, `exposureDarker`), and can let a part of the picture that is far brighter than the rest count for more than its share (`exposureHighlights`, 0 unless a game sets it): the day seen through a door makes a room darker before anybody steps out.
- **Render:** `Renderer::exposure` says what auto exposure made of a view a few frames ago: the multiplier, the exposure as EV100, the average luminance, how far the bright part stands out, and how many stops the picture is too bright or too dark. For tests and tuning.
- **Characters:** `Leader::mostTurn`: no frame turns the view by more than this (1.5 radians), whatever a device reports and however long the frame took.
- **Asset pack Models:** `Wish::ceiling`: how far over its foot a thing has a ceiling or a roof. Under one a fire burns small, with sparks that stay in the fireplace, and smoke is a wisp that is gone well below the ceiling or is not there at all (`smokeUnder`). `ModelLibrary::lit` counts plumes, wisps and fires of both kinds.
- **Asset pack Places:** a hearth in a house of cells has a chimney on the roof over it (`Buildings/Chimney`), where its smoke comes out.
- **Asset pack Basics:** `makeSpill`: the water that a barrel held, when it breaks.
- **Asset pack Models:** chests open. `ModelLibrary::open` lifts the lid of a breakable whose model has a node `lid`, in half a second or at once; `opened` and `lifted` say how far it is. What lay in it (a node `loot`) is gone, and it breaks as before, open or shut: an open one is a second `BreakableModel` with the lid up.
- **Asset pack Medieval:** `MedievalKit::open` opens a chest, with the click of its latch and the creak of its hinges.
- **Asset pack Places:** the cell `open_chest`: a chest with its lid up. `Place::change` from `chest` to it lifts the lid of the chest that stands there, and leaves everything else as it is. Chests stand a hand further from the wall, so that the lid has room.
- **Asset pack Places:** `Place::groundOn`: what the ground of a cell looks like, also beyond the plan.
- **Characters:** people swim as people do. With recorded motion (`PersonKit::motions`) a `Person` who goes somewhere in deep water lies flat along the way with strokes, the legs in line with the body and beating in turn, as quick as they are fast; whoever stays treads water upright. `Walker::Settings::swim` and `afloat`, `Person::swims()`. A `Fighter` who swims has put away what they held.
- **Characters:** `Fighter::work`: work that the whole body does as it was recorded, turned to what is worked on, with any tool in the hand and a `grip` for how it lies there: felling, digging, picking something up. It ends by itself, and at once when they go, strike or are hurt. `Walker::end` lets a motion that goes round fade out.
- **Characters:** `Fray::roomNear` and `roomAt`: a free place near somebody for companions who are only there while there is a fight: on the ground, not in a wall or behind one, not on anybody, not beside an enemy, and behind the camera where there is room.
- **Asset pack Seafaring:** `Voyage::relieve`: another one takes the place of a hand, and the helm if they had it.
- **Sandbox:** the demo **Gallery** shows the models of the asset packs one at a time: choose a pack and a group, go through its models and their versions with the arrows or by typing a name, and turn the camera around the one in the view with the mouse, also over the top and under the bottom. It frames each from its size, a ring as well as a castle, and tells name, version, size in meters and triangles; a grid, a figure of 1.8 m, a turntable and a plain background can be switched. Models shows every kind from its files, buildings also with their rooms or as the simpler shape for the distance; Medieval, Seafaring and Nature show what their code builds. `+sandbox.galleryShow=Trees/Oak` and others choose what a picture shows (README). A demo that takes letters (`Demo::takesLetters`) leaves **P** to it, and the profiler to **Ctrl+P**.
- **Asset pack Models:** `node check.cjs` now also finds textures that are smeared into stripes or squeezed thin, in any finished model, without anybody looking at a picture. `Blender/stripes.cjs` does it and says what it can see; `node stripes.cjs --test` tries it on tubes that are right and wrong.
- **Asset pack Models:** `node holes.cjs` walks around finished buildings as somebody on the street does, with the eyes 1.7 m over the ground, and finds what is open: a floor that juts out without its underside, a slit between two floors, a wall or roof seen from behind, something of the rooms that looks through a wall. It says at its top what it cannot see (anything under about 4 cm, or seen only from above).
- **Asset pack Places:** the cells `lever` and `pulled_lever`. A lever beside a wall is mounted on it at the height of a hand and looks into the room; in the open it stands on the floor on its foot, and people walk past it. `Place::change` from one to the other moves its handle to the other side in a third of a second, where it stays; `Place::pulled` says how far it is over and `leverOn` gives the lever of a cell.
- **Asset pack Models:** `Works/Lever` (stands on the floor) and `Works/WallLever` (on a wall), three versions each, with the node `handle` that turns around x (`Blender/WorksMachines.py`).
- **Asset pack Places:** `Place::houseAt` says which house of cells a room belongs to (rooms that share a wall or a door are one house), `openings` lists the windows and doors as they were made, `roofEdge` how thick the edge of a roof is, and `PlaceKit::roofing` what a roof is covered with, how thick that lies and how steep.
- **Asset pack Places:** heights. `PlacePlan::heights` gives every cell a level, and `Relief` makes ground of it: slopes that can be walked, stone walls and rock banks where it is too steep (`crags`), and the cells for stairs, which turn to the ledge by themselves, take exactly its height and join into one broad flight side by side. Houses level their lot. Feet, sight, ways, marks, plants, water and roofs follow. `Place::raise` changes a level. Without heights a place is flat, as before.
- **Asset pack Places:** `PlacePlan::under` and `Place::change(x, y, cell, under)`: the floor under a thing that stands on a cell. Without it a thing in a room stands on that room's floor.
- **Asset pack Places:** new cells: `mist` (ground nobody has explored: thick fog with dark trees of that country, nobody can go in or look through), `meadow`, `shrubs`, `cactus`, `reeds`, `drift`, `tar_pool`, `notice_board` and `stone_watchtower`.
- **Asset pack Places:** `Pond`: water of single cells in open ground is a pond with soft banks, and neighbors are one.
- **Asset pack Places:** `Place::lookedAt` and `Gaze` say which cell a view rests on, without flicker at borders.
- **Asset pack Places:** `Guide` leads the way: lights along the ground around walls and a light over the end (`Place::course`), or a pillar of light in open country. **Runtime:** `Overlay::drawEdgeMark` points to what is out of the picture, within a free part of it.
- **Asset pack Places:** `Daylight` and `DayClock`: the hour glides to a new one and only runs forward; sun and moon rise and set, and shadows never jump. **Render:** `Scene::skyLights`: a sun below the horizon still lights the sky.
- **Characters:** in a `Fray` somebody can hunt from anywhere in a place, around walls and up stairs, and somebody can hold a post, or walk to a place and work there. `Leader` can have company beside it.
- **Asset pack Basics:** `makeFogBank`.
- **Asset pack Models:** `Works/StoneWatchtower`, three versions.
- **Render:** `ParticleEmitterDesc::nearFade`: particles fade out right before the eye, so that no snowflake fills the picture.
- **Characters:** `Walker::settings.arms`: people who walk and run hold their arms a little off the body, more than was recorded.
- **Input:** `Action::waitForRelease`: an action stays idle until what is held now was let go, so that the click that captures the mouse is not also a blow.

### Changed
- **Places:** under clouds the sun hardly throws shadows, and light comes from the whole sky: streets in the rain no longer burn out. The haze of a night is dark and blue.
- **Models:** fires and lamps under the open sky shine much stronger, so that they light the people around them beside the bright moon of a game. Indoors nothing changes.
- **Render:** in the style Anime the shade on snow and other pale things is blue.
- **Render:** in the style Anime a lamp or a torch right beside a figure lights it no more than from a good meter away, so that pale hair keeps its shape.
- **Characters:** `CreatureLook::Proportions` also says how high the saddle lies (`seat`) and where the tail begins (`dock`).
- **Asset pack Models:** crocodile, lizard, dragon (four versions), drake, hydra, ape, tortoise, toad and seal are new, sculpted after their sheets, three versions each that differ in build (`Blender/AnimalsScaled.py`, `AnimalsWings.py`). They have the sheets' own scales and skin, bones of their own size, mouths that open (the tortoise's beak stays shut), and wings that fold without tears. The tortoise's shell has real scutes, moss grows only on those with `growth`, and an ape has a snake for a tail only if its look says so.
- **Asset pack Models:** boar, cow, bull, pig, sheep, goat, elephant, rhino and mammoth are new, sculpted after their sheets, three versions each that differ in build (`Blender/AnimalsHerd.py`). They have cloven hooves or toes with nails, mouths that open, and bones of their own size. Horns, tusks and the boar's bristles stay parts that the game colors or hides. Their sculptures are kept in `Blender/Shapes/<kind>.cjs`, so that they can be made again. A bull shows its mane only when its look has a light color (`CreatureLook::light`), as the bonnacon and the khalkotauros have.
- **Sandbox:** Bestiary: `sandbox.bestiaryModel` puts any animal of the Models pack into the place of the beasts, such as `Cow`, to see it walk and fight; `sandbox.bestiaryWords` gives them a look of its own (JSON), for animals with several heads or tails.
- **Asset pack Models:** wolf, dog, fox, hell hound, rat, hare, jackalope, porcupine, Cerberus and the nine-tailed fox are new, sculpted after their sheets, with the sheets' own fur, mouths that open, bones of their own size and three or four builds each (`Blender/AnimalsDogs.py`). White chests, bellies and tail tips take the light color of a look.
- **Asset pack Models:** the `Wardrobe` no longer gives the hell hound, which has horns and a collar now, to common dogs; a beast with a crest (`CreatureLook::spines`) wears it without them. Coats that are meant to be black come out nearly black, no longer grey.
- **Characters:** beasts can have bones of their own size (`CreatureLook::proportions`) instead of those that go with their head. The models of the pack Models bring them along.
- **Asset pack Models:** angler, catfish, crab, cockatrice and the spirit of cloth are new, after their sheets, three versions each that differ in build (`Blender/Creatures_angler.py`, `_catfish.py`, `_crab.py`, `_cockatrice.py`, `_cloth.py`). The first four have a picture of their own for all versions, laid on from the sheet's views (`Creatures_<Kind>`, 200 to 290 KB each) and still tinted by the game; the cloth is the library's. The crab has four pairs of legs (the last goes with the third) and claws that open and snap when its arms swing; the cockatrice's wings fold along its flanks. `Blender/Creatures_ref.py` has the tools.
- **Sandbox:** Bestiary also shows a catfish, an angler and a cockatrice on its page of odd ones.
- **Asset pack Models:** horse (five versions), pony, mule, stag, peryton and centaur (three each) are new, sculpted after their sheets (`Blender/AnimalsHorses.py`, `AnimalsDeer.py`, `AnimalsCentaur.py`). The horse has a longer, broader head with cheeks, a leaner body, real knees and hocks, and loose hair for its mane and tail; everything in `Mounts/` is fitted to it again. An old stag has a mane, a young one small antlers. A centaur is a man of the pack from the waist up, with his face, hair, hands and clothes.
- **Asset pack Models:** lion, cat, lynx, sabre-toothed cat, griffin, manticore, sphinx, lamassu and chimera are new, sculpted after their sheets, three versions each that differ in build and color (`Blender/AnimalsCats.py`). They have the sheets' own fur, bones of their own size, and mouths that open. The chimera is a lion with a goat's head beside its own and a snake for a tail; sphinx and lamassu have faces of the game's people under a headdress and a crown.
- **Asset pack Models:** the bear is new, after its sheet. It is as high and short as a bear (its bones changed: `Breeder::beast` and `BREEDS`, no longer `squat`), has a real face, paws and a mouth that opens, and three builds (brown, black, white bear). Its shape was sculpted after the sheet and is kept in `Blender/Shapes`; `BeastShape.py` makes game animals of such shapes, and its coat is the picture `Beasts_Bear`.
- **Sandbox:** the demos use the models of the Models pack. People in Duel, Dungeon, Party, Halls, Town, Land, Broadside, Capes, Character, Ragdoll, Animation, Navigation, Skyward and Bestiary are dressed by the `Wardrobe` and move as they were recorded; wolves, spiders, dragons and horses are its models. Party is fought in a camp in a clearing, Town has a house that was built as a whole, Land has wildlife, Broadside sails ships that are put together from the pack's parts past an island with its trees, Ranger shoots in a forest of its trees, rocks and logs, and Terrain plants them. Bestiary shows the models, or the bodies that the engine grows (`sandbox.bestiaryGrown`). Demos start as fast as before or faster, and none waits for files.
- **Asset pack Places:** `Land::before` gives free ground: not in a river, not in the sea and not where something else stands, beside or behind the thing if there is none before it. Whoever stands there looks at it. What shares its tile with a river stands on the bank beside it, and the river turns away from it.
- **Render:** auto exposure follows the picture as an eye does. It works in stops, goes to a brighter picture in about 0.3 seconds and to a darker one in about 2.5, and faster while it is more than a stop off. Before, it moved the multiplier evenly at one speed: out of a dark room the day stayed white for seconds, and into the room the picture was right almost at once.
- **Platform:** on the Web a held mouse reports the counts of the device (`unadjustedMovement`) where the browser can: the same as on a desktop, without the system's acceleration. Nothing is reported while the browser has not given the mouse yet, and not the first movement after it has.
- **Asset pack Places:** the ceiling of a house of cells is solid, and reaches from wall to wall: nobody jumps through it, and a camera that follows somebody in the room (`Engine::cameraBlocked`, `Leader`) stays below its beams and comes nearer to them instead of rising into the roof.
- **Characters:** nobody swims as fast as they run: a `Person` in deep water goes at `swimShare` (0.45) of the speed that is wanted.
- **Asset pack Places:** the roof of a house of cells has the thickness of its covering: thatch lies thick and steep, shingles, slate and tiles thin. Its edge is closed all around: the cut side of the covering, which reaches out over a board along the eaves, and boards below. A house has one roof over all its rooms, which rises evenly from the eaves and lies on the outer edge of the walls; over a room of one cell it comes to a point instead of a flat top, and courses of tiles run across every slope.
- **Asset pack Places:** all windows of a house of cells are of one make and one color, which fits its walls: timber or painted ones in timber, three kinds in stone, bars where a door of iron or a portcullis shuts the house, none in glass. So are its doors and their frames. Another house has another make, and the same plan always gives the same. A wall that stands alone and a wall between two rooms have no windows; under the earth all doors of a place are of one make.
- **Asset pack Places:** a dirt floor counts as a floor for the roof of a house of cells.
- **Asset pack Places:** things that people moved or smashed stay as they are when a cell nearby changes. All things of a section were made anew.

### Fixed
- **Places:** a locked door whose part of the place was made anew left its bar behind: once unlocked it opened, and nobody could walk through.
- **Places:** `Place::clear()` takes back the meshes of panes and bars that go with their door. About 70 were left behind each time.
- **ECS:** `setParent(world, child, {})` did nothing. It frees the child now. Whoever got off a horse stayed its child, and was drawn somewhere else as soon as they were put on a ship.
- **Asset pack Models:** the eyes of 79 heads of people and of the centaurs were inside out, so that one looked into empty sockets; now people have eyes. The long ears (elves, goblins) had holes and a ragged rim.
- **Characters:** the legs of riders hang beside their animal. In a fight they stood straight down, inside the horse.
- **Asset pack Places:** nothing that stands on a tile of `Land` floats. A town on a slope hung in the air on one side, because only a small round of ground in the middle of its tile was level. The ground is now level under the whole model and 2.5 m around it, and runs out into the country over a distance that grows with its size, also across tiles and chunks. Where the ground still falls away under it (the bank of a river, the sea), a wall goes down to it.
- **Asset pack Places:** a river of `Land` is one surface. It was drawn as a flat ribbon for each direction of each tile, which lay over each other at different heights where it turned, cut into one bank and hovered over the other. Its water is now one sheet with the heights of `Land::flow`, and the bed, the banks and a dike on the lower side are cut to those: no water stands above a bank. It winds, lies still in its bends and where rivers meet, falls in between, and goes down under the sea at its mouth.
- **Asset pack Places:** nobody walks through a town or a dungeon of `Land`. They had one box in their middle, so that people and the camera stood inside the rock beside a cave's mouth.
- **Platform:** one report of a held mouse that is hundreds of counts large in the middle of a slow movement no longer goes on to the game (`MouseRawMotion`), nor does the one report that holds all the movement of a time in which the program hung. Browsers that put the hidden pointer back to the middle of the window sent such jumps, and a camera turned by a quarter turn. A hand that really is that fast speeds up over several reports, and loses nothing.
- **Characters:** `Leader::lead` keeps the view when the one who was led is gone, made anew perhaps: it turned behind the new one. Only the first after `create` or `leave` is looked at from behind.
- **Asset pack Models:** the smoke and the sparks of a hearth rose through the floors above it, and through ceilings and roofs. In the rooms of a building, and wherever `Wish::ceiling` says that something is overhead (`Place` says so under the earth and under the roofs of houses of cells), nothing rises that far any more: the smoke of a hearth comes out of the chimney on the roof.
- **Asset pack Models:** a barrel of water that was smashed left its water standing as a lump of the barrel's shape, and a barrel or crate with straw its straw. What fills a breakable (a node `liquid…`, `water…`, `straw…`, `hay…`, or one all of the material `Water`) is no piece any more: it is gone when the first piece comes off, the water with a splash and the straw in a puff of chaff, and the apples, cabbages and jars that lay on it fall.
- **Asset pack Places:** a town under the sky had a rim of nothing where its plan has `void` cells, as maps have them beyond their gates: one looked through the ground at the sky. The land around (`PlacePlan::around`) goes on there now, with its shore if it is water, and stone walls show the face that looks out on it. Trees and hedges that stand in nothing but sand stand on sand.
- **Characters:** a `Leader`'s camera that is shaken or pushed by a blow stays out of the wall or the ceiling it stands at.
- **Asset pack Models:** buildings are whole from the street. A room took away 0.3 m of the outside under its floor, and with it the underside of every upper floor, bay or room that juts out and the top of the wall below: one looked up into the room on the side of the crooked tower house, into the bay of the tavern and under the timber top of the square tower, and through a slit all along the timber house with its gable to the street. Now a room opens the outside only from its own floor up (`UNDER` in `RoomKit.py`). Besides: roofs of towers have their underside and the edge of their eaves in the outside (`cone` in `Climb.py`), the cap of the stone mill is closed below, the windows of the crooked tower's round room have boards between glass and wall, the bud temple has its ceiling under the shell, the open hall of the smithy sees its gable from inside, a flue no longer looks out of the turf roof beside its chimney, the beam heads under upper floors begin at the wall below, and the walls of the ruined hall (`Ruin_2`) no longer show their insides.
- **Characters:** the legs of a `Fighter` who swam hung straight down, and the arms kept their guard: the fighter put its own legs and arms over the swimming.
- **Asset pack Models:** the bark of trees had a strip of thin stripes up each side of the trunk, and so had logs, stumps, roots, limbs, palms, the stems of mushrooms, ropes of garlands and the bodies of small birds, frogs and fish. The mirrored texture around a branch turned back in the middle of a face, which gave both edges of that face the same place in the picture. It now turns at points (`mirrored()` in `PlantKit.py`). All of `Trees`, `Plants` and `Wildlife` are made again: their shapes are the same, only texture coordinates changed. Also right now: one piece in two of hedges, berries, moss on fallen wood, broken ends of trunks, the underside of mushroom caps, and the soil of potted plants, which lost some slivers in its middle.
- **Asset pack Medieval:** the test `MedievalKit.FireGoesAlong` is skipped where the models of the pack Models are not at hand, as on a test page for the Web, where it failed.
- **Asset pack Places:** a `winch` was put on the floor with nothing to hold it and fell over. It hangs on the wall behind it at the height of a hand, or on a post where there is no wall.
- **Asset pack Places:** a `wall_torch` cell was a wall without a torch. It has one now, a head high on its face, with its fire and a light that casts no shadows: in the room where the wall belongs to a house, else on the first side where the wall is free.
- **Asset pack Places:** `Land::put` on a tile whose country is already there also clears the trees that reach onto it from the blocks beside it.
- **Characters:** `Fighter::work` also ends when whoever works sits down, mounts or lies down.
- **Asset pack Places:** a house of cells whose outer wall is opened stays the house it was. It lost its roof and all its windows as soon as one cell of its wall was broken through or taken down. A gap of one or two cells now counts as part of the wall, which goes on above it as over a door. Houses with a doorway without a door have a roof and windows too.
- **Asset pack Models:** `Blender/Shapes/hydra.cjs` makes the sculptures of the hydra and the zmey again: the state of it that had made their necks was lost.
- **Physics:** two bodies that touch at more than four points kept the four farthest out, even if those hung a little in the air, and dropped the ones that touched. A table with feet that are not quite even rocked at every step, crept over the floor and never came to rest. Points that touch count first now.
- **Asset pack Places:** `Place::change` builds and takes away roofs. A house got its roof only when the whole place was built again.
- **Asset pack Places:** the arch of a way out stands across the way also in a corner, and walls that meet only at a corner are joined: a rounded town wall has no gaps.
- **Asset pack Places:** boulders, mushrooms and the like stand on the ground around them, not on green squares in snow or sand, and things beside thick walls no longer stand inside them. Plants keep off laid floors.
- **Asset pack Models:** no more glowing strips in arches and stairs, and none around closed doors. Towns seen from the road have an open gate with wooden leaves and windows of glass. Thin poles are wood and not bark. Frost makes firs white, not lilac, also far away.
- **Characters:** the fallen lie on the ground. They lay half a meter above it.
- **Asset pack Places:** what stands beside a flight of stairs no longer stands on its boards, and an arch reaches into the walls beside it, without a slit.
- **Asset pack Places:** the floor under a thin wall is that of the cell right beside it (`Place::groundUnder`), not that of the cell across the corner.

## 2026-12-24: Parties, beasts, mounts and places without an end

### Added
- **Asset pack Basics:** `SpellShow` and `makeSpell…` (`Spells.h`): magic to look at. A game names one of 15 kinds and a color: fire, frost, lightning, arcane, force, acid, poison, radiant, shadow, earth, wind, water, heal, ward, boon. Each has what gathers at the hand, what flies with a light of its own, what happens where it lands, what comes over somebody, a wave along the ground and a breath ahead. Lightning is a jagged beam that flickers and forks, and comes from the sky if it covers ground. It adapts to daylight and to the dark.
- **Characters:** fights flow. A blow or a dodge that a `Fighter` is asked for a moment too early is done as soon as it can be; the step into a blow is as long as it takes to reach whoever it is meant for, and turns toward them; the guard, raised while the arm still goes back, takes the blow back. With recorded motion the legs and hips step into a blow (`Walker::hold`).
- **Characters:** blows carry weight. A blade that bites holds both for a moment (`Fighter::stop`), a heavy blow drives them back on their heels (`Fighter::reels`), a parry throws the blade aside with the shield, and the camera of a `Leader` goes along with a blow that lands (`Leader::kick`, `Fray::landed`).
- **Characters:** those who fight by themselves in a `Fray` strike one after the other and not all at once (`Fray::between`), make as if to strike, step back out of reach after their blows, and beat down a guard that stays up.
- **Characters:** `FolkLook` and `makeFolk`: people of many kinds, from halflings and elves to orcs, skeletons and folk with the head of a bull, in whatever they wear. The same words make the same body.
- **Characters:** `CreatureLook`, `makeCreature` and `Creature`: wolves, spiders, dragons, serpents with many heads, swarms and angry trees, which walk, slither and fly by themselves.
- **Characters:** `Sculptor`: bodies of round shapes that melt into each other, tied to a skeleton.
- **Characters:** `Mount`: any creature carries anybody who fits. The rider steers it, and it gallops and jumps.
- **Characters:** `Fray`: many against many, on any number of sides. Those whom no player leads follow, choose somebody, take turns, block, dodge, shoot and cast. The game's `FrayRules` say what a blow is worth.
- **Characters:** `Leader`: the one whom the player leads, over the shoulder, on foot and in the saddle. The player can become any other one of the party at any time.
- **Characters:** `Fighter` fights with any weapon (`Arms`), and can sprint, crouch, jump, cast, fall and get up again. `Person` comes in any size, sits and lies.
- **Asset pack Places:** a new one. `Place` builds dungeons and towns from a plan of cells: corridors for three side by side, doors for two, roofs that go when you are below, water, traps, and things that break. `Land` is open country without an end, made around whoever travels. `weatherOf` makes rain and snow.
- **Asset pack Medieval:** `Armory`: 14 kinds of weapons, and shields, books and torches for the other hand.
- **Characters:** `MotionSet` and `Walker`: people move as people do. Walks and runs that were recorded from people are mixed by speed and direction, at the pace at which feet do not slide; a foot that stands stays where it stands, on stairs too, and steps after the body when it turns; going at an angle turns the legs into the way and leaves the chest. A `Person` whose kit has `motions` walks like this, and the computed `Gait` stays for those without. A `Fighter` rolls when it dodges, reels as it was recorded when it is hit, and lets its arms swing when nobody is there to fight.
- **Asset pack Models:** `Motions/Human.motions`, 97 clips for people, and in `Motions` the tools that make it from motion that is free to use: a reader for glTF and BVH, retargeting onto the engine's skeleton with the legs solved again, and the cutting of clean strides out of recordings. `Wardrobe` gives them to everybody it dresses.
- **Asset pack Models:** motion from a video. `node video.cjs <video> <name>` in `Motions` turns a video of one person, filmed with a phone, into a clip for the engine's people: the body is found in every frame by a pose finder that runs on this computer, the points are put into the room, calmed and scaled, the floor and the feet that stand are found, and the turn of every joint is built. It says what looked unreliable, and `videocheck.cjs` measures how well it does with motion that is known. `video.md` says how to film, and how good the result is.
- **Runtime:** `GameDesc::filmFrom` and `step`: every frame from a given one on is saved as a picture, and every frame is the same length of time for the game, so that a film of a scene has an even pace.
- **Asset pack Models:** a new one, with about 540 kinds of things in several versions, 1,780 models in all, made in Blender by scripts that come along. `ModelLibrary` places them by chance and loads them in the background, `Houses` opens buildings with every floor, loft and tower room to walk into, and `Wardrobe` dresses people and shapes animals and monsters by their `FolkLook` and `CreatureLook`.
- **Asset packs:** Medieval, Places and Seafaring show the models of the pack Models if a game has it.
- **Asset pack Seafaring:** a ship to walk into: a captain's cabin behind a door that opens (`Ship::Orders::door`), and a stair down to a lower deck, both high enough for everybody. `ShipKit::make` takes a library of models: then it is one of three furnished ships, with two more figureheads. `Voyage` knows who is below, and calls hands who were left there back to their posts.
- **Asset pack Places:** towns can have whole houses to go into, and towns by the sea a pier with boats, a crane and a lighthouse. In open country there are mills, towers and wrecks.
- **Asset, Cook:** `encodeJpeg`. Pictures for the Web can be limited in size (`--max-texture`, `NT_WEB_TEXTURE_SIZE`), and parts of packages can be smaller than a megabyte.
- **Geometry:** `ModelFileSettings::small`: models for downloads, which take a quarter less.
- **Render:** `AdaptiveScale` finds the `renderScale` that a computer can keep up with. `MeshPool::used` says how full it is.
- **Build:** packs can have files (`nt_add_pack(... ASSETS)`), which are cooked for each game that uses them.
- **Web:** the loader's option `files` says where packages are, if not beside the page.
- **Asset pack Seafaring:** `Voyage`: a party on a ship. One of them steers or walks about, and whoever falls overboard swims back and climbs aboard.
- **Platform:** `tellHost` and `nextHostMessage`: texts between a program and the page around it, or the program that embeds it. The loader of the Web has `post`, `onMessage` and `args` for it.
- **Render:** the colors of vertices multiply those of the material, for soft shadows in corners and coats with patterns. `MaterialDesc::leaf` lights both sides of leaves and hair alike.
- **Render:** `AtmosphereDesc::groundVisible`: off, haze takes the place of the planet's bare ground below the horizon, for games whose land ends before the eye does.
- **Math, Physics, Render, Runtime:** `DrySpace`: the inside of a hull. With `SailingVessel::dry` no water is seen in a ship's cabins and holds, nobody swims in there until it comes in, and the camera stays inside with whoever it follows.
- **Characters, Runtime:** `Ladder`: whoever walks against it climbs it hand over hand, and steps back onto it from above.
- **Runtime:** `Engine::unseenLayers`: bodies that keep others out, but that cameras and arrows pass. `Engine::cameraBlocked` can ignore several entities.
- **Runtime:** `GameDesc::picture`, together with `frames`, saves the last frame of a game as a PNG.
- **Tools:** `NtModel --folk` and `--creature` write the grown body of a `FolkLook` or `CreatureLook` with its skeleton to a file, to model better ones around the same bones.
- **Sandbox:** the demos Party, Halls, Town, Land and Bestiary.

- **Render:** `ParticleEmitterDesc::stretch`: particles of the GPU drawn out along their flight, for rain and sparks.
- **Asset pack Places:** snow that settles: `Land::snow` turns the country white chunk by chunk, but for deserts, and `PlaceKit::frost` the trees, hedges and stones. `Place::mark` draws frames that shine on the ground, to show where something would go. Rocks outdoors are boulders.
- **Asset pack Places:** marks on the ground can show what is planned there (`Place::Mark::cell`): a thing stands there, a little smaller, hovering and without a body, and a wall or a door is its outline in the color of the frame. `Place::Mark::done` puts a bar over a cell that says how far the work on it is.
- **Asset pack Places:** what is taken off a cell with `Place::change` does not vanish: a tree leans over and comes down, anything else sinks into the ground, with chips and dust.
- **Asset pack Places:** `Cover`: what grows between the trees. Turf, drifts of flowers, ferns, reeds on banks, young trees, fallen wood and stones stand around whoever travels, each kind where it likes it, thin beside roads and under snow. They are no entities and nobody bumps into them. `Land` has one; `Land::site` says what the ground is like at a point.
- **Asset pack Places:** `Wildlife`: animals that only live there. Small birds and rooks sit on the ground and fly off when somebody comes near, gulls and hawks circle, butterflies by day and fireflies at night, frogs leap into the water, fish jump, and deer, hares, foxes and goats graze and run. Each kind comes by country, hour and weather, and nobody can strike them.
- **Asset pack Models:** `Plants/Meadow`, `WildFlowers`, `Sapling`, `YoungPine` and `DeadWood`, of 100 to 550 triangles for covering ground, and the group `Wildlife` with `Songbird`, `Rook`, `Gull`, `Raptor`, `Butterfly`, `Firefly`, `Frog` and `Minnow`: 43 models, made by `Wild.py` and `Wildlife.py`.
- **Render:** `ShadowVolume` and `RenderSettings::shadowVolumes`: a cascade of the sun leaves out whoever cannot throw a shadow into the part of the picture it serves. In a forest, the shadow maps take half the time; the picture is the same.
- **Render:** `RenderSettings::drawBounds`: where the GPU cannot count the draws that culling leaves (WebGPU), the CPU says how many there can be at most, and the rest is not recorded: a fifth to a tenth as many draws in a browser. `RenderStats::draws` and `drawsSaved` count them, and `gpuDrawCounts` draws this way anywhere, for tests.
- **Render, Runtime:** `GpuProfiler::passes` gives each pass of the frame graph a zone (`FrameGraph::profiler`). `GameDesc::timings` writes what a frame takes to the log: the whole, the passes on the GPU, the zones on the CPU; `GameDesc::without` leaves out one of the savings above for comparison. `GameDesc::integratedGpu` runs a game on the small graphics chip of a computer that has two.
- **Asset pack Models:** helmets of six kinds in 23 versions, made by `Blender/People_Helmets.py`: light caps over padding (`SkullCap`), open helmets with a bar over the nose (`Helmet`), helmets closed at the cheeks (`Sallet`), those of leaders with a crest, horns, wings or a horse's tail (`CrestedHelm`), kettle hats and great helms. They have bands, rivets, ridges, cheek plates, mail, padding and straps. For the word `helmet` the `Wardrobe` chooses among the first four: by chance, by what somebody wears and by their face.

### Changed
- **Render:** what an effect emits while it moves is born along the way it came, not in a clump for each frame: tails behind what flies are whole.
- **Characters:** every kind of `Creature` attacks in the manner of its body, with a wind-up that can be read, a fast blow that goes on through, and a recovery: a wolf crouches, springs and snaps, a bear rears and swipes, a horse rears and strikes out with its hooves, a boar lowers its head and tosses it, a spider rears and stabs with its front legs, a scorpion's tail comes over, pincers open and snap, a mantis shoots out its folded arms, a serpent coils and cracks like a whip, a worm towers and falls, a kraken brings one arm down or sweeps one around, a bird dives claws first or pecks, a tree swings its limbs, a spirit draws together and darts, a swarm pours forward and scatters. Large bodies are slower than small ones. A lunge stops at whatever the creature is after. `Creature::striker` says where the part is that strikes.
- **Sandbox:** in the Bestiary those who fight strike together, rest, and go back to their places.
- **Characters:** a `Fighter` who is thrown off balance stays on their feet: the recorded motion for it ended on the ground. A blow shakes the torso over a recorded flinch too.
- **Asset pack Places:** the trees of `Land` stand in groves with open ground between them, those of a kind together, and none above 38 m.
- **Sandbox:** the start screen is a list of names on the left and a larger panel on the right that says what the chosen demo is, with a Start button. A click chooses, Start, Enter or a double click start. Every demo has a few sentences on what there is to see and to try (`DemoInfo::details`).
- **Cook:** pictures for the Web that are larger than `--max-texture` are made smaller. Before, the option did nothing for them.
- **Render:** the message of a full mesh pool says what has run out.
- **Build:** Shipping programs no longer contain paths of the computer that built them.
- **Render:** holes in materials (leaves, fences) cost less: such a pixel looks up nothing but the hole, and is not lit where a browser works it out to the end; shadow maps look up a picture only where it can have holes. A fifth less time for the depth and color passes of a forest.
- **Render:** the exposure of a large picture is measured from every sixteenth pixel, other ones in each frame: a tenth of the time, the same result.

### Fixed
- **Asset pack Places:** roofs of houses that are built of cells sit on their walls with eaves, have an underside and hips at their corners, and a ceiling of boards and beams below. They stay when somebody is inside; `Place::roofed` says who is under one.
- **Asset pack Places:** hedges and fences reach from cell to cell, around corners too, and one line of them has one look. Rubble lies in heaps of its own. Shelves and chests at a wall look into the room. Nobody sees the sky above a door.
- **Asset pack Places:** `Land::before` says where to put somebody who comes out of a camp, a town or a ruin on the land, so that nobody is set down inside it.
- **Characters:** an owl's head is for birds. A beast that asks for one gets an eagle's.
- **Asset pack Places:** `Place::floorAt` says how high the steps of a stair are, so that whoever arrives there can be set down on them instead of in them.
- **Characters:** a blow at a thing within reach hits it, also when the blade or the head of a hammer passes over it.
- **Characters:** a `CreatureLook` that is only a head (`"plan":"spook","form":"head"`) no longer stops the program. A layer of the `Sculptor` with nothing in it is left out.
- **Web:** the cursor shows again after Esc ends Pointer Lock, and while the browser has not granted it.
- **Asset pack Models:** helmets sit close to the head, and nothing pokes through them any more: no hair or ears under plate, hair lies down under a kettle hat, and heads with a muzzle, a sack or wrappings get none.

## 2026-12-23: Fire that looks like fire

### Added
- **Render:** `EffectDraw::Flames`: tongues of fire made by a shader, with bright folds, dark gaps and tips that curl. They always point up, lean back when they are carried, and cover part of what is behind them, so that they also show by day. `flameWidth` and `flameWildness` take them from a candle to a bonfire, and other colors make other fires.
- **Editor:** flames in the effect editor. A new effect begins with them.
- **Asset pack Basics:** `addCoals`, `makeCoal` and `makeCoalGlow`: dark coals with cracks that glow.

### Changed
- **Asset pack Basics:** `makeFlames`, `makeCandle`, `makeCampfire` and `makeBrazierFire` burn with the new flames. `FlameLook` has the height of the fire instead of the size, speed and rate of its particles.
- **Asset pack Medieval:** braziers and torches hold real coals. The kit can also be made without graphics, for servers and tests.

### Fixed
- **Asset pack Medieval:** the fire, light and crackling of a brazier or a torch go along when it is pushed or knocked over. Before, they stayed where it had stood.

## 2026-12-23: A ranger with a bow

### Added
- **Sandbox, Ranger:** a sculpted archer in an old forest, with a quilted coat, an arm of roots, and mushrooms that glow. Walk about, draw the bow, and shoot at targets that stand, swing and slide, and at pots, barrels and crates.
- **Characters:** `Archer`: takes an arrow out of the quiver, draws, aims, shoots and walks at the same time. `Arrows` fly in an arc, are moved by the wind, and stay in what they hit. `bendBow` bends a bow whose string keeps its length.
- **Characters:** `bindFigure` ties a model of separate parts, from any modeling program, to the skeleton of the engine's people. A text file says what moves each part.
- **Tools:** `NtModel --rig` does the same with files.
- **Asset pack Medieval:** the ranger, a bow and arrows, and targets of straw.
- **Asset pack Nature:** an old forest: trees with roots and single leaves, logs, ferns, mushrooms and boulders.
- **Asset pack Basics:** tooled leather, quilted cloth, bark, hammered metal, skin and hair; the sounds of a bow and of an arrow that hits.
- **Geometry:** `makeTube`: a tube along any line, of changing thickness.
- **Runtime:** `Model::materialName` and `forEachSkinnedPart`.

### Changed
- **Render:** `FogDesc::color` is the brightness of thick fog in nits at every quality. Before, High and above multiplied it by the sun, some 160 times by day, and lower qualities hardly showed the sun in the fog.
- **Geometry:** `simplify` measures how far the surface moves. Before, small parts of a model could vanish although little was allowed.

### Fixed
- **Characters:** an archer's arms stay out of the body. The elbow of the string's arm is up and outward and bends more as the bow is drawn, wrists bend no farther than they can, and the hand goes from the shot to the quiver without a jump.
- **Sandbox, Ranger:** logs, boulders, the frame and the rail are solid, and trees only as far as their trunk.
- **Geometry:** glTF files whose parts share their vertices are read once, not once for each part, and exported ones are smaller.

## 2026-12-23: Capes, painted ships, patched holes and a coupe

### Added
- **Sandbox, Capes:** a demo of flowing capes in eight cuts and ten designs, worn by a traveler, a knight or a swordswoman. Change the colors, or drop a picture onto the window to wear it.
- **Sandbox, Broadside:** the window changes the look of both ships: sails, side paint, wood, cannons, figurehead and flag. Hold `G` near a hole to patch it.
- **Sandbox, Vehicle:** a second car, a detailed blue coupe. Key `C` or the window changes cars, also while driving, and the window has seven paints.
- **Asset pack Vehicles:** `CarLook::model` makes a car of a model file: the names of its parts say what is paint, glass, a lamp or a wheel. Also `grip`, `Car::repaint` and `Car::destroy`.
- **Tools:** `NtModel` describes model files, turns 3MF, OBJ and glTF into glTF, and simplifies them.
- **Geometry:** 3MF files, with names, places and colors, from programs that design parts. The cooker and the editor take them too.
- **Characters:** `Cape`: a cape of any cut that hangs from the shoulders, folds, flows in the wind and slides over the body.
- **Asset pack Medieval:** `WornCape`, with cuts, painted designs, collars and clasps.
- **Asset pack Seafaring:** `ShipLook`: 11 sail designs, 9 side paints, 6 kinds of wood, 6 cannon finishes, 7 figureheads in 5 finishes, and 7 flags. `Ship::dress` changes them at any time.
- **Asset pack Seafaring:** `Ship::mend`: lost planks, decks and rails come back as new boards with battens nailed across. The crew pumps.
- **Asset pack Basics:** `emblemAt`: a sun, an eagle, a star, a skull, an anchor, a compass and a kraken to paint on anything.
- **Geometry:** `Clay`: sculpting in code with round shapes that melt into each other.
- **Physics:** `Destructible::mend` puts pieces back, and `Vessel::closeHole` keeps the water out again. **Runtime:** `Engine::mend` does both, in other materials if wanted.
- **Physics:** cloth slides over moving limbs (`Deformable::setLimbs`), flutters in turbulent air, and can be held open by struts. **Runtime:** `SoftBody` calls the game before each step and when it is drawn.

### Changed
- **Asset pack Seafaring:** `Ship::create` takes a `ShipLook` (`pirateLook()`, `navyLook()`) in place of `ShipColors`.

## 2026-12-23: Ships that sail, fight and sink

### Added
- **Sandbox, Broadside:** a pirate on a sailing ship, with a second ship and an island. Walk about, take the wheel, set and turn the sails, man the cannons, fire broadsides, and swim. Hits knock parts off, holes let water in, and ships sink to the sea floor. `R` starts again.
- **Asset pack Seafaring:** the ship (`ShipKit`, `Ship`), `Captain`, who sails and fights a ship, and `makeSailor` (pirate, officer, deckhand).
- **Physics:** `Vessel`: hulls that float by their shape, sails that the wind drives by their angle, keel and rudder, and holds that fill with water through holes.
- **Physics:** cloth tears (`Deformable::tear`) and can be taken in (`setRest`). `CharacterController::swim`. `BodyDesc::floats`.
- **Runtime:** `SailingVessel`: a `Breakable` whose lost planks let water in. `Wake` and `Engine::foam`: foam behind ships and around splashes.
- **Runtime:** `Engine::shots()`: cannonballs, bullets and arrows that fly, break things, tear sails, skip off water and splash. `Shots::aimAt` and `landsAt` aim them.
- **Runtime:** characters swim (`Character::swimsAt`). `Breakable::materials` shows the same model in other colors. `Engine::pieceOf` finds a piece that has come off.
- **Characters:** coats, beards and long hair, things worn at a joint (`PersonKit::extras`), and swimming.
- **Math:** seas of varying height (`variation`): calm for a while, then a row of high waves.
- **Packs:** Basics has planks, canvas, cannon shots, splashes, creaking wood and the sound of the sea. Nature has palms.

### Changed
- **Render:** features have an order (`RenderFeature::order`), and water comes before particles.
- **Runtime:** breakable things are shown between steps, as other bodies are, so they move smoothly at any frame rate.

### Fixed
- **Render:** smoke, sparks and splashes in front of water were not to be seen when the water was added after them, as it always was in games made with the Runtime.
- **Characters:** people on a moving floor walked and slid as if the floor stood still.

## 2026-12-23: From the Sandbox into the engine

What the demos had made for themselves is now part of the engine or of asset packs, for all games. The demos look and play as before.

### Added
- **Asset packs** (`Nothonics/Packs`): Basics, Medieval, Nature, Vehicles and Pixels. Games name them with `nt_add_game(... PACKS Medieval)`; see the [README](README.md#asset-packs).
- **Characters**, a new module: `Person`, `Fighter` and their kits, `Moves` (clips for walking, running, jumping, waving, bowing), `LimpBody` and `FallenFighter` (ragdolls that show a person), `settle` (the rules of a blow), `FighterMind` (an opponent), `SmashingBlade`, `Guards`.
- **Runtime:** `Health` and `HealthBar`, bars that hover over anything, with a name and a second bar; `Engine::overlay().note`, words and numbers that rise where something happened.
- **Runtime:** `Smashable` and `Engine::smashing()`: things that break blow by blow, with the sounds and dust of their material.
- **Runtime:** `WheeledVehicle` and `Driver` (cars as components), `Mover` (ferries, lifts, turntables), `LightFlicker` and `putOut` (flames). Scene files know `Health`, `HealthBar`, `Mover` and `Flicker`. `WorldBuilder` (simple levels in a few lines), `Engine::pixelOf` and `playAt`.
- **Physics:** `Grab` (holds and pulls a body), `blast` (an explosion), `Platformer2D` (the hero of a jump and run game, who forgives late and early keys).
- **UI:** `drawLabel` and `drawHearts`. **Gameplay:** `saveText` and `loadText`.
- **Sandbox:** bars over what is hit in the Dungeon, and over the heads in the Duel if wanted.

### Changed
- **Runtime:** the camera to fly around with is `runtime::FlyCamera` (was `FreeCamera` of the Sandbox).
- **Sandbox, Lantern:** when it plays by itself, it no longer steers onto spikes.

## 2026-12-23: A dungeon to smash

### Added
- **Sandbox, Dungeon:** a knight in a dungeon in which 97 things break: crates, boxes, barrels, vases, urns, jugs, torches, braziers, tables, stools, bookcases, chests, a door, a brick wall, columns, an idol, a chandelier with its winch, and the gears that hold a gate shut. They lose parts with each blow, and what falls breaks what it falls on.
- **Geometry:** `assembleFracture` makes a breakable thing of parts, such as the boards of a crate, that hold together where they touch, each with its own strength. `makeLathe` (vases, barrels, columns), `makePrism` and `projectUvs`.
- **Physics:** `Destructible::strike`, a blow of a weapon that is no body itself: it knocks pieces off and throws them. `release`, `largestPart`, and a collision filter for light debris.
- **Physics:** `CharacterDesc::kickLayers`: things that a character kicks aside instead of stopping at them.
- **Runtime:** `BreakableModel::build` from parts, each with its material.
- **Sandbox:** `+sandbox.measure=true` logs the slowest profiler zones of a smoke run, and `+sandbox.pictureEvery=n` saves numbered pictures.

### Changed
- **Render:** the shadow maps of lamps are as large as their place in the picture needs, and tiny on the sides that light nothing in it. Lamps in the picture come first when there are more than `maxShadowedLights`. In the dungeon, a picture takes the GPU half as long.
- **Physics:** things that only tremble in place fall asleep, such as heaps of thin boards.
- **Physics:** a destructible thing does not break under its own weight.

### Fixed
- **Physics:** characters were thrown into the air by loose things that tipped over under their feet. What a thing carries or throws now depends on its mass, and a small one no longer gets all of a character's weight at once.

## 2026-12-23: Better water, cameras and demos

### Added
- **Math:** `WaterWave`, `makeSea` and `WaveField` (`Math/Waves.h`): a sea of up to 16 waves from wind, height and length. What is drawn and what floats use the same waves.
- **Runtime:** the component `WaterSurface` ("Water" in scenes): a sea with waves in which things float and bob, and under which the view turns blue.
- **Runtime:** cameras no longer go through things: `Engine::cameraTouches`, `cameraBlocked` and `cameraOutside`, used by `FreeCamera` and `OrbitCamera`.
- **Runtime:** characters turn with the platform that they stand on (`Character::turnsWithGround`).
- **Network:** `ReplicationClient::whenShown` runs an event when the others are shown where they were at that time, so that a shot leaves the barrel and not the place where it was before. See [Docs/Networking.md](Docs/Networking.md).
- **UI:** `Crosshair`. **Render:** `fitText` and `wrapText` for bitmap text.
- **Geometry:** `toFlatMesh` draws convex hulls. **Physics:** `ConvexHullData::buildCylinder`, `QueryFilter::ignoreAlso`, a density for each part of a compound, and `Vehicle::overturned`, `findUpright` and `reset`, which put a car that has turned over back on its wheels where there is room.
- **VS Code:** a launch entry for the Development build, which is the best one to play.

### Changed
- **Build:** Debug builds optimize the engine itself (`-O1`), but not the game, which makes demos several times as fast. `-DNT_DEBUG_ENGINE=ON` turns that off, to step through the engine.
- **Runtime:** when the simulation is too slow for real time, it slows down rather than taking the pictures with it (`EngineDesc::maxStepTimePerFrame`).
- **Render:** water has irregular waves with ripples in gusts and foam, detail near the camera, and a view from below.
- **Gameplay:** `FollowCamera2D::lookAhead` has a part across and one upwards. The view stays ahead when the player stops, and no longer swings back at each stop.
- **Sandbox, Navigation:** the player starts hidden, walks with **WASD** too, and **R** starts over.
- **Sandbox, Vehicle:** a fence that cars cannot jump over, solid ramps, and a car that comes back if it gets out anyway. **R** puts it back on its wheels, and **Backspace** starts over.
- **Sandbox:** Physics and Ragdoll show where the ball will go. In Animation, a hand carries the ball and passes it to the other. **Left Alt** frees the mouse, as **Tab** does.

### Fixed
- **Runtime:** `Engine::rayThrough` found nothing in games that draw their own interface. In the Sandbox, this kept clicks from working in Navigation, Terrain, Physics and Ragdoll.
- **Runtime:** a character that the game turns in fixed steps was drawn without the turns between them, which made it shake on screens faster than 60 Hz. This was why the heads in the duel wagged.
- **Physics:** a character between a moving platform and a wall got stuck in the platform.
- **Render:** cracks in the terrain, and trees above it, where levels of detail meet.
- **Sandbox:** legs that swung around when a runner turned back, heads in the ceiling when crouching, text in Gravity that was cut off, and a car whose windows things could pass through.

## 2026-12-23: A new start screen for the Sandbox

### Changed
- **Sandbox:** the start screen shows all demos as cards in groups, as large as the window allows. If they don't fit, they scroll, and the chosen one is always in view.
- **Sandbox:** typing the start of a name finds a demo, in place of the number keys, which reached only the first nine. **P** starts the profiler only in a demo.
- **Sandbox:** smoke runs show the start screen too, and `--size` sets the window's size.

### Fixed
- **Sandbox:** a mouse resting on a demo no longer takes the choice back from the arrow keys.

## 2026-12-23: The MIT License

### Added
- Nothonics is under the MIT License.
- `THIRD_PARTY_NOTICES.txt` with the licenses of what the engine takes from others. The targets `<game>_package` and `<game>Server_package` put it beside the program.

### Changed
- **Render:** soft shadows use a table of sample points of our own, which are spread more evenly.

## 2026-12-23: A duel

### Added
- **Sandbox, Duel:** two fighters with sword and shield, against the computer or two computers against each other. Slashes that follow each other, thrusts, blocks, parries and dodges. Head, neck, chest, belly, and each upper arm, forearm, thigh, shin and foot have a hit box of their own that moves with the body, and the way of the blade between two pictures is tested against them, against the shield and against the other blade. A blade stops where it hits. Who loses falls as a ragdoll.

## 2026-12-23: Demos of everything, and two small games

### Added
- **Sandbox, two complete small games:** *Skyward* (3D: three groups of floating islands, crystals, spiked balls, towers and rafts) and *Lantern* (2D: hills, dusk and a dark cave, with slimes, spikes and springs). Both have menus, lives, sounds and best times, and play themselves to the end in unattended runs.
- **Sandbox, demos:** physics, character controller, vehicle, ragdolls with cloth and soft bodies, 2D physics with sprites, animation, terrain with foliage and water, particles, 50,000 entities, keys that can be changed, and navigation with guards.
- **Runtime:** the component `SoftBody` draws cloth and soft bodies of the physics.
- **Runtime:** `Engine::shownTransform` and `stepFraction`: where something is drawn between two steps, for what follows it.
- **Render:** meshes whose vertices are given each frame (`addShaped`, `setShape`).
- **Physics:** `QueryFilter::ignore` leaves out one body.

### Fixed
- **Render:** temporal antialiasing cut off colors above 10,000 nits, such as bright mist and snow in the sun, and lost precision below. Turning the camera showed a border in such pictures.
- **Physics:** a character that touched the ground exactly, without the usual gap, could not start to walk.

## 2026-12-22: Packets for browsers

### Added
- **Network:** `WebTransport` and `RtcTransport` (WebRTC data channels) bring packets to browsers that can be lost, so that a late one holds up nothing. The server side, with QUIC, HTTP/3, TLS 1.3, DTLS, SCTP and STUN, is our own. Tested with the examples of the standards, with damaged packets, and with Chrome and Edge.
- **Network:** `Identity`, a key with a certificate that a server makes for itself.
- **Platform:** `Secure.h` (AES-128-GCM, SHA-256, HMAC, ECDSA by the system), `BrowserLink`, and `local()` of TCP and WebSockets.
- **Test:** `--argument=<text>` for tests that need to know something.
- **Sandbox:** the Network demo and `SandboxServer` have both ways too.

## 2026-12-22: Interfaces and navigation in the editor

### Added
- **Editor, user interfaces:** a tab for `.ui` files, shown as on a monitor, tablet or phone. Elements are moved and sized with the mouse, have styles, states and templates, and can be tried out.
- **Editor, navigation:** a tab for `.navmesh` files, which finds where one can walk in a scene. Areas, zones, links, and ways to try.
- **Navigation:** `NavMeshSource` reads and writes `.navmesh` files. They can have `"zones"`, and the ground of a `"scene"` in a file of its own. `NavGeometry::zones` gives the ground in a box another area.
- **Runtime:** `collectGround` turns the colliders and the terrain of a world into the geometry for `NavMeshBuilder`.

## 2026-12-22: Materials, animations, particles and cutscenes

### Added
- **Editor, materials:** a tab for `.material` files, shown on a sphere, other shapes or a model, with pictures, presets, and shaders that appear as soon as their code is saved.
- **Editor, animations:** `.glb` and `.gltf` files open with their animations on a timeline; two can be mixed. `.clip` files can be made from them and get events there.
- **Editor, particles:** a tab for `.effect` files with a timeline, curves, seven effects to begin with, and a preview that shows each change at the same moment.
- **Editor, cutscenes:** a tab for `.cutscene` files. Actors are moved with the handles in the scene where it happens; shots, sounds, subtitles, events, animations and any number of a component are on a timeline.
- **Runtime, `.cutscene` files:** cutscenes as text (`CutsceneFile`), which the cooker takes along. The component `Cutscene` plays them and finds its actors by their names.
- **Runtime:** `Engine::setEditing`, and `Cutscene::member` for numbers of components by their names.
- **Editor:** `Timeline` (rows of bars and keys over time) and `curveField` for editors of a game's own.
- **Render, `.effect` files:** particle effects as text (`EffectFile`), which the cooker takes along. The component `Effect` plays them.
- **Runtime:** `MaterialFile` reads and writes `.material` files, and `.shader` files can name their inputs.
- **Render:** `removeMaterialShader`, `ParticleEffects::removeTexture` and `forgetMesh`.
- **Animation:** `readClipText` and `writeClipText`.

### Fixed
- **UI:** `focusWindow` brings docked windows to the front of the tabs at their place.
- **Runtime:** a material shader that was changed 64 times while the program ran could not be loaded any more.
- **Render:** one texel of the sky that is infinite or not a number, such as the sun in a picture, spoiled all reflections of the sky.

## 2026-12-22: Making land

### Added
- **Editor, terrain:** a tab for `.terrain` files. Land from noise, rain and slides, sculpting with seven brushes, painted layers and plants, roads and rivers, and heightmaps in and out, all with undo. [Docs/Editor.md](Docs/Editor.md#terrain) describes it.
- **Terrain, `.terrain` files:** plants, roads and rivers, painted growth, holes as a picture, flat land without a picture (`"samples"`), and pictures for the layers. Cooked terrain has version 2; older files still load.
- **Terrain:** `TerrainData` is a whole land. `growPlants` finds the plants of any part of it, always the same ones, and `layPaths` lays its roads and rivers.
- **Render:** layers of terrain can have a color picture and, on Windows, a normal map. Steep ground is projected from the sides, and far away the pictures do not repeat visibly.
- **Runtime:** `TerrainDetails` shows plants around the cameras, gives them colliders, and shows the surfaces of roads and the water of rivers. Terrain takes over changes of its layers and weights while it runs.
- **Core:** `writeJsonChanges` and `writeJsonMembers` write only what differs from the defaults.
- **Editor:** files that belong to another one are saved with it.

### Changed
- **Terrain:** erosion and the rules of layers run on all threads: rain on 2049 x 2049 samples takes 3 seconds instead of 26. The same settings make other land than before.
- **Runtime:** `TerrainAsset::terrain` is a `GroundAsset`, which has the terrain and what it needs from other files.

### Fixed
- **Terrain:** water became slower on its way down, and rain dug deep holes in steep land. It works by the slope now, at any distance between the samples.
- **Terrain:** layers that may be on flat ground covered only half of it there.
- **Terrain:** rivers deeper than the lowest height of the land were cut off when drawn.
- **CI:** downloads of the tools are tried again when a server does not answer.

## 2026-12-22: Making models

### Added
- **Editor, models:** a tab for `.model` files with shapes, selection of vertices, edges and faces, 20 tools whose settings can be changed afterwards, shapes cut out of each other, subdivision, materials, texture coordinates and export to `.glb`.
- **Editor:** tabs for files other than scenes, each with its own undo. They are drawn on a `Stage`, a small world of its own.
- **Geometry, `.model` files:** models as they were made, with polygons and materials. Scenes, collision shapes, navigation meshes and the cooker take them like any other model.
- **Geometry:** `extrudeEdges`, `fillHole`, `makeFace`, `flipFaces` for some faces, `dissolveEdges`, `copyFaces`, `connectedFaces`, `edgeLoop` and `edgeRing`.
- **Runtime:** materials of a model can be `.material` files (`MaterialInfo::file`). Cooked models have version 2 for it; older ones still load.
- **UI:** `mouseDown` and `wheel` for widgets of one's own.

### Fixed
- **Geometry:** cubes with a number of segments such as 3 or 5 had open seams, since opposite sides were rounded differently.
- **Geometry:** some damaged cooked models could make the reader write past the end of the texture coordinates.
- **Audio:** `waitForStreams` lets recordings that are faster than reality wait for sounds that are read from files. A test failed on busy computers without it.

## 2026-12-22: The editor

[Docs/Editor.md](Docs/Editor.md) is the guide.

### Added
- **NtEditor:** shows and changes scenes. It has a tree of the objects, an inspector for all components, the files of the project, up to four views, arrows and rings to move, rotate and scale, undo without limit, prefabs, copy and paste, and a console and profiler. Windows dock where one likes.
- **Playing in the editor:** the scene runs as it is, in a copy, with pause and single steps.
- **Cook and launch:** packs the assets and starts the game from the package.
- **`nt_add_game(... EDITOR)`:** the same editor with the code and the components of a game. Projects from the template have it.
- **Runtime:** `Project.settings` holds the title, first scene, window, steps and gravity of a game. `SceneGame` runs games that have only scenes and scripts.
- **UI:** drag and drop between widgets, `reveal` to scroll to a place, `busy`, and four numbers in one `drag`.
- **Core:** `Array::removeIf`.

### Fixed
- **Render:** with TAA, orthographic cameras shook by an amount that grew with the distance to the camera. Pictures were blurred, and far away nothing was seen at all.
- **Render:** `TextureCapture::poll` could return a picture that was only partly copied.
- **UI:** when a slow frame brought text and keys together, the keys came first, so Enter lost what was typed before it.
- **UI:** menus and other popups were one pixel too small and had a scroll bar for it.
- **ECS:** two component types with the same name but different sizes are reported now; before, they overwrote each other.

## 2026-12-22: Tools

### Added
- **NtServe:** a small Web server for this computer, with the headers that builds with threads need. The target `<game>_serve` of Web builds shows a game in the browser.
- **NtTexture:** what is in pictures and textures, conversions, cubes, normals from heights, and comparisons.
- **NtReflect:** describes types that are marked with `NT_REFLECT` from their headers, with ranges, units and tooltips from the comments. `REFLECT` of `nt_add_game` calls it.

### Fixed
- **Games:** `SERVER` and `HOST` of `nt_add_game` accept relative paths.

## 2026-12-22: Games for several players

[Docs/Networking.md](Docs/Networking.md) is the guide.

### Added
- **Network module, connections:** `Host` connects programs over UDP, and browsers over WebSockets. Connections are encrypted, channels are reliable or fast, large messages do not hold up small ones, and the speed follows what the network can take. Tokens prove who a player is.
- **Network, the world of a server at its players:** only changes are sent, the important ones first. The player's own things move at once and are corrected if the server disagrees; all others are shown smoothly between two states; the server can turn them back to what a player saw. The same data makes replays.
- **Network, rollback** for games without a server.
- **Network, finding players:** lobbies with codes, lists, chat and matchmaking; ways through routers, and a relay where there is none; games in the local network.
- **Network, a bad network on demand:** delay, jitter, loss, duplicates and slow lines, the same each time.
- **Runtime:** `VoiceChat` and `VoiceServer`; `NetworkPanel` shows the connections and their quality.
- **Platform:** UDP and TCP sockets, a WebSocket client and server, HTTP requests, name lookup. `stopRequested` tells a program without a window that it should end.
- **Games:** `SERVER` of `nt_add_game` builds a dedicated server from the same sources.
- **Sandbox:** the demo Networking, a small arena game, and `SandboxServer` for it.

### Changed
- **Platform, on Windows:** `sleepSeconds` is exact to about half a millisecond; it could take 15 ms longer.
- **Runtime:** `runHeadless` ends with Ctrl+C, after `onStop`.

## 2026-12-22: Scripts

### Added
- **Script module:** a language of our own for games, with closures, lists, maps, vectors and functions that wait. It compiles in the running game, a thousand functions in 6 ms, and calls a function in about 30 ns on the development machine. Scripts that never end or use too much memory are stopped with a message.
- **Runtime, scripts on entities:** the component `Script` runs a `.script` file for an entity. Scripts use components by their names, make and find entities, and reach physics, input, animations, sounds, interfaces, levels and saved games. [Docs/Scripting.md](Docs/Scripting.md) is the guide.
- **Runtime, changes while the game runs:** a script that is saved takes over at once, and its variables keep their values. They are also in saved games.
- **Runtime:** `Data`, a value of any kind for components, and `FieldVisitor`, which finds the members of a component by name.
- **Cooking:** scripts are checked when assets are packed: mistakes, and paths of files that are missing.
- **UI:** `View::name`.
- **Platform:** `releasePersistent`, for objects that go while the browser still loads or saves files for them.

### Fixed
- **Platform, on Windows:** replacing a file, as saved games and options do, failed now and then because a virus scanner had it open. It is tried again for a quarter of a second.
- **Gameplay, on the Web:** `SaveGames` and `Options` that went while the browser was still loading or saving left it with an address in freed memory.

## 2026-12-22: What games need around the game

### Added
- **Gameplay:** timers and callbacks at a later time; game states on top of each other; cameras (free, orbit, follow, first person, 2D) with shake and blends.
- **Gameplay, saved games:** `SaveGames` keeps slots with a title, playing time and picture. A save that is interrupted or damaged falls back to the one before it.
- **Gameplay, options:** `Options` are kept in a file, with the console variables that are marked for it. On the engine's side, `addEngineOptions` has those that most games need, and `drawOptions` is a menu for all of them.
- **Gameplay, languages:** `.strings` files hold the texts of a language, with plurals by the rules of each language and numbers as they are written there. Interfaces show the text for `"#menu.start"`, change with the language, and are mirrored for languages that are written from right to left.
- **Runtime, levels:** `Engine::levels()` changes from one level to another behind a fade or a loading screen, and adds and removes parts of large worlds while the game runs.
- **Runtime, saved states:** entities with the component `Saved` are kept in saved games, and can be remembered while their level is gone: where they are, how they move, their components, and what refers to them.
- **Runtime, new code in a running game:** in development builds the game's own code is a library. Built again, it takes over in the running game, with the world as it is, or the game starts again by itself. New games from the template do so.
- **Runtime:** `Game::requestRestart` for a fresh start without closing the window; `Game::onTypes` for the game's components.
- **RHI:** `vsync` tells whether it is on.

### Changed
- **Runtime, on the Web:** a game starts when the files that the browser keeps for it are there.
- **Scenes:** a `Collider` that a `ColliderAsset` has made is no longer written.

### Fixed
- **Tests:** the job system's test of work stealing could fail on a busy computer.

## 2026-12-22: Characters that find their way, and decide

### Added
- **Navigation, meshes from levels:** `NavMeshBuilder` finds the ground in the triangles of a level: slopes, steps, headroom, and a margin for the size of the characters. It works tile by tile, in any number of threads. In `.navmesh` files, `"generate"` does the same.
- **Navigation, worlds:** `NavWorld` joins meshes that stream in and out, cuts holes for obstacles that move, and has links for jumps, ladders and doors that open and close. It answers straight walks, nearest places and borders, heights and random places.
- **Navigation, ways:** `PathFinder` finds the cheapest way with A*, at once or spread over several frames. Paths are straightened, and corners can be rounded.
- **Navigation, crowds:** `Crowd` walks many characters to their goals, out of each other's way. A thousand take 1.5 ms with several threads on the development machine.
- **Navigation, grids:** pathfinding on 2D grids, and flow fields for many characters with one goal.
- **AI module:** blackboards, state machines, behavior trees from files, perception by sight and hearing, choices by usefulness, and a goal-oriented planner.
- **Runtime, navigation:** the components `NavSurface`, `NavMeshAsset`, `NavBlocker`, `NavConnector` and `NavAgent`. An agent moves its entity, or its `Character` or kinematic body, to a goal or after another entity. `Engine::drawNavigation` shows all of it.
- **Runtime, interface:** `UiScreen` shows a `ui::View` on the screen. Interfaces can be files (`.ui`) with pictures of their own, for the screen and for panels in the world (`UiLayoutAsset`).
- **Web tests:** a page that never finishes shows how far it came.

### Fixed
- **Web tests:** pages that waited for the GPU sometimes never got its answer, and ran until their time was up. They ran on the browser's virtual clock, which raced ahead of the GPU; now they run in real time. Several can run at once, also with software WebGPU.

## 2026-12-22: On GitHub

### Added
- **CI:** it runs on GitHub for every push to `main` and every pull request, with a job for each configuration. There is no GPU there: native GPU tests skip themselves, and the browser's software WebGPU runs those of the Web. Test reports are kept with every run.
- **Web tests:** the environment variable `NT_BROWSER_ARGUMENTS` passes more arguments to the browser.
- **Test:** fixtures (`NT_TEST_F`), tests that skip themselves and say why (`NT_SKIP`), and reports as JUnit XML (`--junit=<file>`, or `NT_JUNIT_FOLDER` for all programs of a run).
- **Test, golden images:** `NT_EXPECT_GOLDEN` compares what was drawn with a picture in the module's `Tests/Golden` folder. Vulkan and WebGPU are held to the same pictures. The tests of Render, UI and Runtime use it.
- **Tests:** GPU tests no longer load the overlays of other programs.
- **Render:** tests that draw to a window while it changes size, is minimized, and switches vsync.
- **Asset:** `compareImages` tells how different two pictures are, and marks where.
- **Platform:** `environmentVariable`.

### Changed
- **Tests:** the test presets fail when there are no tests, so that a build that did not happen is not taken for a success.
- **Render, on the Web:** the renderer keeps to what WebGPU guarantees everywhere, 8 storage buffers for each shader stage. It needed 11, which phones and software WebGPU may not have. Material shaders see only the frame data that their stage needs.

### Fixed
- **Shader files:** programs or threads that compiled shaders at the same time used the same temporary folder. Compiling could fail, or give one the shader of the other.
- **RHI:** `swapchainExtent` kept the old size while a window was minimized. It is zero now, as documented.

## 2026-12-22: Levels made of files, and more of every module

### Added
- **Scenes and prefabs:** `.scene` and `.prefab` files describe entities with their components. Prefabs can contain others, and each use can change, add or remove components. All components of the engine can be in them, and games add their own with a few lines. `writeScene` saves entities as such a text.
- **Material files:** `.material`, with textures and a shader. Models can use them in place of their own materials.
- **Shader files:** `.shader`, compiled by the cooker for the target, or by the running game while it is made. They carry what they bind.
- **Collision shapes, skeletons, clips, terrain and navigation meshes as files,** made from models and pictures: `.collider`, `.skeleton`, `.clip`, `.terrain`, `.navmesh`.
- **Font files:** `.font` takes only the characters that a game needs from a font; Arial with European letters is a fifth of its size.
- **Navigation module:** navigation meshes with areas, costs and links. Paths through them are still to come.
- **Components with assets:** `Primitive`, `SpriteAsset`, `ColliderAsset`, `AnimationAsset` and `TerrainAsset`. They follow when files change.
- **Cooking:** models become files of the engine's own, ordered for the GPU, with levels of detail and compressed pictures. All the files above are converted too.
- **Cooking, checks:** the cooker knows what every asset needs. It reports missing files and files that contain each other, and converts again whatever was made from a changed file. `NtCook --graph` and `--unused` show what it knows.
- **Versions:** files of the engine say which version they are, and readers can convert older ones. Components in scenes have versions of their own.
- **Asset, for phones and the Web:** ETC2 and ASTC textures, packages in parts that load when they are needed, and textures whose large levels stream in.
- **Render:** material shaders and post-processing passes of the game, with hot reload; skyboxes, outlines, baked light, particle effects, tilemaps, 2D lights with shadows, global illumination without ray-tracing hardware, and uploads in the background.
- **Physics:** wind, water, explosions and other force fields; joints that break; characters on moving platforms; things that shatter; and an origin that follows the player through large worlds.
- **Animation:** actions over other animation, faces with lip sync, and cutscenes.
- **UI:** OpenType fonts with PostScript outlines, ligatures, right-to-left scripts, line breaks by the Unicode rules, docking, a retained interface (`View`), panels in the world, subtitles, and modes for color-blind players.
- **Sandbox:** the Island demo, a level made only of files. Change one, and the island changes.

### Changed
- **Cooking:** files whose name or folder begins with `_` are no longer packed. They are for making others.
- **Core:** `JsonWriter::beginArray` can keep short arrays on one line.
- **Core:** the compiler warns about a `FunctionRef` that is made from a temporary function and kept.

### Fixed
- **Web builds:** they kept cooking with an old `NtCook` after the engine had changed.
- **Audio:** damaged Ogg Vorbis files could give numbers that are none.
- **Geometry:** damaged files with positions that are no numbers confused the bounding volume tree.

## 2026-12-22: Building, shipping and more audio

### Added
- **New games:** `NewGame.cmake` makes a project from a template: a small game with levels, a texture and a sound, builds for Windows and the Web, and VS Code settings. `nt_add_game` builds a game, cooks its assets, and sets its icon and version.
- **Windows packaging:** the target `<game>_package` makes one setup program. It installs for one player without administrator rights, updates older versions, and adds shortcuts and an entry in Windows' list of apps. Removing the game leaves files that the player added. Tools: `NtPackage`, `NtSetup`, and `NtCook --icon`.
- **Web packaging:** the same target makes the folder for a server: a page that shows the game in the whole window, and a module without debug information, a fifth of the size.
- **Runtime:** `GameDesc` can mount the game's assets: the folder while the game is made, the package once it ships.
- **Programs:** paths and arguments with any characters, sharp windows on every display.
- **Performance tracking:** `nt_perf_baseline` remembers how fast every benchmark is on this computer, and `nt_perf` fails when something has become slower.
- **API documentation:** the target `nt_docs` makes pages for all public headers, with search.
- **Static analysis:** the preset `windows-x64-tidy` runs clang-tidy over everything.
- **Core:** GUIDs, and dates and times of day.
- **Platform:** other programs, file dialogs, dropped files, displays, languages, window icons, the choice of audio devices, recording, and gamepads that Windows knows only as HID devices.
- **Audio, files:** Ogg Vorbis (with loop comments) and MP3, also streamed. Cooking turns both into QOA.
- **Audio, headphones:** `HeadData` places sounds with responses measured at a head. `NtCook --head` makes it from measurements.
- **Audio, voices:** `VoiceCapture` records a microphone with a noise gate and automatic gain, in small packets for a network. `LiveSound` plays sound that is still being made.
- **Audio, devices:** the output can be chosen and changed while playing.
- **Sandbox:** the Audio demo has the measured head (KEMAR), the choice of the output, and hearing yourself. `Sandbox_package` packs it.

### Fixed
- **Audio:** sound files with five channels were mixed down wrongly.

## 2026-12-22: Audio

### Added
- **Audio module:** a mixer on the audio device's own thread. Games play sounds with a volume, pitch and place, and get a handle to change or stop them. It is fast: 64 resampled 3D voices take about 2% of one core.
- **Audio, voices:** hundreds can play at once; those that would not be heard only keep their place, so they are back at the right moment. Resampling is band-limited.
- **Audio, 3D:** distance, direction and Doppler effect, sounds with a direction, muffling by air and by walls. Stereo, quad, 5.1 and 7.1 output, and a headphone mode that places sounds around the head.
- **Audio, mixing:** buses with volume and mute, effects (filters, reverb, delay, compressor), sends, and ducking of one bus by another, for example music by speech. A limiter keeps the output from clipping.
- **Audio, files:** WAV, and QOA at a fifth of the size. Long files can stream from storage. Loop points in files are kept.
- **Audio, music:** `MusicPlayer` with crossfades, layers that fade in and out, and changes on the beat or bar.
- **Audio, events:** `SoundEvent` picks among several sounds and varies volume and pitch, so that repeated sounds don't sound the same.
- **Runtime:** `Engine::audio()`, and the components `AudioSource` and `AudioListener`. Sources follow their entity, pause with the engine and can be muffled by static bodies in between. `AudioPanel` is a window with the levels of all buses and voices.
- **Cook:** `.wav` files become QOA files, for Windows and the Web. They keep their names.
- **Sandbox:** an Audio demo: sounds around a listener, a wall, echo, headphones, and music in layers. The crates in the Rendering demo knock when they hit something. All sounds are computed, so no files are needed.

## 2026-12-22: User interface

### Added
- **UI module:** an immediate-mode user interface. Programs call a function for each window and widget every frame, and learn what the user did with it.
- **UI, widgets:** buttons, checkboxes, toggles, radio buttons, sliders, drag fields, text fields and areas (with IME and clipboard), combo boxes, lists, trees, tables, tabs, menus, context menus, tooltips, popups, modal windows, color pickers, plots, progress bars, images and rich text with links. Long lists only cost what is in view.
- **UI, input:** mouse, touch (with flick scrolling), keyboard and gamepad. Events on the interface do not reach the game.
- **UI, text:** a font of its own for the European languages with Latin script, so that no font file is needed. TrueType fonts load from files, with kerning, and can stand in for characters that another lacks. Large text is drawn from distance fields.
- **UI, looks:** dark, light and high-contrast themes, any scale, nine-slice images, and HDR displays.
- **UI, for developers:** a console that shows the log, sets console variables and runs commands, with completion and history; frame statistics; and a profiler window.
- **Runtime:** `Engine::ui()` and `Game::onUi` for menus and displays. `Engine::handleEvent` tells whether the interface took the event.
- **Sandbox:** an Interface demo with every widget. The Rendering demo has a settings window in place of its text. The key below Escape opens the console, F1 the statistics.

### Changed
- **Sandbox:** P shows the profile in a window instead of the log.
- **WebGPU:** transient buffers can be copied from, as on Vulkan.

## 2026-12-22: Assets

### Added
- **Asset, image decoders:** JPEG (baseline and progressive), TGA, BMP and Radiance HDR besides PNG. `decodeImage` recognizes the format by its content. glTF models can use JPEG textures.
- **Asset manager** (`AssetManager`): loads files in the background, decodes them in jobs and shares each through reference-counted handles. Assets can need other files and other assets. A memory budget decides how long unused ones stay loaded. With hot reload on, changed files load again while the game runs; a file with a mistake leaves the old version in place.
- **Asset packages** (`PackageWriter`, `Package`): many files in one, compressed one by one, with checksums. Folders and packages can be mounted over each other, for patches and mods. On the Web both can come from the server.
- **Core:** `lzCompress` and `lzDecompress` (the LZ4 block format), which decompress about five times as fast as `inflate`.
- **Texture compression:** encoders for BC1, BC3, BC4, BC5, BC6H and BC7 at three quality levels, running on all cores, and a decoder for GPUs without these formats. BC7 decoding matches the GPU bit for bit in every mode.
- **Textures** (`asset::Texture`): mip levels built by use (color as light, normals at full length), arrays and cubes, normal maps from height maps, cubemaps from panoramas. Reads DDS and KTX2, writes DDS.
- **Cook module and `NtCook` tool:** turn a folder of source assets into a package. For Windows, textures become BC-compressed with mip levels, chosen by how the models use them; for the Web, files are packed as they are. Unchanged textures come from a cache. A missing or damaged file is reported and leaves the previous package alone.
- **Render:** `TexturePool` and `Scene::addTexture` take these textures, and unpack them where the GPU cannot read their format, as on the Web.
- **Runtime:** `Engine::assets()` loads models (glTF, OBJ) and textures. An entity with a `ModelAsset` shows its model once it has arrived, and the new version after a reload.
- **Runtime:** `prepareModel` does the slow part of creating a model, decoding textures and making levels of detail, away from the main thread.

### Changed
- **Asset:** the module now depends on Platform and Jobs.
- **Render:** materials work out the z of a normal map from its x and y, so that two-channel maps (BC5) work.

### Fixed
- **Render:** `TexturePool::supports` accepted compressed formats that the GPU does not have.
- **Sandbox:** the smoke run could give up in the browser when other programs kept the GPU busy.
- **Tests:** CTest runs one GPU test at a time. Several at once could hang the graphics driver, and with it the computer.
- **Tests:** browser tests use the high-performance GPU on laptops with two.
- **Tests:** each build has its own temp folder, so the tests of two configurations no longer overwrite each other's files.
- **Jobs:** the profiler test failed when the main thread finished before a worker had started.

## 2026-12-22: Runtime layer, first 3D demo, fewer platforms

### Removed
- **Linux, Android and ARM64 are no longer targets.** The engine supports Windows x64 and the Web (wasm32 and wasm64). Gone are their toolchain files, presets and CI jobs, the Linux part of Core, the NEON math backend, and the ARM64 and System V fiber switches. The Web CI job runs on Windows now. Building for another platform stops with an error.

### Added
- **Runtime module:** `Engine` runs input, physics, animation, terrain and rendering in a fixed order from entities and components, with pause, time scale and single step. `runGame` runs a game in a window, `runHeadless` without one. glTF models become entities, and collisions and animation events arrive as ECS events.
- **Sandbox, Rendering demo:** the first 3D demo: materials, lights, shadows, glass, particles and physics at four quality levels and three times of day.
- **Sandbox, smoke run:** `--smoke` runs every demo and fails on validation messages. CTest runs it on Windows and in the browser.
- **Platform:** `AppContext::exitCode`, which reaches the page on the Web too. A Web test can pass arguments to its program.
- **Physics:** `World::setType` and `World2D::setType` change a body between static, kinematic and dynamic and keep its joints.
- **Render:** `Scene::removeMaterial`; skinned instances can opt out of casting shadows.
- **ECS:** `Schedule::clear`.

### Fixed
- **Render:** normals of rotated objects were turned the wrong way, so lighting and reflections on them were wrong. Mirrored objects had inverted normals.
- **Render:** ray-traced reflections and global illumination left out lamps and showed metals as black, and their shadow rays ignored `castShadows = false`.
- **Render:** curved surfaces reflected themselves in screen-space reflections, which gave them bright rims.
- **Render:** global illumination took hundreds of frames to follow a sudden change of light, such as day to night.
- **Vulkan:** scratch buffers for ray tracing were not always aligned as the GPU requires.
- **Geometry:** `Mesh::transform` with a mirroring matrix left normal maps inside out.
- **Web:** 2D shapes did not draw, because the browser rejected their shader.

### Changed
- **ECS:** the transform system marks only the transforms that really move as changed.

## 2026-12-22: Renderer limits

### Added
- **Material textures** (`TexturePool`): textures can be added and removed at any time. On desktop each keeps its own size and format, block-compressed and floating point ones included. On the Web and mobile they go into texture arrays from 256 to 2048 pixels, which grow as needed; larger textures are scaled down. Before, all textures shared 32 slots per kind and were scaled to 512 x 512.
- **Several materials per mesh:** each submesh is drawn with its own material, in all render paths, shadows and ray tracing.
- **Levels of detail:** `geometry::generateLods` makes coarser versions that share a mesh's vertices. The GPU picks the coarsest one whose error on screen stays below `RenderSettings::lodPixelError`.
- **Skinning:** more than 256 joints per mesh.
- **Asset:** `halveImage` and `resizeImage`, which average colors as linear light.
- **Several views per frame:** `Renderer::render` takes a list of views, each with its own scene, camera, target, rectangle, layers and settings: split screens, picture in picture, several scenes. Each view keeps its own temporal history, exposure and visibility (`Renderer::createView`).
- **Render to texture:** `TexturePool::addTarget` makes a texture that materials show and views render to, a mirror that sees itself included.
- **Layers:** `Scene::setInstanceLayers` and `RenderView::layers` choose which instances a view draws.
- **Vulkan:** synchronization validation is part of the validation mode, so every GPU test checks for missing barriers.

### Fixed
- **Web:** freed memory blocks of 1 MB or more were never used again, so a game that keeps loading data ran out of memory.
- **Web:** programs using more than 2 GB of memory crashed when they passed data to the browser.
- **Vulkan:** uploads could overwrite buffers and textures that the GPU was still reading for the frame before. Overlapping uploads could arrive in any order.
- **Vulkan:** reused render targets did not wait for the work that used them last.
- **Vulkan:** resources could be destroyed while a recorded, not yet submitted command list used them.
- **Render:** orthographic cameras had wrong shadow cascades and light clusters.

### Changed
- Render takes `geometry::Mesh` and `geometry::MorphShape` directly. Its own `MeshData`, `SkinWeights` and `MorphTarget` types, shape builders and meshlet builder are gone.
- `Scene::Desc::textureSize`, `maxTextures` and `maxLights` are gone, and `kNoTexture` is now 0xFFFFFFFF.
- Shadow maps take only the memory that the lights in view need, instead of always 576 MB at 2048 pixels.
- Resizing no longer waits for the GPU.
- `RendererFrame.cpp` is split by kind of pass.

## 2026-12-22: Review fixes

### Added
- **Sanitizer build:** the `windows-x64-sanitize` preset builds with the address and undefined behavior sanitizers, and its tests run with CTest. The engine heap hands out separate blocks in this build, so overflows inside it are caught.
- **Fuzz tests:** the glTF, OBJ, PNG, PGM, terrain tile, zlib, JSON and world parsers are fed damaged files: 1,000 per format in normal builds, 20,000 with sanitizers (`Nothonics/Test/Fuzz.h`).
- **Compression:** deflate and inflate in Core (`Nothonics/Core/Compression.h`), as fast as zlib and with slightly smaller output, checked against zlib in both directions.
- **Asset module:** images and a complete PNG codec: every color type and bit depth, palettes, transparency and interlacing.
- **glTF:** sparse accessors.

### Fixed
- **Jobs:** a job could write to a `Counter` after the wait on it had returned, damaging memory already in use for something else. `Counter` may now be destroyed as soon as a wait returns.
- **Core:** `Array::pushAll` and `Deque` read freed memory when given their own elements while growing. This damaged the texture coordinates of terrain skirts.
- **Core:** `%.*s` read one character past the given length. `JsonValue::asInt` returned nonsense for numbers too large for an `i64`; it now returns the fallback.
- **Geometry:** damaged glTF files could crash the importer or produce models with invalid references. Every offset, count and index is now checked, and node loops are rejected.
- **Asset:** a PNG file with a short header chunk was read past its end.
- **Render:** ray tracing kept using the old shape of removed, replaced and animated meshes. Animated meshes are now updated every frame.
- **Render:** memory of a removed mesh was reused while the GPU could still be drawing it.
- **ECS:** adding a tag component returned a null reference.

### Changed
- `Array::pushAll` grows in steps like `push`, so appending in a loop no longer copies the array every time.
- Terrain and Render share the PNG and compression code of Asset and Core. `terrain::inflateZlib` and `render::encodePng` are now `nt::inflateZlib` and `asset::encodePng`.
- CI installs the shader compiler for the Web builds and runs the sanitizer build. It has not run yet: the project has no remote.

## 2026-12-21: Animation module

### Added
- **Skeletons and poses:** joints with parents, a rest pose and inverse bind matrices; conversions between local and model space, and partial updates.
- **Clips:** keyframe tracks with step, linear and cubic interpolation, looping, and events that fire exactly once per pass, forwards or backwards.
- **Compression:** `CompressedClip` keeps every joint within a chosen distance of the source. A 113 KB test clip packs into 6.9 KB with an error of 0.25 mm.
- **Blending:** crossfades, per-joint masks for layers, additive poses and clips, blends of any number of poses, and inertialized transitions.
- **Blend spaces:** 1D, and 2D with Delaunay triangulation. Clips of different lengths stay in step.
- **State machine:** float, bool and trigger parameters, transitions with conditions and exit times, "any state" transitions, fades that can be interrupted, events and root motion.
- **Inverse kinematics:** two-bone with a pole, FABRIK with joint limits, look-at shared along the spine, and foot placement on uneven ground.
- **Root motion:** exact across loops and turns, extracted from the pose.
- **Skinning:** linear blend and dual quaternion skinning and morph targets on the CPU.
- **Retargeting:** pairs joints by name across naming conventions, and adapts to different rest poses and sizes.
- **Ragdoll binding:** poses to physics bodies and back.
- **Sprites:** sheets from grids or atlases; looping, ping-pong and one-shot animations with events and queues.
- **Tweens:** easing curves, CSS-style Bezier curves, springs, delays, repeats, sequences and callbacks. `PropertyClip` animates any reflected field by its path.
- **Import:** glTF skeletons, clips and morph weights.
- **Render:** GPU dual quaternion skinning (`SkinningSystem::setJointDualQuats`).
- **Geometry:** glTF import and export of animations and morph targets.
- **Tests:** 19 Animation tests, passing on Windows and the Web, and Render tests of dual quaternion skinning on Vulkan and WebGPU. Benchmarks for sampling, blending and skinning.

### Fixed
- **Web test runner:** GPU tests could fail or stop early while the browser was still compiling shaders for the first time. Time limits counted in steps on virtual time ran out in 1 to 2 real seconds; they are now about ten times as long.
  - Threaded test pages could also fall back to running without threads. They now wait until the workers have really started.

## 2026-12-21: Physics module

### Added
- **Shapes:** capsules, convex hulls, triangle meshes, heightfields and compounds.
- **Collision detection:** a dynamic AABB tree, GJK, EPA, SAT, persistent contact manifolds, and continuous collision detection.
- **Solver:** warm starting, islands and sleeping, friction and restitution per material.
- **Joints:** fixed, hinge, ball-and-socket, slider, distance, cone-twist and six-DOF.
- **Filtering, queries and events:** layers and masks, ray casts, shape casts, overlaps, triggers and contact events.
- **Characters, vehicles and ragdolls:** a character controller, wheeled vehicles, and ragdolls whose joints can be driven towards a pose.
- **Cloth and soft bodies:** XPBD with two-way coupling to rigid bodies.
- **2D physics:** `World2D` with circles, capsules, boxes, polygons, segments and chains. It has eight joint types, one-way platforms, sleeping, continuous collision, queries and events.
- **Multithreading and determinism:** simulation on Jobs, with the same result for any number of threads. Clang x64, MSVC x64 and wasm32 give bit-identical results, checked by fixed hashes in the tests.
- **Debug drawing** for 3D and 2D worlds.
- **Benchmarks:** 1000 stacked boxes take 6.3 ms per step on one thread and 2.2 ms on all cores (profile build).

### Fixed
- **Geometry:** `Bvh::raycast` with an unlimited distance reported misses as hits.

## 2026-12-21: Terrain module

### Added
- **Heightfield data and chunking:** heights on a regular grid with chunk rectangles and bounds, dirty-region tracking for incremental uploads, and bilinear resampling.
  - Height, normal and slope queries and ray casts all use the same triangle split as the meshes and the physics collider, so they agree exactly.
- **Holes:** per-cell holes, respected by ray casts, chunk meshes, scattering, the physics collider and the renderer.
- **Procedural generation:** stacked noise layers (fractal simplex or Perlin, ridged, billowed, cellular). Each layer has its own frequency, octaves, domain warp, redistribution exponent, blend mode and height mask. There is also an island-style radial falloff. Results are deterministic per seed.
- **Erosion:**
  - Hydraulic: droplets carve and deposit sediment, deterministic per seed.
  - Thermal: talus-angle weathering that conserves material.
- **Sculpting brushes:** raise/lower, smooth, flatten, noise and stamp (a rotated height image with add, max, min or replace blending), with smooth, linear, sphere or constant falloff. Each brush returns the rectangle it changed.
- **Material layers and splat maps:** up to 8 layers with byte weights that always sum to 255, painted with brushes. `packRgba` gives four layers as an RGBA8 image for the renderer.
- **Auto-material:** layers assigned by height and slope rules with soft transitions; later layers cover earlier ones.
- **Level of detail:** chunk meshes at any level with outward-facing skirts, the error each level introduces, and level selection by screen-space error. A whole-terrain mesh is available for export.
- **Tile streaming:**
  - A compact tile format: 16-bit quantized heights plus hole bits.
  - A streamer loads the tiles around the viewer nearest first, a few per update, within a budget. Far and least recently needed tiles are unloaded, and tiles the source doesn't have are remembered and not requested again.
- **Voxel terrain:** density volumes seeded from a heightfield, edited with spheres and boxes, and carved with 3D noise caves under a roof. They are meshed by chunk with surface nets, which gives closed, smooth surfaces.
- **Foliage and object scattering:** rules with density, minimum spacing, height, slope and splat-layer filters, random rotation and scale, and optional alignment to the ground. Results are deterministic per seed.
- **Roads and splines:** centripetal Catmull-Rom splines sampled by arc length.
  - Road beds are flattened with smoothed grades and blended shoulders.
  - Road ribbons are built as meshes, and roads can be painted into a splat layer.
- **Rivers and lakes:**
  - Rivers carve channels whose water surface never rises downstream, with a water-ribbon mesh.
  - Lakes come from priority-flood depression filling, each with a water level, the samples it covers, its depth and its area.
- **Heightmap import and export:**
  - Formats: RAW 16-bit, RAW 32-bit float, PGM (P5), and PNG (16-bit export; 8- and 16-bit gray, gray+alpha, RGB and RGBA import, all filters).
  - Includes a zlib inflate.
- **Physics heightfield collider:** a heightfield shape for static bodies, with sphere and box contacts, holes and surface queries.
- **Render:** the CDLOD terrain renderer draws painted splat layers (four layers with their own colors and roughness) and discards holes in every pass.
- **Tests:**
  - 11 Terrain tests, passing on Windows and the Web. A test PNG compressed with dynamic Huffman blocks and every filter type checks the inflate path.
  - 2 Physics tests: bodies resting on terrain and falling through holes.
  - A GPU test of splat layers and holes.

## 2026-12-21: Geometry module

### Added
- **Render mesh format:** separate vertex streams (positions, normals, tangents, two UV sets, colors, joints, weights), 32-bit triangle indices and submeshes per material.
  - Validation, bounds and bounding spheres, area and volume, transforms (mirroring keeps the winding), appending.
  - `interleave` packs the streams into any GPU vertex layout (float, half, normalized 8- and 16-bit formats).
- **Normals and tangents:** angle-weighted smooth normals with a crease angle (sharp edges split vertices), flat normals, and tangents with handedness. Also vertex deduplication, unwelding and removal of unused vertices.
- **Editable mesh (half-edge):** polygons of any size with a UV per corner, a material and a smoothing flag per face.
  - Face corners are the half-edges, so connectivity is compact and rebuilt after topology edits.
  - Queries: twins, vertex fans, boundaries, valence, closed and manifold checks, Euler characteristic, face normals, areas and volume.
  - `toMesh` triangulates by ear clipping (concave polygons included), with smoothing groups and tangents.
- **Primitives:** plane, cube, UV sphere, ico sphere, cylinder, cone, torus and capsule, as closed, outward-facing polygon meshes whose UV seams need no duplicate vertices.
- **Modeling operations:** region extrude, inset (with depth), edge bevel (corner caps where three or more beveled edges meet), loop cut, bridge (boundary loops or two faces), weld and merge, and mirror (welding the seam).
- **Booleans:** union, subtract and intersect through BSP trees. The pieces are then welded and T-junctions repaired, so results are closed: a cylinder drilled through a cube comes out as a closed solid with one hole.
- **Catmull-Clark subdivision**, with boundary curves and face-varying UVs.
- **UVs:** unwrapping into charts of similar normal direction, each flattened with least-squares conformal maps (solved by conjugate gradients), then packing. Packing aligns charts to their principal axis and places them with skyline packing and texel padding.
- **Simplification and LODs:**
  - Quadric error metrics with half-edge collapses, so remaining vertices keep their attributes.
  - Checks for flipped triangles and the link condition; UV seams are locked and borders collapse only along themselves.
  - An error bound; LOD chains with `generateLods`.
- **Meshlets:** greedy clustering that prefers triangles adding no vertices, with bounding spheres and normal cones.
- **Vertex cache and fetch optimization:** Forsyth's triangle ordering (average cache miss ratio 0.69 on a shuffled 64x64 grid, from 2.99), vertex reordering by first use, and an ACMR measure.
- **Convex hull** (quickhull) and **convex decomposition**: voxelize the solid, split recursively along the plane that most reduces concavity, and wrap each part in a hull (reduced to a vertex budget).
- **BVH:** binned-SAH build, refit, box queries, and nearest-hit ray casts (with a triangle-mesh helper).
- **glTF 2.0 import and export:**
  - Import from .gltf (external or data-URI buffers) and .glb: every standard attribute, quantized and normalized accessors, triangle strips and fans, materials, embedded or referenced textures, the node hierarchy and skins.
  - Export to .glb, or to .gltf with the buffer embedded.
  - Files a model refers to are loaded through a callback, so the module does not depend on Platform.
- **OBJ import:** positions (with vertex colors), UVs, normals, polygons, negative indices, line continuations, and MTL materials.
- **Render:** `fromGeometry` converts a Geometry mesh into the renderer's vertex layout.
- **Tests:** 17 tests covering every item, passing on Windows and the Web. A shape test checks each primitive for closure and analytic volume, and boolean results are checked against exact volumes.

## 2026-12-21: Render module

### Added
- **Frame graph:** passes declare the textures and buffers they create, read and write. The graph culls unused passes, pools and aliases transient resources, inserts every barrier, and runs async-compute passes on the compute queue; cross-queue work is submitted when a pass first needs it.
- **GPU scene:** mesh pool (shared vertex, index and meshlet buffers, vertex pulling), instances, materials, lights, decals and texture arrays in GPU buffers, uploaded incrementally.
- **Cameras:** perspective and orthographic, reversed Z, an infinite far plane, Halton jitter for temporal anti-aliasing, previous-frame matrices for motion vectors.
- **GPU-driven rendering:**
  - Culling on the GPU: frustum, plus two-phase Hi-Z occlusion (last frame's visible set first, then the rest against this frame's depth pyramid).
  - Indirect draws: compacted behind a GPU count on the desktop, one slot per instance on the Web.
  - Meshlet rendering with task and mesh shaders: meshlets are culled per cluster by frustum and normal cone.
- **Lighting and materials:**
  - Metal/roughness PBR (GGX with correlated Smith visibility), with specular anti-aliasing.
  - Directional, point, spot, sphere-area and rect-area lights.
  - Clustered forward (16x9x24 froxels, assigned on async compute), a deferred path (G-buffer plus compute lighting), and a tile-based deferred path for mobile GPUs: G-buffer and lighting in one render pass through local read, so the G-buffer never leaves tile memory.
- **Shadows:** cascaded sun shadows (stable, texel-snapped), spot and point light shadows in one shadow array, PCF and contact-hardening PCSS filtering, and ray-traced sun shadows (ray queries).
- **Sky, IBL and probes:** physically based atmosphere (transmittance, multiple scattering and sky-view LUTs), image-based lighting (GGX-prefiltered environment, irradiance SH, BRDF LUT), and box-projected reflection probes captured by rendering the scene.
- **Effects:**
  - Ambient occlusion: screen-space, or ray-traced. Reflections: screen-space, or ray-traced.
  - Dynamic diffuse global illumination: ray-traced irradiance probes in a grid around the camera.
  - Transparency (sorted), decals, height fog and froxel volumetric fog with light shafts.
- **Post-processing:** auto exposure (luminance histogram), AgX, ACES and PBR Neutral tonemapping, bloom, temporal anti-aliasing and temporal upscaling, depth of field, motion blur, and color grading (lift, gamma, gain, saturation, contrast, vignette, film grain, chromatic aberration). HDR10 and scRGB output.
- **Render features** (`RenderFeature` hooks for the depth prepass, shadows, opaque and transparent passes):
  - Terrain with CDLOD (morphing levels of detail, per-pixel normals, a slope and height material blend).
  - Foliage: GPU-culled grass blades with wind.
  - Water: Gerstner waves, refraction with depth absorption, Fresnel reflection, sun highlight and foam.
  - GPU particles: simulated in compute, soft billboards, additive or lit.
  - Skinned meshes and morph targets, deformed in compute.
  - Debug drawing: lines, wire shapes, triangles and text, for one frame or a duration.
- **2D:** `SpriteBatch` draws textured, rotated sprites, sorted by layer, one draw per texture run.
- **Scalability:** `RenderSettings` and Low/Medium/High/Ultra presets, limited to what the device supports. Each tier gets its own path: desktop (clustered forward, ray tracing, mesh shaders), mobile (tile-based deferred), Web (WebGPU).
- **Tools:** GPU profiling zones (timestamp queries), debug markers, PNG output and texture readback (blocking, or asynchronous on the Web).
- **Tests:**
  - Windows (Vulkan): 14 tests with 0 validation messages. They cover every path, ray-traced effects, meshlets, the mobile tier, presets, probes, the profiler and every feature. Each saves a PNG for inspection.
  - Web (WebGPU in headless Edge): 2 tests, forward with features and deferred, with 0 GPU errors.

### Fixed
- **WebGPU command replay:** pipelines and bind groups are applied when a draw or dispatch needs them, and only the groups the pipeline uses. WebGPU validates every bind group set in a render pass, so state left over from an earlier pass caused false conflicts.
- **Web runtime:** provides `strlen`, which link-time optimization can call (the Sandbox's Web shipping build failed to link).

## 2026-12-21: RHI module

### Added
- **Devices:** Vulkan 1.3 and WebGPU backends behind opaque handles. Desktop, Mobile and Web tiers (`maxTier` caps the tier for testing), headless devices, HDR swapchain selection, device loss with fault information and breadcrumbs.
- **Queues:** graphics, compute and transfer queues with timeline semaphores. Uploads go through a staging ring on the transfer queue; transient allocations serve per-frame data.
- **Memory:** a TLSF GPU allocator, dedicated allocations for large resources, and deferred destruction that waits for the GPU and for command lists not yet submitted.
- **Resources:** buffers, textures (2D, 3D, cube, arrays, mips, multisampling), views and samplers.
- **Binding:** bind groups, plus a bindless heap of textures, storage images, samplers and buffers on the desktop.
- **Pipelines:** graphics, compute, mesh-shader and ray-tracing pipelines, with specialization constants, layouts checked against SPIR-V reflection, and a pipeline cache.
- **Commands:** command lists recorded on any thread, barriers from resource states, and dynamic rendering. Dynamic rendering covers load and store operations, resolves, local read (tile memory) and transient attachments. Draws can be direct, indirect or indirect with a GPU count. Copies and mip generation are included.
- **Queries and debugging:** timestamps, occlusion and pipeline statistics; debug markers and NVIDIA checkpoints.
- **Ray tracing:** acceleration structures (BLAS and TLAS) and ray queries.
- **WebGPU:** command lists are recorded as word streams and replayed in JavaScript on submit. The device is acquired before `main`; WGSL is generated offline from the same Slang sources.
- **Tests:** 20 Vulkan tests (with validation) and the WebGPU tests in headless Edge.

## 2026-12-20: Input module

### Added
- **Controls (device abstraction):**
  - A `Control` names one input on any device: a key, a mouse button or axis (position, motion, wheel), a gamepad button or axis (on any pad or a specific one), a touch gesture, or a part of an on-screen control.
  - Every control has a readable name (`Keyboard/W`, `Gamepad2/LeftX`, `Touch/SwipeUp`, `Virtual/0/X`); `controlName` and `parseControl` convert both ways.
  - `InputSystem` keeps per-frame device state from platform events and gamepad polling: `value`, `down`, `pressed`, `released` for any control. A key tapped and released between two updates still counts for that frame. Losing focus releases everything held.
  - `simulateGamepad` supplies a gamepad slot instead of the hardware, for tests, remote play and bots.
- **Actions and bindings:**
  - Action types: Button, Axis, Vector2. State each frame: `down`, `pressed`, `released`, `value`, `vector`, `heldSeconds`.
  - Bindings: single control, 1D composite (negative/positive), 2D composite (up/down/left/right, diagonals normalized), and stick (x/y). A binding can require key modifiers (for example Ctrl+S).
  - When several bindings are active, the strongest one drives the action.
- **Processors:** dead zone (per axis, with an outer edge), radial dead zone, scale (sensitivity), invert, response curve, clamp and normalize. Up to four per binding, applied in order.
- **Layered contexts:** each context has a priority and can be enabled or disabled. A context that consumes input hides the controls it used from lower contexts; a blocking context silences everything below it. Actions in disabled or blocked contexts release cleanly.
- **Touch gestures:** tap, double tap, long press, swipe (four directions, with vector and speed), plus two-finger pinch, rotate and pan. Thresholds are in `GestureSettings`, and every gesture is also bindable as a control.
- **Virtual on-screen controls:** joysticks (fixed or floating, with knob travel) and buttons. A finger that starts on a control belongs to it and is kept out of gesture recognition. Optional mouse emulation for testing on the desktop.
- **Rebinding and saved bindings:**
  - `startRebind` listens for the next key, mouse button, gamepad button or axis on the allowed devices. It waits for the confirm key to be released first; Escape cancels.
  - `findConflicts` lists actions already using a control.
  - `saveBindings` / `loadBindings` store every binding as readable text (`gameplay/move/0 = composite2d Keyboard/W Keyboard/S Keyboard/A Keyboard/D`). Processors stay as the game defines them.
- **Rumble / haptics:** effects with low- and high-frequency strength, duration (or until stopped), and attack and release envelopes, for one gamepad or all. The strongest effect per motor wins, scaled by a global intensity setting. The hardware is updated only on changes.
- **Recording and playback:** records raw events, gamepad states and time steps per frame. Playback reproduces identical action states and supplies the recorded time step, ignoring live input. Recordings save to and load from bytes.
- **Tests and benchmarks:**
  - 17 tests, from control names to a 120-frame record-and-replay that must match exactly. They pass on Windows (debug, development, profile, clang-cl) and the Web (wasm32, wasm64, threads).
  - 2 benchmarks. Profile build: 2.5 µs per update for 64 actions in four layered contexts, with no allocations once warm; about 4 ns per event.

### Changed
- **Sandbox:** the Gravity demo reads input through actions. Drop, reset, drop height and bounce now also work from a gamepad (A, Y, D-pad, X) and touch (tap, double tap, swipe up or down). Holding a height control repeats.

## 2026-12-20: ECS module

### Added
- **Entities:** 32-bit index plus generation, so stale handles never refer to a newer entity. The entity table is paged and never moves, so ids can be reserved from any thread.
- **Components:**
  - A process-wide registry shared by all worlds, filled on first use, up to 1024 types.
  - Per type: size, alignment, relocation and copy functions, and reflection. Tags (empty types) have no storage.
- **Archetype storage (SoA):**
  - 16 KiB chunks hold one contiguous array per component, plus per-row added and changed ticks.
  - Rows stay packed: a removal moves the archetype's last row into the hole.
  - Add and remove move entities along cached archetype-graph edges.
- **Queries:**
  - Terms: `read`, `write`, `with`, `without`, `optional`, `changed`, `added`, `includePrefabs`.
  - Matching archetypes are cached and refreshed when new archetypes appear.
  - Iteration: typed `each<...>`, chunk-level `eachChunk`, and parallel versions on the job system.
- **Change detection:** world ticks are stamped on add and on write access. Each query, and each system, sees the changes made since it last ran.
- **Systems:**
  - `SystemDesc` declares component and resource access; `Schedule` builds a task graph on the job system.
  - Conflicting systems keep their registration order; the rest run in parallel.
  - Exclusive and main-thread systems are supported.
- **Command buffers:** create (reserving the id immediately), destroy, add, remove, setParent and instantiate. They are thread-safe to record into, applied in order, and each system has its own, applied in registration order.
- **Resources and events:**
  - Resources are one value per world.
  - Events last two updates, so each reader sees each event once.
- **Hierarchy and transforms:**
  - `Parent` and `Children` with `setParent`, `removeParent`, cycle refusal, `destroy` (children become roots) and `destroyRecursive`.
  - `propagateTransforms` computes `WorldTransform` (`Mat3x4`) from `LocalTransform` down the hierarchy, subtrees in parallel.
- **Prefabs and worlds:**
  - The `Prefab` tag hides an entity from queries; `instantiate` copies it with its children, from this world or another one.
  - Any number of worlds can exist side by side.
- **World serialization:**
  - Binary, with a schema per component type: fields are matched by name and widened where compatible; new fields keep their defaults; removed fields and unknown types are skipped.
  - Entity references are remapped; hierarchy sibling order is kept; resources are saved.
  - Custom save/load hooks for types reflection cannot describe; `excludeFromSerialization` for runtime-only types.
- **Math:** reflection for `Vec2`, `Vec3`, `Vec4`, `Quat`, `Transform` and `LinearColor` (`MathReflection.h`).
- **Tests and benchmarks:**
  - 17 ECS tests, including schema evolution, prefabs across worlds, parallel scheduling, and 20,000 random operations checked against a model. 30 repeated optimized runs had no failures.
  - 6 benchmarks. Profile build: about 2.7 ns per entity to update a million entities, memory-bandwidth bound; 58 ns per create+destroy pair; 35 ns per component add or remove; 5 ns per random `get`.

### Changed
- Core containers (`Array`, `String`, `HashMap`, `HashSet`, `SmallArray`, `Deque`, `SlotMap`, `SparseSet`, `SparseMap`, `DynamicBitSet`, `BinaryWriter`, `JsonDocument`) now have a non-explicit default constructor. Structs holding them can be initialized with `{}`. Passing an allocator is still explicit.

## 2026-12-20: Jobs module

### Added
- **Job system:**
  - Worker threads: one per extra logical processor, with the main thread as worker 0.
  - Each worker has Chase-Lev work-stealing deques per priority (High, Normal, Low). Jobs from outside the workers go to shared injection queues.
- **Execution modes** (jobs never depend on which one runs them):
  - **Fibers:** the desktop default, with a fiber pool (256 by default). A waiting job is parked and resumed by any worker once its counter is reached. On worker threads a fiber that finishes runs the next queued job itself.
  - **Threads:** the non-fiber mode, used on the Web. A waiting thread runs other jobs meanwhile.
  - **Single-threaded fallback:** with no worker threads, the main thread runs jobs while it waits and in `runMainThreadJobs()`.
- **Synchronization and waiting:**
  - `Counter` with `waitForCounter`, `JobEvent`, and `yield`.
  - `JobMutex`, a fiber-safe lock: a job that cannot take it yields instead of blocking its thread.
- **Building blocks:**
  - `parallelFor`; `TaskGraph` with dependencies, reusable, with cycle detection.
  - Main-thread-only jobs, which also resume on the main thread after waits.
  - An IO thread (`submitIo`, `loadFile`); on the Web, IO jobs run on the main thread.
  - `FramePipeline` overlaps stages of consecutive frames, with a set number of frames in flight.
- **Profiler integration:** each job slice is a profiler zone named after the job; worker threads are named.
- **Wake-ups:**
  - New work wakes one sleeping worker, and a worker that finds more waiting wakes the next.
  - Idle threads spin briefly before sleeping.
  - Threads waiting on a counter sleep on that counter.
- **Sandbox:** starts the job system. The Gravity demo steps its four physics worlds in parallel.
- **Tests and benchmarks:**
  - 13 Jobs tests, run in each mode: fibers and threads, multi-threaded and single-threaded. They include work stealing, nested waits, priorities, frame overlap, profiler zones and a randomized stress test. 100 repeated optimized runs had no failures.
  - 5 benchmarks.
  - Profile build, 16 logical processors: about 200 ns per empty job in fiber mode and 270 ns in thread mode, with `parallelFor` at 4.6× a serial loop.
- Core: `Atomic::fetchOr` and `fetchAnd`.

## 2026-12-20: Platform layer for Windows and the Web

Linux and Android backends are deferred. Until they exist, the Platform module is built only for Windows and the Web.

### Added
- **Threads:**
  - `Thread` (name, priority, affinity) and thread-local storage slots.
  - A futex: WaitOnAddress on Windows, `memory.atomic.wait32` on the Web.
  - `Mutex`, `ConditionVariable` and `Semaphore`, all built on the futex. They take a few bytes, need no setup, and never allocate.
- **Fibers:** hand-written context switches for x64 and ARM64. On Windows they also swap the TEB stack bounds. Stacks have a guard page. A switch round trip takes 24 ns.
- **System information:**
  - CPU: vendor, brand, cores (including efficiency cores), caches and SIMD features.
  - Memory, power and battery, OS version, and `crossOriginIsolated()`.
- **File system:**
  - Paths: UTF-8 with `/` separators; normalize, join, relative, extension.
  - `File`, whole-file helpers and atomic writes; file info, directories, copy, move.
  - `DirectoryIterator` and `walkDirectory`, `MappedFile`, known folders (user data, cache, temp, documents, executable).
  - `FileWatcher`: ReadDirectoryChangesW on Windows, exact change tracking on the Web.
- **Async IO:**
  - `AsyncFile` on an IO completion port, published by `pollAsyncIo`.
  - `AsyncLoad` loads a whole file: from disk on desktop, from memory or `fetch` on the Web.
- **The Web file system:**
  - The same synchronous API runs on an in-memory file system.
  - `/persistent` is saved to and loaded from OPFS, with IndexedDB as the fallback.
- **Windows and input:**
  - Multiple windows, with events tagged by window.
  - Windowed, borderless and fullscreen modes; minimize, maximize, focus.
  - Cursor shapes, plus hidden and locked cursor modes; the clipboard.
  - Text input with IME composition events.
  - Raw mouse motion, touch and pen (WM_POINTER), more keys, modifier state, X1/X2 buttons, horizontal wheel, mouse enter and leave.
  - Gamepads: XInput on Windows, the Gamepad API on the Web; rumble.
- **Audio output device:**
  - Windows: WASAPI shared mode, event-driven, on a Pro Audio thread. It reopens on the new default device when the old one disappears.
  - Web: an AudioWorklet fed from the main thread.
- **Crash handler:**
  - Windows: a stack trace with function, file and line through DbgHelp and the .pdb, plus a minidump in `<Cache>/Crashes`.
  - Web: the browser's stack trace, and an `onCrash` hook.
  - `captureStackTrace`, `symbolizeAddress`, `currentStackTrace`.
- **Applications and embedding:**
  - `beginApplication`, `tickApplication` and `endApplication` let a host drive frames. `runApplication` is built on them and publishes async IO every frame.
  - A C embedding interface: `ntEmbedStart`, `ntEmbedFrame`, `ntEmbedResize`, `ntEmbedStop`, `ntEmbedSetCVar`. Register the application with `NT_EMBEDDABLE_APPLICATION`.
  - Windows can be created inside a parent window.
- **The Web as an application platform:**
  - Canvases are bound by id, from the loader's `canvas` option, or created. They are sized with `devicePixelRatio` through ResizeObserver.
  - Input: keyboard (by physical key), pointer, wheel and touch events, Pointer Lock, the Fullscreen API.
  - Page visibility, the clipboard, IME text input through a hidden textarea.
  - A `requestAnimationFrame` frame loop: `runApplication` does not return on the Web.
  - Exports `nt_initialize`, `nt_frame`, `nt_alloc`, `nt_free` and `nt_embed_*`; `module.embed` wrappers in the loader.
- **Web threads:**
  - New presets `web-wasm32-threads-debug` and `-shipping`, with shared memory, atomics and TLS.
  - The loader starts a pool of Web Workers before `main()`; each instantiates the module on the shared memory.
  - The loader exports `requiresCrossOriginIsolation`; the threaded build needs COOP/COEP headers.
- **Web runtime:**
  - The loader is now split into feature files under `CMake/Web/Features`.
  - Crashes (traps) are reported with the browser's stack trace and end the program with exit code 134.
  - `run()` returns `undefined` while a frame loop runs; `exited` resolves with the exit code.
- **Test framework:** `NT_ASYNC_TEST` for work that completes across frames, with `NT_REQUIRE_ASYNC`. On the Web these tests run from the frame loop.
- **Sandbox:**
  - A Platform demo shows live input, window, audio and system state. Keys F1–F9 exercise text input, the clipboard, cursor lock, fullscreen, borderless, a test tone and rumble.
  - The Sandbox installs the crash handler.
- **Tests and benchmarks:**
  - 27 Platform tests on Windows and 25 on the Web.
  - Some tests are real end to end: a child process crashes on purpose and its report and minidump are checked; WASAPI and the AudioWorklet play; real Web Worker threads run.
  - 4 Platform benchmarks.

### Changed
- Core `String` gains `String == String` and `String == const char*` comparisons. Without them, C++20 reports those comparisons as ambiguous.
- Web test runs use a longer virtual-time budget and three browser switches: autoplay without a gesture, `SharedArrayBuffer` on `file://` pages, and timer-driven frames.

## 2026-12-20: Math module complete

### Added
- **Trigonometry** in double precision with no C math library: `sin`, `cos`, `tan`, `sinCos`, `asin`, `acos`, `atan`, `atan2`, with f32 wrappers.
  - Cody-Waite reduction against a four-part π/2 (about 150 bits), so results near multiples of π/2 stay accurate (for example, `sin(π)` is exact).
  - Scalar helpers: `trunc`, `roundEven`, `fract`, `modulo`, `saturate`, `smoothstep`, `remap`, `wrapAngle`, `isNan`, `isInfinite`, `isFinite`.
- **SIMD:** `nt::simd` provides `f32x4`, `i32x4`, `mask4`, `f32x8` and `mask8`.
  - Backends: SSE4.2/AVX2 (FMA where available), NEON and WebAssembly SIMD128, plus the scalar reference `nt::simdscalar`.
  - Without native 8-wide registers, `f32x8` is a pair of 4-wide registers.
  - `NT_SIMD_FORCE_SCALAR` selects the scalar backend.
- **Wide SoA math** (`Vec3x4`, `Vec3x8`):
  - dot, cross, normalize, lerp, min, max, select
  - affine transforms
  - one ray against a batch of spheres, points-in-box tests
- **Vectors and matrices:**
  - integer vectors (`Vec2i/3i/4i`, `Vec2u/3u/4u`)
  - `Mat3`, `Mat4` and the 48-byte affine `Mat3x4`, with inverses, determinants and rotations
  - `orthonormalBasis`
- **Rotations and transforms:**
  - `Quat`: axis-angle, from-to, look rotation, from-matrix (Shepperd), slerp and nlerp
  - Euler angles in all six orders, with gimbal-lock handling
  - `Transform` (translation, rotation, scale)
  - `DualQuat`, with dual-quaternion blending for skinning
- **Projections:** reversed-Z perspective (finite and infinite far plane), reversed-Z orthographic, and `lookAt`. Depth range is [0, 1] with near at 1; clip space is y-up.
- **Primitives:** `Ray`, `Segment`, `Plane`, `Sphere`, `Aabb`, `Obb`, `Capsule`, `Triangle`, `Frustum`. `Frustum::fromMatrix` extracts the planes, including with an infinite far plane.
- **Queries:**
  - `raycast` against planes, spheres, boxes, OBBs, capsules and triangles (Möller–Trumbore); `raycastInverse` for one ray against many boxes
  - `overlaps` for sphere, box, OBB (separating axes), capsule, triangle (Akenine-Möller) and plane pairs
  - plane and frustum classification
  - closest points and distances (point–triangle, segment–segment and others)
- **Half floats:** IEEE binary16 conversion with round-to-nearest-even. It is exhaustively tested; bulk conversion uses F16C where available.
- **Packing:**
  - unorm/snorm 4×8 and 2×16, half 2×16, 10:10:10:2
  - octahedral normals in 16 and 32 bits
- **Color:** HSV conversion, `colorFromHex`, `colorFromHsv`, `luminance`, `lerp`, `premultiplied`.
- **Noise:** seeded Perlin and simplex noise (2D and 3D), Worley F1/F2, and fBm, ridged and turbulence fractals over any noise function.
- **Curves:**
  - quadratic and cubic Bézier, with derivatives and splitting
  - Hermite
  - uniform and centripetal Catmull-Rom
- **Random distributions:**
  - circle, disk, sphere, ball, hemisphere, cosine-weighted hemisphere
  - cone, triangle
  - normal (Box-Muller), exponential
- **Benchmark harness** (Test module):
  - `NT_BENCHMARK` with `state.keepRunning()`, automatic iteration calibration, best and median timings, and throughput.
  - Options: `--filter`, `--list`, `--quick`.
  - A module's `Benchmarks/` folder builds `<Module>Benchmarks`. CTest runs it with `--quick`.
- **Math tests and benchmarks:**
  - 44 new tests (50 in total), including native SIMD against the scalar reference on every backend that runs here, and brute-force cross-checks for the OBB and closest-point queries.
  - 17 benchmarks.

### Changed
- All builds use `-ffp-contract=off`. Without it, the compiler fuses `a*b+c` into FMA on x64 and ARM64 but not on WebAssembly, and float results differ between platforms. Explicit fused operations (`simd::madd`) still fuse.

## 2026-12-20: Sandbox demo selector

### Added
- **Sandbox demo selector:**
  - The start screen lists every demo.
  - Keyboard: ↑/↓ or W/S to select, Enter or Space to launch, 1–9 to launch directly, Esc to quit.
  - Mouse: hover to select, click to launch, wheel to move the selection.
  - Esc in a demo returns to the selector; P starts and stops a profiler capture anywhere.
- **Sandbox structure:**
  - `SandboxApp` owns the window, GPU device and renderer.
  - Demos implement `Demo` (`onStart`, `onStop`, `onEvent`, `onUpdate`, `onRender`, optional `setAutorun`) and are listed in `DemoRegistry.cpp` in selector order.
  - New options: `--demo=<name>` starts a demo directly, `--list-demos` prints them, and `--autorun` now applies to the chosen demo. PGO training uses `--demo=gravity --autorun=20`.
- **Gravity demo** on-screen display: planet names, g values, measured and theoretical fall times, the live simulation clock, and a key-help line (these replace the window-title readout).
- **Render:**
  - built-in 5×7 bitmap font (`drawText`, `measureText`): printable ASCII plus ² · — … ° ↑ ↓ ← →, drawn as merged pixel runs with the shape renderer, no textures
  - `ShapeRenderer2D` supports several batches per frame (`beginFrame`) and a screen-space mode in pixels (`beginScreen`)
- **Platform:** mouse move, button and wheel events.

### Changed
- Windows are sized to fit the primary monitor's work area (keeping the aspect ratio) and centered.
- `runApplication` creates the window hidden and shows it after `onInit`, so no blank window appears while the GPU device starts.

## 2026-12-20: Core module complete

### Added
- **Utilities:**
  - `Optional`
  - `FunctionRef` (non-owning) and `Delegate` (owning, inline storage, never allocates)
  - `UniquePtr` (allocator-aware)
  - `ScopeGuard` and `NT_DEFER`
  - `NT_ENUM_FLAGS`
  - type names and IDs without RTTI (`typeName<T>()`, `typeIdOf<T>()`)
- **Hashing:** `hash64` (the xxHash64 algorithm, matching reference vectors), compile-time FNV-1a (`NT_HASH`), `crc32`, and a `Hasher<T>` customization point.
- **Containers:**
  - `FixedArray`, `SmallArray`
  - `HashMap` and `HashSet` (Robin Hood open addressing with backward-shift deletion; heterogeneous lookup)
  - `Deque` and `Queue`, `RingBuffer`
  - `BitSet` and `DynamicBitSet`
  - `SparseSet` and `SparseMap`
  - `SlotMap` with generational `Handle`s
  - `IntrusiveList`
- **Algorithms:** introsort `sort`, `insertionSort`, `isSorted`, `lowerBound`, `upperBound`, `binarySearch`, `find`, `findIf`, `reverse`.
- **Strings:** `StringView`, `String` (small-string optimization, allocator-aware, formatting), `Name` (thread-safe interning), and UTF-8/16/32 transcoding with strict validation.
- **Numbers:**
  - integer parsing with overflow detection
  - **correctly rounded** float parsing (`parseF64`, `parseF32`)
  - **shortest round-trip** float printing (`printShortest`), all built on an exact decimal implementation
  - Verified against the C runtime for 20,000 random doubles on both llvm-mingw (UCRT) and the MSVC runtime.
- **Memory:**
  - `LinearAllocator` (fixed or growing, with mark and rewind)
  - `StackAllocator`, `PoolAllocator` and `ObjectPool`, `FrameAllocator`
  - `TaggedHeap` and `TaggedAllocator`
  - `TrackingAllocator` (usage statistics, leak reports, double-free and size-mismatch checks)
  - `heapStats()` for the global heap
- **Time and random:**
  - `Duration`, `Instant`, `Stopwatch` and `currentThreadId()` on Windows, Linux and Web (the loader gains a `now` import)
  - `SplitMix64`, `Pcg32` (matches the reference sequence) and `Xoshiro256` (the default `Random`), with unbiased ranges
- **Reflection:** `TypeInfo`, `FieldInfo`, `EnumValue` and `Attribute` (`range`, `tooltip`, `displayName`, `units`, `hidden`), via the `NT_REFLECT_STRUCT_*`, `NT_REFLECT_FIELD` and `NT_REFLECT_ENUM_*` macros.
- **Serialization:**
  - `BinaryWriter` and `BinaryReader` (little-endian, LEB128 and zigzag varints, length-prefixed strings, safe end-of-data handling)
  - JSON: `JsonDocument` parser (full RFC 8259, `\u` surrogate pairs, error line and column), `JsonWriter` (compact or pretty), and reflection-driven `writeJson` / `readJson`
- **Console variables:** `CVar<bool | integer | float | String>` with flags, change callbacks, `findCVar`, `setCVar` and `forEachCVar`.
- **Command line:** `CommandLine` (`--flag`, `--name=value`, `-x`, `--`, positional arguments, `+cvar=value` assignments, typed getters).
- **Profiler:** CPU zones (`NT_PROFILE_ZONE`, `NT_PROFILE_FUNCTION`), per-thread event buffers, frame markers, plots and counters, capture start and stop, per-zone statistics, and binary capture save and load. Compiled out of Shipping builds.
- **Sandbox:** uses `CommandLine` (`--autorun=<seconds>`, `+sandbox.dropHeight=<m>`, `+sandbox.bounce=<bool>`), console variables for drop height and bouncing, profiler zones, and a **P** key that captures a profile and logs the slowest zones.
- **Tests:** 65 Core tests (64 on the Web; one compares against the C runtime and runs natively only). All pass with llvm-mingw, clang-cl + MSVC, wasm32 and wasm64.

### Changed
- `String.h` keeps the C-string helpers and adds the owning `String`. `parseU32(const char*)` moved to `Number.h` as `parseU32(StringView, u32&, base)`.
- `formatString` now formats `%f`, `%e` and `%g` exactly from the decimal expansion of the value, matching a correctly rounding `printf` at any precision (up to 340 digits).
- The Platform timer (`ticks`, `secondsNow`) now reads the Core monotonic clock.

## 2026-12-20: Build & Infrastructure toolchains, and engine code free of the C/C++ libraries

### Added
- **Toolchains and presets:**
  - Windows ARM64 (llvm-mingw cross-build).
  - Web wasm32 and wasm64 (official LLVM, freestanding).
  - Windows x64 clang-cl + MSVC check build (Visual Studio 2022 generator, ClangCL toolset).
  - Linux x64 and ARM64 toolchain files and presets. Not yet tested; for CI.
  - Linux-hosted Web presets, also for CI.
- **Web packaging** (`nt_web_package`): every WebAssembly executable gets an ES-module loader (`loadNothonics`), TypeScript definitions, an HTML page and, for tests, a self-contained `.test.html`.
- **Headless browser tests:** CTest runs Web test pages in Edge or Chrome (`nt_add_web_test`). All suites pass in wasm32 and wasm64.
- **Profile-guided optimization:**
  - `NT_PGO` (Generate/Use), the `windows-x64-shipping-pgo-generate` and `windows-x64-shipping-pgo` presets, and the `nt_pgo_train` target, which runs `Sandbox --autorun=20` and merges `Profiles/Windows-x64.profdata`.
  - The Sandbox gains `--autorun=<seconds>`.
- **CI:** `.github/workflows/ci.yml` covers Windows x64 (Debug, Development, Shipping, plus the ARM64 cross-build), the clang-cl check build, Linux x64 and ARM64, and Web wasm32 and wasm64 with headless Chrome. It has not run yet; the repository isn't on GitHub.
- **Core runtime**, replacing all C runtime and C++ standard library use in engine code:
  - fundamental types from compiler macros, `TypeTraits.h` (traits, `move`, `forward`, `bitCast`), `New.h` (tagged placement new), `Memory.h`, `Span`, `Atomic` and `SpinLock`, and `String.h`
  - `formatString` (printf-compatible: flags, width, precision, length modifiers, `d i u x X o c s p f F e E g G`)
  - `Console` output
  - `VirtualMemory` (reserve, commit, decommit, release on Windows, Linux and Web)
  - a TLSF general-purpose heap over OS pages, with direct page mapping for large allocations
  - the WebAssembly runtime (memory functions, `nt_main` entry, `__cxa` stubs)
- **Math:** `exp`, `ln`, `log2` and `pow` implemented in the engine, so results are identical on every platform.
- **Tests:** formatter, Span, String, Atomic, virtual memory, TLSF (including a randomized stress test), heap, and transcendental functions. 37 tests in total.

### Changed
- `Array` no longer has an `std::initializer_list` constructor. Use `pushAll(...)` instead.
- The Windows x64 toolchain uses llvm-mingw's target-prefixed driver names, so another Clang on PATH is never picked up.
- Platform, RHI, Render and the Sandbox build only where an application backend exists (Windows for now). Every platform builds the remaining modules and their tests.
- The VS Code debug launch disables third-party implicit Vulkan layers (`VK_LOADER_LAYERS_DISABLE=~implicit~`). With them disabled, validation reports nothing; the framebuffer errors and the leaked semaphores seen at shutdown came from overlay layers installed on the development PC.

### Environment
- Installed LLVM 23.1.7 (official release) and Visual Studio Build Tools 2022 17.14.47 with clang-cl.

## 2026-12-20: First milestone, gravity demo

### Added
- **Sandbox gravity demo.** Balls drop simultaneously onto platforms on the Moon, Mars, Earth and Jupiter. Each lane's gravity comes from the body's mass and radius (g = GM/r²). The simulation runs in SI units in real time, and each lane reports its measured fall time against the vacuum prediction t = √(2h/g). Measured times match theory within 0.01 ms in Debug and Shipping builds. Keys: Space drop, R reset, Up/Down height, B bounce, Esc quit.
- **Build system:** root `CMakeLists.txt` and `CMakePresets.json` (Windows x64: Debug, Development, Profile, Shipping with ThinLTO); llvm-mingw toolchain file; build trees in `%LOCALAPPDATA%\Nothonics\build` (outside OneDrive); shared compiler flags (`-Werror`, no exceptions or RTTI, `x86-64-v3`, CodeView/PDB); `nt_add_module` (static or header-only modules, per-platform and per-GPU-backend source folders, automatic test executables registered with CTest); `nt_add_shaders` (Slang to validated SPIR-V embedded as C++ headers, plus WGSL).
- **Core:** config and platform detection, fixed-width types, assertions with a pluggable handler, logging with sinks, `Result<T>`, allocator interface with the default heap, `Array<T>`.
- **Math:** scalar helpers, `Vec2` / `Vec3` / `Vec4`, sRGB / linear color.
- **Platform (Windows):** Win32 window with DPI awareness and an event queue, Raw Input keyboard, high-resolution timer, dynamic libraries, debugger output, Vulkan surface creation, and an application runner that calls the app once per frame.
- **RHI (Vulkan):** runtime-loaded Vulkan, instance with validation and debug messenger, GPU selection (Vulkan 1.3, dynamic rendering, synchronization2, shader draw parameters), swapchain with resize handling, two frames in flight, buffers, graphics pipelines with push constants, command recording.
- **Render:** `Camera2D` and `ShapeRenderer2D` (instanced, anti-aliased circles and rectangles in one draw call).
- **Physics:** `World` with static, kinematic and dynamic bodies; exact constant-acceleration integration; sphere and axis-aligned box shapes; contact detection, restitution and penetration correction; celestial body data with surface gravity, free-fall time and speed, and impact-time recovery between steps.
- **Gameplay:** `FixedTimestep`.
- **Test:** in-house test framework (registration, expectations, filtering runner, console output); 23 tests across Core, Math, Physics and Gameplay.
- **Tooling:** `.clang-format`, `.clang-tidy`, `.clangd`, VS Code `tasks.json` and `launch.json`.

### Changed
- `.vscode/settings.json`: CMake Tools copies `compile_commands.json` to the repository root for clangd.
- `.gitkeep` placeholders removed from folders that now contain files.

## 2026-12-20: Planning and setup

### Changed
- Added **Web** (WebAssembly + WebGPU) as a target platform. The RHI now has two backends (Vulkan, WebGPU); Slang also outputs WGSL; Math gains a SIMD128 backend; the job system gains non-fiber and single-threaded modes; the engine uses a per-frame callback model and can be embedded in a host web app. `TECH_STACK.md`, `ENGINE_CHECKLIST.md` and `README.md` updated to match.

### Added
- `ENGINE_CHECKLIST.md`: checklist of every engine part to build.
- Engine modules Navigation, Network and Gameplay.
- Repository layout: `Nothonics/` (engine) with 19 module folders, CMake, Shaders, Editor and Tools; `Sandbox/` (sample app) with Host, Game, Shaders and Assets.
- `README.md`: repository layout and module guide.
- `TECH_STACK.md`: technology decision record (stack locked).
- VS Code workspace settings and recommended extensions.
- `.gitignore` and `.gitattributes`.

### Environment
- Installed llvm-mingw 23.1.8, CMake 4.4.4, Ninja 1.13.2, Vulkan SDK 1.4.370.0 and RenderDoc 1.47.0.
- Installed the VS Code extensions clangd, CMake Tools, C/C++, CodeLLDB and Slang.
- Verified the toolchain with a C++23 + Vulkan + Slang smoke test.
