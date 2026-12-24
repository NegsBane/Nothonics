// The rest of the desktop as far as a page has it: files that the user chooses or drops, downloads, the screen and
// the user's language.
nothonicsFeatures.push((env) => {
    if (typeof document === 'undefined') return {};

    // Copies File objects into the module's memory; returns their paths there.
    let delivery = 0;
    env.importFiles = async (folder, files) => {
        const id = ++delivery;
        const paths = [];
        for (const file of files) {
            let bytes;
            try {
                bytes = new Uint8Array(await file.arrayBuffer());
            } catch {
                continue; // a folder, or gone in the meantime
            }
            const path = `/${folder}/${id}/${file.webkitRelativePath || file.name}`;
            env.call(() => {
                const [pointer, length] = env.allocateString(path);
                const target = env.exports.nt_web_file(pointer, env.pointer(length), env.pointer(bytes.length));
                env.free(pointer, length);
                if (!env.toNumber(target) && bytes.length) return;
                if (bytes.length) new Uint8Array(env.memory.buffer, env.toNumber(target), bytes.length).set(bytes);
                paths.push(path);
            });
        }
        return paths;
    };
    env.testFiles = null; // set by tests: what the next dialog returns

    const KIND = { OpenMany: 1, Folder: 3 };
    return {
        openUrl(pointer, length) {
            return window.open(env.string(pointer, length), '_blank', 'noopener') === null ? 0 : 1;
        },
        fileDialog(dialog, kind, acceptPointer, acceptLength) {
            const done = async (files) => {
                const paths = await env.importFiles('opened', files);
                env.call(() => {
                    const [pointer, length] = env.allocateString(paths.join('\n'));
                    env.exports.nt_web_dialog_done(dialog, pointer, env.pointer(length));
                    env.free(pointer, length);
                });
            };
            if (env.testFiles) {
                done(env.testFiles);
                env.testFiles = null;
                return;
            }
            const input = document.createElement('input');
            input.type = 'file';
            input.accept = env.string(acceptPointer, acceptLength);
            input.multiple = kind === KIND.OpenMany;
            input.webkitdirectory = kind === KIND.Folder;
            input.addEventListener('change', () => done([...input.files]));
            input.addEventListener('cancel', () => done([]));
            input.click();
        },
        downloadFile(namePointer, nameLength, data, size) {
            const url = URL.createObjectURL(new Blob([env.bytes(data, size).slice()]));
            const link = document.createElement('a');
            link.href = url;
            link.download = env.string(namePointer, nameLength);
            link.click();
            setTimeout(() => URL.revokeObjectURL(url), 10000);
        },
        screenInfo(pointer) {
            const s = globalThis.screen ?? {};
            new Float32Array(env.memory.buffer, env.toNumber(pointer), 5).set(
                [s.width ?? 0, s.height ?? 0, s.availWidth ?? 0, s.availHeight ?? 0, globalThis.devicePixelRatio || 1]);
        },
        localeInfo(pointer, capacity, valuesPointer) {
            const tags = navigator.languages?.length ? navigator.languages : [navigator.language || 'en'];
            const values = [1, 1, 1, 46];
            try {
                const locale = new Intl.Locale(tags[0]);
                const region = locale.region ?? locale.maximize().region;
                values[0] = ['US', 'LR', 'MM'].includes(region) ? 0 : 1;
                const cycle = new Intl.DateTimeFormat(tags[0], { hour: 'numeric' }).resolvedOptions().hourCycle;
                values[1] = cycle === 'h11' || cycle === 'h12' ? 0 : 1;
                const week = locale.getWeekInfo?.() ?? locale.weekInfo;
                if (week) values[2] = week.firstDay % 7; // Intl: 1 Monday .. 7 Sunday
                const decimal = new Intl.NumberFormat(tags[0]).formatToParts(1.5).find((part) => part.type === 'decimal');
                if (decimal && decimal.value.charCodeAt(0) < 128) values[3] = decimal.value.charCodeAt(0);
            } catch {}
            new Int32Array(env.memory.buffer, env.toNumber(valuesPointer), 4).set(values);
            return env.pointer(env.writeString(tags.join(','), pointer, capacity));
        },
    };
});

// Texts between the page and the program: HostMessages.h, module.post and LoadOptions.onMessage. Also without a page.
nothonicsFeatures.push((env) => ({
    hostMessage(pointer, length) {
        const text = env.string(pointer, length);
        // Not from inside the module's own call, so that the page may post an answer at once
        queueMicrotask(() => env.options.onMessage?.(text));
    },
}));
