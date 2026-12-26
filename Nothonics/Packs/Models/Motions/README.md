# Motions of people

`Assets/Motions/Human.motions` holds the walks, runs, rolls and blows that the people of the engine move with
(`Characters/Motions.h`: `MotionSet` reads it, `Walker` plays it). It is made here, from motion that others have recorded
from people or drawn by hand, and that everybody may use.

    node fetch.cjs      brings the sources into Sources/ (about 1.6 GB, not part of the repository)
    node convert.cjs    makes Human.motions from them, and clips.txt, the list of what is in it

Both take another folder for the sources as their argument, for whoever keeps the repository where every file is
copied to a cloud.

Motion of your own, from a video of one person filmed with a phone: [video.md](video.md).

    node videofetch.cjs                         once: brings the pose finder into Sources/pose
    node video.cjs <video> <name of the clip>   writes Video/<name>.json, which convert.cjs puts into Human.motions

## Where the motion comes from

| Source | What is taken | License |
|---|---|---|
| [Universal Animation Library](https://quaternius.com/packs/universalanimationlibrary.html) 1 and 2 by Quaternius | Everything that is done once or on the spot: standing, crouching, rolling, jumping, blows taken, blows with a sword, shield, spells, swimming, sitting | CC0 1.0: no conditions |
| [100STYLE](https://ianxmason.github.io/100style) by Ian Mason, Sebastian Starke and Taku Komura | Walks and slow runs forwards, backwards and to both sides | CC BY 4.0: name the source |
| [CMU Graphics Lab Motion Capture Database](http://mocap.cs.cmu.edu) | Faster runs | Free for research and commercial projects; asks for an acknowledgment |

The credits that the licenses ask for are in `THIRD_PARTY_NOTICES.txt` at the top of the repository, which goes along
with every game. Looked at and not used, because their licenses do not allow it: LAFAN1 (non-commercial, no changes),
AMASS and HumanML3D (research only), the code of AI4Animation (research only), Mixamo (its files may not be passed on).
Only take motion whose license allows commercial use and passing it on, and that does not ask the same of what it is used in.

## How it is made

1. `readers.cjs` reads glTF binaries and BVH files: where every joint is in the world, 30 times a second.
2. `retarget.cjs` puts that on the 17 joints of the engine's people. Each of our joints turns as its partner has turned
   away from a rest pose with arms and legs hanging down, measured in the world; so joints that we do not have (more of
   the spine, collar bones, fingers) are taken along. Then each leg is solved again, so that the ankle is exactly where
   the source has it, scaled to our legs: feet neither float nor slide because somebody's legs were longer.
3. `walks.cjs` cuts strides out of the recordings: from one time the left foot comes down to the next (or from right to
   right, shown in a mirror), the one that goes straightest, closes best on itself and has the usual pace. It becomes a
   loop on the spot; what is missing between its end and its beginning is spread over it.
4. `convert.cjs` writes the file: for each clip its name, whether it loops, how fast a body walks whose feet do this,
   and for each frame the place of the hips, the turn of every joint, and which feet stand flat or touch the ground.

To add a skeleton, describe it in `RIGS` of `retarget.cjs`; to add clips, name them in `convert.cjs` or `walks.cjs`.
All walks begin as the left foot comes down, so that the engine can mix any two of them.
