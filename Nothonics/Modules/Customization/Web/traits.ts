import { readColor } from './catalog';
import type { Catalog, Condition, Feature, Layer, Setting, Sheet } from './catalog';
import { shareOf } from './config';
import type { Config } from './config';

// How somebody is, when all is said: each feature has a value. What the species does not have, what the game has turned off and
// what does not come to bear (Feature.when) has its plain default: no horns, no glow. The same as Traits.h in the engine.

// Whether conditions hold, with the values of all features in their order
export function holds(condition: Condition, catalog: Catalog, sheet: Sheet, values: readonly Setting[]): boolean {
    if (condition.test === 'any') return condition.any.some(one => holds(one, catalog, sheet, values));
    const place = catalog.find(condition.id);
    return place >= 0 && matches(condition, sheet.features[place], values[place]);
}
export const holdAll = (all: readonly Condition[], catalog: Catalog, sheet: Sheet, values: readonly Setting[]): boolean => all.every(one => holds(one, catalog, sheet, values));

// The same for the fields of a layer, among each other
export function holdsInLayer(condition: Condition, feature: Feature, layer: Layer): boolean {
    if (condition.test === 'any') return condition.any.some(one => holdsInLayer(one, feature, layer));
    const field = feature.fields.find(one => one.id === condition.id);
    return !!field && matches(condition, field, layer[field.id] ?? field.default);
}

function matches(condition: Condition, feature: Feature, value: Setting): boolean {
    const amount = amountOf(feature, value);
    if (condition.test === 'above') return amount > condition.number;
    if (condition.test === 'below') return amount < condition.number;
    const word = feature.kind === 'choice' || feature.kind === 'picture' ? (value as string) : '';
    const among = condition.names.length === 0 ? amount === condition.number : condition.names.includes(word);
    return among === (condition.test === 'is' || condition.test === 'in');
}
// Of toggles 0 or 1, of layers how many there are
function amountOf(feature: Feature, value: Setting): number {
    if (Array.isArray(value)) return value.length;
    if (typeof value === 'boolean') return value ? 1 : 0;
    if (typeof value === 'number') return value;
    return feature.kind === 'color' ? readColor(value) ?? 0 : 0;
}

// A layer with all of its fields: those that were not written have their defaults
export function completeLayer(feature: Feature, written: Layer): Layer {
    const whole: Layer = {};
    for (const field of feature.fields) whole[field.id] = written[field.id] ?? (field.default as string | number | boolean);
    return whole;
}

// The value of each feature, in their order
export function resolve(catalog: Catalog, sheet: Sheet, config: Config): Setting[] {
    const values = sheet.features.map(feature => feature.default);
    for (const id of Object.keys(config.set)) {
        const place = catalog.find(id);
        if (place < 0 || !sheet.features[place].available) continue;
        const value = config.set[id];
        values[place] = Array.isArray(value) ? value.map(layer => completeLayer(sheet.features[place], layer)) : value;
    }
    // What stands on something that is not there falls, and what stands on that: a few rounds, since they may be in any order
    for (let round = 0; round < 4; ++round) {
        let changed = false;
        sheet.features.forEach((feature, i) => {
            if (feature.when.length === 0 || holdAll(feature.when, catalog, sheet, values)) return;
            if (Array.isArray(values[i]) ? (values[i] as Layer[]).length === 0 : values[i] === feature.default) return;
            values[i] = feature.default;
            changed = true;
        });
        if (!changed) break;
    }
    return values;
}

export class Traits {
    readonly sheet: Sheet;
    readonly values: Setting[];
    readonly config: Config;
    private readonly catalog: Catalog;

    // There must be such a species
    constructor(catalog: Catalog, config: Config) {
        const sheet = catalog.sheet(config.species, config.sex);
        if (!sheet) throw new Error(`There is no species '${config.species}'`);
        this.catalog = catalog;
        this.sheet = sheet;
        this.config = config;
        this.values = resolve(catalog, sheet, config);
    }

    get species(): string {
        return this.config.species;
    }
    get sex(): string {
        return this.config.sex;
    }
    get seed(): number {
        return this.config.seed;
    }
    // Also for a species that is like the other one
    isSpecies(id: string): boolean {
        return this.sheet.species.id === id || this.sheet.species.like === id;
    }
    feature(id: string): Feature | null {
        return this.sheet.features[this.catalog.find(id)] ?? null;
    }
    value(id: string): Setting | null {
        return this.values[this.catalog.find(id)] ?? null;
    }

    // As the slider says: centimeters, 0 … 1, -1 … 1
    number(id: string): number {
        const value = this.value(id);
        return typeof value === 'number' ? value : value === true ? 1 : 0;
    }
    // How far from the default: -1 at the smallest, 0, 1 at the largest
    share(id: string): number {
        const feature = this.feature(id);
        return feature && feature.kind === 'slider' ? shareOf(feature, this.number(id)) : 0;
    }
    on(id: string): boolean {
        return this.number(id) !== 0;
    }
    choice(id: string): string {
        const feature = this.feature(id);
        return feature && (feature.kind === 'choice' || feature.kind === 'picture') ? (this.value(id) as string) : '';
    }
    is(id: string, option: string): boolean {
        return this.choice(id) === option;
    }
    // "#f1c7a5"
    color(id: string): string {
        const feature = this.feature(id);
        return feature && feature.kind === 'color' ? (this.value(id) as string) : '#000000';
    }
    // Complete: each has all its fields
    layers(id: string): Layer[] {
        const value = this.value(id);
        return Array.isArray(value) ? value : [];
    }
    // Whether it was chosen, and not left as it is
    changed(id: string): boolean {
        return id in this.config.set;
    }
    // Whether it can be changed now: this species has it, and what it stands on is there
    shown(feature: Feature): boolean {
        return feature.available && holdAll(feature.when, this.catalog, this.sheet, this.values);
    }
    // From 0 (just grown up) to 1 (as old as it gets), with "general.ageLook"
    aged(): number {
        const { adult, old, oldest } = this.sheet.species;
        const years = this.number('general.age');
        const clamp = (x: number): number => Math.min(Math.max(x, 0), 1);
        // Old age begins at .6 of the way: until there it goes slowly
        const share = years <= old ? 0.6 * clamp((years - adult) / Math.max(old - adult, 1)) : 0.6 + 0.4 * clamp((years - old) / Math.max(oldest - old, 1));
        return clamp(share + this.number('general.ageLook') * 0.5);
    }
}
