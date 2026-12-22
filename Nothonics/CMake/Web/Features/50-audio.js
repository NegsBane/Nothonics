// Audio output: an AudioWorklet plays blocks the module renders on the main thread. Browsers keep
// an AudioContext suspended until the user interacts with the page; it resumes on the first
// pointer or key press.
nothonicsFeatures.push((env) => {
    if (typeof AudioContext === 'undefined') {
        return { audioOpen: () => 0, audioClose() {}, audioFramesNeeded: () => 0, audioSubmit() {}, audioDevices: () => env.pointer(0),
            audioInputOpen: () => 0, audioInputClose() {}, audioInputState: () => 2, audioInputRead: () => 0 };
    }

    const PROCESSOR = `
class NothonicsOutput extends AudioWorkletProcessor {
    constructor(options) {
        super();
        this.channels = options.processorOptions.channels;
        this.queue = [];
        this.offset = 0;
        this.played = 0;
        this.port.onmessage = (e) => this.queue.push(e.data);
    }
    process(inputs, outputs) {
        const out = outputs[0];
        const frames = out[0].length;
        let written = 0;
        while (written < frames && this.queue.length) {
            const chunk = this.queue[0];
            const count = Math.min(chunk.length / this.channels - this.offset, frames - written);
            for (let c = 0; c < out.length; ++c) {
                const source = Math.min(c, this.channels - 1);
                const target = out[c];
                for (let f = 0; f < count; ++f) target[written + f] = chunk[(this.offset + f) * this.channels + source];
            }
            written += count;
            this.offset += count;
            if (this.offset * this.channels >= chunk.length) {
                this.queue.shift();
                this.offset = 0;
            }
        }
        for (let c = 0; c < out.length; ++c) out[c].fill(0, written); // underrun: silence
        this.played += frames;
        if (this.played % 1024 < frames) this.port.postMessage(this.played);
        return true;
    }
}
registerProcessor('nothonics-output', NothonicsOutput);
class NothonicsInput extends AudioWorkletProcessor {
    constructor(options) {
        super();
        this.channels = options.processorOptions.channels;
    }
    process(inputs) {
        const input = inputs[0];
        if (input.length) {
            const frames = input[0].length;
            const chunk = new Float32Array(frames * this.channels);
            for (let c = 0; c < this.channels; ++c) {
                const source = input[Math.min(c, input.length - 1)];
                for (let f = 0; f < frames; ++f) chunk[f * this.channels + c] = source[f];
            }
            this.port.postMessage(chunk, [chunk.buffer]);
        }
        return true;
    }
}
registerProcessor('nothonics-input', NothonicsInput);
`;
    const streams = new Map();
    let nextHandle = 1;
    let moduleUrl = null;

    const inputs = new Map(); // handle -> { context, media, chunks, offset, state }

    // Pages loaded from file:// may not load blob: worklets; a data: URL works there.
    const addProcessors = (context) => {
        moduleUrl ??= URL.createObjectURL(new Blob([PROCESSOR], { type: 'text/javascript' }));
        return context.audioWorklet.addModule(moduleUrl)
            .catch(() => context.audioWorklet.addModule(`data:text/javascript,${encodeURIComponent(PROCESSOR)}`));
    };

    // The browser lists devices asynchronously: the last answer counts.
    let devices = null;
    const listDevices = () => navigator.mediaDevices?.enumerateDevices?.().then((list) => (devices = list)).catch(() => {});
    navigator.mediaDevices?.addEventListener?.('devicechange', listDevices);

    // Resume suspended contexts on the first user gesture.
    const resumeAll = () => {
        for (const stream of [...streams.values(), ...inputs.values()]) {
            if (stream.context.state === 'suspended') stream.context.resume().catch(() => {});
        }
    };
    if (typeof document !== 'undefined') {
        for (const type of ['pointerdown', 'keydown', 'touchend']) {
            document.addEventListener(type, resumeAll, { capture: true });
        }
    }

    return {
        audioOpen(sampleRate, channels, latencyFrames, ratePointer, devicePointer, deviceLength) {
            let context;
            try {
                context = new AudioContext({ latencyHint: 'interactive', sampleRate: sampleRate || undefined });
            } catch {
                try {
                    context = new AudioContext({ latencyHint: 'interactive' }); // rate not supported: use the default
                } catch {
                    return 0;
                }
            }
            new Uint32Array(env.memory.buffer, env.toNumber(ratePointer), 1)[0] = context.sampleRate;
            const handle = nextHandle++;
            const stream = {
                context, channels, node: null, submitted: 0, played: 0,
                target: latencyFrames || Math.round(context.sampleRate / 10), // ~100 ms ahead
            };
            streams.set(handle, stream);
            const device = env.toNumber(deviceLength) ? env.string(devicePointer, deviceLength) : '';
            if (device) context.setSinkId?.(device)?.catch(() => {}); // gone: the default one plays
            addProcessors(context).then(() => {
                if (!streams.has(handle)) return;
                stream.node = new AudioWorkletNode(context, 'nothonics-output', {
                    numberOfInputs: 0, outputChannelCount: [channels], processorOptions: { channels },
                });
                stream.node.port.onmessage = (e) => (stream.played = e.data);
                stream.node.connect(context.destination);
                if (context.state === 'suspended') context.resume().catch(() => {});
            }).catch((error) => console.warn(`Nothonics: audio worklet failed: ${error}`));
            return handle;
        },
        audioClose(handle) {
            const stream = streams.get(handle);
            if (!stream) return;
            stream.node?.disconnect();
            stream.context.close().catch(() => {});
            streams.delete(handle);
        },
        audioFramesNeeded(handle) {
            const stream = streams.get(handle);
            if (!stream || !stream.node || stream.context.state !== 'running') return 0;
            const queued = stream.submitted - stream.played;
            return Math.max(0, stream.target - queued);
        },
        audioSubmit(handle, pointer, frames) {
            const stream = streams.get(handle);
            if (!stream || !stream.node) return;
            const samples = new Float32Array(env.memory.buffer, env.toNumber(pointer), frames * stream.channels).slice();
            stream.node.port.postMessage(samples, [samples.buffer]);
            stream.submitted += frames;
        },
        audioDevices(input, pointer, capacity) {
            if (!devices) listDevices();
            const kind = input ? 'audioinput' : 'audiooutput';
            const clean = (text) => text.replace(/[\t\n]/g, ' ');
            const lines = (devices ?? []).filter((d) => d.kind === kind && d.deviceId)
                .map((d) => `${clean(d.deviceId)}\t${clean(d.label)}\t${d.deviceId === 'default' ? 1 : 0}`);
            return env.pointer(env.writeString(lines.join('\n'), pointer, capacity));
        },
        audioInputOpen(sampleRate, channels, ratePointer, devicePointer, deviceLength) {
            if (!navigator.mediaDevices?.getUserMedia) return 0;
            let context;
            try {
                context = new AudioContext({ sampleRate: sampleRate || undefined });
            } catch {
                return 0;
            }
            new Uint32Array(env.memory.buffer, env.toNumber(ratePointer), 1)[0] = context.sampleRate;
            const handle = nextHandle++;
            const input = { context, media: null, chunks: [], offset: 0, state: 0 };
            inputs.set(handle, input);
            const device = env.toNumber(deviceLength) ? env.string(devicePointer, deviceLength) : '';
            const audio = { channelCount: channels, ...(device && { deviceId: device }) };
            Promise.all([navigator.mediaDevices.getUserMedia({ audio }), addProcessors(context)]).then(([media]) => {
                if (!inputs.has(handle)) { // closed in the meantime
                    for (const track of media.getTracks()) track.stop();
                    return;
                }
                input.media = media;
                const node = new AudioWorkletNode(context, 'nothonics-input', { numberOfOutputs: 0, processorOptions: { channels } });
                node.port.onmessage = (e) => {
                    input.chunks.push(e.data);
                    if (input.chunks.length > 1000) input.chunks.shift(); // nobody listens
                };
                context.createMediaStreamSource(media).connect(node);
                context.resume().catch(() => {});
                input.channels = channels;
                input.state = 1;
                listDevices(); // now with names
            }).catch(() => (input.state = 2));
            return handle;
        },
        audioInputClose(handle) {
            const input = inputs.get(handle);
            if (!input) return;
            for (const track of input.media?.getTracks() ?? []) track.stop();
            input.context.close().catch(() => {});
            inputs.delete(handle);
        },
        audioInputState: (handle) => inputs.get(handle)?.state ?? 2,
        audioInputRead(handle, pointer, frames) {
            const input = inputs.get(handle);
            if (!input || !input.chunks.length) return 0;
            const chunk = input.chunks[0];
            const count = Math.min(frames * input.channels, chunk.length - input.offset);
            new Float32Array(env.memory.buffer, env.toNumber(pointer), count).set(chunk.subarray(input.offset, input.offset + count));
            input.offset += count;
            if (input.offset === chunk.length) {
                input.chunks.shift();
                input.offset = 0;
            }
            return count / input.channels;
        },
    };
});
