import { flag, get, has, isObject, items, members, namesOf, number, text } from './json';
import type { Json } from './json';

// What can be changed about a character, as data: each adjustment has a definition with its range, its default, its name and its
// place in the editor, by species and sex. The same as Catalog.h in the engine. The files: README.md of the module.

export type Kind = 'slider' | 'choice' | 'color' | 'toggle' | 'layers' | 'picture';
export type Single = number | boolean | string;
export type Layer = { [field: string]: Single };
// Sliders have numbers, toggles true or false, colors "#f1c7a5", choices the id of their option, pictures text
export type Setting = Single | Layer[];

export type Test = 'is' | 'not' | 'in' | 'notIn' | 'above' | 'below' | 'any';
export interface Condition {
    test: Test;
    id: string;
    number: number;
    names: string[];
    any: Condition[];
}

export interface Option {
    id: string;
    name: string;
    kind: string; // what sort of thing it is, where a list serves several features
    theme: string; // the species that it comes from; anybody may wear it
    data: Json; // all that was written about it
}

export interface Feature {
    id: string;
    category: string;
    group: string;
    kind: Kind;
    name: string;
    text: string;
    low: string;
    high: string;
    unit: string;
    available: boolean; // for this species, and not turned off by the game
    min: number;
    max: number;
    step: number; // 0: as fine as one likes
    default: Setting;
    options: Option[]; // only those that this species can choose
    swatches: string[]; // suggestions; every other color may be chosen, too
    when: Condition[]; // without these it changes nothing, and an editor does not show it
    most: number; // layers
    fields: Feature[]; // of a layer
    random: Json; // how chance goes about it
    data: Json; // the definition as it was written first
}

export interface Group {
    id: string;
    name: string;
    text: string;
    focus: string; // where a camera looks: body, upper, lower, arms, back, head, side, face, eyes, mouth
    expression: string; // the face that shows it best, such as a grin for teeth
    data: Json;
}
export interface Category {
    id: string;
    name: string;
    text: string;
    focus: string;
    order: number;
    groups: Group[];
}
export interface Species {
    id: string;
    like: string; // whose features and body it has, too
    name: string;
    sexes: string[];
    adult: number;
    old: number;
    oldest: number;
}
export interface Sheet {
    species: Species;
    sex: string;
    features: Feature[]; // in the order of the catalog
}
export interface Rule {
    id: string;
    text: string;
    only: string[];
    if: Condition[];
    must: Condition[];
    set: Json;
    back: Json;
}
export interface Preset {
    id: string;
    kind: string; // height, weight, body, look; "own" for those that players save
    name: string;
    text: string;
    only: string[];
    sex: string;
    clear: string[]; // what is reset before: features, "category/group", categories, "*"
    set: Json;
}
// Colors, or whatever else, that go together: chance takes one of each group
export interface Scheme {
    id: string;
    group: string;
    only: string[];
    sex: string;
    weight: number;
    set: Json;
}

interface Raw {
    id: string;
    category: string;
    written: Json[]; // the definition, and after it what later files change about it
}

export function readColor(value: Json): number | null {
    return typeof value === 'string' && /^#[0-9a-fA-F]{6}$/.test(value) ? parseInt(value.slice(1), 16) : null;
}
export const writeColor = (color: number): string => '#' + (color & 0xffffff).toString(16).padStart(6, '0');

export const isOf = (species: Species, names: string[]): boolean => names.includes(species.id) || (species.like !== '' && names.includes(species.like));
// A rule, a preset or a scheme for this species and sex
export const suits = (one: { only: string[]; sex?: string }, sheet: Sheet): boolean => (one.only.length === 0 || isOf(sheet.species, one.only)) && (!one.sex || one.sex === sheet.sex);

export function readConditions(json: Json): Condition[] {
    if (!isObject(json)) return items(json).flatMap(readConditions);
    const one: Condition = { test: 'is', id: text(get(json, 'id')), number: 0, names: [], any: [] };
    if (has(json, 'any')) return [{ ...one, test: 'any', any: readConditions(get(json, 'any')) }];
    for (const test of ['is', 'not', 'in', 'notIn', 'above', 'below'] as const) {
        if (!has(json, test)) continue;
        const value = get(json, test);
        one.test = test;
        if (typeof value === 'boolean') one.number = value ? 1 : 0;
        else if (typeof value === 'number') one.number = value;
        else one.names = namesOf(value);
        break;
    }
    return [one];
}

