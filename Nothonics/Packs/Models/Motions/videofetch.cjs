// Brings what video.cjs needs to find a body in a picture into Sources/pose, which is not part of the repository:
//   node videofetch.cjs [folder of the sources]
// Two things, both under the Apache License 2.0, both made by Google, both checked against their sums:
//   MediaPipe Tasks Vision (the program, JavaScript and WebAssembly)  https://www.npmjs.com/package/@mediapipe/tasks-vision
//   BlazePose GHUM 3D, the heavy one (the trained model, 31 MB)       https://huggingface.co/litert-community/MediaPipe-PoseLandmarker-Heavy
// They run in Chrome on this computer. Nothing of a video ever leaves it.
const fs = require('fs'), path = require('path'), https = require('https'), crypto = require('crypto'), { execFileSync } = require('child_process');
const OUT = path.join(process.argv[2] || path.join(__dirname, 'Sources'), 'pose'), AGENT = 'Mozilla/5.0 (motion tools)';
const FILES = [
    { name: 'tasks-vision.tgz', url: 'https://registry.npmjs.org/@mediapipe/tasks-vision/-/tasks-vision-1.5.0.tgz', sum: ['sha512', 'base64', 'xO/MMBsBGxJAdFMWOh4B95tPC4sP1p7qIYL3M3Is69r/h7/Vc0dfYAj4+MQRXQDG8TwwPzflgldiH/2FGrX6EQ=='], unpack: 'package/vision_bundle.mjs' },
    { name: 'pose_landmarker_heavy.task', url: 'https://huggingface.co/litert-community/MediaPipe-PoseLandmarker-Heavy/resolve/8a9deee6a176119dbaf22006b4a1db71fd889d82/pose_landmarker_heavy.task', sum: ['sha256', 'hex', '64437af838a65d18e5ba7a0d39b465540069bc8aae8308de3e318aad31fcbc7b'] }];
const get = (url, file) => new Promise((done, fail) => {
    https.get(url, { headers: { 'User-Agent': AGENT } }, r => {
        if (r.statusCode >= 300 && r.statusCode < 400 && r.headers.location) return r.resume(), get(new URL(r.headers.location, url).href, file).then(done, fail);
        if (r.statusCode !== 200) return r.resume(), fail(new Error(`${url}: ${r.statusCode}`));
        const out = fs.createWriteStream(file); r.pipe(out), out.on('finish', () => out.close(done)), out.on('error', fail);
    }).on('error', fail);
});
const sumOf = (file, [kind, form]) => crypto.createHash(kind).update(fs.readFileSync(file)).digest(form);
(async () => {
    fs.mkdirSync(OUT, { recursive: true });
    for (const f of FILES) {
        const file = path.join(OUT, f.name);
        if (fs.existsSync(file) && sumOf(file, f.sum) === f.sum[2]) console.log(f.name + ': there already');
        else {
            console.log(f.name + ' …'), await get(f.url, file);
            if (sumOf(file, f.sum) !== f.sum[2]) { fs.unlinkSync(file); throw new Error(f.name + ' is not the file that was expected: thrown away'); }
        }
        // tar is given a plain name, from inside the folder: some of them take "C:" for another computer
        if (f.unpack && !fs.existsSync(path.join(OUT, f.unpack))) execFileSync('tar', ['-xzf', f.name], { cwd: OUT });
    }
    console.log('Done. Now: node video.cjs <video> <name of the clip>');
})().catch(e => { console.error(e.message), process.exit(1); });
