// Motion for the engine's people from a video of one person: node video.cjs <video, or folder of pictures> <name of the clip> [options]
// It writes Video/<name>.json; node convert.cjs then puts every clip of that folder into Human.motions. How to film, what the
// options are for and what to expect: video.md. The pose finder has to be there first: node videofetch.cjs
//   --from=1.5 --to=4     the part of the video that becomes the clip, in seconds
//   --loop                it goes round: the end is laid on the beginning (the two cuts are moved a little to where they fit best)
//   --travel              the character goes along with the body; without it, it stays where it stood at the beginning
//   --spot                a walk or run, with --loop: the going is taken out, and the clip says how fast it was
//   --tilt=10 --roll=0    how far the camera looked down and leaned, in degrees, instead of finding it (video.md: what to give)
//   --fov=62              the angle that the longer side of the picture takes in (only matters for moving towards the camera)
//   --smooth=1            more holds stiller and slows fast moves down (2), less lets more through (0.5)
//   --face=0              degrees to turn the clip to the left, if the body does not look ahead when it begins
//   --fps=30              for pictures: how many of them are a second
//   --sources=<folder>    where videofetch.cjs has put the pose finder, if not in Sources/
//   --out=<file>          instead of Video/<name>.json
//   --try=<file>          also a whole file of motions with this clip in it, for looking at it in a game before it is added
//   --again               finds the body anew (the points of a video are kept for the next time); --gpu: with the graphics card
const fs = require('fs'), path = require('path'), os = require('os'), crypto = require('crypto');
const { estimate, picturesIn } = require('./videopose.cjs'), { clipOf, RATE } = require('./videosolve.cjs');

const args = process.argv.slice(2), o = {}, rest = [];
for (const a of args) { const m = /^--([a-z]+)(?:=(.*))?$/.exec(a); if (m) o[m[1]] = m[2] === undefined ? true : m[2] !== '' && !isNaN(+m[2]) ? +m[2] : m[2]; else rest.push(a); }
const round = x => Math.round(x * 1e5) / 1e5;

// Pictures that are not 30 a second: the points between them
function atThirty(pose, fps) {
    if (Math.abs(fps - RATE) < 0.01) return { ...pose, rate: RATE };
    const frames = [], count = Math.floor((pose.frames.length - 1) * RATE / fps) + 1, mix = (a, b, t) => a.map((p, k) => p.map((x, c) => x + (b[k][c] - x) * t));
    for (let j = 0; j < count; j++) { const x = j * fps / RATE, i = Math.min(Math.floor(x), pose.frames.length - 1), k = Math.min(i + 1, pose.frames.length - 1), a = pose.frames[i], b = pose.frames[k]; frames.push(a && b ? { p: mix(a.p, b.p, x - i), w: mix(a.w, b.w, x - i) } : null); }
    return { ...pose, rate: RATE, frames };
}