export class Catalog {
    readonly species: Species[] = [];
    readonly categories: Category[] = [];
    readonly rules: Rule[] = [];
    readonly presets: Preset[] = [];
    readonly schemes: Scheme[] = [];
    readonly chances: Json[] = []; // the "random" of the files, which stands over that of the features

    private readonly files: Json[];
    private readonly raw: Raw[] = [];
    private readonly places = new Map<string, number>();
    private readonly switches = new Map<string, { off: boolean; at: number }>();
    private readonly sheets = new Map<string, Sheet>();
    private readonly wrong: string[] = [];
    private whole = false;

    // The files in their order (Assets/Customization of the pack, those of the game after them): parsed, or as text
    constructor(files: readonly unknown[]) {
        this.files = files.map((file, i) => {
            if (typeof file !== 'string') return file as Json;
            try {
                return JSON.parse(file) as Json;
            } catch {
                this.wrong.push(`file ${i + 1} is no JSON`);
                return null;
            }
        });
        this.read();
    }

    // What is wrong in the files. Only this reads all species at once; without it each is read when it is asked for.
    get problems(): readonly string[] {
        if (!this.whole) {
            this.whole = true;
            for (const species of this.species) for (const sex of species.sexes) this.sheet(species.id, sex);
        }
        return this.wrong;
    }

    // Null: there is no such species. A sex that it does not have gives its first one.
    sheet(species: string, sex: string): Sheet | null {
        const known = this.species.find(one => one.id === species);
        if (!known) return null;
        const right = known.sexes.includes(sex) ? sex : known.sexes[0];
        const key = `${known.id}/${right}`;
        let sheet = this.sheets.get(key);
        if (!sheet) {
            sheet = { species: known, sex: right, features: this.raw.map(raw => this.feature(raw.written, raw.category, known, right)) };
            this.sheets.set(key, sheet);
        }
        return sheet;
    }

    // Its place in the features of each sheet, -1 if there is no such thing
    find(feature: string): number {
        return this.places.get(feature) ?? -1;
    }
    palette(name: string): string[] {
        for (let i = this.files.length; i-- > 0; ) {
            const colors = items(get(get(this.files[i], 'palettes'), name)).filter(one => readColor(one) !== null);
            if (colors.length > 0) return colors.map(one => text(one).toLowerCase());
        }
        return [];
    }

    private turnedOff(...ids: string[]): boolean {
        let last = { off: false, at: -1 };
        for (const id of ids) {
            const one = this.switches.get(id);
            if (one && one.at > last.at) last = one;
        }
        return last.off;
    }

    private read(): void {
        let at = 0;
        for (const file of this.files) {
            for (const [key, off] of [['disable', true], ['enable', false]] as const) {
                for (const id of items(get(file, key))) this.switches.set(text(id), { off, at: at++ });
            }
        }
        for (const file of this.files) {
            for (const [id, json] of members(get(file, 'species'))) this.readSpecies(id, json);
            if (isObject(get(file, 'category'))) this.readCategory(file);
            for (const more of items(get(file, 'categories'))) this.readCategory(more);
            for (const [id, change] of members(get(file, 'change'))) {
                const place = this.places.get(id);
                if (place === undefined) this.wrong.push(`${id} is changed, but there is no such feature`);
                else this.raw[place].written.push(change);
            }
            if (isObject(get(file, 'random'))) this.chances.push(get(file, 'random'));
            for (const json of items(get(file, 'rules'))) {
                const rule: Rule = {
                    id: text(get(json, 'id')), text: text(get(json, 'text')), only: namesOf(get(json, 'only')),
                    if: readConditions(get(json, 'if')), must: readConditions(get(json, 'must')), set: get(json, 'set'), back: get(json, 'back'),
                };
                this.put(this.rules, rule, 'rule');
            }
            for (const json of items(get(file, 'presets'))) this.put(this.presets, readPreset(json), 'preset');
            for (const json of items(get(file, 'schemes'))) {
                const scheme: Scheme = {
                    id: text(get(json, 'id')), group: text(get(json, 'group')), only: namesOf(get(json, 'only')), sex: text(get(json, 'sex')),
                    weight: number(get(json, 'weight'), 1), set: get(json, 'set'),
                };
                this.put(this.schemes, scheme, 'scheme');
            }
        }
        // In their order; those of the same stay as they came
        this.categories.sort((a, b) => a.order - b.order);
    }

