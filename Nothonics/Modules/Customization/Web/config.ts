import { get, isObject, members, number as numberOf, text } from './json';
import type { Json, JsonObject } from './json';
import { readColor, writeColor } from './catalog';
import type { Catalog, Feature, Layer, Setting, Sheet, Single } from './catalog';

// What somebody chose: a species, a sex, and only what differs from the usual. It is JSON as it stands, and is never changed: what
// changes something returns another one.
//
//   {"v": 1, "species": "elf", "sex": "female", "seed": 71, "set": {"body.height": 183, "hair.style": "braid", "hair.color": "#c45a26",
//    "deco.tattoos": [{"design": "leafVine", "place": "shoulderR", "size": 0.8}]}}
export interface Config {
    v: number;
    species: string;
    sex: string;
    seed: number; // for what is left to chance: where freckles sit
    set: { [feature: string]: Setting };
}
export const kVersion = 1;

export const newConfig = (species: string, sex: string, seed = 0): Config => ({ v: kVersion, species, sex, seed: seed >>> 0, set: {} });

// Into the range and onto the steps of the slider
export function fitted(feature: Feature, value: number): number {
    if (!(value >= feature.min)) return feature.min; // what is no number, too
    if (value > feature.max) return feature.max;
    if (feature.step <= 0) return value;
    const steps = (value - feature.min) / feature.step;
    const stepped = feature.min + Math.floor(steps + 0.5) * feature.step;
    return stepped > feature.max ? feature.max : stepped;
}

// Null: this is no value for it
export function readSingle(json: Json, feature: Feature): Single | null {
    switch (feature.kind) {
        case 'slider': return typeof json === 'number' ? fitted(feature, json) : null;
        case 'toggle': return typeof json === 'boolean' ? json : null;
        case 'color': {
            const color = readColor(json);
            return color === null ? null : writeColor(color);
        }
        case 'choice': return typeof json === 'string' && feature.options.some(one => one.id === json) ? json : null;
        case 'picture': return typeof json === 'string' ? json : null;
        case 'layers': return null;
    }
}
export function readLayer(json: Json, feature: Feature): Layer {
    const layer: Layer = {};
    for (const [key, value] of members(json)) {
        const field = feature.fields.find(one => one.id === key);
        const single = field && field.available ? readSingle(value, field) : null;
        if (single !== null) layer[key] = single;
    }
    return layer;
}
export function readSetting(json: Json, feature: Feature): Setting | null {
    if (feature.kind !== 'layers') return readSingle(json, feature);
    if (!Array.isArray(json)) return null;
    const layers: Layer[] = [];
    for (const written of json) {
        if (layers.length >= feature.most || !isObject(written)) break;
        layers.push(readLayer(written, feature));
    }
    return layers;
}

// What the catalog does not know is left out, and what is out of range is moved into it. Null: there is no such species.
export function readConfig(json: unknown, catalog: Catalog): Config | null {
    let from = json as Json;
    if (typeof json === 'string') {
        try {
            from = JSON.parse(json) as Json;
        } catch {
            return null;
        }
    }
    const sheet = catalog.sheet(text(get(from, 'species')), text(get(from, 'sex')));
    if (!sheet) return null;
    const config = newConfig(sheet.species.id, sheet.sex, numberOf(get(from, 'seed')));
    for (const [key, value] of members(get(from, 'set'))) {
        const feature = sheet.features[catalog.find(key)];
        const setting = feature && feature.available ? readSetting(value, feature) : null;
        if (setting !== null) config.set[key] = setting;
    }
    return config;
}

// In the order of the catalog, so that equal ones have the same text
export function writeConfig(config: Config, catalog: Catalog): JsonObject {
    const set: JsonObject = {};
    const known = Object.keys(config.set).map(id => ({ id, at: catalog.find(id) })).filter(one => one.at >= 0);
    known.sort((a, b) => a.at - b.at);
    const sheet = catalog.sheet(config.species, config.sex);
    if (sheet) {
        for (const { id, at } of known) {
            const value = config.set[id];
            set[id] = Array.isArray(value) ? value.map(layer => writeLayer(layer, sheet.features[at])) : value;
        }
    }
    return { v: kVersion, species: config.species, sex: config.sex, seed: config.seed, set };
}
export const toText = (config: Config, catalog: Catalog): string => JSON.stringify(writeConfig(config, catalog));
function writeLayer(layer: Layer, feature: Feature): JsonObject {
    const out: JsonObject = {};
    for (const field of feature.fields) if (field.id in layer) out[field.id] = layer[field.id];
    return out;
}

export const same = (a: Setting, b: Setting): boolean => (Array.isArray(a) && Array.isArray(b) ? a.length === b.length && a.every((layer, i) => sameLayer(layer, b[i])) : a === b);
const sameLayer = (a: Layer, b: Layer): boolean => Object.keys(a).length === Object.keys(b).length && Object.keys(a).every(key => a[key] === b[key]);

// With another value. What is as usual is not kept.
export function withSetting(config: Config, sheet: Sheet, catalog: Catalog, id: string, value: Setting): Config {
    const feature = sheet.features[catalog.find(id)];
    const set = { ...config.set };
    if (feature && same(value, feature.default)) delete set[id];
    else set[id] = value;
    return { ...config, set };
}
export function without(config: Config, id: string): Config {
    if (!(id in config.set)) return config;
    const set = { ...config.set };
    delete set[id];
    return { ...config, set };
}

// How far from the default: -1 at the smallest, 0, 1 at the largest; and back
export function shareOf(feature: Feature, value: number): number {
    const usual = feature.default as number;
    const off = value - usual;
    const room = off < 0 ? usual - feature.min : feature.max - usual;
    return room > 0 ? off / room : 0;
}
export function fromShare(feature: Feature, share: number): number {
    const usual = feature.default as number;
    const value = usual + share * (share < 0 ? usual - feature.min : feature.max - usual);
    // Without steps to a thousandth, so that nothing is left of the way there and back
    return fitted(feature, feature.step > 0 ? value : Math.floor(value * 1000 + 0.5) / 1000);
}
export const layersOf = (value: Setting): Layer[] => (Array.isArray(value) ? value : []);
