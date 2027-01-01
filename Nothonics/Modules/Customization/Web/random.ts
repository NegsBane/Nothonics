import { flag, get, has, isObject, items, members, namesOf, number, text } from './json';
import type { Json } from './json';
import { covers, isOf, readColor, suits, writeColor } from './catalog';
import type { Catalog, Condition, Feature, Layer, Option, Setting, Sheet, Single } from './catalog';
import { Chance, hundredths } from './chance';
import { fitted, kVersion, layersOf, newConfig, readSetting, same, shareOf } from './config';
import type { Config } from './config';
import { settle } from './rules';
import type { Settled } from './rules';
import { completeLayer, holdAll, holdsInLayer, resolve } from './traits';

// People by chance. How each feature goes about it is data: "random" of the feature, "random" of the files (rules.json), what the
// caller asks for. The same seed gives the same person, here and in the engine. Each feature has chance of its own, so that a new
// one, or a lock, does not turn everything else over.
export interface RandomOptions {
    seed: number;
    strength?: number; // 0 modest, 0.5 as people are, 1 wild
    scope?: readonly string[]; // features, "category/group", categories; without it everything
    locks?: readonly string[]; // the same: these stay
    constraints?: Json; // {"body.height": {"min": 160}, "hair.style": {"not": ["mohawk"]}, "hair.beard": "none", "makeup.paint": false}
}

type Rules = Map<string, Json>;

// How chance goes about one feature: what was said last counts, weights and fields add up. Null: it stays out.
function rulesOf(layers: readonly Json[], sheet: Sheet): Rules | null {
    let rules: Rules | null = new Map();
    const lay = (json: Json): void => {
        for (const [key, value] of members(json)) {
            if (key === 'species' || key === 'sex') continue;
            const known = rules?.get(key) ?? null;
            rules?.set(key, (key === 'weights' || key === 'fields') && isObject(known) && isObject(value) ? { ...known, ...value } : value);
        }
    };
    for (const json of layers) {
        if (json === null) continue;
        if (json === false) {
            rules = null;
            continue;
        }
        rules ??= new Map();
        if (!isObject(json)) {
            if (json !== true) rules.set('is', json);
            continue;
        }
        lay(json);
        lay(get(get(json, 'sex'), sheet.sex));
        for (const [species, more] of members(get(json, 'species'))) {
            if (!isOf(sheet.species, [species])) continue;
            lay(more);
            lay(get(get(more, 'sex'), sheet.sex));
        }
    }
    return rules;
}

const brightness = (color: number): number => ((color >> 16) * 3 + ((color >> 8) & 255) * 6 + (color & 255)) / 2550;
// Towards white, or with less than 0 towards black
function lighter(color: number, by: number): number {
    const change = (c: number): number => Math.floor((by < 0 ? c * (1 + by) : c + (255 - c) * by) + 0.5);
    return (change(color >> 16) << 16) | (change((color >> 8) & 255) << 8) | change(color & 255);
}
const between = (json: Json, chance: Chance): number => {
    const from = number(items(json)[0] ?? null);
    const to = number(items(json)[1] ?? null);
    return from + (to - from) * chance.next();
};

class Maker {
    private readonly catalog: Catalog;
    private readonly sheet: Sheet;
    private readonly options: RandomOptions;
    private readonly strength: number;
    private readonly values: Setting[];
    private readonly state: number[]; // of each feature: 0 to be made, 1 being made, 2 there
    private readonly made: boolean[];
    private readonly schemes = new Map<string, Json>();

    constructor(catalog: Catalog, sheet: Sheet, config: Config, options: RandomOptions) {
        this.catalog = catalog;
        this.sheet = sheet;
        this.options = options;
        this.strength = Math.min(Math.max(options.strength ?? 0.5, 0), 1);
        this.values = resolve(catalog, sheet, config);
        const scope = options.scope ?? [];
        const locks = options.locks ?? [];
        this.state = sheet.features.map(f => (!f.available || (scope.length > 0 && !scope.some(one => covers(one, f))) || locks.some(one => covers(one, f)) ? 2 : 0));
        this.made = sheet.features.map(() => false);
        this.choose();
    }

