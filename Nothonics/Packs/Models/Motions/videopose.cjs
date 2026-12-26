// Finds the body in every frame of a video, or of a folder of pictures: 33 points of it, in the picture and in meters around
// the hips. The work is done by MediaPipe's pose landmarker (videofetch.cjs brings it; Apache 2.0), which runs in Chrome,
// without a window, on this computer: the page and the video come from a server that only this computer can reach, and the
// page sends its findings back to it. Nothing goes anywhere else.
//   estimate({ file | pictures, from, to, rate, pose, gpu, say }) -> { width, height, rate, start, frames: [null | { p, w }] }
//   p: the 33 points in the picture, [x, y, z, seen] with x and y from 0 to 1; w: the same in meters, x right, y down, z away
const fs = require('fs'), path = require('path'), http = require('http'), os = require('os'), { spawn } = require('child_process');

const TYPES = { '.mjs': 'text/javascript', '.js': 'text/javascript', '.wasm': 'application/wasm', '.html': 'text/html', '.png': 'image/png', '.jpg': 'image/jpeg', '.jpeg': 'image/jpeg', '.webp': 'image/webp',
    '.mp4': 'video/mp4', '.m4v': 'video/mp4', '.mov': 'video/mp4', '.webm': 'video/webm', '.mkv': 'video/webm', '.ogv': 'video/ogg' };
const PICTURE = /\.(png|jpe?g|webp)$/i;

// What runs in the browser. `job` says what to look at.
const PAGE = `<!doctype html><meta charset="utf-8"><title>pose</title><body><script type="module">
const tell = (kind, body) => fetch('/' + kind, { method: 'POST', body: typeof body === 'string' ? body : JSON.stringify(body) });
const once = (thing, good, bad) => new Promise((done, fail) => { thing.addEventListener(good, done, { once: true }); if (bad) thing.addEventListener(bad, () => fail(new Error(bad)), { once: true }); });
const round = x => Math.round(x * 1e5) / 1e5;
try {
    const job = await (await fetch('/job')).json();
    const { FilesetResolver, PoseLandmarker } = await import('/pose/package/vision_bundle.mjs');
    const files = await FilesetResolver.forVisionTasks('/pose/package/wasm');
    const finder = await PoseLandmarker.createFromOptions(files, { baseOptions: { modelAssetPath: '/pose/pose_landmarker_heavy.task', delegate: job.gpu ? 'GPU' : 'CPU' },
        runningMode: 'VIDEO', numPoses: 1, minPoseDetectionConfidence: 0.5, minPosePresenceConfidence: 0.5, minTrackingConfidence: 0.5 });
    const canvas = document.createElement('canvas'), pen = canvas.getContext('2d', { willReadFrequently: false });
    const frames = []; let width = 0, height = 0;
    // One frame: drawn first, so that a video that was filmed upright stands upright, and a very large one is made smaller
    const look = (source, w, h, index) => {
        const fit = Math.min(1, 1280 / Math.max(w, h));
        if (!width) width = w, height = h, canvas.width = Math.round(w * fit), canvas.height = Math.round(h * fit);
        pen.drawImage(source, 0, 0, canvas.width, canvas.height);
        const found = finder.detectForVideo(canvas, Math.round(index * 1000 / job.rate) + 1);
        const points = list => list.map(p => [round(p.x), round(p.y), round(p.z), round(p.visibility ?? 0)]);
        frames.push(found.landmarks && found.landmarks.length ? { p: points(found.landmarks[0]), w: points(found.worldLandmarks[0]) } : null);
        if (frames.length % 30 === 0) tell('say', frames.length + ' frames');
    };
    let start = 0;
    if (job.pictures) {
        for (let i = 0; i < job.pictures; i++) { const picture = new Image(); picture.src = '/picture/' + i; await picture.decode(); look(picture, picture.naturalWidth, picture.naturalHeight, i); }
    } else {
        const video = document.createElement('video');
        video.muted = true, video.preload = 'auto', video.src = '/video';
        try { await once(video, 'loadedmetadata', 'error'); } catch { throw new Error('unreadable'); }
        if (!video.videoWidth) throw new Error('unreadable');
        const end = Math.min(job.to ?? 1e9, video.duration); start = Math.max(0, job.from ?? 0);
        const count = Math.floor((end - start) * job.rate + 1e-6);
        for (let i = 0; i < count; i++) {
            // A little after the moment, so that the frame that begins there is the one that is shown
            const seeked = once(video, 'seeked', 'error'); video.currentTime = Math.min(start + i / job.rate + 0.004, video.duration - 0.001); await seeked;
            look(video, video.videoWidth, video.videoHeight, i);
        }
    }
    await tell('done', { width, height, rate: job.rate, start, frames });
} catch (e) { await tell('fail', String(e && e.message || e)); }
</script>`;

