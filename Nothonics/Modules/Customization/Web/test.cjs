// Tests of the TypeScript in this folder, without anything to install:
//   node Modules/Customization/Web/test.cjs                  the cases that it shares with the engine, and the files of the Models pack
//   … --engine=<path of CustomizationTests.exe> [--people=300]   people by chance from the files of the pack, made by both and compared
const fs = require('node:fs');
const os = require('node:os');
const path = require('node:path');
const { registerHooks } = require('node:module');
const { execFileSync } = require('node:child_process');

// Node reads TypeScript, but wants to know what files are called
registerHooks({
    resolve(name, context, next) {
        const local = name.startsWith('./') && !path.extname(name) && context.parentURL?.startsWith('file:') && context.parentURL.endsWith('.ts');
        return next(local ? `${name}.ts` : name, context);
    },
});
process.removeAllListeners('warning'); // that this is new in Node
const { Catalog, Chance, Editor, Traits, applyPreset, convert, fromCode, makePreset, newConfig, presetsFor, randomize, randomPerson, readConfig, readPreset, same, settle, shareOf, toCode, toText, validate, wears, whyNot, writeConfig } = require('./index.ts');

const argument = name => process.argv.find(one => one.startsWith(`--${name}=`))?.slice(name.length + 3);
const pack = path.resolve(__dirname, '../../../Packs/Models/Assets/Customization');
let checks = 0;
let failed = 0;
function expect(right, what) {
    ++checks;
    if (right) return;
    ++failed;
    if (failed <= 20) console.log(`FAILED: ${what}`);
}

// What Tests/VectorTests.cpp does, in the same form
function run(catalog, op, input) {
    const nobody = { v: 1, species: '', sex: '', seed: 0, set: {} };
    const read = () => readConfig(input.config, catalog) ?? nobody;
    const write = config => writeConfig(config, catalog);
    const fired = all => all.map(one => ({ rule: one.rule, back: one.back, changed: one.changed }));
    const presetOf = id => catalog.presets.find(one => one.id === id);
    switch (op) {
        case 'chance': {
            const chance = new Chance(input.seed, input.name);
            return [chance.next(), chance.next(), chance.next(), chance.next(), chance.bell(), chance.below(7)];
        }
        case 'problems': return [...catalog.problems];
        case 'sheet': {
            const sheet = catalog.sheet(input.species, input.sex);
            return {
                categories: catalog.categories.map(one => one.id),
                features: sheet.features.map(f => ({ id: f.id, name: f.name, available: f.available, min: f.min, max: f.max, default: f.default, options: f.options.map(one => one.id), swatches: f.swatches })),
            };
        }
        case 'read': return write(read());
        case 'traits': {
            const traits = new Traits(catalog, read());
            const values = {};
            const shares = {};
            traits.sheet.features.forEach((f, i) => {
                if (!same(traits.values[i], f.default)) values[f.id] = traits.values[i];
                if (f.kind === 'slider' && traits.values[i] !== f.default) shares[f.id] = shareOf(f, traits.values[i]);
            });
            return { values, shares, aged: Math.floor(traits.aged() * 10000 + 0.5) / 10000 };
        }
        case 'settle': {
            const did = settle(read(), catalog, input.changed, input.fixed);
            return { config: write(did.config), fired: fired(did.fired) };
        }
        case 'whyNot': return whyNot(read(), catalog, input.feature, input.option);
        case 'validate': return validate(input.config, catalog);
        case 'convert': {
            const did = convert(read(), catalog, input.species, input.sex) ?? { config: read(), fired: [], lost: [] };
            return { config: write(did.config), fired: fired(did.fired), lost: did.lost };
        }
        case 'presets': return presetsFor(catalog, input.species, input.sex, input.kind).map(one => one.id);
        case 'preset': {
            const preset = presetOf(input.preset) ?? readPreset(input.own);
            const did = applyPreset(read(), catalog, preset);
            return { config: write(did.config), fired: fired(did.fired), before: wears(read(), catalog, preset), after: wears(did.config, catalog, preset) };
        }
        case 'makePreset': {
            const code = toCode(makePreset(read(), catalog, input.id, input.name, input.scope));
            const json = fromCode(code);
            return { json, code, right: json !== null };
        }
        case 'random': return write(randomize(read(), catalog, input).config);
        case 'editor': {
            const editor = new Editor(catalog, read());
            return input.steps.map(([what, id, ...more]) => {
                let done = true;
                if (what === 'set') done = editor.set(id, more[0]);
                else if (what === 'reset') editor.reset(id);
                else if (what === 'begin') editor.begin();
                else if (what === 'end') editor.end();
                else if (what === 'cancel') editor.cancel();
                else if (what === 'undo') done = editor.undo();
                else if (what === 'redo') done = editor.redo();
                else if (what === 'add') done = editor.addLayer(id, more[0]) >= 0;
                else if (what === 'copy') done = editor.copyLayer(id, more[0]) >= 0;
                else if (what === 'remove') done = editor.removeLayer(id, more[0]);
                else if (what === 'move') done = editor.moveLayer(id, more[0], more[1]) >= 0;
                else if (what === 'layer') done = editor.setLayer(id, more[0], more[1], more[2]);
                else if (what === 'lock') editor.lock(id, more[0] ?? true);
                else if (what === 'random') editor.random({ seed: more[0], scope: id ? [id] : [] });
                else if (what === 'preset') editor.preset(presetOf(id));
                else if (what === 'become') done = editor.become(id, more[0]);
                else if (what === 'saved') editor.markSaved();
                return { done, config: write(editor.config), fired: fired(editor.fired), lost: [...editor.lost], undo: editor.undoName, redo: editor.redoName, unsaved: editor.changedSinceSaved };
            });
        }
        default: throw new Error(`There is no such thing to do: ${op}`);
    }
}

