# Motion from a video

`video.cjs` turns an ordinary video of one person, filmed with a phone, into a clip for the engine's people, in the same
form as the clips that come from recorded motion.

    node videofetch.cjs                     once: brings the pose finder into Sources/pose (115 MB, not part of the repository)
    node video.cjs lunge.mp4 Sword_Lunge    writes Video/Sword_Lunge.json, and says what looked unreliable
    node convert.cjs                        puts every clip of Video/ into Human.motions, beside the others

Nothing of a video leaves the computer: the pose finder runs here, in Chrome without a window.

## How to film

- **One person**, with the **whole body in the picture** all the time, feet and hands too, and some room around it. The
  body should fill half of the height of the picture or more.
- The **camera stands still**: on a tripod, or leaning against something. It is how the tool knows which foot stands.
  About hip to chest high, roughly level, three to five meters away.
- From **three quarters in front**: both arms and both legs should be seen most of the time. Straight from the side
  hides the far arm and leg behind the body, and their motion is then a guess.
- **Even light**, no hard shadow on the floor, clothes that stand out from the background, legs that stand out from the
  floor. Wide clothes, skirts and coats hide the joints.
- A **bare, level floor**. The person stands on it: whoever sits, lies or hangs on something is measured badly.
- Begin and end standing still for a moment. For a loop, do the motion several times and cut one round out of the middle.
- 30 frames a second or more, and a short time for each frame (plenty of light), so that fast hands are not smeared.
- Chrome has to be able to play the file: MP4 with H.264, or WebM. Phones often film in HEVC: export "most compatible",
  or give a folder of numbered pictures instead of a video (`--fps=` says how many are a second).

## The options

| | |
|---|---|
| `--from=1.5 --to=4` | The part of the video that becomes the clip, in seconds |
| `--loop` | The clip goes round. The two cuts are moved by up to a fifth of a second to where the body is most alike, and what is still missing is spread over the round |
| `--travel` | The character goes along with the body (a clip that moves, like those called `_RM`). Without it the character stays where the body stood at the beginning, and the body moves away from it and back |
| `--spot` | With `--loop`, for walks and runs: the going is taken out, and the clip says how fast it was, as the other walks do. It begins as the left foot comes down |
| `--tilt=10 --roll=0` | Which way is up, as degrees that a camera looks down and leans, instead of finding it. See below |
| `--fov=62` | The angle that the longer side of the picture takes in. 62 fits the main camera of most phones. It matters when the body is near the camera or comes towards it |
| `--smooth=1` | 2 holds the points stiller and slows fast moves down, 0.5 lets more through |
| `--face=0` | Degrees to turn the clip to the left. A clip looks ahead where the hips and shoulders looked in its first frame |
| `--fps=30` | For a folder of pictures |
| `--sources=<folder>` | Where `videofetch.cjs` has put the pose finder, if not in `Sources/` (as for `fetch.cjs` and `convert.cjs`) |
| `--out=<file>` | Instead of `Video/<name>.json` |
| `--try=<file>` | Also writes a whole file of motions with this clip in it, for looking at it before it is added |
| `--again`, `--gpu` | Finds the body anew (the points of a video are kept, so that other options are tried in a second); lets the model run on the graphics card |

What it prints: how long the clip is and what the character does in it, in how many frames the body was found, which way
it took for up and why, how much of the time each foot is on the ground, and, marked with `!`, everything that makes the
result less sure: frames in which the body was lost and how they were filled, limbs that were hidden, a body that is small
in the picture or leaves it, a floor that had to be guessed, a leg that could not reach its foot, a loop that does not close.

**Which way is up.** The tool finds it from how the body keeps its balance over its feet, and, when somebody walks far
enough, from the ground under them. That is right for whoever stands, bends, steps or walks, and wrong for whoever sits,
lies, leans on something or starts to sprint. The pose finder also sees every body a little from above, whatever the
camera did: for a level camera the tool says 5 to 13 degrees, and that is what makes the result stand upright. So leave
it to the tool, and if the character leans in the result, give `--tilt` a few degrees more or less than it printed.

## Looking at a clip

`--try=C:/Temp/Try.motions` writes all motions and the new one into a file of their own. The desktop program of a game that
has the stage message `motion` (Adventures: `native/README.md`) plays it on a character without anything being added:

    {"do":"motion","id":"a","clip":"Sword_Lunge","file":"C:/Temp/Try.motions"}

## How it works

1. `videopose.cjs` starts Chrome, which draws frame after frame of the video and gives it to the pose finder: 33 points of
   the body, in the picture and, guessed by a model of a human body, in meters around the hips.