    // One with the same id takes the place of the earlier one
    private put<T extends { id: string }>(all: T[], one: T, sort: string): void {
        if (this.turnedOff(`${sort}:${one.id}`)) return;
        const known = all.findIndex(other => other.id === one.id);
        if (known >= 0) all[known] = one;
        else all.push(one);
    }

    private readSpecies(id: string, json: Json): void {
        if (this.turnedOff(`species:${id}`)) return;
        let one = this.species.find(known => known.id === id);
        if (!one) {
            one = { id, like: '', name: id, sexes: [], adult: 18, old: 60, oldest: 95 };
            this.species.push(one);
        }
        one.name = text(get(json, 'name'), one.name);
        one.like = text(get(json, 'like'), one.like);
        if (has(json, 'sexes')) one.sexes = namesOf(get(json, 'sexes'));
        if (one.sexes.length === 0) one.sexes = ['none'];
        const age = get(json, 'age');
        one.adult = number(get(age, 'adult'), one.adult);
        one.old = number(get(age, 'old'), one.old);
        one.oldest = number(get(age, 'max'), one.oldest);
    }

    private readCategory(file: Json): void {
        const json = get(file, 'category');
        const id = text(get(json, 'id'));
        let category = this.categories.find(known => known.id === id);
        if (!category) {
            category = { id, name: id, text: '', focus: 'body', order: this.categories.length + 1, groups: [] };
            this.categories.push(category);
        }
        category.name = text(get(json, 'name'), category.name);
        category.text = text(get(json, 'text'), category.text);
        category.focus = text(get(json, 'focus'), category.focus);
        category.order = number(get(json, 'order'), category.order);
        for (const written of items(get(file, 'groups'))) {
            const name = text(get(written, 'id'));
            let group = category.groups.find(known => known.id === name);
            if (!group) {
                group = { id: name, name, text: '', focus: category.focus, expression: '', data: written };
                category.groups.push(group);
            }
            group.name = text(get(written, 'name'), group.name);
            group.text = text(get(written, 'text'), group.text);
            group.focus = text(get(written, 'focus'), group.focus);
            group.expression = text(get(written, 'expression'), group.expression);
        }
        for (const feature of items(get(file, 'features'))) {
            const name = text(get(feature, 'id'));
            if (this.places.has(name)) this.wrong.push(`${name} is there twice`);
            else {
                this.places.set(name, this.raw.length);
                this.raw.push({ id: name, category: id, written: [feature] });
            }
        }
    }

    private options(from: Json, species: Species, options: Option[]): void {
        const add = (json: Json, list: string): void => {
            const only = get(json, 'only');
            if ((only !== null && !isOf(species, namesOf(only))) || isOf(species, namesOf(get(json, 'not')))) return;
            const id = text(get(json, 'id'));
            if (list && this.turnedOff(`${list}:${id}`)) return;
            const option: Option = { id, name: text(get(json, 'name'), id), kind: text(get(json, 'kind')), theme: text(get(json, 'theme')), data: json };
            const known = options.findIndex(one => one.id === id);
            if (known >= 0) options[known] = option;
            else options.push(option);
        };
        for (const json of items(from)) add(json, '');
        if (!isObject(from)) return;
        const list = text(get(from, 'list'));
        const kinds = get(from, 'kind');
        for (const file of this.files) {
            for (const json of items(get(get(file, 'lists'), list))) {
                if (kinds === null || namesOf(kinds).includes(text(get(json, 'kind')))) add(json, list);
            }
        }
    }

