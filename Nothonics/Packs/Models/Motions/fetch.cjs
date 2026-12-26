// Brings the motion that convert.cjs works from into Sources/, which is not part of the repository: node fetch.cjs [folder]
// What comes from where, and under which license: README.md beside this file. About 1.6 GB, most of it 100STYLE.
const fs = require('fs'), path = require('path'), https = require('https'), { execFileSync } = require('child_process');
const OUT = process.argv[2] || path.join(__dirname, 'Sources'), AGENT = 'Mozilla/5.0 (motion tools)';
const ZIPS = [
    ['universal_animation_librarystandard', 'https://opengameart.org/sites/default/files/universal_animation_librarystandard.zip'],
    ['universal_animation_library_2standard', 'https://opengameart.org/sites/default/files/universal_animation_library_2standard.zip'],
    ['100STYLE', 'https://zenodo.org/records/8127870/files/100STYLE.zip?download=1']];
// Recordings of people who run, from the CMU database, as BVH files (conversion by B. Hahne, kept at github.com/una-dinosauria/cmu-mocap)
const CMU = ['002/02_03', '009/09_01', '009/09_02', '009/09_03', '009/09_05', '009/09_07', '016/16_35', '016/16_36', '016/16_45', '016/16_55', '035/35_17', '035/35_20', '035/35_22', '127/127_03', '127/127_04'];
const get = (url, file) => new Promise((done, fail) => {
    https.get(url, { headers: { 'User-Agent': AGENT } }, r => {
        if (r.statusCode >= 300 && r.statusCode < 400 && r.headers.location) return r.resume(), get(new URL(r.headers.location, url).href, file).then(done, fail);
        if (r.statusCode !== 200) return r.resume(), fail(new Error(`${url}: ${r.statusCode}`));
        const out = fs.createWriteStream(file); r.pipe(out), out.on('finish', () => out.close(done)), out.on('error', fail);
    }).on('error', fail);
});
const unpack = (zip, to) => { try { execFileSync('unzip', ['-q', '-o', zip, '-d', to]); } catch { execFileSync('tar', ['-xf', zip, '-C', to]); } };
(async () => {
    for (const [name, url] of ZIPS) {
        const dir = path.join(OUT, name), zip = path.join(dir, name + '.zip');
        if (fs.existsSync(dir) && fs.readdirSync(dir).length > 1) { console.log(name + ': there already'); continue; }
        fs.mkdirSync(dir, { recursive: true }), console.log(name + ' …'), await get(url, zip), unpack(zip, dir), fs.unlinkSync(zip);
    }
    fs.mkdirSync(path.join(OUT, 'cmu'), { recursive: true });
    for (const f of CMU) { const file = path.join(OUT, 'cmu', path.basename(f) + '.bvh'); if (!fs.existsSync(file)) await get(`https://raw.githubusercontent.com/una-dinosauria/cmu-mocap/master/data/${f}.bvh`, file); }
    console.log('Done. Now: node convert.cjs');
})().catch(e => { console.error(e.message), process.exit(1); });
