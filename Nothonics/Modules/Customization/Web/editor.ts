import { covers, readPreset } from './catalog';
import type { Catalog, Feature, Layer, Preset, Setting, Sheet, Single } from './catalog';
import { convert } from './check';
import { layersOf, readLayer, readSetting, same, withSetting, without } from './config';
import type { Config } from './config';
import type { Json, JsonObject } from './json';
import { applyPreset, makePreset } from './presets';
import { randomize } from './random';
import type { RandomOptions } from './random';
import { settle, whyNot } from './rules';
import type { Fired, Reason } from './rules';
import { Traits } from './traits';

export interface Step {
    name: string; // what was changed, for people: "Height"
    config: Config; // how it was before
}
export type Listener = (editor: Editor) => void;

const kSteps = 200;
const alike = (a: Config, b: Config): boolean => {
    const keys = Object.keys(a.set);
    return a.species === b.species && a.sex === b.sex && a.seed === b.seed && keys.length === Object.keys(b.set).length && keys.every(id => id in b.set && same(a.set[id], b.set[id]));
};

// Somebody who is being changed: with rules, steps to take back, locks and presets. Whoever shows it asks for `traits` and listens.
export class Editor {
    readonly catalog: Catalog;
    // What rules did after the last change, to tell the user
    fired: readonly Fired[] = [];
    // What was lost with the last change of species or sex
    lost: readonly string[] = [];
    readonly locks = new Set<string>(); // features, "category/group", categories

    private now: Config;
    private saved: Config;
    private known: Traits | null = null;
    private done: Step[] = [];
    private undone: Step[] = [];
    private drag: Step | null = null;
    private readonly listeners = new Set<Listener>();

    // The species must be one of the catalog
    constructor(catalog: Catalog, config: Config) {
        this.catalog = catalog;
        this.now = config;
        this.saved = config;
    }

    get config(): Config {
        return this.now;
    }
    get traits(): Traits {
        this.known ??= new Traits(this.catalog, this.now);
        return this.known;
    }
    get sheet(): Sheet {
        return this.traits.sheet;
    }
    onChange(listener: Listener): () => void {
        this.listeners.add(listener);
        return () => void this.listeners.delete(listener);
    }

    // False: it is no such feature, or no value for it. Out of range is moved into it.
    set(id: string, value: Setting): boolean {
        const feature = this.traits.feature(id);
        const right = feature && feature.available ? readSetting(value as Json, feature) : null;
        if (!feature || right === null) return false;
        const next = withSetting(this.now, this.sheet, this.catalog, id, right);
        this.change(feature.name, settle(next, this.catalog, [id], [...this.locks]));
        return true;
    }
    // Features, "category/group", categories, or "*" for everything
    reset(scope = '*', name = 'Reset'): void {
        let next = this.now;
        const reset: string[] = [];
        for (const feature of this.sheet.features) {
            if (!(feature.id in next.set) || !covers(scope, feature)) continue;
            next = without(next, feature.id);
            reset.push(feature.id);
        }
        this.change(name, settle(next, this.catalog, reset));
    }

    // From begin() to end() all changes are one step: a slider that is being dragged
    begin(name = ''): void {
        if (!this.drag) this.drag = { name, config: this.now };
    }
    end(): void {
        const step = this.drag;
        this.drag = null;
        if (step && !alike(step.config, this.now)) this.keep(step);
        this.tell();
    }
    // As it was at begin()
    cancel(): void {
        const step = this.drag;
        this.drag = null;
        if (step) this.show(step.config);
    }

    get canUndo(): boolean {
        return this.done.length > 0;
    }
    get canRedo(): boolean {
        return this.undone.length > 0;
    }
    get undoName(): string {
        return this.done.length > 0 ? this.done[this.done.length - 1].name : '';
    }
    get redoName(): string {
        return this.undone.length > 0 ? this.undone[this.undone.length - 1].name : '';
    }
    undo(): boolean {
        return this.go(this.done, this.undone);
    }
    redo(): boolean {
        return this.go(this.undone, this.done);
    }

