// Files: wall-clock time, fetch() for remote files, and persistent storage for /persistent
// (the Origin Private File System, falling back to IndexedDB).
nothonicsFeatures.push((env) => {
    const cancelledFetches = new Set();
    const baseUrl = () => (typeof document !== 'undefined' ? document.baseURI : globalThis.location?.href);

    // --- Persistent storage --------------------------------------------------------------------
    const OPFS = 1;
    const INDEXED_DB = 2;
    let backend = null; // detected on first use
    let queue = Promise.resolve(); // storage operations run one at a time

    const opfsDirectory = async () => {
        const root = await navigator.storage.getDirectory();
        return root.getDirectoryHandle('nothonics-persistent', { create: true });
    };
    const idbOpen = () => new Promise((resolve, reject) => {
        const request = indexedDB.open('nothonics', 1);
        request.onupgradeneeded = () => request.result.createObjectStore('persistent');
        request.onsuccess = () => resolve(request.result);
        request.onerror = () => reject(request.error);
    });
    const idbRequest = (request) => new Promise((resolve, reject) => {
        request.onsuccess = () => resolve(request.result);
        request.onerror = () => reject(request.error);
    });
    const detect = async () => {
        if (backend !== null) return backend;
        try {
            const directory = await opfsDirectory();
            // Writing needs createWritable (main-thread OPFS writes); probe it.
            const probe = await directory.getFileHandle('.probe', { create: true });
            const writable = await probe.createWritable();
            await writable.close();
            await directory.removeEntry('.probe');
            backend = OPFS;
            return backend;
        } catch {}
        try {
            (await idbOpen()).close();
            backend = INDEXED_DB;
            return backend;
        } catch {}
        backend = 0;
        return backend;
    };

    // Every saved file as [relativePath, Uint8Array].
    const readAll = async (kind) => {
        const files = [];
        if (kind === OPFS) {
            const walk = async (directory, prefix) => {
                for await (const [name, handle] of directory.entries()) {
                    const path = prefix ? `${prefix}/${name}` : name;
                    if (handle.kind === 'directory') {
                        await walk(handle, path);
                    } else {
                        files.push([path, new Uint8Array(await (await handle.getFile()).arrayBuffer())]);
                    }
                }
            };
            await walk(await opfsDirectory(), '');
        } else if (kind === INDEXED_DB) {
            const db = await idbOpen();
            const store = db.transaction('persistent', 'readonly').objectStore('persistent');
            const [keys, values] = await Promise.all([idbRequest(store.getAllKeys()), idbRequest(store.getAll())]);
            keys.forEach((key, i) => files.push([key, values[i]]));
            db.close();
        }
        return files;
    };

    const writeAll = async (kind, files) => {
        if (kind === OPFS) {
            const root = await opfsDirectory();
            const keep = new Set(files.map(([path]) => path));
            for (const [path, bytes] of files) {
                const parts = path.split('/');
                let directory = root;
                for (const part of parts.slice(0, -1)) {
                    directory = await directory.getDirectoryHandle(part, { create: true });
                }
                const handle = await directory.getFileHandle(parts[parts.length - 1], { create: true });
                const writable = await handle.createWritable();
                await writable.write(bytes);
                await writable.close();
            }
            // Remove saved files that no longer exist in memory.
            const prune = async (directory, prefix) => {
                let empty = true;
                for await (const [name, handle] of directory.entries()) {
                    const path = prefix ? `${prefix}/${name}` : name;
                    if (handle.kind === 'directory') {
                        if (await prune(handle, path)) await directory.removeEntry(name, { recursive: true });
                        else empty = false;
                    } else if (!keep.has(path)) {
                        await directory.removeEntry(name);
                    } else {
                        empty = false;
                    }
                }
                return empty;
            };
            await prune(root, '');
        } else if (kind === INDEXED_DB) {
            const db = await idbOpen();
            const transaction = db.transaction('persistent', 'readwrite');
            const store = transaction.objectStore('persistent');
            store.clear();
            for (const [path, bytes] of files) store.put(bytes, path);
            await new Promise((resolve, reject) => {
                transaction.oncomplete = resolve;
                transaction.onerror = () => reject(transaction.error);
            });
            db.close();
        }
    };

    return {

        fetch(urlPointer, length, load, cache) {
            const key = env.toNumber(load);
            const complete = (bytes, status) => {
                if (cancelledFetches.delete(key)) return;
                env.call(() => {
                    if (bytes) {
                        const pointer = env.exports.nt_fetch_buffer(load, env.pointer(bytes.length));
                        if (bytes.length) new Uint8Array(env.memory.buffer, env.toNumber(pointer), bytes.length).set(bytes);
                    }
                    env.exports.nt_fetch_complete(load, status);
                });
            };
            let url;
            try {
                url = new URL(env.string(urlPointer, length), baseUrl());
            } catch {
                queueMicrotask(() => complete(null, 0));
                return;
            }
            globalThis.fetch(url, { cache: ['default', 'no-cache', 'force-cache', 'reload'][cache] })
                .then(async (response) => complete(response.ok ? new Uint8Array(await response.arrayBuffer()) : null, response.status))
                .catch(() => complete(null, 0));
        },
        cancelFetch(load) {
            cancelledFetches.add(env.toNumber(load));
        },

        persistentLoad(operation) {
            queue = queue.then(async () => {
                const kind = await detect();
                let ok = 1;
                try {
                    for (const [path, bytes] of await readAll(kind)) {
                        env.call(() => {
                            const [pathPointer, pathLength] = env.allocateString(path);
                            const target = env.exports.nt_persistent_file(pathPointer, env.pointer(pathLength), env.pointer(bytes.length));
                            if (env.toNumber(target) && bytes.length) {
                                new Uint8Array(env.memory.buffer, env.toNumber(target), bytes.length).set(bytes);
                            }
                            env.free(pathPointer, pathLength);
                        });
                    }
                } catch {
                    ok = 0;
                }
                env.call(() => env.exports.nt_persistent_done(operation, ok, kind));
            });
        },
        persistentSave(operation, entriesPointer, count) {
            // Copy everything now: the module may change its files as soon as this returns.
            const n = env.toNumber(count);
            const words = env.is64
                ? Array.from(new BigUint64Array(env.memory.buffer, env.toNumber(entriesPointer), n * 4), Number)
                : Array.from(new Uint32Array(env.memory.buffer, env.toNumber(entriesPointer), n * 4));
            const files = [];
            for (let i = 0; i < n; ++i) {
                const [pathPointer, pathLength, dataPointer, size] = words.slice(i * 4, i * 4 + 4);
                files.push([env.string(pathPointer, pathLength), size ? env.bytes(dataPointer, size).slice() : new Uint8Array(0)]);
            }
            queue = queue.then(async () => {
                const kind = await detect();
                let ok = 1;
                try {
                    await writeAll(kind, files);
                } catch {
                    ok = 0;
                }
                env.call(() => env.exports.nt_persistent_done(operation, ok, kind));
            });
        },
    };
});
