import { get, isObject, members, text } from './json';
import type { Json, JsonObject } from './json';
import { covers, readPreset, suits } from './catalog';
import type { Catalog, Feature, Preset, Setting, Sheet } from './catalog';
import { fromBytes, hash32, toBytes } from './chance';
import { same, shareOf, withSetting, without, writeConfig } from './config';
import type { Config } from './config';
import { readGiven, settle } from './rules';
import type { Settled } from './rules';

// Those for this species and sex, of one kind or of all
export function presetsFor(catalog: Catalog, species: string, sex: string, kind = ''): Preset[] {
    const sheet = catalog.sheet(species, sex);
    return sheet ? catalog.presets.filter(one => (kind === '' || one.kind === kind) && suits(one, sheet)) : [];
}

function given(preset: Preset, catalog: Catalog, sheet: Sheet): { feature: Feature; value: Setting }[] {
    return members(preset.set).flatMap(([id, json]) => {
        const feature = sheet.features[catalog.find(id)];
        const value = feature && feature.available ? readGiven(json, feature) : null;
        return value === null ? [] : [{ feature, value }];
    });
}
const held = (config: Config, one: { feature: Feature; value: Setting }): boolean => same(config.set[one.feature.id] ?? one.feature.default, one.value);

// Whether somebody looks like it: all that it sets is so
export function wears(config: Config, catalog: Catalog, preset: Preset): boolean {
    const sheet = catalog.sheet(config.species, config.sex);
    const all = sheet ? given(preset, catalog, sheet) : [];
    return all.length > 0 && all.every(one => held(config, one));
}

// What this species does not have is left out. What another preset of the same kind had brought goes, if most of it is still there.
export function applyPreset(config: Config, catalog: Catalog, preset: Preset): Settled {
    const sheet = catalog.sheet(config.species, config.sex);
    if (!sheet) return { config, fired: [] };
    let next = config;
    for (const id of Object.keys(config.set)) {
        const feature = sheet.features[catalog.find(id)];
        if (feature && preset.clear.some(scope => covers(scope, feature))) next = without(next, id);
    }
    for (const other of presetsFor(catalog, config.species, config.sex, preset.kind)) {
        if (other.id === preset.id) continue;
        const brought = given(other, catalog, sheet);
        const still = brought.filter(one => held(config, one));
        if (still.length * 2 >= brought.length) for (const one of still) next = without(next, one.feature.id);
    }
    const all = given(preset, catalog, sheet);
    for (const { feature, value } of all) next = withSetting(next, sheet, catalog, feature.id, value);
    return settle(next, catalog, all.map(one => one.feature.id));
}

// A preset of a player's own: the whole person, or only a part of them (a category, a "category/group")
export function makePreset(config: Config, catalog: Catalog, id: string, name: string, scope = '*'): JsonObject {
    const set: JsonObject = {};
    const sheet = catalog.sheet(config.species, config.sex);
    const written = get(writeConfig(config, catalog), 'set');
    for (const [key, value] of members(written)) {
        const feature = sheet?.features[catalog.find(key)];
        if (!feature || !covers(scope, feature)) continue;
        // Where others have other ranges, the share says it better
        const varies = feature.kind === 'slider' && catalog.species.some(species => species.sexes.some(sex => {
            const other = catalog.sheet(species.id, sex)?.features[catalog.find(key)];
            return !!other && other.available && (other.min !== feature.min || other.max !== feature.max);
        }));
        set[key] = varies ? { share: Math.floor(shareOf(feature, value as number) * 10000 + 0.5) / 10000 } : value;
    }
    return { id, kind: 'own', name, clear: [scope], set };
}

// Text that can be sent to others: "NT1.<what it says>.<whether it came whole>". Configurations go the same way.
const kLetters = 'ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_';
export function toCode(json: Json): string {
    const bytes = toBytes(JSON.stringify(json));
    let out = '';
    for (let i = 0; i < bytes.length; i += 3) {
        const three = (bytes[i] << 16) | ((bytes[i + 1] ?? 0) << 8) | (bytes[i + 2] ?? 0);
        const letters = Math.min(bytes.length - i, 3) + 1;
        for (let k = 0; k < letters; ++k) out += kLetters[(three >> (18 - 6 * k)) & 63];
    }
    return `NT1.${out}.${hash32(out).toString(16).padStart(8, '0')}`;
}
// Null: it is none, or it did not come whole. JSON as it is can be read, too.
export function fromCode(code: string): JsonObject | null {
    const clean = code.trim();
    let written = clean;
    if (!clean.startsWith('{')) {
        const parts = clean.split('.');
        if (parts.length !== 3 || parts[0] !== 'NT1' || hash32(parts[1]).toString(16).padStart(8, '0') !== parts[2]) return null;
        const bytes: number[] = [];
        for (let i = 0; i < parts[1].length; i += 4) {
            const four = [0, 1, 2, 3].map(k => kLetters.indexOf(parts[1][i + k] ?? 'A'));
            if (four.some(value => value < 0)) return null;
            const three = (four[0] << 18) | (four[1] << 12) | (four[2] << 6) | four[3];
            const count = Math.min(parts[1].length - i, 4) - 1;
            for (let k = 0; k < count; ++k) bytes.push((three >> (16 - 8 * k)) & 255);
        }
        written = fromBytes(bytes);
    }
    try {
        const json = JSON.parse(written) as Json;
        return isObject(json) ? json : null;
    } catch {
        return null;
    }
}
export function presetFromCode(code: string): Preset | null {
    const json = fromCode(code);
    if (!json || !isObject(get(json, 'set')) || text(get(json, 'species')) !== '') return null;
    return readPreset(json);
}
