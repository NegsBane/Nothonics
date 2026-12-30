// Windows as canvases: sizing with devicePixelRatio, keyboard, pointer, wheel and touch input,
// Pointer Lock, the Fullscreen API, page visibility, IME text input, clipboard and gamepads.
nothonicsFeatures.push((env) => {
    if (typeof document === 'undefined') return {}; // workers have no DOM

    // KeyboardEvent.code for each nt::platform::Key, in enum order (index = Key value).
    const KEY_CODES = [''];
    for (let c = 65; c <= 90; ++c) KEY_CODES.push(`Key${String.fromCharCode(c)}`);
    for (let d = 0; d <= 9; ++d) KEY_CODES.push(`Digit${d}`);
    KEY_CODES.push('Space', 'Enter', 'Escape', 'Tab', 'Backspace', 'ArrowLeft', 'ArrowRight', 'ArrowUp', 'ArrowDown',
        'ShiftLeft', 'ShiftRight', 'ControlLeft', 'ControlRight', 'AltLeft', 'AltRight');
    for (let f = 1; f <= 12; ++f) KEY_CODES.push(`F${f}`);
    KEY_CODES.push('Insert', 'Delete', 'Home', 'End', 'PageUp', 'PageDown', 'CapsLock', 'ScrollLock', 'NumLock',
        'PrintScreen', 'Pause', 'ContextMenu', 'MetaLeft', 'MetaRight', 'Backquote', 'Minus', 'Equal', 'BracketLeft',
        'BracketRight', 'Backslash', 'Semicolon', 'Quote', 'Comma', 'Period', 'Slash');
    for (let n = 0; n <= 9; ++n) KEY_CODES.push(`Numpad${n}`);
    KEY_CODES.push('NumpadDecimal', 'NumpadDivide', 'NumpadMultiply', 'NumpadSubtract', 'NumpadAdd', 'NumpadEnter');
    const KEY_OF_CODE = new Map(KEY_CODES.map((code, index) => [code, index]));

    // nt::platform::EventType values used by nt_web_signal.
    const EVENT = { FocusGained: 6, FocusLost: 7, CursorLockLost: 25, Hidden: 27, Shown: 28 };
    const CURSORS = ['default', 'text', 'pointer', 'crosshair', 'move', 'ew-resize', 'ns-resize', 'nwse-resize',
        'nesw-resize', 'not-allowed', 'wait'];
    const MOUSE_BUTTON = [0, 2, 1, 3, 4]; // DOM button -> MouseButton (Left, Middle, Right, Back, Forward)

    const canvases = new Map(); // handle -> state
    env.canvasElement = (handle) => canvases.get(handle)?.canvas ?? null; // for the WebGPU backend
    let nextHandle = 1;
    let clipboard = null; // last known clipboard text
    const exports = () => env.exports;

    const modifiers = (e) => (e.shiftKey ? 1 : 0) | (e.ctrlKey ? 2 : 0) | (e.altKey ? 4 : 0) | (e.metaKey ? 8 : 0);
    const position = (state, e) => {
        const rect = state.canvas.getBoundingClientRect();
        const sx = rect.width ? state.canvas.width / rect.width : 1;
        const sy = rect.height ? state.canvas.height / rect.height : 1;
        return [(e.clientX - rect.left) * sx, (e.clientY - rect.top) * sy];
    };
    const syncSize = (state, entry) => {
        const dpr = globalThis.devicePixelRatio || 1;
        let width;
        let height;
        const box = entry?.devicePixelContentBoxSize?.[0];
        if (box) {
            width = box.inlineSize;
            height = box.blockSize;
        } else {
            const rect = state.canvas.getBoundingClientRect();
            width = Math.round(rect.width * dpr);
            height = Math.round(rect.height * dpr);
        }
        if (state.canvas.width !== width) state.canvas.width = width;
        if (state.canvas.height !== height) state.canvas.height = height;
        env.call(() => exports().nt_web_resize(state.handle, width, height, dpr));
    };
    // The mouse as it moves, without the system's acceleration, where the browser can give that: the same counts as on a
    // desktop. And browsers that work out the movement of a hidden pointer from where they put it back to now and then
    // report a jump of half a window that never happened; the counts of the device itself have no such jumps.
    const lockPointer = (canvas) => {
        const plain = () => canvas.requestPointerLock?.()?.catch?.(() => {});
        let asked;
        try {
            asked = canvas.requestPointerLock?.({ unadjustedMovement: true });
        } catch {
            return plain();
        }
        asked?.catch?.((error) => error?.name === 'NotSupportedError' && plain());
    };
    // Pointer Lock and fullscreen need a user gesture: requests wait for the next one if refused.
    const honourGesture = (state) => {
        if (state.wantLock && document.pointerLockElement !== state.canvas) lockPointer(state.canvas);
        if (state.wantFullscreen && document.fullscreenElement !== state.canvas) {
            state.canvas.requestFullscreen?.().then(() => (state.wantFullscreen = false)).catch(() => {});
        }
    };

    // --- Text input: a hidden textarea receives typing and IME composition ----------------------
    const textArea = document.createElement('textarea');
    Object.assign(textArea.style, {
        position: 'fixed', opacity: '0', pointerEvents: 'none', resize: 'none', border: '0', padding: '0',
        fontSize: '16px', left: '0', top: '0', width: '1px', height: '1px', zIndex: '-1',
    });
    textArea.setAttribute('autocomplete', 'off');
    textArea.setAttribute('autocapitalize', 'off');
    textArea.setAttribute('spellcheck', 'false');
    textArea.setAttribute('aria-hidden', 'true');
    let textHandle = 0;
    let composing = false;
    const sendText = (text) => {
        for (const character of text) {
            env.call(() => exports().nt_web_text(textHandle, character.codePointAt(0)));
        }
    };
    const sendComposition = (text) => {
        const encoded = nothonicsEncoder.encode(text);
        const caret = nothonicsEncoder.encode(text.slice(0, textArea.selectionStart ?? text.length)).length;
        env.call(() => {
            const [pointer, length] = env.allocate(encoded);
            exports().nt_web_composition(textHandle, pointer, env.pointer(length), Math.min(caret, length));
            env.free(pointer, length);
        });
    };
    textArea.addEventListener('compositionstart', () => (composing = true));
    textArea.addEventListener('compositionupdate', (e) => sendComposition(e.data ?? ''));
    textArea.addEventListener('compositionend', (e) => {
        composing = false;
        sendComposition('');
        sendText(e.data ?? '');
        textArea.value = '';
    });
    textArea.addEventListener('input', (e) => {
        if (composing || e.isComposing) return;
        if (e.inputType?.startsWith('insert') && e.data) sendText(e.data);
        else if (e.inputType === 'insertFromPaste' || (!e.inputType && textArea.value)) sendText(textArea.value);
        textArea.value = '';
    });

    // --- Keyboard and pointer listeners ---------------------------------------------------------
    const keyHandler = (state, down) => (e) => {
        const key = KEY_OF_CODE.get(e.code) ?? 0;
        if (down) honourGesture(state);
        if (key) {
            if (down) state.keysDown.add(key);
            else state.keysDown.delete(key);
            env.call(() => exports().nt_web_key(state.handle, down ? 1 : 0, key, e.repeat ? 1 : 0, modifiers(e)));
        }
        const browserShortcut = e.ctrlKey || e.metaKey || ['F5', 'F11', 'F12'].includes(e.code);
        if (e.target !== textArea && !browserShortcut) e.preventDefault(); // no scrolling on Space or arrows
    };
    const releaseKeys = (state) => {
        for (const key of state.keysDown) env.call(() => exports().nt_web_key(state.handle, 0, key, 0, 0));
        state.keysDown.clear();
    };

    const attach = (state) => {
        const { canvas, handle } = state;
        const on = (target, type, listener, options) => {
            target.addEventListener(type, listener, options);
            state.listeners.push(() => target.removeEventListener(type, listener, options));
        };
        on(canvas, 'keydown', keyHandler(state, true));
        on(canvas, 'keyup', keyHandler(state, false));
        on(textArea, 'keydown', (e) => textHandle === handle && keyHandler(state, true)(e));
        on(textArea, 'keyup', (e) => textHandle === handle && keyHandler(state, false)(e));
        on(canvas, 'focus', () => env.call(() => exports().nt_web_signal(handle, EVENT.FocusGained)));
        on(canvas, 'blur', () => {
            if (textHandle === handle && document.activeElement === textArea) return; // focus went to text input
            releaseKeys(state);
            env.call(() => exports().nt_web_signal(handle, EVENT.FocusLost));
        });
        on(canvas, 'contextmenu', (e) => e.preventDefault());
        on(canvas, 'pointerdown', (e) => {
            if (textHandle !== handle) canvas.focus({ preventScroll: true });
            honourGesture(state);
            try {
                canvas.setPointerCapture?.(e.pointerId); // keep receiving moves outside the canvas
            } catch {} // not an active pointer (synthetic events)
            const [x, y] = position(state, e);
            if (e.pointerType === 'mouse' || e.isPrimary) {
                env.call(() => exports().nt_web_mouse(handle, 1, MOUSE_BUTTON[e.button] ?? 0, x, y, modifiers(e)));
            }
            if (e.pointerType !== 'mouse') {
                env.call(() => exports().nt_web_touch(handle, 0, e.pointerId, x, y, e.pressure || 1));
            }
            e.preventDefault();
        });
        on(canvas, 'pointermove', (e) => {
            const [x, y] = position(state, e);
            if (e.pointerType === 'mouse' || e.isPrimary) {
                env.call(() => exports().nt_web_mouse(handle, 0, 0, x, y, modifiers(e)));
            }
            // While the game wants the mouse and the browser has not given it yet, the pointer is free and to be seen:
            // what it does then is no movement of a held mouse. Nor is the first report after it was given, which in
            // some browsers still counts from where the pointer was before.
            const free = state.wantLock && !state.locked;
            if (e.pointerType === 'mouse' && (e.movementX || e.movementY) && !free && !state.skipMotion) {
                env.call(() => exports().nt_web_motion(handle, e.movementX, e.movementY, e.timeStamp));
            }
            if (!free) state.skipMotion = false;
            if (e.pointerType !== 'mouse' && e.buttons) {
                env.call(() => exports().nt_web_touch(handle, 1, e.pointerId, x, y, e.pressure || 1));
            }
        });
        const pointerEnd = (cancel) => (e) => {
            const [x, y] = position(state, e);
            if (e.pointerType === 'mouse' || e.isPrimary) {
                env.call(() => exports().nt_web_mouse(handle, 2, MOUSE_BUTTON[e.button] ?? 0, x, y, modifiers(e)));
            }
            if (e.pointerType !== 'mouse') {
                env.call(() => exports().nt_web_touch(handle, cancel ? 3 : 2, e.pointerId, x, y, e.pressure || 1));
            }
        };
        on(canvas, 'pointerup', pointerEnd(false));
        on(canvas, 'pointercancel', pointerEnd(true));
        on(canvas, 'pointerenter', (e) => e.pointerType === 'mouse' && env.call(() => exports().nt_web_mouse(handle, 3, 0, 0, 0, 0)));
        on(canvas, 'pointerleave', (e) => e.pointerType === 'mouse' && env.call(() => exports().nt_web_mouse(handle, 4, 0, 0, 0, 0)));
        on(canvas, 'wheel', (e) => {
            const scale = e.deltaMode === 1 ? 1 / 3 : e.deltaMode === 2 ? 1 : 1 / 100; // lines, pages, pixels -> notches
            env.call(() => exports().nt_web_wheel(handle, -e.deltaY * scale, e.deltaX * scale));
            e.preventDefault();
        }, { passive: false });
        on(canvas, 'dragover', (e) => e.preventDefault()); // allows dropping
        on(canvas, 'drop', (e) => {
            e.preventDefault();
            const [x, y] = position(state, e);
            env.importFiles('dropped', [...(e.dataTransfer?.files ?? [])]).then((paths) => env.call(() => {
                const [pointer, length] = env.allocateString(paths.join('\n'));
                exports().nt_web_drop(handle, x, y, pointer, env.pointer(length));
                env.free(pointer, length);
            }));
        });
        on(document, 'pointerlockchange', () => {
            const locked = document.pointerLockElement === canvas;
            if (!locked && state.locked && state.wantLock) {
                state.wantLock = false;
                env.call(() => exports().nt_web_signal(handle, EVENT.CursorLockLost));
            }
            if (locked && !state.locked) state.skipMotion = true;
            state.locked = locked;
        });
        on(document, 'fullscreenchange', () => {
            const fullscreen = document.fullscreenElement === canvas;
            if (fullscreen !== state.fullscreen) {
                state.fullscreen = fullscreen;
                env.call(() => exports().nt_web_fullscreen(handle, fullscreen ? 1 : 0));
            }
        });
        if (typeof ResizeObserver === 'function') {
            const observer = new ResizeObserver((entries) => syncSize(state, entries[entries.length - 1]));
            try {
                observer.observe(canvas, { box: 'device-pixel-content-box' });
            } catch {
                observer.observe(canvas);
            }
            state.listeners.push(() => observer.disconnect());
        }
    };

    document.addEventListener('visibilitychange', () => {
        const type = document.visibilityState === 'hidden' ? EVENT.Hidden : EVENT.Shown;
        for (const handle of canvases.keys()) env.call(() => exports().nt_web_signal(handle, type));
    });
    document.addEventListener('paste', (e) => {
        const text = e.clipboardData?.getData('text/plain');
        if (text) clipboard = text;
    });
    document.addEventListener('copy', () => {
        const selection = globalThis.getSelection?.()?.toString();
        if (selection) clipboard = selection;
    });

    const bound = (canvas) => [...canvases.values()].some((s) => s.canvas === canvas);

    // --- Gamepads -------------------------------------------------------------------------------
    const BUTTON_BITS = { 0: 0, 1: 1, 2: 2, 3: 3, 4: 4, 5: 5, 8: 6, 9: 7, 10: 8, 11: 9, 12: 10, 13: 11, 14: 12, 15: 13, 16: 14 };

    return {
        canvasCreate(idPointer, idLength, width, height, visible) {
            const id = env.toNumber(idLength) ? env.string(idPointer, idLength) : null;
            let canvas = id ? document.getElementById(id) : null;
            if (!canvas && !id && env.options.canvas) {
                canvas = typeof env.options.canvas === 'string' ? document.querySelector(env.options.canvas) : env.options.canvas;
            }
            if (!canvas && !id) {
                canvas = [...document.querySelectorAll('canvas')].find((c) => !bound(c)) ?? null;
            }
            let created = false;
            if (!canvas) {
                if (id) return 0; // asked for a specific canvas that does not exist
                canvas = document.createElement('canvas');
                canvas.style.width = `${width}px`;
                canvas.style.height = `${height}px`;
                canvas.style.display = 'block';
                document.body.appendChild(canvas);
                created = true;
            }
            if (!(canvas instanceof HTMLCanvasElement) || bound(canvas)) return 0;
            if (canvas.tabIndex < 0) canvas.tabIndex = 0; // focusable, for keyboard events
            canvas.style.outline = 'none';
            canvas.style.touchAction = 'none';
            if (!textArea.isConnected) document.body.appendChild(textArea);
            const handle = nextHandle++;
            const state = { handle, canvas, created, keysDown: new Set(), listeners: [], wantLock: false, locked: false,
                skipMotion: false, wantFullscreen: false, fullscreen: false, visible: visible !== 0 };
            canvases.set(handle, state);
            if (!state.visible) canvas.style.display = 'none';
            attach(state);
            // Report the initial size once the module has registered the window.
            queueMicrotask(() => canvases.has(handle) && syncSize(state));
            return handle;
        },
        canvasDestroy(handle) {
            const state = canvases.get(handle);
            if (!state) return;
            for (const remove of state.listeners) remove();
            if (textHandle === handle) textHandle = 0;
            if (document.pointerLockElement === state.canvas) document.exitPointerLock?.();
            if (state.created) state.canvas.remove();
            canvases.delete(handle);
        },
        canvasSetTitle(handle, pointer, length) {
            document.title = env.string(pointer, length);
        },
        setPageIcon(pointer, width, height) {
            const canvas = document.createElement('canvas');
            canvas.width = width;
            canvas.height = height;
            const pixels = new Uint8ClampedArray(env.bytes(pointer, width * height * 4)); // a copy
            canvas.getContext('2d').putImageData(new ImageData(pixels, width, height), 0, 0);
            const link = document.querySelector('link[rel~="icon"]') ?? document.head.appendChild(document.createElement('link'));
            link.rel = 'icon';
            link.href = canvas.toDataURL('image/png');
        },
        canvasSetVisible(handle, visible) {
            const state = canvases.get(handle);
            if (!state) return;
            state.visible = visible !== 0;
            state.canvas.style.display = state.visible ? 'block' : 'none';
            env.call(() => exports().nt_web_signal(handle, state.visible ? EVENT.Shown : EVENT.Hidden));
            if (state.visible) queueMicrotask(() => syncSize(state));
        },
        canvasSetSize(handle, width, height) {
            const state = canvases.get(handle);
            if (!state) return;
            const dpr = globalThis.devicePixelRatio || 1;
            state.canvas.style.width = `${width / dpr}px`;
            state.canvas.style.height = `${height / dpr}px`;
            queueMicrotask(() => syncSize(state));
        },
        canvasFocus(handle) {
            canvases.get(handle)?.canvas.focus({ preventScroll: true });
        },
        canvasSetCursor(handle, shape, mode) {
            const state = canvases.get(handle);
            if (!state) return;
            // Pointer Lock hides the cursor by itself. Until the browser grants it, and after Esc, the cursor has to show.
            state.canvas.style.cursor = mode === 1 ? 'none' : CURSORS[shape] ?? 'default';
            const lock = mode === 2;
            state.wantLock = lock;
            if (lock) honourGesture(state);
            else if (document.pointerLockElement === state.canvas) document.exitPointerLock?.();
        },
        canvasSetFullscreen(handle, fullscreen) {
            const state = canvases.get(handle);
            if (!state) return;
            state.wantFullscreen = fullscreen !== 0;
            if (state.wantFullscreen) honourGesture(state);
            else if (document.fullscreenElement === state.canvas) document.exitFullscreen?.().catch(() => {});
        },
        textInput(handle, enable, x, y, width, height) {
            const state = canvases.get(handle);
            if (!state) return;
            if (enable) {
                const dpr = globalThis.devicePixelRatio || 1;
                const rect = state.canvas.getBoundingClientRect();
                Object.assign(textArea.style, {
                    left: `${rect.left + x / dpr}px`, top: `${rect.top + y / dpr}px`,
                    width: `${Math.max(1, width / dpr)}px`, height: `${Math.max(1, height / dpr)}px`,
                });
                textHandle = handle;
                if (document.activeElement !== textArea) textArea.focus({ preventScroll: true });
            } else if (textHandle === handle) {
                textHandle = 0;
                composing = false;
                textArea.value = '';
                if (document.activeElement === textArea) state.canvas.focus({ preventScroll: true });
            }
        },
        clipboardWrite(pointer, length) {
            clipboard = env.string(pointer, length);
            navigator.clipboard?.writeText(clipboard).catch(() => {});
        },
        clipboardRead(pointer, capacity) {
            if (clipboard === null) return env.is64 ? 0xFFFFFFFFFFFFFFFFn : 0xFFFFFFFF;
            return env.pointer(env.writeString(clipboard, pointer, capacity));
        },
        gamepadsPoll(valuesPointer, namesPointer, nameCapacity) {
            const pads = navigator.getGamepads?.() ?? [];
            const values = new Float32Array(env.memory.buffer, env.toNumber(valuesPointer), 4 * 8);
            values.fill(0);
            for (let i = 0; i < 4; ++i) {
                const pad = pads[i];
                if (!pad || !pad.connected) continue;
                let buttons = 0;
                pad.buttons.forEach((button, index) => {
                    if (button.pressed && BUTTON_BITS[index] !== undefined) buttons |= 1 << BUTTON_BITS[index];
                });
                const axis = (index, invert) => (pad.axes[index] ?? 0) * (invert ? -1 : 1);
                values.set([1, buttons, axis(0), axis(1, true), axis(2), axis(3, true),
                    pad.buttons[6]?.value ?? 0, pad.buttons[7]?.value ?? 0], i * 8);
                env.writeString(pad.id, env.toNumber(namesPointer) + i * nameCapacity, nameCapacity);
            }
        },
        gamepadRumble(index, low, high) {
            const actuator = navigator.getGamepads?.()?.[index]?.vibrationActuator;
            if (!actuator) return 0;
            if (low <= 0 && high <= 0) actuator.reset?.();
            else actuator.playEffect?.('dual-rumble', { duration: 5000, strongMagnitude: low, weakMagnitude: high })?.catch?.(() => {});
            return 1;
        },

        // Test support: dispatches synthetic DOM events so tests exercise the real listeners.
        // kind: 1 keydown, 2 keyup (a = Key), 3 pointermove, 4 pointerdown, 5 pointerup (a, b = CSS
        // position), 6 wheel (a = deltaY pixels), 7 typed text (a = code point), 8 IME update,
        // 9 IME commit, 10 touch down (a, b), 11 blur, 12 drop of two files (a, b), 13 the next file dialog finds one.
        testEvent(handle, kind, a, b) {
            const state = canvases.get(handle);
            if (!state) return;
            const canvas = state.canvas;
            const rect = canvas.getBoundingClientRect();
            const pointer = (type, extra = {}) => new PointerEvent(type, { bubbles: true, clientX: rect.left + a,
                clientY: rect.top + b, pointerId: 1, pointerType: 'mouse', isPrimary: true, button: 0, ...extra });
            switch (kind) {
            case 1: canvas.dispatchEvent(new KeyboardEvent('keydown', { code: KEY_CODES[a], bubbles: true })); break;
            case 2: canvas.dispatchEvent(new KeyboardEvent('keyup', { code: KEY_CODES[a], bubbles: true })); break;
            case 3: canvas.dispatchEvent(pointer('pointermove', { movementX: 3, movementY: -2 })); break;
            case 4: canvas.dispatchEvent(pointer('pointerdown', { button: 2, buttons: 2 })); break;
            case 5: canvas.dispatchEvent(pointer('pointerup', { button: 2 })); break;
            case 6: canvas.dispatchEvent(new WheelEvent('wheel', { deltaY: a, deltaMode: 0, bubbles: true, cancelable: true })); break;
            case 7: textArea.dispatchEvent(new InputEvent('input', { data: String.fromCodePoint(a), inputType: 'insertText' })); break;
            case 8: textArea.dispatchEvent(new CompositionEvent('compositionupdate', { data: 'にほ' })); break;
            case 9: textArea.dispatchEvent(new CompositionEvent('compositionend', { data: '日本' })); break;
            case 10: canvas.dispatchEvent(pointer('pointerdown', { pointerType: 'touch', pointerId: 7, isPrimary: false })); break;
            case 11: canvas.dispatchEvent(new FocusEvent('blur')); break;
            case 12: {
                const data = new DataTransfer();
                data.items.add(new File(['hello'], 'a.txt'));
                data.items.add(new File([new Uint8Array(3000).fill(7)], 'b.bin'));
                canvas.dispatchEvent(new DragEvent('drop', { bubbles: true, clientX: rect.left + a, clientY: rect.top + b, dataTransfer: data }));
                break;
            }
            case 13: env.testFiles = [new File(['chosen'], 'picked.txt')]; break;
            default: break;
            }
        },
    };
});
