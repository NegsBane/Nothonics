// Nothonics WebAssembly loader.
// Instantiates a Nothonics module, provides its imports (module "nothonics") and returns a handle
// to run it. Platform features (canvas, input, audio, storage, ...) are added by the files that
// WebPackage.cmake appends after this one; each registers with nothonicsFeatures.

const nothonicsDecoder = new TextDecoder();
const nothonicsEncoder = new TextEncoder();

// Thrown by the "unwind" import to hand the thread back to the browser while a frame loop runs.
class NothonicsUnwind extends Error {
    constructor() {
        super('nothonics-unwind');
    }
}

// Whether this module is the threaded build, which needs a cross-origin isolated page. A page
// can check globalThis.crossOriginIsolated and import the threaded or single-threaded build.
export const requiresCrossOriginIsolation = @NT_WASM_THREADS@;

// Feature files push functions (env) => ({ importName: function, ... }).
const nothonicsFeatures = [];

async function nothonicsInstantiate(source, imports) {
    if (source instanceof WebAssembly.Module) {
        return { module: source, instance: await WebAssembly.instantiate(source, imports) };
    }
    if (source instanceof ArrayBuffer || ArrayBuffer.isView(source)) {
        return WebAssembly.instantiate(source, imports);
    }
    const response = await fetch(source);
    if (!response.ok) {
        throw new Error(`Nothonics: failed to fetch ${source} (${response.status})`);
    }
    try {
        return await WebAssembly.instantiateStreaming(response.clone(), imports);
    } catch {
        // Servers that do not send application/wasm: fall back to compiling from bytes.
        return WebAssembly.instantiate(await response.arrayBuffer(), imports);
    }
}


// --- Threads (threaded builds): a pool of workers on the shared memory ------------------------
const NOTHONICS_WORKER = `
let instance = null;
let busy = null;
let index = 0;
let timeOffset = 0;
const decoder = new TextDecoder();
onmessage = async (event) => {
    const data = event.data;
    if (data.type === 'init') {
        index = data.index;
        busy = data.busy;
        timeOffset = data.timeOrigin - performance.timeOrigin;
        const memory = data.memory;
        const text = (p, n) => decoder.decode(new Uint8Array(memory.buffer, p >>> 0, n >>> 0).slice());
        // Every import the module declares: the few that work in a worker, the rest throw.
        const imports = { env: { memory } };
        for (const entry of WebAssembly.Module.imports(data.module)) {
            if (entry.kind !== 'function') continue;
            imports[entry.module] ??= {};
            imports[entry.module][entry.name] = () => {
                throw new Error('Nothonics: ' + entry.name + ' is not available on worker threads');
            };
        }
        Object.assign(imports.nothonics ??= {}, {
            write: (stream, p, n) => postMessage({ type: 'write', stream, text: text(p, n) }),
            now: () => performance.now() - timeOffset, // the main thread's clock
            nowUnixMs: () => Date.now(),
            localOffsetMinutes: (unixMs) => -new Date(unixMs).getTimezoneOffset(),
            randomBytes: (p, n) => {
                const target = new Uint8Array(memory.buffer, p >>> 0, n >>> 0); // shared: filled through a copy
                for (let i = 0; i < target.length; i += 65536) {
                    target.set(crypto.getRandomValues(new Uint8Array(Math.min(65536, target.length - i))), i);
                }
            },
            debugOutput: (p, n) => console.debug(text(p, n)),
        });
        instance = await WebAssembly.instantiate(data.module, imports);
        postMessage({ type: 'ready' });
    } else if (data.type === 'run') {
        try {
            instance.exports.__stack_pointer.value = data.stackTop;
            instance.exports.__wasm_init_tls(data.tls);
            instance.exports.nt_thread_entry(data.start);
        } catch (error) {
            postMessage({ type: 'crash', message: String(error), stack: String(error && error.stack || '') });
        }
        Atomics.store(busy, index, 0);
    }
};
`;