function compare(file, what) {
    const { files, cases } = JSON.parse(fs.readFileSync(file, 'utf8'));
    const catalog = new Catalog(files);
    for (const one of cases) {
        const now = JSON.stringify(run(catalog, one.op, one.in));
        const then = JSON.stringify(one.out);
        expect(now === then, `${one.name}\n  ${now}\n  instead of\n  ${then}`);
    }
    console.log(`${what}: ${cases.length} cases`);
}

compare(path.resolve(__dirname, '../Tests/vectors/cases.json'), 'As the engine does it');

// The files of the pack: nothing in them is wrong, and what they bring is right for those who can have it
if (fs.existsSync(pack)) {
    const names = ['people', 'lists', 'general', 'body', 'face', 'hair', 'skin', 'eyes', 'makeup', 'deco', 'species', 'expression', 'rules', 'presets'];
    const texts = names.map(name => fs.readFileSync(path.join(pack, `${name}.json`), 'utf8'));
    const files = texts.map(one => JSON.parse(one));
    const start = performance.now();
    const catalog = new Catalog(texts);
    catalog.sheet('human', 'female');
    const loaded = performance.now() - start;
    expect(catalog.problems.length === 0, catalog.problems.join('\n'));

    // Rules, schemes, chance and presets speak of things that there are
    const ids = json => (Array.isArray(json) ? json.flatMap(ids) : json && json.any ? ids(json.any) : json ? [json] : []);
    const anywhere = (id, right) => catalog.species.some(species => species.sexes.some(sex => {
        const f = catalog.sheet(species.id, sex).features[catalog.find(id)];
        return f && f.available && right(f);
    }));
    const conditions = [...catalog.rules.flatMap(rule => [...rule.if, ...rule.must]), ...catalog.sheet('human', 'male').features.flatMap(f => f.when)];
    for (const one of ids(conditions)) {
        if (one.test === 'any') continue;
        for (const name of one.names) expect(anywhere(one.id, f => f.options.some(option => option.id === name)), `A condition: ${one.id} is never '${name}'`);
        expect(catalog.find(one.id) >= 0, `A condition: there is no ${one.id}`);
    }
    for (const chances of catalog.chances) {
        for (const [id, about] of Object.entries(chances)) {
            expect(catalog.find(id) >= 0, `random: there is no ${id}`);
            const pieces = about === false ? [] : [about, ...Object.values(about.sex ?? {}), ...Object.values(about.species ?? {}), ...Object.values(about.species ?? {}).flatMap(one => Object.values(one.sex ?? {}))];
            for (const piece of pieces) {
                for (const other of [...Object.keys(piece.with ?? {}), piece.near?.id, piece.match?.id]) expect(other === undefined || catalog.find(other) >= 0, `random of ${id}: there is no ${other}`);
                for (const name of [...Object.keys(piece.weights ?? {}), ...(piece.in ?? []), ...(piece.not ?? [])]) expect(anywhere(id, f => (f.kind === 'color' ? f.swatches.includes(name) : f.options.some(option => option.id === name))), `random of ${id}: there is no '${name}'`);
                for (const [field, more] of Object.entries(piece.fields ?? {})) {
                    expect(anywhere(id, f => f.fields.some(one => one.id === field)), `random of ${id}: there is no field ${field}`);
                    for (const name of [...Object.keys(more.weights ?? {}), ...(more.in ?? []), ...(more.not ?? [])]) expect(anywhere(id, f => f.fields.some(one => one.id === field && (one.swatches.includes(name) || one.options.some(option => option.id === name)))), `random of ${id}: ${field} is never '${name}'`);
                }
            }
        }
    }
    let presets = 0;
    let people = 0;
    for (const species of catalog.species) {
        for (const sex of species.sexes) {
            const who = `${species.id}, ${sex}`;
            const sheet = catalog.sheet(species.id, sex);
            const plain = newConfig(species.id, sex);
            expect(settle(plain, catalog).fired.length === 0, `${who}: breaks a rule from the start`);
            for (const scheme of catalog.schemes) {
                if (scheme.only.length > 0 && !scheme.only.includes(species.id)) continue;
                expect(validate({ ...plain, set: scheme.set }, catalog).length === 0, `${who}: scheme ${scheme.id}: ${JSON.stringify(validate({ ...plain, set: scheme.set }, catalog))}`);
            }
            const all = presetsFor(catalog, species.id, sex);
            for (const kind of ['height', 'weight', 'body', 'look']) expect(all.filter(one => one.kind === kind).length >= 3, `${who}: fewer than three presets of the kind ${kind}`);
            for (const preset of all) {
                ++presets;
                // As it is written, every value is right here
                const set = Object.fromEntries(Object.entries(preset.set).filter(([, value]) => typeof value !== 'object' || value.share === undefined));
                const wrong = validate({ ...plain, set }, catalog);
                expect(wrong.length === 0, `${who}: preset ${preset.id}: ${JSON.stringify(wrong)}`);
                const did = applyPreset(plain, catalog, preset);
                expect(did.fired.length === 0, `${who}: preset ${preset.id} breaks the rule ${did.fired[0]?.rule}`);
                expect(wears(did.config, catalog, preset), `${who}: preset ${preset.id} is not all there`);
                expect(validate(writeConfig(did.config, catalog), catalog).length === 0, `${who}: preset ${preset.id} is not valid`);
            }
            for (let seed = 1; seed <= 60; ++seed) {
                ++people;
                const one = randomPerson(catalog, species.id, sex, { seed: seed * 7919, strength: (seed % 5) / 4 });
                const wrong = validate(writeConfig(one, catalog), catalog);
                expect(wrong.length === 0, `${who}, seed ${seed * 7919}: ${JSON.stringify(wrong)}`);
                for (const other of catalog.species) {
                    const changed = convert(one, catalog, other.id, sex);
                    expect(validate(writeConfig(changed.config, catalog), catalog).length === 0, `${who}, seed ${seed * 7919}, as ${other.id}`);
                }
            }
            expect(sheet.features.every(f => f.id.includes('.')), who);
        }
    }
    const someone = randomPerson(catalog, 'fenhorn', 'female', { seed: 5 });
    const count = 2000;
    const from = performance.now();
    for (let i = 0; i < count; ++i) new Traits(catalog, someone);
    console.log(`The files of the pack: ${catalog.sheet('human', 'male').features.length} features, ${presets} presets of all species and sexes, ${people} people by chance`);
    console.log(`Read in ${loaded.toFixed(1)} ms, resolved in ${((performance.now() - from) / count).toFixed(3)} ms`);

    const engine = argument('engine');
    if (engine) {
        const cases = [];
        const many = Number(argument('people') ?? 300);
        for (let i = 0; i < many; ++i) {
            const species = catalog.species[i % catalog.species.length];
            const sex = species.sexes[(i >> 3) % species.sexes.length];
            const seed = Math.imul(i, 2654435761) >>> 0;
            const config = newConfig(species.id, sex);
            cases.push({ name: `${species.id} ${sex} ${seed}`, op: 'random', in: { config, seed, strength: (i % 7) / 6 }, out: null });
            const one = randomPerson(catalog, species.id, sex, { seed });
            cases.push({ name: `traits ${i}`, op: 'traits', in: { config: writeConfig(one, catalog) }, out: null });
            cases.push({ name: `another species ${i}`, op: 'convert', in: { config: writeConfig(one, catalog), species: catalog.species[(i * 3 + 1) % catalog.species.length].id, sex }, out: null });
            const preset = catalog.presets[i % catalog.presets.length];
            cases.push({ name: `preset ${i}`, op: 'preset', in: { config: writeConfig(one, catalog), preset: preset.id }, out: null });
        }
        for (const species of catalog.species) for (const sex of species.sexes) cases.push({ name: `sheet ${species.id} ${sex}`, op: 'sheet', in: { species: species.id, sex }, out: null });
        const file = path.join(os.tmpdir(), `customization-${process.pid}.json`);
        fs.writeFileSync(file, JSON.stringify({ files, cases }));
        execFileSync(engine, ['--filter=Vectors.Fill', `--argument=${file}`], { stdio: 'pipe' });
        compare(file, 'People from the engine');
        fs.unlinkSync(file);
    }
}

console.log(failed === 0 ? `${checks} checks, all right` : `${failed} of ${checks} checks FAILED`);
process.exitCode = failed === 0 ? 0 : 1;