2. `videosolve.cjs` puts the points into the room. Where a point is in the picture is found well, to a few centimeters;
   that says in which direction from the camera it lies. How far away the body is follows from its size in the picture.
   Only how much nearer or farther each point is than the hips is taken from the model. Frames in which the body was lost
   are filled from their neighbors, and all points are calmed by a one-euro filter that is run forwards and backwards:
   it holds still what is slow and lets fast moves through, and nothing comes late.
3. Which way is up: see above. The legs are made as long as ours, and the floor is put under the feet that stand: those
   that do not move in the picture. The body is then held so that a standing foot neither slides nor floats.
4. The turn of each joint is built from the points around it: a limb points from one point to the next, and is turned
   about itself as its bend says (elbows bend forward, knees backward; a straight arm hangs from the chest, a straight leg
   is turned as its foot points). Hips and chest share the line from hips to shoulders and look where their own two points
   say; the head is across from ear to ear and up from mouth to eyes.
5. `retarget.cjs` solves the legs again, so that the ankles are exactly where they were found, and `convert.cjs` stores
   the clip: the place of the hips, the turns, how the character goes, and which feet stand, so that the engine can hold them.

## How good it is

`videocheck.cjs` measures it with motion that is known.

**The arithmetic alone**, without any picture (`node videocheck.cjs --self Punch_Cross --view=35 --tilt=10 --noise=0.01`):
the points that a perfect pose finder would give for a clip of ours, seen by a camera to the side that looks down, with a
centimeter of trembling. For standing, bending, blows, walks and runs the limbs come back 3 to 8 degrees off in the mean,
the feet 2 to 7 cm, and the tilt of the camera is found to 1 to 4 degrees.

**With the pose finder**: one of our own people was filmed in the desktop game doing a clip (1600 x 900, 30 pictures a
second, a camera three quarters in front that stands still), the film was given to `video.cjs`, and the result was compared
with the clip, after turning and moving it as a whole to fit best:

| Clip filmed | Limbs point off, mean (95 of 100) | Joints off | Feet off | Feet touch the ground when they should |
|---|---|---|---|---|
| `Idle_Loop` | 13° (32°) | 5 cm | 7 cm | 100% |
| `Punch_Cross` | 12° (27°) | 10 cm | 12 cm | 80% |
| `Punch_Cross`, camera 4 m away looking down by 14° | 15° (33°) | 9 cm | 10 cm | 73% |
| `Farm_Harvest` (bent far over) | 16° (35°) | 9 cm | 9 cm | 100% |
| `Dance_Loop` | 15° (35°) | 8 cm | 10 cm | 85% |
| `Sword_Attack` (a lunge with a fast swing) | 26° (81°) | 15 cm | 15 cm | 39% |

Trunk and legs are within 5 to 15 degrees, arms within 10 to 30, and the arm on the far side of the body is the worst.
How the limbs are turned about themselves, which points cannot show, is off by 20 to 30 degrees in the mean. Played on a
character, the punch is the same punch: guard, blow and return at the right moments, on feet that stand; the stance is a
little narrower and the heel of the back foot stays down.

What this shows, and what not:

- Nearly all of the error is **depth**. The pose finder puts the points within 2 to 5 cm of where they are in the picture,
  but is 10 to 25 cm off in how far an ankle, knee or wrist is from the camera, and that is what tilts the limbs. No
  arithmetic after it repairs that; a second camera would.
- The film is of a **drawn figure**, and the pose finder has learned from photographs of people. On a real person in real
  clothes it may do better or worse; this has not been measured, because there is no such video with known motion here.
- The game does not show a clip exactly: it keeps feet where they stand. For clips with steps (`Sword_Attack`) part of the
  difference is the game's, not the tool's.
- Light, focus, smeared hands, a camera that shakes and wide clothes are not in a film from a game. They all cost.

So: good enough for a blow, a gesture, a stance or a walk that reads as what it is; not a replacement for recorded
motion where the exact place of a hand or a foot matters. Fast swings of the arms come out worst.

To repeat the check with a film: the desktop program of Adventures saves one (`--film=<frame>`, see `native/README.md`);
its camera takes in 91.5 degrees, so `node video.cjs <folder> Trial --out=trial.json --fov=91.5`, then
`node videocheck.cjs trial.json Punch_Cross`.

## What is used

| | | License |
|---|---|---|
| [MediaPipe Tasks Vision](https://www.npmjs.com/package/@mediapipe/tasks-vision) 1.5.0, Google | The program that runs the pose finder, JavaScript and WebAssembly | Apache 2.0 |
| [BlazePose GHUM 3D, heavy](https://huggingface.co/litert-community/MediaPipe-PoseLandmarker-Heavy) (`pose_landmarker_heavy.task`), Google | The trained model | Apache 2.0, as its model card says |

Both are fetched by `videofetch.cjs`, which checks them against their sums, and neither is kept in the repository or
passed on with a game. A video is yours; a clip made from a video of somebody else needs their consent, and the right to
the video.