    run(config: Config): Config {
        this.sheet.features.forEach((_, i) => this.make(i));
        const next = { ...newConfig(config.species, config.sex, config.seed), v: kVersion };
        if ((this.options.scope ?? []).length === 0) next.seed = this.options.seed >>> 0;
        this.sheet.features.forEach((f, i) => {
            if (!this.made[i]) {
                if (f.id in config.set) next.set[f.id] = config.set[f.id];
            } else if (!same(this.values[i], f.default)) next.set[f.id] = this.values[i];
        });
        return next;
    }

    // One scheme of each group: colors that go together
    private choose(): void {
        const groups: string[] = [];
        for (const scheme of this.catalog.schemes) if (!groups.includes(scheme.group)) groups.push(scheme.group);
        for (const group of groups) {
            const all = this.catalog.schemes.filter(one => one.group === group && suits(one, this.sheet));
            const chance = new Chance(this.options.seed, `scheme ${group}`);
            const chosen = this.weighted(all.map(one => one.weight), chance);
            if (chosen < 0) continue;
            for (const [id, json] of members(all[chosen].set)) this.schemes.set(id, json);
        }
    }

    // -1: none of them has any weight
    private weighted(weights: number[], chance: Chance): number {
        let sum = 0;
        for (const one of weights) sum += Math.max(one, 0);
        let at = chance.next() * sum;
        for (let i = 0; i < weights.length; ++i) {
            if (weights[i] <= 0) continue;
            at -= weights[i];
            if (at < 0) return i;
        }
        for (let i = weights.length; i-- > 0; ) if (weights[i] > 0) return i; // the last bit of a number
        return -1;
    }

    private make(place: number): void {
        if (place < 0 || this.state[place] !== 0) return;
        this.state[place] = 1;
        const feature = this.sheet.features[place];
        const asked = get(this.options.constraints ?? null, feature.id);
        const rules = rulesOf([feature.random, ...this.catalog.chances.map(one => get(one, feature.id)), asked], this.sheet);
        if (rules) {
            this.made[place] = true;
            // What it goes by comes first
            for (const one of feature.when) this.first(one);
            for (const [id] of members(rules.get('with') ?? null)) this.make(this.catalog.find(id));
            for (const key of ['near', 'match']) this.make(this.catalog.find(text(get(rules.get(key) ?? null, 'id'))));
            if (!holdAll(feature.when, this.catalog, this.sheet, this.values)) this.values[place] = feature.default;
            else {
                const chance = new Chance(this.options.seed, feature.id);
                const scheme = asked === null ? this.schemes.get(feature.id) : undefined;
                if (scheme !== undefined) rules.set('is', scheme).set('scheme', true);
                this.values[place] = feature.kind === 'layers' ? this.layers(feature, rules, chance) : this.single(feature, rules, chance, []) ?? feature.default;
            }
        }
        this.state[place] = 2;
    }
    private first(condition: Condition): void {
        if (condition.test === 'any') for (const one of condition.any) this.first(one);
        else this.make(this.catalog.find(condition.id));
    }

    // Null: as usual. `taken`: options that are not chosen again
    private single(feature: Feature, rules: Rules, chance: Chance, taken: string[]): Single | null {
        const fixed = rules.get('is') ?? null;
        if (fixed !== null) {
            if (feature.kind === 'slider') return typeof fixed === 'number' ? fitted(feature, fixed) : null;
            if (feature.kind === 'toggle') return typeof fixed === 'boolean' ? fixed : null;
            if (feature.kind === 'color') {
                const color = readColor(fixed);
                return color === null ? null : writeColor(rules.has('scheme') ? lighter(color, chance.bell() * number(rules.get('vary') ?? null)) : color);
            }
            return feature.options.some(one => one.id === fixed) ? text(fixed) : null;
        }
        // How often it is anything but usual
        const often = rules.get('chance');
        const rare = typeof often === 'number' && often < 1;
        const hit = chance.next();
        if (rare && hit >= often * (0.5 + this.strength)) return null;
        switch (feature.kind) {
            case 'slider': return this.slider(feature, rules, chance, typeof often === 'number');
            case 'toggle': return typeof often === 'number' ? !(feature.default as boolean) : hit < 0.5;
            case 'color': return this.color(feature, rules, chance);
            case 'choice': return this.choice(feature, rules, chance, typeof often === 'number', taken);
            default: return null;
        }
    }