    // Layers: tattoos, marks, piercings. Later ones lie over earlier ones. They return where the layer is then, -1: it cannot be.
    addLayer(id: string, layer: Layer = {}): number {
        const layers = this.layers(id);
        const feature = this.traits.feature(id);
        if (!layers || !feature || layers.length >= feature.most) return -1;
        this.lay(feature, [...layers, readLayer(layer as Json, feature)], `Add: ${feature.name}`);
        return layers.length;
    }
    copyLayer(id: string, at: number): number {
        const layers = this.layers(id);
        const feature = this.traits.feature(id);
        if (!layers || !feature || !layers[at] || layers.length >= feature.most) return -1;
        this.lay(feature, [...layers.slice(0, at + 1), { ...layers[at] }, ...layers.slice(at + 1)], `Copy: ${feature.name}`);
        return at + 1;
    }
    removeLayer(id: string, at: number): boolean {
        const layers = this.layers(id);
        const feature = this.traits.feature(id);
        if (!layers || !feature || !layers[at]) return false;
        this.lay(feature, layers.filter((_, i) => i !== at), `Remove: ${feature.name}`);
        return true;
    }
    moveLayer(id: string, from: number, to: number): number {
        const layers = this.layers(id);
        const feature = this.traits.feature(id);
        if (!layers || !feature || !layers[from]) return -1;
        const place = Math.min(Math.max(to, 0), layers.length - 1);
        const others = layers.filter((_, i) => i !== from);
        others.splice(place, 0, layers[from]);
        this.lay(feature, others, `Move: ${feature.name}`);
        return place;
    }
    setLayer(id: string, at: number, field: string, value: Single): boolean {
        const layers = this.layers(id);
        const feature = this.traits.feature(id);
        const known = feature?.fields.find(one => one.id === field);
        if (!layers || !feature || !layers[at] || !known || !known.available) return false;
        const read = readLayer({ [field]: value }, feature)[field];
        if (read === undefined) return false;
        const layer: Layer = { ...layers[at], [field]: read };
        if (read === known.default) delete layer[field];
        this.lay(feature, layers.map((one, i) => (i === at ? layer : one)), `${feature.name}: ${known.name}`);
        return true;
    }

    lock(scope: string, on = true): void {
        if (on) this.locks.add(scope);
        else this.locks.delete(scope);
        this.tell();
    }
    // By itself, or with its group or category
    locked(feature: Feature): boolean {
        return [...this.locks].some(scope => covers(scope, feature));
    }

    // Everything, or a part: "hair", "body/arms". What is locked stays.
    random(options: RandomOptions, name = 'Randomize'): void {
        this.change(name, randomize(this.now, this.catalog, { ...options, locks: [...(options.locks ?? []), ...this.locks] }));
    }
    preset(preset: Preset): void {
        this.change(preset.name, applyPreset(this.now, this.catalog, preset));
    }
    // Of a player's own, as JSON to keep or to send (toCode); readPreset() reads it
    keepPreset(id: string, name: string, scope = '*'): JsonObject {
        return makePreset(this.now, this.catalog, id, name, scope);
    }
    presetOf(json: Json): Preset {
        return readPreset(json);
    }
    become(species: string, sex: string): boolean {
        const next = convert(this.now, this.catalog, species, sex);
        if (!next) return false;
        const sheet = this.catalog.sheet(species, sex);
        this.change(sheet && species !== this.now.species ? sheet.species.name : 'Sex', next);
        this.lost = next.lost;
        return true;
    }
    // Somebody else altogether, as one step: loaded from a file
    load(config: Config, name = 'Load'): void {
        this.change(name, { config, fired: [] });
    }

    // Why it does not go together with the rest. Empty: it does.
    whyNot(id: string, option = ''): Reason[] {
        return whyNot(this.now, this.catalog, id, option);
    }

    markSaved(): void {
        this.saved = this.now;
        this.tell();
    }
    get changedSinceSaved(): boolean {
        return !alike(this.saved, this.now);
    }

    private layers(id: string): Layer[] | null {
        const feature = this.traits.feature(id);
        if (!feature || !feature.available || feature.kind !== 'layers') return null;
        return layersOf(this.now.set[id] ?? feature.default);
    }
    private lay(feature: Feature, layers: Layer[], name: string): void {
        this.change(name, settle(withSetting(this.now, this.sheet, this.catalog, feature.id, layers), this.catalog, [feature.id], [...this.locks]));
    }
    private change(name: string, to: { config: Config; fired: readonly Fired[] }): void {
        this.fired = to.fired;
        this.lost = [];
        if (this.drag) {
            if (this.drag.name === '') this.drag.name = name;
        } else if (!alike(this.now, to.config)) this.keep({ name, config: this.now });
        this.show(to.config);
    }
    private keep(step: Step): void {
        this.done.push(step);
        if (this.done.length > kSteps) this.done.shift();
        this.undone = [];
    }
    private go(from: Step[], to: Step[]): boolean {
        if (this.drag) this.end();
        const step = from.pop();
        if (!step) return false;
        to.push({ name: step.name, config: this.now });
        this.fired = [];
        this.lost = [];
        this.show(step.config);
        return true;
    }
    private show(config: Config): void {
        this.now = config;
        this.known = null;
        this.tell();
    }
    private tell(): void {
        for (const listener of [...this.listeners]) listener(this);
    }
}
