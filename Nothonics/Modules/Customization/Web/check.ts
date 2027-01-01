import { get, has, isObject, members, number, text } from './json';
import type { Json } from './json';
import { readColor } from './catalog';
import type { Catalog, Feature, Layer } from './catalog';
import { fromShare, kVersion, newConfig, readConfig, readLayer, shareOf, withSetting } from './config';
import type { Config } from './config';
import { broken, settle } from './rules';
import type { Fired } from './rules';
import { resolve } from './traits';

export type Fault = 'json' | 'version' | 'species' | 'sex' | 'unknown' | 'missing' | 'kind' | 'range' | 'option' | 'layers' | 'rule';
export interface Issue {
    fault: Fault;
    id: string; // the feature, "deco.tattoos.size" for the field of a layer, or the rule
    text: string;
}

// Everything that is wrong with a configuration. Empty: nothing.
export function validate(json: unknown, catalog: Catalog): Issue[] {
    let from = json as Json;
    if (typeof json === 'string') {
        try {
            from = JSON.parse(json) as Json;
        } catch {
            from = null;
        }
    }
    if (!isObject(from)) return [{ fault: 'json', id: '', text: 'This is no configuration.' }];
    const issues: Issue[] = [];
    const add = (fault: Fault, id: string, what: string): number => issues.push({ fault, id, text: what });
    if (number(get(from, 'v'), kVersion) > kVersion) add('version', '', 'It comes from a newer version.');
    const species = text(get(from, 'species'));
    const sex = text(get(from, 'sex'));
    const sheet = catalog.sheet(species, sex);
    if (!sheet) {
        add('species', '', `There is no species '${species}'.`);
        return issues;
    }
    if (sheet.sex !== sex) add('sex', '', `${sheet.species.name}: there is no sex '${sex}'.`);

    const single = (value: Json, feature: Feature, id: string): void => {
        const right = feature.kind === 'slider' ? typeof value === 'number' : feature.kind === 'toggle' ? typeof value === 'boolean' : feature.kind === 'color' ? readColor(value) !== null : typeof value === 'string';
        if (!right) add('kind', id, `${feature.name}: this is no value for it.`);
        else if (feature.kind === 'slider' && !((value as number) >= feature.min && (value as number) <= feature.max)) add('range', id, `${feature.name}: it goes from ${feature.min} to ${feature.max}.`);
        else if (feature.kind === 'choice' && !feature.options.some(one => one.id === value)) add('option', id, `${feature.name}: ${sheet.species.name} cannot choose '${text(value)}'.`);
    };
    for (const [id, value] of members(get(from, 'set'))) {
        const feature = sheet.features[catalog.find(id)];
        if (!feature) add('unknown', id, `There is no feature '${id}'.`);
        else if (!feature.available) add('missing', id, `${sheet.species.name}: ${feature.name} is not available.`);
        else if (feature.kind !== 'layers') single(value, feature, id);
        else if (!Array.isArray(value)) add('kind', id, `${feature.name}: this is no value for it.`);
        else {
            if (value.length > feature.most) add('layers', id, `${feature.name}: no more than ${feature.most}.`);
            for (const layer of value) {
                if (!isObject(layer)) add('kind', id, `${feature.name}: this is no value for it.`);
                for (const [key, part] of members(layer)) {
                    const field = feature.fields.find(one => one.id === key);
                    if (!field) add('unknown', `${id}.${key}`, `${feature.name}: there is no '${key}'.`);
                    else if (!field.available) add('missing', `${id}.${key}`, `${sheet.species.name}: ${field.name} is not available.`);
                    else single(part, field, `${id}.${key}`);
                }
            }
        }
    }
    const config = readConfig(from, catalog);
    if (config) {
        const values = resolve(catalog, sheet, config);
        for (const rule of catalog.rules) if (broken(rule, catalog, sheet, values)) add('rule', rule.id, rule.text);
    }
    return issues;
}

export interface Changed {
    config: Config;
    fired: Fired[];
    lost: string[]; // the features whose choice does not exist any more
}

// What can be used of it. Null: there is no such species.
export function repair(json: unknown, catalog: Catalog): Changed | null {
    const config = readConfig(json, catalog);
    return config && { ...settle(config, catalog), lost: [] };
}

// Of another species or sex. A tall elf becomes a tall dwarf; choices stay where they exist.
export function convert(config: Config, catalog: Catalog, species: string, sex: string): Changed | null {
    const before = catalog.sheet(config.species, config.sex);
    const after = catalog.sheet(species, sex);
    if (!before || !after) return null;
    let next = { ...newConfig(after.species.id, after.sex, config.seed) };
    const lost: string[] = [];
    for (const id of Object.keys(config.set)) {
        const place = catalog.find(id);
        const old = before.features[place];
        const feature = after.features[place];
        const value = config.set[id];
        if (!old || !old.available) continue;
        if (!feature.available) {
            lost.push(id);
            continue;
        }
        if (typeof value === 'number') {
            const alike = old.min === feature.min && old.max === feature.max && old.default === feature.default;
            next = withSetting(next, after, catalog, id, alike ? value : fromShare(feature, shareOf(old, value)));
        } else if (Array.isArray(value)) {
            const layers: Layer[] = [];
            for (const layer of value.slice(0, feature.most)) {
                // A ring in the tip of an ear is not worn elsewhere
                const possible = feature.fields.every(field => field.kind !== 'choice' || !has(layer, field.id) || field.options.some(one => one.id === layer[field.id]) || !field.available);
                if (possible) layers.push(readLayer(layer, feature));
            }
            if (layers.length < value.length) lost.push(id);
            next = withSetting(next, after, catalog, id, layers);
        } else if (feature.kind === 'choice' ? !feature.options.some(one => one.id === value) : feature.kind === 'color' && old.swatches.includes(value as string) && !feature.swatches.includes(value as string)) {
            lost.push(id); // green skin that was one of those of orcs is not taken along to elves; a color of one's own is
        } else next = withSetting(next, after, catalog, id, value);
    }
    return { ...settle(next, catalog), lost };
}
