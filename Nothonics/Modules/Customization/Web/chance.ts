// Chance that comes out the same in the engine and here: only whole numbers of 32 bits and the four basic operations.
export class Chance {
    private state: number;

    // The same seed gives other numbers for each name, so that what happens to one thing does not change with the others
    constructor(seed: number, name = '') {
        this.state = Math.imul((hash32(name) ^ Math.imul(seed >>> 0, 0x9e3779b1)) >>> 0, 0x85ebca6b) >>> 0;
    }

    // 0 to just below 1 (mulberry32)
    next(): number {
        this.state = (this.state + 0x6d2b79f5) >>> 0;
        let z = this.state;
        z = Math.imul(z ^ (z >>> 15), z | 1);
        z ^= z + Math.imul(z ^ (z >>> 7), z | 61);
        return ((z ^ (z >>> 14)) >>> 0) / 4294967296;
    }
    // -1 to 1, mostly near 0
    bell(): number {
        const a = this.next();
        const b = this.next();
        const c = this.next();
        return (a + b + c) / 1.5 - 1;
    }
    // 0 to count - 1
    below(count: number): number {
        return Math.floor(this.next() * count);
    }
}

// FNV-1a of the bytes of the text (UTF-8)
export function hash32(name: string): number {
    let hash = 0x811c9dc5;
    for (const byte of toBytes(name)) hash = Math.imul(hash ^ byte, 0x01000193) >>> 0;
    return hash >>> 0;
}

export function toBytes(value: string): number[] {
    const bytes: number[] = [];
    for (const letter of value) {
        const code = letter.codePointAt(0) ?? 0;
        if (code < 0x80) bytes.push(code);
        else if (code < 0x800) bytes.push(0xc0 | (code >> 6), 0x80 | (code & 63));
        else if (code < 0x10000) bytes.push(0xe0 | (code >> 12), 0x80 | ((code >> 6) & 63), 0x80 | (code & 63));
        else bytes.push(0xf0 | (code >> 18), 0x80 | ((code >> 12) & 63), 0x80 | ((code >> 6) & 63), 0x80 | (code & 63));
    }
    return bytes;
}
export function fromBytes(bytes: number[]): string {
    let out = '';
    for (let i = 0; i < bytes.length; ) {
        const first = bytes[i++];
        const more = first < 0x80 ? 0 : first < 0xe0 ? 1 : first < 0xf0 ? 2 : 3;
        let code = more === 0 ? first : first & (more === 1 ? 31 : more === 2 ? 15 : 7);
        for (let k = 0; k < more; ++k) code = (code << 6) | ((bytes[i++] ?? 0) & 63);
        out += String.fromCodePoint(code > 0x10ffff ? 0xfffd : code);
    }
    return out;
}

// To hundredths, halves up
export const hundredths = (value: number): number => Math.floor(value * 100 + 0.5) / 100;