    private feature(written: Json[], category: string, species: Species, sex: string, owner = ''): Feature {
        // What was written last counts; in each piece that for this species and sex stands over the rest
        const special = (json: Json, key: string): Json | undefined => {
            const cases = items(get(json, 'for'));
            for (let i = cases.length; i-- > 0; ) {
                const one = cases[i];
                const of = get(one, 'species');
                const by = get(one, 'sex');
                if ((of === null || isOf(species, namesOf(of))) && (by === null || namesOf(by).includes(sex)) && has(one, key)) return get(one, key);
            }
            return undefined;
        };
        const find = (key: string, plain: boolean): Json => {
            for (let i = written.length; i-- > 0; ) {
                const found = plain ? undefined : special(written[i], key);
                if (found !== undefined) return found;
                if (has(written[i], key)) return get(written[i], key);
            }
            return null;
        };
        const id = text(find('id', true));
        const path = owner ? `${owner}.${id}` : id;
        const group = text(find('group', true));
        const only = find('only', true);
        const allowed = only === null || isOf(species, namesOf(only)) || written.some(json => isOf(species, namesOf(get(json, 'only+'))));
        const kind = text(find('kind', true));
        const f: Feature = {
            id, category, group, kind: 'slider', name: text(find('name', false), id), text: text(find('text', false)), low: text(find('low', false)), high: text(find('high', false)), unit: text(find('unit', false)),
            available: allowed && !isOf(species, namesOf(find('not', true))) && !(owner ? this.turnedOff(path) : this.turnedOff(category, `${category}/${group}`, id)),
            min: 0, max: 1, step: 0, default: 0, options: [], swatches: [], when: readConditions(find('when', false)), most: 0, fields: [], random: find('random', false), data: written[0],
        };
        // What this species does not have has its plain default, whatever is said about those that do
        const usual = find('default', !f.available);
        if (kind === 'slider') {
            f.min = number(find('min', false), 0);
            f.max = number(find('max', false), 1);
            f.step = number(find('step', false), 0);
            const start = number(usual, 0);
            f.default = start;
            if (!(f.min <= f.max)) this.wrong.push(`${path}: the smallest is above the largest`);
            else f.default = start < f.min ? f.min : start > f.max ? f.max : start;
        } else if (kind === 'toggle') {
            f.kind = 'toggle';
            f.default = flag(usual);
        } else if (kind === 'color') {
            f.kind = 'color';
            f.max = 16777215;
            const color = readColor(usual);
            if (color === null) this.wrong.push(`${path}: its default is no color`);
            f.default = writeColor(color ?? 0);
            const swatches = find('swatches', false);
            if (typeof swatches === 'string') f.swatches = this.palette(swatches);
            else if (swatches === null) f.swatches = this.palette('any');
            else f.swatches = items(swatches).filter(one => readColor(one) !== null).map(one => text(one).toLowerCase());
        } else if (kind === 'choice') {
            f.kind = 'choice';
            f.default = text(usual);
            this.options(find('choices', false), species, f.options);
            for (const json of written) this.options(get(json, 'choices+'), species, f.options);
            const offered = f.options.some(one => one.id === f.default);
            f.options = f.options.filter(one => !this.turnedOff(`${path}:${one.id}`));
            if (f.available && !f.options.some(one => one.id === f.default)) {
                if (!offered) this.wrong.push(`${path}: its default '${String(f.default)}' is none of the choices of ${species.id}`);
                if (f.options.length === 0) f.available = false;
                else f.default = f.options[0].id;
            }
        } else if (kind === 'layers') {
            f.kind = 'layers';
            f.default = [];
            f.most = Math.trunc(number(find('max', false), 8));
            f.fields = items(find('fields', true)).map(field => this.feature([field], '', species, sex, id));
        } else if (kind === 'picture') {
            f.kind = 'picture';
            f.default = '';
        } else {
            this.wrong.push(`${path}: there is no kind '${kind}'`);
            f.available = false;
        }
        return f;
    }
}

export function readPreset(json: Json): Preset {
    return {
        id: text(get(json, 'id')), kind: text(get(json, 'kind')), name: text(get(json, 'name')), text: text(get(json, 'text')),
        only: namesOf(get(json, 'only')), sex: text(get(json, 'sex')), clear: namesOf(get(json, 'clear')), set: get(json, 'set'),
    };
}

// Whether "body.height", "body/overall", "body" or "*" means this feature, too
export const covers = (scope: string, feature: Feature): boolean => scope === '*' || scope === feature.id || scope === feature.category || scope === `${feature.category}/${feature.group}`;

export interface Tab {
    category: Category;
    groups: { group: Group; features: Feature[] }[];
}
// What an editor shows for one species and sex: only what there is something to choose about
export function tabs(catalog: Catalog, sheet: Sheet): Tab[] {
    return catalog.categories
        .map(category => ({
            category,
            groups: category.groups
                .map(group => ({ group, features: sheet.features.filter(f => f.category === category.id && f.group === group.id && f.available && !(f.kind === 'choice' && f.options.length < 2)) }))
                .filter(one => one.features.length > 0),
        }))
        .filter(one => one.groups.length > 0);
}