(async () => {
    const [source, name] = rest;
    if (!source || !name) throw new Error('node video.cjs <video, or folder of pictures> <name of the clip> [--from= --to= --loop --travel --spot …]   (all options: the top of video.cjs, and video.md)');
    if (!/^[A-Za-z][A-Za-z0-9_]{0,38}$/.test(name)) throw new Error('The name of a clip is letters, digits and _, at most 39, like Sword_Lunge');
    if (!fs.existsSync(source)) throw new Error('There is no ' + source);
    const out = o.out || path.join(__dirname, 'Video', name + '.json'), list = path.join(__dirname, 'clips.txt');
    if (!o.out && !fs.existsSync(out) && fs.existsSync(list) && fs.readFileSync(list, 'utf8').split(/\r?\n/).some(l => l.split(/\s+/)[0] === name)) throw new Error(`There is a clip called ${name} already (clips.txt): take another name`);
    if (o.spot && !o.loop) throw new Error('--spot is for walks that go round: say --loop too');
    const folder = fs.statSync(source).isDirectory(), pictures = folder ? picturesIn(source) : null, fps = folder ? o.fps || RATE : RATE;
    if (folder && pictures.length < 8) throw new Error('There are too few pictures in ' + source);

    // The points of the body: found once, and kept for trying other options
    const pose = path.join(o.sources || process.env.MOTION_SOURCES || path.join(__dirname, 'Sources'), 'pose'), st = fs.statSync(folder ? pictures[0] : source);
    const from = folder ? undefined : o.from === undefined ? undefined : Math.max(0, o.from - 0.5), to = folder ? undefined : o.to === undefined ? undefined : o.to + 0.5;
    const key = crypto.createHash('sha1').update([path.resolve(source), st.size, st.mtimeMs, folder ? pictures.length : 0, from, to, !!o.gpu].join('|')).digest('hex').slice(0, 16);
    const kept = path.join(os.tmpdir(), 'motion-pose', key + '.json');
    let found;
    if (!o.again && fs.existsSync(kept)) found = JSON.parse(fs.readFileSync(kept, 'utf8')), console.log('The points of the body are known from the last time (--again finds them anew)');
    else {
        console.log(`Looking for the body in ${folder ? pictures.length + ' pictures' : path.basename(source)} …`);
        found = await estimate({ file: folder ? null : source, pictures, from, to, rate: RATE, pose, gpu: !!o.gpu, say: text => console.log('  ' + text) });
        fs.mkdirSync(path.dirname(kept), { recursive: true }), fs.writeFileSync(kept, JSON.stringify(found));
    }
    if (folder) { found = atThirty(found, fps); if (o.from !== undefined || o.to !== undefined) found.start = 0; }

    const made = clipOf(found, { name, from: o.from, to: o.to, loop: !!o.loop, mode: o.travel ? 'travel' : o.spot ? 'spot' : 'stay', fov: o.fov, tilt: o.tilt, roll: o.roll, smooth: o.smooth, face: o.face, loose: !!o.loose });
    const { clip, facts, notes } = made, speed = Math.hypot(...clip.speed);
    console.log(`${name}: ${(clip.frames.length / RATE).toFixed(2)} s (${clip.frames.length} frames) from ${facts.from.toFixed(2)} s to ${facts.to.toFixed(2)} s, ${clip.loops ? 'goes round' : 'once'}, ` +
        (clip.moves ? `the character goes along (${facts.far.toFixed(2)} m)` : speed > 0 ? `on the spot, a walk at ${speed.toFixed(2)} m/s` : 'the character stays where it is'));
    console.log(`  the body was found in ${facts.frames - facts.lost} of ${facts.frames} frames, and fills ${Math.round(100 * facts.size)}% of the height of the picture`);
    console.log(`  upright is as for a camera that looks ${facts.tilt >= 0 ? 'down' : 'up'} by ${Math.abs(facts.tilt).toFixed(0)} degrees and leans by ${Math.abs(facts.roll).toFixed(0)}: ${facts.upFrom}${/told/.test(facts.upFrom) ? '' : ' (--tilt and --roll set it by hand, if the body leans)'}`);
    console.log(`  the left foot is on the ground ${Math.round(100 * facts.stood[0])}% of the time, the right one ${Math.round(100 * facts.stood[1])}%`);
    for (const n of notes) console.log('  ! ' + n);
    if (!notes.length) console.log('  nothing looked unreliable');

    // One frame a line: the place of the hips, the turn of each joint from its parent, how the character goes, which feet stand
    const lines = clip.frames.map(f => JSON.stringify({ hips: f.hips.map(round), q: f.q.map(q => q.map(round)), root: f.root.map(round), contacts: f.contacts }));
    const text = `{"name":${JSON.stringify(clip.name)},"loops":${clip.loops},"moves":${clip.moves},"speed":${JSON.stringify(clip.speed.map(round))},"from":"a video, by video.cjs","frames":[\n${lines.join(',\n')}\n]}\n`;
    fs.mkdirSync(path.dirname(out), { recursive: true }), fs.writeFileSync(out, text);
    const shown = path.relative(process.cwd(), out); console.log(`Written to ${shown && !shown.startsWith('..') ? shown : out}.` + (o.out ? '' : ' Now: node convert.cjs, which puts it into Human.motions'));
    if (o.try) { // the pack's motions and this one, in a file of its own
        const { readMotions, HUMAN } = require('./videocheck.cjs'), { write } = require('./convert.cjs');
        write(readMotions(HUMAN).filter(c => c.name !== clip.name).concat([JSON.parse(text)]), o.try);
        console.log(`To look at it: ${o.try} has all motions and this one`);
    }
})().catch(e => { console.error(e.message), process.exit(1); });
