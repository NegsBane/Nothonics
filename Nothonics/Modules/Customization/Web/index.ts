// Character customization for web pages: the same as Modules/Customization of the engine Nothonics, checked against it by shared
// test cases. No dependencies; copy the folder. How to use it: README.md of the module.
export { Catalog, covers, isOf, readColor, readConditions, readPreset, suits, tabs, writeColor } from './catalog';
export type { Category, Condition, Feature, Group, Kind, Layer, Option, Preset, Rule, Scheme, Setting, Sheet, Single, Species, Tab } from './catalog';
export { Chance, hash32 } from './chance';
export { convert, repair, validate } from './check';
export type { Changed, Fault, Issue } from './check';
export { fitted, fromShare, kVersion, newConfig, readConfig, same, shareOf, toText, withSetting, without, writeConfig } from './config';
export type { Config } from './config';
export { Editor } from './editor';
export type { Listener, Step } from './editor';
export type { Json, JsonObject } from './json';
export { applyPreset, fromCode, makePreset, presetFromCode, presetsFor, toCode, wears } from './presets';
export { randomize, randomPerson } from './random';
export type { RandomOptions } from './random';
export { broken, describe, settle, whyNot } from './rules';
export type { Fired, Reason, Settled } from './rules';
export { completeLayer, holdAll, holds, holdsInLayer, resolve, Traits } from './traits';