    private slider(feature: Feature, rules: Rules, chance: Chance, rare: boolean): number {
        const usual = feature.default as number;
        const share = flag(rules.get('share') ?? null);
        const limit = (key: string, otherwise: number): number => {
            const value = rules.get(key);
            if (typeof value !== 'number') return otherwise;
            return Math.min(Math.max(share ? feature.min + value * (feature.max - feature.min) : value, feature.min), feature.max);
        };
        const low = limit('min', feature.min);
        const high = Math.max(limit('max', feature.max), low);
        const bell = chance.bell();
        const spread = rules.get('spread');
        let value: number;
        if (typeof spread !== 'number' && !rare && (rules.has('min') || rules.has('max'))) value = low + (high - low) * (bell * 0.5 + 0.5);
        else {
            const wide = (typeof spread === 'number' ? spread : rare ? 1 : 0.35) * (0.4 + 1.2 * this.strength);
            let off = (rare ? (bell < 0 ? bell * 0.9 - 0.1 : bell * 0.9 + 0.1) : bell) * wide;
            // Goes with others: the heavy are fat or strong
            const others = members(rules.get('with') ?? null);
            if (others.length > 0) {
                let own = 1;
                let sum = 0;
                for (const [id, by] of others) {
                    const place = this.catalog.find(id);
                    const other = this.sheet.features[place];
                    if (!other || other.kind !== 'slider' || typeof by !== 'number') continue;
                    own -= Math.abs(by);
                    sum += by * shareOf(other, this.values[place] as number);
                }
                off = off * Math.max(own, 0) + sum;
            }
            if (usual <= feature.min) off = Math.abs(off);
            else if (usual >= feature.max) off = -Math.abs(off);
            off = Math.min(Math.max(off, -1), 1);
            value = usual + off * (off < 0 ? usual - feature.min : feature.max - usual);
        }
        value = Math.min(Math.max(value, low), high);
        return fitted(feature, feature.step > 0 ? value : hundredths(value));
    }

    private allowed(rules: Rules, id: string): boolean {
        const only = rules.get('in') ?? null;
        return (only === null || namesOf(only).includes(id)) && !namesOf(rules.get('not') ?? null).includes(id);
    }

    private choice(feature: Feature, rules: Rules, chance: Chance, rare: boolean, taken: string[]): string | null {
        const weights = rules.get('weights') ?? null;
        const weigh = (option: Option): number => {
            if (!this.allowed(rules, option.id) || taken.includes(option.id) || (rare && option.id === feature.default)) return 0;
            let weight = number(get(weights, option.id), 1);
            if (option.id === feature.default) weight *= 1 + 2 * (1 - this.strength);
            // What comes from one people is worn by them above all
            if (option.theme !== '') weight *= isOf(this.sheet.species, [option.theme]) ? 4 : 0.2 * (0.5 + this.strength);
            return weight;
        };
        const chosen = this.weighted(feature.options.map(weigh), chance);
        return chosen < 0 ? null : feature.options[chosen].id;
    }

