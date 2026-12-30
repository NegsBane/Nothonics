// Writes the materials as the engine reads them, Assets/Materials/<Name>.material, from the folders with their pictures and
// material.json: node materials.cjs
const fs = require('fs'), path = require('path');
const root = path.join(__dirname, '../Assets/Materials');
const names = fs.readdirSync(root, {withFileTypes: true}).filter(e => e.isDirectory()).map(e => e.name);
// Thin things whose back is lit like their front
const leafy = /^(Plants_|People_Leaves|People_Hair|Hair$|Creatures_(Leaves|Feather)|Beasts_Feather|Rocks_Grass|Web$)/;
// For drawn art styles (MaterialDesc::plant and ground): foliage, and what grows or lies loose on the ground, no paving
const plant = /^(Creatures_Leaves|Plants_(?!Mushroom))/, ground = /^(Ground_(Dirt|ForestFloor|Grass|GrassDry|Gravel|Road|Sand|Snow|Soil|Swamp)_\d|Moss|Mud|Snow|Soil|Rocks_Grass)$/;
let written = 0;
const more = new Set();
for (const name of names) {
    const folder = path.join(root, name), about = JSON.parse(fs.readFileSync(path.join(folder, 'material.json'), 'utf8'));
    const picture = kind => ['.jpg', '.png'].map(e => kind + e).find(f => fs.existsSync(path.join(folder, f)));
    const m = {metallic: 1, roughness: 1}; // the pictures say it
    const use = (key, kind) => { const f = picture(kind); if (f) m[key] = `${name}/${f}`; return f; };
    use('baseColorTexture', 'Color');
    if (!use('metalRoughTexture', 'ORM')) m.metallic = 0, m.roughness = 0.8;
    use('normalTexture', 'Normal');
    use('tuftTexture', 'Tufts'); // hair, faces and cloth in drawn art styles: DrawnFur.py, DrawnFaces.py, DrawnPeople.py
    const smooth = picture('Smooth'); // DrawnFaces.py
    if (smooth) m.customTextures = [{texture: `${name}/${smooth}`, data: true}];
    if (about.drawn) m.drawn = about.drawn; // what these styles take it for: Drawn in Scene.h
    if (about.normalScale) m.normalScale = about.normalScale;
    if (about.meters && about.meters !== 1) m.uvScale = +(1 / about.meters).toFixed(5);
    if (about.emissive) {
        m.emissive = about.emissive;
        use('emissiveTexture', 'Emissive');
        m.emissiveIntensity = 1000;
    }
    if (about.transparent) m.transparent = true;
    else if (about.alphaTest) {
        m.alphaTest = true;
        if (typeof about.alphaTest === 'number' && about.alphaTest !== 0.5) m.alphaCutoff = about.alphaTest;
    }
    if (about.atlas) m._atlas = true;
    if (about.doubleSided) m.doubleSided = true;
    if (about.doubleSided && leafy.test(name)) m.leaf = true;
    if (plant.test(name)) m.plant = true;
    if (ground.test(name)) m.ground = true;
    if (about.tintable) m._tintable = true;
    if (about.plain) { // the same without its glow, for others with the same body
        const p = {...m}; delete p.emissive, delete p.emissiveTexture, delete p.emissiveIntensity; const f = path.join(root, name + 'Plain.material'), t = JSON.stringify(p, null, 2) + '\n'; more.add(name + 'Plain');
        if (!fs.existsSync(f) || fs.readFileSync(f, 'utf8') !== t) fs.writeFileSync(f, t), ++written;
    }
    const text = JSON.stringify(m, null, 2) + '\n', file = path.join(root, name + '.material');
    if (!fs.existsSync(file) || fs.readFileSync(file, 'utf8') !== text) fs.writeFileSync(file, text), ++written;
}
for (const f of fs.readdirSync(root)) if (f.endsWith('.material') && !names.includes(f.slice(0, -9)) && !more.has(f.slice(0, -9))) console.log(`${f}: its folder is gone`);
console.log(`${names.length} materials, ${written} written`);
