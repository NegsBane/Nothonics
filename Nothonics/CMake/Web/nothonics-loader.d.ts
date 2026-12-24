/** Nothonics WebAssembly module loader. */

/** 1 = standard output, 2 = standard error. */
export type ConsoleStream = 1 | 2;

export interface LoadOptions {
    /** The module: a URL to fetch, or its bytes. Defaults to the .wasm next to this loader. */
    wasm?: string | URL | ArrayBuffer | ArrayBufferView;
    /** Receives the module's console output one line at a time. Defaults to console.log / console.error. */
    onOutput?: (stream: ConsoleStream, line: string) => void;
    /** Called when the module traps or throws (after the crash report is written to onOutput). */
    onCrash?: (error: unknown) => void;
    /** Receives the texts that the program sends with platform::tellHost. */
    onMessage?: (text: string) => void;
    /** Command line arguments of the program. */
    args?: string[];
    /** How frames are scheduled: requestAnimationFrame (default) or timers (headless test pages). */
    frameTimer?: 'animation' | 'timeout';
    /** Milliseconds between frames that are driven by timers. Defaults to 16. */
    frameInterval?: number;
}

export interface NothonicsExports extends WebAssembly.Exports {
    readonly memory: WebAssembly.Memory;
    /** Runs static initialization and the program's main(); returns its exit code. */
    nt_main(): number;
    /** One frame of the program's frame loop (the loader calls it from requestAnimationFrame). */
    nt_frame(milliseconds: number): number;
    /** Allocates `size` bytes of module memory (16-byte aligned); wasm64 modules take a bigint. */
    nt_alloc(size: number | bigint): number | bigint;
    nt_free(pointer: number | bigint, size: number | bigint): void;
}

export interface NothonicsModule {
    readonly instance: WebAssembly.Instance;
    readonly exports: NothonicsExports;
    readonly memory: WebAssembly.Memory;
    /**
     * Calls nt_main() and flushes any partial output line. Returns the exit code, or undefined when
     * the program keeps running in a frame loop (see `exited`). A crash returns 134.
     */
    run(): number | undefined;
    /** Sends a text to the program, which gets it from platform::nextHostMessage. */
    post(text: string): void;
    /** Resolves with the exit code once the program has ended (returned, exited or crashed). */
    readonly exited: Promise<number>;
}

export declare function loadNothonics(options?: LoadOptions): Promise<NothonicsModule>;

/**
 * True for the threaded build (Web Workers on shared memory), which needs a cross-origin isolated
 * page: serve it with `Cross-Origin-Opener-Policy: same-origin` and
 * `Cross-Origin-Embedder-Policy: require-corp`. Pages can test `globalThis.crossOriginIsolated`
 * and load the threaded or single-threaded build accordingly.
 */
export declare const requiresCrossOriginIsolation: boolean;