    private color(feature: Feature, rules: Rules, chance: Chance): string | null {
        const colorOf = (json: Json): number | null => {
            const place = this.catalog.find(text(get(json, 'id')));
            return place < 0 ? null : readColor(this.values[place] as Json);
        };
        // A lighter or darker shade of another one
        const near = rules.get('near') ?? null;
        const base = colorOf(near);
        if (base !== null) return writeColor(lighter(base, between(get(near, 'lighter'), chance)));
        const first = number(rules.get('first') ?? null, feature.swatches.length);
        let from = feature.swatches.slice(0, first).filter(one => this.allowed(rules, one));
        // Those that are lighter or darker than another one by so much, or the one that comes nearest to it
        const match = rules.get('match') ?? null;
        const beside = colorOf(match);
        if (beside !== null && from.length > 0) {
            const low = number(items(get(match, 'lighter'))[0] ?? null);
            const high = number(items(get(match, 'lighter'))[1] ?? null);
            const miss = from.map(one => {
                const off = brightness(readColor(one) ?? 0) - brightness(beside);
                return off < low ? low - off : off > high ? off - high : 0;
            });
            const least = Math.min(...miss);
            from = from.filter((_, i) => miss[i] === least);
        }
        const weights = rules.get('weights') ?? null;
        const chosen = this.weighted(from.map(one => number(get(weights, one), 1)), chance);
        if (chosen < 0) return null;
        const vary = number(rules.get('vary') ?? null);
        const shade = chance.bell() * vary;
        return vary > 0 ? writeColor(lighter(readColor(from[chosen]) ?? 0, shade)) : from[chosen];
    }

    private layers(feature: Feature, rules: Rules, chance: Chance): Layer[] {
        const fixed = rules.get('is') ?? null;
        if (fixed !== null) return layersOf(readSetting(fixed, feature) ?? []);
        const often = number(rules.get('chance') ?? null, 0.5);
        if (often < 1 && chance.next() >= often * (0.5 + this.strength)) return [];
        const count = Math.min(1 + chance.below(Math.max(number(rules.get('count') ?? null, 1), 1)), feature.most);
        const distinct = namesOf(rules.get('distinct') ?? null);
        const fields = rules.get('fields') ?? null;
        const all: Layer[] = [];
        const taken = new Map<string, string[]>(distinct.map(id => [id, []]));
        for (let i = 0; i < count; ++i) {
            const layer: Layer = {};
            const said: Json[] = []; // by the options that were chosen, about the other fields
            for (const field of feature.fields) {
                if (!field.available || field.kind === 'picture' || !holdAllInLayer(field.when, feature, layer)) continue;
                const about = said.map(one => get(one, field.id));
                const own = rulesOf([field.random, get(fields, field.id), ...about], this.sheet);
                // Without a word about it a field is as usual; the choices and colors of a layer are what it is made of
                if (!own || (own.size === 0 && field.kind !== 'choice' && field.kind !== 'color')) continue;
                const used = taken.get(field.id);
                const value = this.single(field, own, new Chance(this.options.seed, `${feature.id} ${i} ${field.id}`), used ?? []);
                const right = value ?? (field.default as Single);
                if (used) used.push(String(right));
                if (right !== field.default) layer[field.id] = right;
                const option = field.options.find(one => one.id === right);
                if (option && has(option.data, 'random')) said.push(get(option.data, 'random'));
            }
            all.push(layer);
        }
        return all;
    }
}
const holdAllInLayer = (all: readonly Condition[], feature: Feature, layer: Layer): boolean => all.every(one => holdsInLayer(one, feature, completeLayer(feature, layer)));

// Somebody else, or another part of them. Rules are kept, and what is locked stays.
export function randomize(config: Config, catalog: Catalog, options: RandomOptions): Settled {
    const sheet = catalog.sheet(config.species, config.sex);
    if (!sheet) return { config, fired: [] };
    const next = new Maker(catalog, sheet, config, options).run(config);
    return settle(next, catalog, [], options.locks ?? []);
}
// Somebody new. Null: there is no such species.
export function randomPerson(catalog: Catalog, species: string, sex: string, options: RandomOptions): Config | null {
    const sheet = catalog.sheet(species, sex);
    return sheet && randomize(newConfig(sheet.species.id, sheet.sex), catalog, options).config;
}
