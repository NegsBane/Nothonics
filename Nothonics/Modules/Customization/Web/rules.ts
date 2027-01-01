import { get, isObject, members } from './json';
import type { Json } from './json';
import { covers, suits } from './catalog';
import type { Catalog, Condition, Feature, Rule, Setting, Sheet } from './catalog';
import { fromShare, readSetting, withSetting } from './config';
import type { Config } from './config';
import { holdAll, holds, resolve } from './traits';

// Rules: `if` holds and `must` does not, so `set` is done, or `back` where the last change was one of those in `set`.

export interface Fired {
    rule: string;
    text: string;
    back: boolean; // the last change was taken back in part, instead of changing something else
    changed: string[]; // the features
}
export interface Settled {
    config: Config;
    fired: Fired[];
}

// A value from a rule or a preset: plain, or {"share": x} between the default and the end of the range
export function readGiven(json: Json, feature: Feature): Setting | null {
    if (feature.kind === 'slider' && isObject(json)) {
        const share = get(json, 'share');
        return typeof share === 'number' ? fromShare(feature, Math.min(Math.max(share, -1), 1)) : null;
    }
    return readSetting(json, feature);
}

export const broken = (rule: Rule, catalog: Catalog, sheet: Sheet, values: readonly Setting[]): boolean =>
    suits(rule, sheet) && holdAll(rule.if, catalog, sheet, values) && !holdAll(rule.must, catalog, sheet, values);

// All of it, or nothing where something of it cannot be. Null: that is so, or there is nothing.
function done(config: Config, given: Json, catalog: Catalog, sheet: Sheet): Config | null {
    const all = members(given);
    if (all.length === 0) return null;
    let next = config;
    for (const [id, json] of all) {
        const feature = sheet.features[catalog.find(id)];
        const value = feature && feature.available ? readGiven(json, feature) : null;
        if (value === null) return null;
        next = withSetting(next, sheet, catalog, id, value);
    }
    return next;
}

// After a change of `changed` (the ids of features). What is in `fixed` (features, groups, categories) stays as it is if there is a way.
export function settle(config: Config, catalog: Catalog, changed: readonly string[] = [], fixed: readonly string[] = []): Settled {
    const sheet = catalog.sheet(config.species, config.sex);
    const fired: Fired[] = [];
    if (!sheet || catalog.rules.length === 0) return { config, fired };
    // Each rule may do both things once, so this comes to an end
    const did = catalog.rules.map(() => [false, false]);
    const kept = (given: Json): boolean => members(given).some(([id]) => {
        const feature = sheet.features[catalog.find(id)];
        return changed.includes(id) || (!!feature && fixed.some(scope => covers(scope, feature)));
    });
    for (;;) {
        const values = resolve(catalog, sheet, config);
        let went = false;
        for (let i = 0; i < catalog.rules.length && !went; ++i) {
            const rule = catalog.rules[i];
            if ((did[i][0] && did[i][1]) || !broken(rule, catalog, sheet, values)) continue;
            const backFirst = kept(rule.set);
            for (const back of [backFirst, !backFirst]) {
                if (did[i][back ? 1 : 0]) continue;
                did[i][back ? 1 : 0] = true;
                const given = back ? rule.back : rule.set;
                const next = done(config, given, catalog, sheet);
                if (!next || broken(rule, catalog, sheet, resolve(catalog, sheet, next))) continue; // it would not help
                config = next;
                fired.push({ rule: rule.id, text: rule.text, back, changed: members(given).map(([id]) => id) });
                went = true;
                break;
            }
        }
        if (!went) return { config, fired };
    }
}

export interface Reason {
    kind: 'missing' | 'needs' | 'rule';
    text: string;
    rule: string;
    changed: string[]; // what would change if it were chosen all the same
}
// Why a feature, or one option of it, does not go together with the present choices. Empty: it does.
export function whyNot(config: Config, catalog: Catalog, id: string, option = ''): Reason[] {
    const sheet = catalog.sheet(config.species, config.sex);
    const feature = sheet?.features[catalog.find(id)];
    if (!sheet || !feature || !feature.available) return [{ kind: 'missing', text: `${sheet?.species.name ?? config.species}: ${feature?.name ?? id} is not available.`, rule: '', changed: [] }];
    const values = resolve(catalog, sheet, config);
    const reasons: Reason[] = feature.when
        .filter(one => !holds(one, catalog, sheet, values))
        .map(one => ({ kind: 'needs', text: `Needs ${describe(one, catalog, sheet)}.`, rule: '', changed: [] }));
    if (!option) return reasons;
    const known = feature.options.find(one => one.id === option);
    if (!known) return [...reasons, { kind: 'missing', text: `${sheet.species.name}: ${option} is not available.`, rule: '', changed: [] }];
    // As if it were chosen
    for (const one of settle(withSetting(config, sheet, catalog, id, option), catalog, [id]).fired) reasons.push({ kind: 'rule', text: one.text, rule: one.rule, changed: one.changed });
    return reasons;
}

// "Tail: Smooth or Spiked"
export function describe(condition: Condition, catalog: Catalog, sheet: Sheet): string {
    if (condition.test === 'any') return condition.any.map(one => describe(one, catalog, sheet)).join(', or ');
    const feature = sheet.features[catalog.find(condition.id)];
    if (!feature) return condition.id;
    if (condition.test === 'above') return `${feature.name}: more than ${condition.number}`;
    if (condition.test === 'below') return `${feature.name}: less than ${condition.number}`;
    const yes = condition.test === 'is' || condition.test === 'in';
    if (condition.names.length === 0) return feature.kind === 'toggle' ? `${feature.name}: ${(condition.number !== 0) === yes ? 'on' : 'off'}` : `${feature.name}: ${yes ? '' : 'not '}${condition.number}`;
    const names = condition.names.map(name => feature.options.find(one => one.id === name)?.name ?? name).join(' or ');
    return yes ? `${feature.name}: ${names}` : `${feature.name}: other than ${names}`;
}