function findChrome() {
    const env = process.env, here = [env.CHROME, env.CHROME_PATH];
    for (const root of [env.PROGRAMFILES, env['PROGRAMFILES(X86)'], env.LOCALAPPDATA]) if (root) here.push(path.join(root, 'Google/Chrome/Application/chrome.exe'));
    for (const root of [env['PROGRAMFILES(X86)'], env.PROGRAMFILES]) if (root) here.push(path.join(root, 'Microsoft/Edge/Application/msedge.exe'));
    here.push('/Applications/Google Chrome.app/Contents/MacOS/Google Chrome', '/usr/bin/google-chrome', '/usr/bin/google-chrome-stable', '/usr/bin/chromium', '/usr/bin/chromium-browser');
    return here.find(f => f && fs.existsSync(f));
}

function estimate(o) {
    const say = o.say || (() => { }), pose = o.pose, pictures = o.pictures || null;
    for (const f of ['package/vision_bundle.mjs', 'package/wasm/vision_wasm_internal.wasm', 'pose_landmarker_heavy.task']) if (!fs.existsSync(path.join(pose, f))) throw new Error(`The pose finder is not in ${pose}. Bring it first: node videofetch.cjs [folder of the sources]`);
    const chrome = findChrome(); if (!chrome) throw new Error('Chrome was not found. Say where it is: set CHROME=<path of chrome.exe>');
    const send = (res, file) => { // whole files, or the part of one that a video player asks for
        fs.stat(file, (e, st) => {
            if (e || !st.isFile()) return res.writeHead(404), res.end();
            const type = TYPES[path.extname(file).toLowerCase()] || 'application/octet-stream', range = /bytes=(\d*)-(\d*)/.exec(res.req.headers.range || '');
            if (!range) return res.writeHead(200, { 'Content-Type': type, 'Content-Length': st.size, 'Accept-Ranges': 'bytes' }), fs.createReadStream(file).pipe(res);
            const a = range[1] ? +range[1] : st.size - +range[2], b = range[1] && range[2] ? Math.min(+range[2], st.size - 1) : st.size - 1;
            res.writeHead(206, { 'Content-Type': type, 'Content-Length': b - a + 1, 'Content-Range': `bytes ${a}-${b}/${st.size}`, 'Accept-Ranges': 'bytes' }), fs.createReadStream(file, { start: a, end: b }).pipe(res);
        });
    };
    return new Promise((done, fail) => {
        let child = null, profile = null, watch = null, over = false;
        const end = (error, result) => {
            if (over) return; over = true, clearTimeout(watch), server.close(), server.closeAllConnections?.();
            if (child) { child.once('exit', () => fs.rm(profile, { recursive: true, force: true, maxRetries: 5, retryDelay: 300 }, () => { })); child.kill(); }
            error ? fail(error) : done(result);
        };
        const alive = () => { clearTimeout(watch), watch = setTimeout(() => end(new Error('The browser has said nothing for three minutes: given up')), 180000); };
        const body = (req, then) => { const parts = []; req.on('data', d => parts.push(d)).on('end', () => then(Buffer.concat(parts).toString('utf8'))); };
        const server = http.createServer((req, res) => {
            const url = decodeURIComponent(req.url.split('?')[0]); alive();
            if (req.method === 'POST') return body(req, text => {
                res.writeHead(200), res.end();
                if (url === '/say') say(text);
                else if (url === '/done') end(null, JSON.parse(text));
                else end(new Error(text === 'unreadable' ? 'Chrome cannot read this video. Phones often film in HEVC: export it as H.264 ("most compatible"), or give a folder of pictures instead' : 'The pose finder failed: ' + text));
            });
            if (url === '/') return res.writeHead(200, { 'Content-Type': 'text/html' }), res.end(PAGE);
            if (url === '/job') return res.writeHead(200, { 'Content-Type': 'application/json' }), res.end(JSON.stringify({ pictures: pictures ? pictures.length : 0, from: o.from, to: o.to, rate: o.rate || 30, gpu: !!o.gpu }));
            if (url === '/video' && o.file) return send(res, o.file);
            if (url.startsWith('/picture/') && pictures && pictures[+url.slice(9)]) return send(res, pictures[+url.slice(9)]);
            if (url.startsWith('/pose/') && !url.includes('..')) return send(res, path.join(pose, url.slice(6)));
            res.writeHead(404), res.end();
        });
        server.listen(0, '127.0.0.1', () => {
            profile = fs.mkdtempSync(path.join(os.tmpdir(), 'motion-pose-'));
            child = spawn(chrome, ['--headless=new', `--user-data-dir=${profile}`, '--no-first-run', '--no-default-browser-check', '--disable-extensions', '--mute-audio', '--window-size=640,480', `http://127.0.0.1:${server.address().port}/`], { stdio: 'ignore' });
            child.on('error', e => end(new Error('Chrome did not start: ' + e.message)));
            child.on('exit', () => end(new Error('Chrome ended before it was done')));
            alive();
        });
    });
}

// The pictures of a folder, in the order of the numbers in their names
const picturesIn = folder => fs.readdirSync(folder).filter(f => PICTURE.test(f)).sort((a, b) => a.localeCompare(b, 'en', { numeric: true })).map(f => path.join(folder, f));
module.exports = { estimate, picturesIn };
