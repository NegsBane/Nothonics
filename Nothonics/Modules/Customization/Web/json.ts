// JSON as it is read: what is missing or of another kind gives the fallback, as in the engine (Core/Json.h).
export type Json = null | boolean | number | string | Json[] | { [key: string]: Json };
export type JsonObject = { [key: string]: Json };

export const isObject = (json: unknown): json is JsonObject => typeof json === 'object' && json !== null && !Array.isArray(json);
export const has = (json: Json, key: string): boolean => isObject(json) && Object.prototype.hasOwnProperty.call(json, key);
export const get = (json: Json, key: string): Json => (isObject(json) && Object.prototype.hasOwnProperty.call(json, key) ? json[key] : null);
export const items = (json: Json): Json[] => (Array.isArray(json) ? json : []);
export const members = (json: Json): [string, Json][] => (isObject(json) ? Object.entries(json) : []);
export const text = (json: Json, fallback = ''): string => (typeof json === 'string' ? json : fallback);
export const number = (json: Json, fallback = 0): number => (typeof json === 'number' ? json : fallback);
export const flag = (json: Json, fallback = false): boolean => (typeof json === 'boolean' ? json : fallback);

// "elf" is the same as ["elf"]
export const namesOf = (json: Json): string[] => (typeof json === 'string' ? [json] : items(json).map(one => text(one)));