// Starts `count` workers and waits until each has instantiated the module (a busy main thread
// cannot start workers later, so they must exist before main() runs).
// `deadline(started)` returns a promise that settles when it is time to give up (started() turns true
// once all workers are ready).
async function nothonicsStartWorkers(module, memory, count, onMessage, deadline) {
    const busy = new Int32Array(new SharedArrayBuffer(4 * count));
    let url = URL.createObjectURL(new Blob([NOTHONICS_WORKER], { type: 'text/javascript' }));
    const create = () => {
        try {
            return new Worker(url);
        } catch {
            url = `data:text/javascript,${encodeURIComponent(NOTHONICS_WORKER)}`; // file:// pages
            return new Worker(url);
        }
    };
    const workers = [];
    const ready = [];
    for (let i = 0; i < count; ++i) {
        const worker = create();
        ready.push(new Promise((resolve, reject) => {
            worker.onmessage = (event) => {
                if (event.data.type === 'ready') resolve();
                else onMessage(event.data);
            };
            worker.onerror = (error) => reject(error.message ?? error);
        }));
        worker.postMessage({ type: 'init', module, memory, busy, index: i, timeOrigin: performance.timeOrigin });
        workers.push(worker);
    }
    let started = false;
    const allReady = Promise.all(ready).then(() => { started = true; });
    const timeout = deadline(() => started).then(() => { if (!started) throw new Error('workers did not start'); });
    await Promise.race([allReady, timeout]);
    for (const worker of workers) {
        worker.onmessage = (event) => onMessage(event.data);
    }
    return { workers, busy };
}
export async function loadNothonics(options = {}) {
    const source = options.wasm ?? new URL('@NT_WASM_FILE@', import.meta.url);
    const onOutput = options.onOutput ?? ((stream, line) => (stream === 2 ? console.error : console.log)(line));

    const pending = { 1: '', 2: '' };
    const emit = (stream, text) => {
        const lines = (pending[stream] + text).split('\n');
        pending[stream] = lines.pop();
        for (const line of lines) {
            onOutput(stream, line);
        }
    };
    const flush = () => {
        for (const stream of [1, 2]) {
            if (pending[stream]) {
                onOutput(stream, pending[stream]);
                pending[stream] = '';
            }
        }
    };

    let resolveExited;
    const exited = new Promise((resolve) => (resolveExited = resolve));
    let finished = false;
    let frameLoopActive = false;

    // Shared state and helpers for the import implementations (core and feature files).
    const env = {
        options,
        instance: null,
        memory: null,
        exports: null,
        is64: false,
        // wasm64 passes pointers and sizes as BigInt; wasm32 as signed numbers, negative from 2 GB on.
        toNumber: (value) => (typeof value === 'bigint' ? Number(value) : value >>> 0),
        pointer: (value) => (env.is64 ? BigInt(value) : value),
        bytes: (pointer, length) => new Uint8Array(env.memory.buffer, env.toNumber(pointer), env.toNumber(length)),
        string: (pointer, length) => nothonicsDecoder.decode(env.bytes(pointer, length).slice()),
        // Null-terminated UTF-8 string at `pointer`.
        cString(pointer) {
            const heap = new Uint8Array(env.memory.buffer);
            const start = env.toNumber(pointer);
            let end = start;
            while (heap[end] !== 0) ++end;
            return nothonicsDecoder.decode(heap.slice(start, end));
        },
        // Copies `bytes` into a new heap block (nt_alloc); returns [pointer, length]. Free with free().
        allocate(bytes) {
            const pointer = env.exports.nt_alloc(env.pointer(bytes.length));
            new Uint8Array(env.memory.buffer, env.toNumber(pointer), bytes.length).set(bytes);
            return [pointer, bytes.length];
        },
        allocateString: (text) => env.allocate(nothonicsEncoder.encode(text)),
        free: (pointer, length) => env.exports.nt_free(pointer, env.pointer(length)),
        // Writes UTF-8 `text` to a buffer of `capacity` bytes, null-terminated and truncated to fit;
        // returns the full length the text needs (excluding the terminator).
        writeString(text, pointer, capacity) {
            const encoded = nothonicsEncoder.encode(text);
            const size = env.toNumber(capacity);
            if (size > 0) {
                const count = Math.min(encoded.length, size - 1);
                const target = new Uint8Array(env.memory.buffer, env.toNumber(pointer), size);
                target.set(encoded.subarray(0, count));
                target[count] = 0;
            }
            return encoded.length;
        },
        flush,
        // Reports an error thrown out of the module (a trap or a JavaScript exception) and ends it.
        crash(error) {
            flush();
            frameLoopActive = false;
            onOutput(2, `[nothonics] crash: ${error}`);
            if (error && error.stack) {
                for (const line of String(error.stack).split('\n').slice(1)) onOutput(2, `    ${line.trim()}`);
            }
            options.onCrash?.(error);
            // Let the module's own crash handler see the report (its memory is still intact).
            if (env.exports?.nt_crash_hook) {
                try {
                    const [pointer, length] = env.allocate(nothonicsEncoder.encode(`${error}\n${error?.stack ?? ''}\0`));
                    env.exports.nt_crash_hook(pointer);
                    env.free(pointer, length);
                } catch {}
            }
            finish(134);
        },
        // Runs a call into the module, turning crashes into a report.
        call(fn) {
            if (finished) return undefined;
            try {
                return fn();
            } catch (error) {
                if (error instanceof NothonicsUnwind) return undefined;
                env.crash(error);
                return undefined;
            } finally {
                flush();
            }
        },
    };

    const finish = (code) => {
        if (finished) return;
        finished = true;
        frameLoopActive = false;
        flush();
        for (const hook of env.shutdownHooks) hook();
        resolveExited(code);
    };
    env.shutdownHooks = [];
    // Async setup that must finish before the module runs (e.g. acquiring the WebGPU device);
    // each hook receives the compiled WebAssembly.Module.
    env.prepareHooks = [];

    // 'timeout' drives frames from timers: for headless test pages, which are not drawn, and for workers.
    const requestFrame = typeof requestAnimationFrame === 'function' && options.frameTimer !== 'timeout'
        ? requestAnimationFrame
        : (callback) => setTimeout(() => callback(performance.now()), options.frameInterval ?? 16);
    const frame = (time) => {
        if (!frameLoopActive || finished) return;
        const more = env.call(() => env.exports.nt_frame(time));
        if (more && frameLoopActive && !finished) {
            requestFrame(frame);
        } else {
            frameLoopActive = false;
        }
    };

    const imports = {
        nothonics: {
            write(stream, pointer, length) {
                emit(stream, env.string(pointer, length)); // copies: TextDecoder rejects shared memory
            },
            now() {
                return performance.now();
            },
            nowUnixMs: () => Date.now(),
            localOffsetMinutes: (unixMs) => -new Date(unixMs).getTimezoneOffset(),
            randomBytes(pointer, size) {
                const target = new Uint8Array(env.memory.buffer, env.toNumber(pointer), env.toNumber(size));
                for (let i = 0; i < target.length; i += 65536) { // the most that one call may ask for
                    target.set(crypto.getRandomValues(new Uint8Array(Math.min(65536, target.length - i))), i);
                }
            },
            frameLoop(enable) {
                const wasActive = frameLoopActive;
                frameLoopActive = enable !== 0;
                if (frameLoopActive && !wasActive) requestFrame(frame);
            },
            unwind() {
                throw new NothonicsUnwind();
            },
            exit(code) {
                finish(code);
            },
            commandLine(pointer, capacity) {
                const args = env.options.args ?? [];
                return env.writeString(args.join("\0"), pointer, capacity);
            },
        },
    };
    for (const feature of nothonicsFeatures) {
        Object.assign(imports.nothonics, feature(env));
    }

    // Threaded builds import a shared memory, which the worker threads also use.
    const threaded = @NT_WASM_THREADS@;
    let sharedMemory = null;
    let pool = null;
    if (threaded) {
        if (typeof SharedArrayBuffer === 'undefined') {
            throw new Error('Nothonics: this build uses threads, which need a cross-origin isolated page (serve it with '
                + 'Cross-Origin-Opener-Policy: same-origin and Cross-Origin-Embedder-Policy: require-corp)');
        }
        sharedMemory = new WebAssembly.Memory({ initial: @NT_WASM_MEMORY_INITIAL@, maximum: @NT_WASM_MEMORY_MAXIMUM@, shared: true });
        imports.env = { memory: sharedMemory };
        Object.assign(imports.nothonics, {
            threadPoolSize: () => (pool ? pool.workers.length : 0),
            threadSpawn(start, stackTop, tls) {
                if (!pool) return 0;
                for (let i = 0; i < pool.workers.length; ++i) {
                    if (Atomics.compareExchange(pool.busy, i, 0, 1) === 0) {
                        pool.workers[i].postMessage({ type: 'run', start, stackTop, tls });
                        return 1;
                    }
                }
                return 0;
            },
        });
    }

    const { module, instance } = await nothonicsInstantiate(source, imports);
    env.instance = instance;
    env.exports = instance.exports;
    env.memory = sharedMemory ?? instance.exports.memory;
    env.is64 = @NT_WASM64@; // set by WebPackage.cmake: wasm64 passes pointers and sizes as BigInt
    for (const hook of env.prepareHooks) await hook(module);

    if (threaded) {
        const count = Math.min(Math.max(globalThis.navigator?.hardwareConcurrency ?? 4, 4), 16);
        try {
            pool = await nothonicsStartWorkers(module, sharedMemory, count, (message) => {
                if (message.type === 'write') emit(message.stream, message.text);
                else if (message.type === 'crash') env.crash(Object.assign(new Error(message.message), { stack: message.stack }));
            }, () => new Promise((resolve) => setTimeout(resolve, 20000)));
            env.shutdownHooks.push(() => pool.workers.forEach((worker) => worker.terminate()));
        } catch (error) {
            onOutput(2, `[nothonics] worker threads unavailable: ${error}`);
            pool = null;
        }
    }

    return {
        instance,
        exports: instance.exports,
        memory: env.memory,
        exited,
        // The embedding interface (Embedding.h): host the application in a canvas and drive its
        // frames yourself instead of calling run(). Needs NT_EMBEDDABLE_APPLICATION in the module.
        embed: {
            start(canvasId = null, width = 0, height = 0) {
                return env.call(() => {
                    instance.exports.nt_initialize();
                    const [pointer, length] = canvasId ? env.allocate(nothonicsEncoder.encode(`${canvasId}\0`)) : [env.pointer(0), 0];
                    const started = instance.exports.nt_embed_start(pointer, width, height);
                    if (length) env.free(pointer, length);
                    return started === 1;
                }) ?? false;
            },
            frame: () => env.call(() => instance.exports.nt_embed_frame()) === 1,
            resize: (width, height) => env.call(() => instance.exports.nt_embed_resize(width, height)),
            stop: () => env.call(() => instance.exports.nt_embed_stop()),
            setCVar(name, value) {
                return env.call(() => {
                    const [n, nl] = env.allocate(nothonicsEncoder.encode(`${name}\0`));
                    const [v, vl] = env.allocate(nothonicsEncoder.encode(`${value}\0`));
                    const ok = instance.exports.nt_embed_set_cvar(n, v);
                    env.free(n, nl);
                    env.free(v, vl);
                    return ok === 1;
                }) ?? false;
            },
        },
        // A text for the program: HostMessages.h. What it says comes to options.onMessage.
        post(text) {
            env.call(() => {
                const [pointer, length] = env.allocateString(text);
                instance.exports.nt_embed_post(pointer, env.pointer(length));
                env.free(pointer, length);
            });
        },
        // Runs main(). Returns its exit code, or undefined if the program keeps running in a frame
        // loop (then `exited` resolves with the code when it ends).
        run() {
            let code;
            let unwound = false;
            try {
                code = instance.exports.nt_main();
            } catch (error) {
                if (error instanceof NothonicsUnwind) {
                    unwound = true;
                } else {
                    env.crash(error);
                    return 134;
                }
            } finally {
                flush();
            }
            if (unwound || finished) {
                return undefined;
            }
            finish(code);
            return code;
        },
    };
}
