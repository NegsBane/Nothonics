// WebGPU backend of the RHI (Modules/RHI/Source/WebGPU). The C++ side owns no JavaScript
// objects: it refers to them by integer handles into `objects`. Descriptors and command lists
// arrive as streams of 32-bit words in wasm memory and are decoded here, so a whole command list
// costs one call across the boundary.
nothonicsFeatures.push((env) => {
    const gpu = {
        adapter: null,
        device: null,
        error: '',
        features: new Set(),
        lost: false,
        lostMessage: '',
        errors: 0,
        completed: 0,
        context: null,
        canvas: null,
        canvasFormat: 'bgra8unorm',
    };
    const objects = [null];
    const freeHandles = [];
    const put = (object) => {
        const handle = freeHandles.length ? freeHandles.pop() : objects.length;
        objects[handle] = object;
        return handle;
    };
    const get = (handle) => objects[handle] ?? null;
    const release = (handle) => {
        if (handle > 0 && objects[handle] !== undefined) {
            objects[handle] = null;
            freeHandles.push(handle);
        }
    };

    // Same order as nt::rhi::Format.
    const FORMATS = ['', 'r8unorm', 'r8snorm', 'r8uint', 'rg8unorm', 'rg8snorm', 'rgba8unorm', 'rgba8snorm', 'rgba8uint',
        'rgba8unorm-srgb', 'bgra8unorm', 'bgra8unorm-srgb', 'r16uint', 'r16unorm', 'r16float', 'rg16float', 'rg16unorm',
        'rgba16float', 'rgba16unorm', 'r32uint', 'r32sint', 'r32float', 'rg32uint', 'rg32float', '', 'rgba32uint',
        'rgba32float', 'rgb10a2unorm', 'rg11b10ufloat', 'rgb9e5ufloat', 'depth16unorm', 'depth24plus-stencil8',
        'depth32float', 'depth32float-stencil8', 'bc1-rgba-unorm', 'bc1-rgba-unorm-srgb', 'bc3-rgba-unorm',
        'bc3-rgba-unorm-srgb', 'bc4-r-unorm', 'bc5-rg-unorm', 'bc6h-rgb-ufloat', 'bc7-rgba-unorm', 'bc7-rgba-unorm-srgb',
        'etc2-rgb8unorm', 'etc2-rgb8unorm-srgb', 'etc2-rgba8unorm', 'etc2-rgba8unorm-srgb', 'eac-r11unorm', 'eac-rg11unorm',
        'astc-4x4-unorm', 'astc-4x4-unorm-srgb'];
    const VERTEX_FORMATS = { 4: 'unorm8x2', 6: 'unorm8x4', 7: 'snorm8x4', 8: 'uint8x4', 15: 'float16x2', 16: 'unorm16x2',
        17: 'float16x4', 18: 'unorm16x4', 19: 'uint32', 20: 'sint32', 21: 'float32', 22: 'uint32x2', 23: 'float32x2',
        24: 'float32x3', 25: 'uint32x4', 26: 'float32x4', 27: 'unorm10-10-10-2' };
    const VIEW_DIMENSIONS = ['2d', '2d-array', 'cube', 'cube-array', '3d'];
    const COMPARE = ['never', 'less', 'equal', 'less-equal', 'greater', 'not-equal', 'greater-equal', 'always'];
    const BLEND_FACTORS = ['zero', 'one', 'src', 'one-minus-src', 'dst', 'one-minus-dst', 'src-alpha', 'one-minus-src-alpha',
        'dst-alpha', 'one-minus-dst-alpha'];
    const BLEND_OPS = ['add', 'subtract', 'reverse-subtract', 'min', 'max'];
    const TOPOLOGY = ['triangle-list', 'triangle-strip', 'line-list', 'line-strip', 'point-list'];
    const ADDRESS = ['repeat', 'mirror-repeat', 'clamp-to-edge', 'clamp-to-edge']; // no border on WebGPU
    const SAMPLE_TYPES = ['float', 'unfilterable-float', 'depth', 'uint', 'sint'];
    const ACCESS = ['read-write', 'read-only', 'write-only'];
    const STAGE_BITS = { vertex: 1, fragment: 2, compute: 4 };

    // Optional features the engine uses when the adapter has them.
    const WANTED = ['timestamp-query', 'texture-compression-bc', 'texture-compression-etc2', 'texture-compression-astc',
        'float32-filterable', 'rg11b10ufloat-renderable', 'depth32float-stencil8', 'indirect-first-instance', 'shader-f16',
        'depth-clip-control', 'bgra8unorm-storage', 'texture-formats-tier1', 'texture-formats-tier2',
        'chromium-experimental-timestamp-query-inside-passes', 'clip-distances', 'dual-source-blending', 'subgroups'];
    // Limits raised to the adapter's maximum. Not maxStorageBuffersPerShaderStage: WebGPU promises 8, and what needs more
    // should fail on every computer, not only on the player's.
    const LIMITS = ['maxTextureDimension2D', 'maxTextureDimension3D', 'maxTextureArrayLayers', 'maxBindGroups',
        'maxSampledTexturesPerShaderStage', 'maxStorageTexturesPerShaderStage',
        'maxUniformBufferBindingSize', 'maxStorageBufferBindingSize', 'maxBufferSize', 'maxVertexBuffers',
        'maxVertexAttributes', 'maxColorAttachments', 'maxColorAttachmentBytesPerSample', 'maxComputeWorkgroupStorageSize',
        'maxComputeInvocationsPerWorkgroup', 'maxComputeWorkgroupSizeX', 'maxComputeWorkgroupSizeY',
        'maxComputeWorkgroupSizeZ', 'maxComputeWorkgroupsPerDimension', 'maxImmediateSize', 'maxInterStageShaderVariables'];

    const usesWebGpu = (module) => WebAssembly.Module.imports(module).some((entry) => entry.name.startsWith('gpu'));
    env.prepareHooks.push(async (module) => {
        if (!usesWebGpu(module)) return;
        if (!globalThis.navigator?.gpu) {
            gpu.error = 'WebGPU is not available in this browser';
            return;
        }
        // Headless test browsers advance virtual time without waiting for the GPU process; a
        // ticking timer keeps time moving in small steps until the device is ready.
        let waiting = true;
        const tick = () => waiting && setTimeout(tick, 1);
        tick();
        try {
            gpu.adapter = await navigator.gpu.requestAdapter({ powerPreference: 'high-performance' });
            if (!gpu.adapter) throw new Error('no WebGPU adapter');
            const requiredFeatures = WANTED.filter((f) => gpu.adapter.features.has(f));
            const requiredLimits = {};
            for (const name of LIMITS) {
                if (gpu.adapter.limits[name] !== undefined) requiredLimits[name] = gpu.adapter.limits[name];
            }
            gpu.device = await gpu.adapter.requestDevice({ requiredFeatures, requiredLimits });
            gpu.features = new Set(gpu.device.features);
            gpu.device.lost.then((info) => {
                gpu.lost = true;
                gpu.lostMessage = `${info.reason}: ${info.message}`;
            });
            gpu.device.onuncapturederror = (event) => {
                ++gpu.errors;
                console.error(`[WebGPU] ${event.error.message}`);
                env.options.onOutput?.(2, `[WebGPU] ${event.error.message}`);
            };
        } catch (error) {
            gpu.error = String(error);
        } finally {
            waiting = false;
        }
    });

    // --- Stream decoding ---------------------------------------------------------------------
    class Reader {
        constructor(pointer, count) {
            const offset = env.toNumber(pointer);
            this.u32 = new Uint32Array(env.memory.buffer, offset, env.toNumber(count));
            this.i32 = new Int32Array(env.memory.buffer, offset, env.toNumber(count));
            this.f32 = new Float32Array(env.memory.buffer, offset, env.toNumber(count));
            this.at = 0;
        }
        u() { return this.u32[this.at++]; }
        i() { return this.i32[this.at++]; }
        f() { return this.f32[this.at++]; }
        u64() { const lo = this.u(); const hi = this.u(); return hi * 4294967296 + lo; }
        bytes() {
            const length = this.u();
            const words = (length + 3) >> 2;
            const view = new Uint8Array(this.u32.buffer, this.u32.byteOffset + this.at * 4, length);
            this.at += words;
            return view;
        }
        string() { return nothonicsDecoder.decode(this.bytes().slice()); }
        done() { return this.at >= this.u32.length; }
    }

    // --- Mip generation ----------------------------------------------------------------------
    const mipPipelines = new Map();
    let mipSampler = null;
    const MIP_SHADER = `
        struct Out { @builtin(position) position: vec4f, @location(0) uv: vec2f };
        @vertex fn vs(@builtin(vertex_index) i: u32) -> Out {
            let p = vec2f(f32((i << 1u) & 2u), f32(i & 2u));
            var out: Out;
            out.position = vec4f(p * 2.0 - 1.0, 0.0, 1.0);
            out.uv = vec2f(p.x, 1.0 - p.y);
            return out;
        }
        @group(0) @binding(0) var source: texture_2d<f32>;
        @group(0) @binding(1) var linearSampler: sampler;
        @fragment fn fs(in: Out) -> @location(0) vec4f { return textureSample(source, linearSampler, in.uv); }`;
    const mipPipeline = (format) => {
        let pipeline = mipPipelines.get(format);
        if (!pipeline) {
            const module = gpu.device.createShaderModule({ code: MIP_SHADER, label: 'Mip generation' });
            pipeline = gpu.device.createRenderPipeline({
                layout: 'auto', label: `Mips ${format}`,
                vertex: { module, entryPoint: 'vs' },
                fragment: { module, entryPoint: 'fs', targets: [{ format }] },
                primitive: { topology: 'triangle-list' },
            });
            mipPipelines.set(format, pipeline);
        }
        mipSampler ??= gpu.device.createSampler({ minFilter: 'linear', magFilter: 'linear' });
        return pipeline;
    };
    const generateMips = (encoder, texture) => {
        const pipeline = mipPipeline(texture.format);
        const layers = texture.dimension === '3d' ? 1 : texture.depthOrArrayLayers;
        for (let layer = 0; layer < layers; ++layer) {
            for (let mip = 1; mip < texture.mipLevelCount; ++mip) {
                const view = (m) => texture.createView({ dimension: '2d', baseMipLevel: m, mipLevelCount: 1, baseArrayLayer: layer, arrayLayerCount: 1 });
                const group = gpu.device.createBindGroup({ layout: pipeline.getBindGroupLayout(0),
                    entries: [{ binding: 0, resource: view(mip - 1) }, { binding: 1, resource: mipSampler }] });
                const pass = encoder.beginRenderPass({ colorAttachments: [{ view: view(mip), loadOp: 'clear', storeOp: 'store', clearValue: [0, 0, 0, 0] }] });
                pass.setPipeline(pipeline);
                pass.setBindGroup(0, group);
                pass.draw(3);
                pass.end();
            }
        }
    };

    // --- Query results -----------------------------------------------------------------------
    // Each query set resolves into a buffer, copied to a mappable buffer read asynchronously.
    const resolveQueries = (encoder, set, first, count) => {
        const bytes = set.count * 8;
        set.resolveBuffer ??= gpu.device.createBuffer({ size: bytes, usage: GPUBufferUsage.QUERY_RESOLVE | GPUBufferUsage.COPY_SRC });
        set.readBuffers ??= [];
        let target = set.readBuffers.find((b) => b.state === 'idle');
        if (!target) {
            target = { buffer: gpu.device.createBuffer({ size: bytes, usage: GPUBufferUsage.MAP_READ | GPUBufferUsage.COPY_DST }), state: 'idle' };
            set.readBuffers.push(target);
        }
        encoder.resolveQuerySet(set.querySet, first, count, set.resolveBuffer, first * 8);
        encoder.copyBufferToBuffer(set.resolveBuffer, first * 8, target.buffer, first * 8, count * 8);
        target.state = 'pending';
        target.first = first;
        target.count = count;
        set.toMap = set.toMap ?? [];
        set.toMap.push(target);
    };
    const startQueryMaps = (set) => {
        for (const target of set.toMap ?? []) {
            target.state = 'mapping';
            target.buffer.mapAsync(GPUMapMode.READ).then(() => {
                const values = new BigUint64Array(target.buffer.getMappedRange(target.first * 8, target.count * 8).slice(0));
                set.results ??= new Map();
                for (let i = 0; i < target.count; ++i) set.results.set(target.first + i, values[i]);
                target.buffer.unmap();
                target.state = 'idle';
            }).catch(() => (target.state = 'idle'));
        }
        set.toMap = [];
    };

    // --- Command list replay -----------------------------------------------------------------
    const OP = { BeginRenderPass: 1, EndRenderPass: 2, SetPipeline: 3, SetBindGroup: 4, SetImmediates: 5, SetVertexBuffer: 6,
        SetIndexBuffer: 7, Draw: 8, DrawIndexed: 9, DrawIndirect: 10, DrawIndexedIndirect: 11, Dispatch: 12,
        DispatchIndirect: 13, CopyBuffer: 14, CopyBufferToTexture: 15, CopyTextureToBuffer: 16, CopyTextureToTexture: 17,
        ClearBuffer: 18, GenerateMips: 19, WriteTimestamp: 20, BeginOcclusion: 21, EndOcclusion: 22, ResolveQueries: 23,
        PushGroup: 24, PopGroup: 25, InsertMarker: 26, SetViewport: 27, SetScissor: 28 };

    const replay = (encoder, reader, touchedQueries) => {
        let pass = null;
        let passKind = null; // 'render' | 'compute'
        // Bound state survives passes (as in Vulkan). It is applied lazily, right before each draw or
        // dispatch, and only what the current pipeline uses: WebGPU validates every bind group set
        // in a render pass (usage scope) and every pipeline set, even ones nothing draws with.
        const state = { pipeline: null, groupCount: 0, compute: false, groups: [], immediates: new Map(), vertexBuffers: [], indexBuffer: null };
        let applied = null; // what the current pass has: { pipeline, groups[], immediates, vertex, index }
        const endPass = () => {
            if (pass) pass.end();
            pass = null;
            passKind = null;
            applied = null;
        };
        const flush = () => {
            if (!applied) applied = { pipeline: null, groups: [], immediates: new Map(), vertexBuffers: [], indexBuffer: null };
            if (state.pipeline && applied.pipeline !== state.pipeline) {
                pass.setPipeline(state.pipeline);
                applied.pipeline = state.pipeline;
            }
            for (let i = 0; i < state.groupCount; ++i) {
                const g = state.groups[i];
                if (g && applied.groups[i] !== g) {
                    pass.setBindGroup(i, g.group, g.offsets);
                    applied.groups[i] = g;
                }
            }
            for (const [offset, data] of state.immediates) {
                if (applied.immediates.get(offset) !== data) {
                    pass.setImmediates?.(offset, data);
                    applied.immediates.set(offset, data);
                }
            }
            if (passKind === 'render') {
                state.vertexBuffers.forEach((v, slot) => {
                    if (v && applied.vertexBuffers[slot] !== v) {
                        pass.setVertexBuffer(slot, v.buffer, v.offset);
                        applied.vertexBuffers[slot] = v;
                    }
                });
                const ib = state.indexBuffer;
                if (ib && applied.indexBuffer !== ib) {
                    pass.setIndexBuffer(ib.buffer, ib.format, ib.offset);
                    applied.indexBuffer = ib;
                }
            }
        };
        const ensureCompute = () => {
            if (passKind === 'compute') return;
            endPass();
            pass = encoder.beginComputePass();
            passKind = 'compute';
        };
        const outsidePass = () => {
            if (passKind === 'compute') endPass();
        };
        while (!reader.done()) {
            const op = reader.u();
            switch (op) {
            case OP.BeginRenderPass: {
                endPass();
                const colorCount = reader.u();
                const colorAttachments = [];
                for (let i = 0; i < colorCount; ++i) {
                    const view = get(reader.u());
                    const load = reader.u();
                    const store = reader.u();
                    const clearValue = [reader.f(), reader.f(), reader.f(), reader.f()];
                    const resolve = reader.u();
                    colorAttachments.push({ view, loadOp: load === 0 ? 'load' : 'clear', storeOp: store === 0 ? 'store' : 'discard',
                        clearValue, resolveTarget: resolve ? get(resolve) : undefined });
                }
                const depthView = reader.u();
                const depthLoad = reader.u();
                const depthStore = reader.u();
                const clearDepth = reader.f();
                const clearStencil = reader.u();
                const readOnly = reader.u();
                const hasStencil = reader.u();
                const occlusion = reader.u();
                const timestamps = reader.u();
                const tsBegin = reader.u();
                const tsEnd = reader.u();
                const descriptor = { colorAttachments };
                if (depthView) {
                    const attachment = { view: get(depthView) };
                    if (readOnly) {
                        attachment.depthReadOnly = true;
                    } else {
                        attachment.depthLoadOp = depthLoad === 0 ? 'load' : 'clear';
                        attachment.depthStoreOp = depthStore === 0 ? 'store' : 'discard';
                        attachment.depthClearValue = clearDepth;
                    }
                    if (hasStencil) {
                        if (readOnly) {
                            attachment.stencilReadOnly = true;
                        } else {
                            attachment.stencilLoadOp = depthLoad === 0 ? 'load' : 'clear';
                            attachment.stencilStoreOp = depthStore === 0 ? 'store' : 'discard';
                            attachment.stencilClearValue = clearStencil;
                        }
                    }
                    descriptor.depthStencilAttachment = attachment;
                }
                if (occlusion) descriptor.occlusionQuerySet = get(occlusion).querySet;
                if (timestamps) {
                    const set = get(timestamps);
                    descriptor.timestampWrites = { querySet: set.querySet, beginningOfPassWriteIndex: tsBegin, endOfPassWriteIndex: tsEnd };
                    touchedQueries.add(set);
                }
                pass = encoder.beginRenderPass(descriptor);
                passKind = 'render';
                break;
            }
            case OP.EndRenderPass: endPass(); break;
            case OP.SetPipeline: {
                const pipeline = get(reader.u());
                const compute = reader.u() === 1;
                state.pipeline = pipeline.pipeline;
                state.groupCount = pipeline.groupCount;
                state.compute = compute;
                break;
            }
            case OP.SetBindGroup: {
                const index = reader.u();
                const group = get(reader.u()).group;
                const count = reader.u();
                const offsets = [];
                for (let i = 0; i < count; ++i) offsets.push(reader.u());
                state.groups[index] = { group, offsets };
                break;
            }
            case OP.SetImmediates: {
                const offset = reader.u();
                const data = reader.bytes().slice();
                state.immediates.set(offset, data);
                break;
            }
            case OP.SetVertexBuffer: {
                const slot = reader.u();
                const buffer = get(reader.u()).buffer;
                const offset = reader.u64();
                state.vertexBuffers[slot] = { buffer, offset };
                break;
            }
            case OP.SetIndexBuffer: {
                const buffer = get(reader.u()).buffer;
                const format = reader.u() === 0 ? 'uint16' : 'uint32';
                const offset = reader.u64();
                state.indexBuffer = { buffer, format, offset };
                break;
            }
            case OP.Draw: flush(); pass.draw(reader.u(), reader.u(), reader.u(), reader.u()); break;
            case OP.DrawIndexed: flush(); pass.drawIndexed(reader.u(), reader.u(), reader.u(), reader.i(), reader.u()); break;
            case OP.DrawIndirect:
            case OP.DrawIndexedIndirect: {
                const buffer = get(reader.u()).buffer;
                const offset = reader.u64();
                const count = reader.u();
                const stride = reader.u();
                flush();
                for (let i = 0; i < count; ++i) {
                    if (op === OP.DrawIndirect) pass.drawIndirect(buffer, offset + i * stride);
                    else pass.drawIndexedIndirect(buffer, offset + i * stride);
                }
                break;
            }
            case OP.Dispatch: ensureCompute(); flush(); pass.dispatchWorkgroups(reader.u(), reader.u(), reader.u()); break;
            case OP.DispatchIndirect: {
                ensureCompute();
                flush();
                const buffer = get(reader.u()).buffer;
                pass.dispatchWorkgroupsIndirect(buffer, reader.u64());
                break;
            }
            case OP.CopyBuffer: {
                outsidePass();
                const source = get(reader.u()).buffer;
                const sourceOffset = reader.u64();
                const dest = get(reader.u()).buffer;
                const destOffset = reader.u64();
                encoder.copyBufferToBuffer(source, sourceOffset, dest, destOffset, reader.u64());
                break;
            }
            case OP.CopyBufferToTexture:
            case OP.CopyTextureToBuffer: {
                outsidePass();
                const buffer = get(reader.u()).buffer;
                const offset = reader.u64();
                const bytesPerRow = reader.u();
                const rowsPerImage = reader.u();
                const texture = get(reader.u()).texture;
                const mipLevel = reader.u();
                const origin = { x: reader.u(), y: reader.u(), z: reader.u() };
                const size = { width: reader.u(), height: reader.u(), depthOrArrayLayers: reader.u() };
                const aspect = reader.u() === 1 ? 'depth-only' : 'all';
                const bufferCopy = { buffer, offset, bytesPerRow, rowsPerImage };
                const textureCopy = { texture, mipLevel, origin, aspect };
                if (op === OP.CopyBufferToTexture) encoder.copyBufferToTexture(bufferCopy, textureCopy, size);
                else encoder.copyTextureToBuffer(textureCopy, bufferCopy, size);
                break;
            }
            case OP.CopyTextureToTexture: {
                outsidePass();
                const source = { texture: get(reader.u()).texture, mipLevel: reader.u(), origin: { x: reader.u(), y: reader.u(), z: reader.u() } };
                const dest = { texture: get(reader.u()).texture, mipLevel: reader.u(), origin: { x: reader.u(), y: reader.u(), z: reader.u() } };
                encoder.copyTextureToTexture(source, dest, { width: reader.u(), height: reader.u(), depthOrArrayLayers: reader.u() });
                break;
            }
            case OP.ClearBuffer: {
                outsidePass();
                const buffer = get(reader.u()).buffer;
                const offset = reader.u64();
                encoder.clearBuffer(buffer, offset, reader.u64());
                break;
            }
            case OP.GenerateMips: outsidePass(); generateMips(encoder, get(reader.u()).texture); break;
            case OP.WriteTimestamp: {
                const set = get(reader.u());
                const index = reader.u();
                touchedQueries.add(set);
                if (pass && pass.writeTimestamp) pass.writeTimestamp(set.querySet, index);
                else if (encoder.writeTimestamp) encoder.writeTimestamp(set.querySet, index);
                break;
            }
            case OP.BeginOcclusion: pass.beginOcclusionQuery(reader.u()); break;
            case OP.EndOcclusion: pass.endOcclusionQuery(); break;
            case OP.ResolveQueries: {
                outsidePass();
                const set = get(reader.u());
                const first = reader.u();
                const count = reader.u();
                resolveQueries(encoder, set, first, count);
                touchedQueries.add(set);
                break;
            }
            // Debug groups live on the encoder, or inside a render pass; implicit compute passes end first.
            case OP.PushGroup: outsidePass(); (passKind === "render" ? pass : encoder).pushDebugGroup(reader.string()); break;
            case OP.PopGroup: outsidePass(); (passKind === "render" ? pass : encoder).popDebugGroup(); break;
            case OP.InsertMarker: outsidePass(); (passKind === "render" ? pass : encoder).insertDebugMarker(reader.string()); break;
            case OP.SetViewport: pass.setViewport(reader.f(), reader.f(), reader.f(), reader.f(), reader.f(), reader.f()); break;
            case OP.SetScissor: pass.setScissorRect(reader.u(), reader.u(), reader.u(), reader.u()); break;
            default: throw new Error(`WebGPU command stream: unknown opcode ${op}`);
            }
        }
        endPass();
    };

    // Specialization constants: [id, type (0 uint, 1 int, 2 float, 3 bool), bits].
    const readConstants = (r) => {
        const count = r.u();
        const constants = [];
        for (let i = 0; i < count; ++i) {
            const id = r.u();
            const type = r.u();
            const bits = r.u();
            let value = bits;
            if (type === 1) value = bits | 0;
            else if (type === 2) value = new Float32Array(new Uint32Array([bits]).buffer)[0];
            else if (type === 3) value = bits ? 1 : 0;
            constants.push([String(id), value]);
        }
        return constants;
    };
    const stageConstants = (module, constants) =>
        Object.fromEntries(constants.filter(([id]) => module.overrideIds?.has(id)));

    // --- Imports -----------------------------------------------------------------------------
    const usage = (bits, map) => Object.entries(map).reduce((u, [bit, flag]) => (bits & Number(bit) ? u | flag : u), 0);

    return {
        gpuReady: () => (gpu.device ? 1 : 0),
        gpuError: (pointer, capacity) => env.writeString(gpu.error, pointer, capacity),
        gpuAdapterName(pointer, capacity) {
            const info = gpu.adapter?.info ?? {};
            const name = [info.vendor, info.architecture, info.description].filter((s) => s).join(' ') || 'WebGPU adapter';
            return env.writeString(name, pointer, capacity);
        },
        gpuHasFeature(namePointer, nameLength) { return gpu.features.has(env.string(namePointer, nameLength)) ? 1 : 0; },
        gpuLimit(namePointer, nameLength) { return gpu.device?.limits[env.string(namePointer, nameLength)] ?? 0; },
        gpuLost: () => (gpu.lost ? 1 : 0),
        gpuLostMessage: (pointer, capacity) => env.writeString(gpu.lostMessage, pointer, capacity),
        gpuDestroyDevice() { gpu.device?.destroy(); },
        gpuErrorCount: () => gpu.errors,
        gpuCompletedValue: () => gpu.completed,

        // Canvas presentation.
        gpuConfigureCanvas(canvasHandle) {
            const canvas = env.canvasElement?.(canvasHandle);
            if (!canvas) return 0;
            gpu.canvas = canvas;
            gpu.context = canvas.getContext('webgpu');
            if (!gpu.context) return 0;
            gpu.canvasFormat = navigator.gpu.getPreferredCanvasFormat();
            gpu.context.configure({ device: gpu.device, format: gpu.canvasFormat, alphaMode: 'opaque',
                viewFormats: [`${gpu.canvasFormat}-srgb`], usage: GPUTextureUsage.RENDER_ATTACHMENT | GPUTextureUsage.COPY_SRC | GPUTextureUsage.COPY_DST });
            return gpu.canvasFormat === 'rgba8unorm' ? 2 : 1; // 1: bgra8, 2: rgba8
        },
        // The frame's canvas texture, as handles stored in the caller's slots (reused every frame).
        gpuAcquireCanvas(textureSlot, viewSlot) {
            if (!gpu.context) return 0;
            const texture = gpu.context.getCurrentTexture();
            objects[textureSlot] = { texture };
            objects[viewSlot] = texture.createView({ format: `${gpu.canvasFormat}-srgb` });
            return 1;
        },
        gpuReserveHandle: () => put({}),
        gpuCanvasSize(out) {
            const v = new Uint32Array(env.memory.buffer, env.toNumber(out), 2);
            v[0] = gpu.canvas?.width ?? 0;
            v[1] = gpu.canvas?.height ?? 0;
        },

        // Objects. Descriptors are word streams (see WebGpuInternal.h).
        gpuRelease(handle) {
            const object = get(handle);
            object?.buffer?.destroy?.();
            object?.texture?.destroy?.();
            object?.querySet?.destroy();
            release(handle);
        },
        gpuCreateBuffer(sizeLo, sizeHi, usageBits, mappable, labelPointer, labelLength) {
            const size = sizeHi * 4294967296 + sizeLo;
            let flags = usage(usageBits, { 1: GPUBufferUsage.VERTEX, 2: GPUBufferUsage.INDEX, 4: GPUBufferUsage.UNIFORM,
                8: GPUBufferUsage.STORAGE, 16: GPUBufferUsage.INDIRECT, 2048: GPUBufferUsage.QUERY_RESOLVE });
            flags |= mappable === 2 ? GPUBufferUsage.MAP_READ | GPUBufferUsage.COPY_DST : GPUBufferUsage.COPY_SRC | GPUBufferUsage.COPY_DST;
            const label = env.toNumber(labelLength) ? env.string(labelPointer, labelLength) : undefined;
            const buffer = gpu.device.createBuffer({ size: Math.ceil(size / 4) * 4, usage: flags, label });
            return put({ buffer, state: 'idle' });
        },
        gpuWriteBuffer(handle, offsetLo, offsetHi, pointer, size) {
            const offset = offsetHi * 4294967296 + offsetLo;
            const bytes = env.toNumber(size);
            gpu.device.queue.writeBuffer(get(handle).buffer, offset, env.memory.buffer, env.toNumber(pointer), (bytes + 3) & ~3);
        },
        // Readback: 0 while mapping, 1 once the contents are copied to `pointer`.
        gpuReadBuffer(handle, pointer, size) {
            const object = get(handle);
            if (object.state === 'ready') {
                object.state = 'idle';
                return 1;
            }
            if (object.state === 'idle') {
                object.state = 'mapping';
                object.buffer.mapAsync(GPUMapMode.READ).then(() => {
                    new Uint8Array(env.memory.buffer, env.toNumber(pointer), env.toNumber(size))
                        .set(new Uint8Array(object.buffer.getMappedRange(0, env.toNumber(size))));
                    object.buffer.unmap();
                    object.state = 'ready';
                }).catch(() => (object.state = 'idle'));
            }
            return 0;
        },
        gpuCreateTexture(pointer, count) {
            const r = new Reader(pointer, count);
            const type = r.u();
            const format = FORMATS[r.u()];
            const width = r.u();
            const height = r.u();
            const depth = r.u();
            const layers = r.u();
            const mipLevelCount = r.u();
            const sampleCount = r.u();
            const usageBits = r.u();
            const label = r.string() || undefined;
            let flags = usage(usageBits, { 1: GPUTextureUsage.TEXTURE_BINDING, 2: GPUTextureUsage.STORAGE_BINDING,
                4: GPUTextureUsage.RENDER_ATTACHMENT, 8: GPUTextureUsage.RENDER_ATTACHMENT, 16: GPUTextureUsage.COPY_SRC,
                32: GPUTextureUsage.COPY_DST });
            if (sampleCount === 1 && !(usageBits & 128)) flags |= GPUTextureUsage.COPY_SRC | GPUTextureUsage.COPY_DST;
            const compressed = format.startsWith('bc') || format.startsWith('etc') || format.startsWith('eac') || format.startsWith('astc');
            if (mipLevelCount > 1 && !compressed && (usageBits & 1)) flags |= GPUTextureUsage.RENDER_ATTACHMENT; // mip generation
            const texture = gpu.device.createTexture({ label, format, mipLevelCount, sampleCount, usage: flags,
                dimension: type === 4 ? '3d' : '2d', size: { width, height, depthOrArrayLayers: type === 4 ? depth : layers } });
            return put({ texture });
        },
        gpuWriteTexture(handle, mip, layer, layerCount, pointer, bytesPerRow, rowsPerImage, width, height, size, volume) {
            gpu.device.queue.writeTexture(
                { texture: get(handle).texture, mipLevel: mip, origin: { x: 0, y: 0, z: layer } },
                new Uint8Array(env.memory.buffer, env.toNumber(pointer), env.toNumber(size)),
                { offset: 0, bytesPerRow, rowsPerImage },
                { width, height, depthOrArrayLayers: layerCount });
        },
        gpuCreateView(pointer, count) {
            const r = new Reader(pointer, count);
            const texture = get(r.u()).texture;
            const dimension = VIEW_DIMENSIONS[r.u()];
            const format = FORMATS[r.u()];
            const baseMipLevel = r.u();
            const mipLevelCount = r.u();
            const baseArrayLayer = r.u();
            const arrayLayerCount = r.u();
            const aspectIndex = r.u();
            const label = r.string() || undefined;
            const aspect = ['all', 'all', 'depth-only', 'stencil-only'][aspectIndex];
            return put(texture.createView({ label, dimension, format, baseMipLevel, mipLevelCount, baseArrayLayer, arrayLayerCount, aspect }));
        },
        gpuCreateSampler(pointer, count) {
            const r = new Reader(pointer, count);
            const filter = (v) => (v === 0 ? 'nearest' : 'linear');
            const descriptor = { minFilter: filter(r.u()), magFilter: filter(r.u()), mipmapFilter: filter(r.u()),
                addressModeU: ADDRESS[r.u()], addressModeV: ADDRESS[r.u()], addressModeW: ADDRESS[r.u()],
                lodMinClamp: r.f(), lodMaxClamp: r.f() };
            const anisotropy = Math.min(16, Math.max(1, Math.floor(r.f())));
            const compare = r.u();
            descriptor.label = r.string() || undefined;
            if (anisotropy > 1 && descriptor.minFilter === 'linear' && descriptor.magFilter === 'linear' && descriptor.mipmapFilter === 'linear') {
                descriptor.maxAnisotropy = anisotropy;
            }
            if (compare !== 0) descriptor.compare = COMPARE[compare];
            return put(gpu.device.createSampler(descriptor));
        },
        gpuCreateBindGroupLayout(pointer, count) {
            const r = new Reader(pointer, count);
            const entryCount = r.u();
            const entries = [];
            for (let i = 0; i < entryCount; ++i) {
                const binding = r.u();
                const type = r.u();
                let visibility = r.u();
                const dynamicOffset = r.u() === 1;
                const viewDimension = VIEW_DIMENSIONS[r.u()];
                const sampleType = SAMPLE_TYPES[r.u()];
                const multisampled = r.u() === 1;
                const storageFormat = FORMATS[r.u()];
                const access = ACCESS[r.u()];
                const entry = { binding, visibility };
                switch (type) {
                case 0: entry.buffer = { type: 'uniform', hasDynamicOffset: dynamicOffset }; break;
                case 1: entry.buffer = { type: 'storage', hasDynamicOffset: dynamicOffset }; entry.visibility &= ~STAGE_BITS.vertex; break;
                case 2: entry.buffer = { type: 'read-only-storage', hasDynamicOffset: dynamicOffset }; break;
                case 3: entry.texture = { sampleType, viewDimension, multisampled }; break;
                case 4: entry.storageTexture = { access, format: storageFormat, viewDimension }; entry.visibility &= ~STAGE_BITS.vertex; break;
                case 5: entry.sampler = { type: sampleType === 'unfilterable-float' ? 'non-filtering' : 'filtering' }; break;
                case 6: entry.sampler = { type: 'comparison' }; break;
                default: throw new Error(`WebGPU: binding type ${type} is not supported`);
                }
                entries.push(entry);
            }
            const label = r.string() || undefined;
            return put(gpu.device.createBindGroupLayout({ label, entries }));
        },
        gpuCreateBindGroup(pointer, count) {
            const r = new Reader(pointer, count);
            const layout = get(r.u());
            const entryCount = r.u();
            const entries = [];
            for (let i = 0; i < entryCount; ++i) {
                const binding = r.u();
                const kind = r.u();
                const handle = r.u();
                const offset = r.u64();
                const size = r.u64();
                const object = get(handle);
                let resource;
                if (kind === 0) resource = { buffer: object.buffer, offset, size: size || undefined };
                else resource = object; // view or sampler
                entries.push({ binding, resource });
            }
            const label = r.string() || undefined;
            return put({ group: gpu.device.createBindGroup({ label, layout, entries }) });
        },
        gpuCreatePipelineLayout(pointer, count) {
            const r = new Reader(pointer, count);
            const groupCount = r.u();
            const bindGroupLayouts = [];
            for (let i = 0; i < groupCount; ++i) bindGroupLayouts.push(get(r.u()));
            const immediateSize = r.u();
            const label = r.string() || undefined;
            const descriptor = { label, bindGroupLayouts };
            if (immediateSize) descriptor.immediateSize = (immediateSize + 15) & ~15; // structures end at a multiple of 16 bytes in WGSL
            const layout = gpu.device.createPipelineLayout(descriptor);
            layout.ntGroupCount = groupCount; // pipelines bind only these groups (see replay)
            return put(layout);
        },
        gpuCreateShaderModule(pointer, length, labelPointer, labelLength) {
            const code = env.string(pointer, length);
            const label = env.toNumber(labelLength) ? env.string(labelPointer, labelLength) : undefined;
            const module = gpu.device.createShaderModule({ code, label });
            // Override constants it declares (WebGPU rejects constants a stage does not have).
            module.overrideIds = new Set([...code.matchAll(/@id\((\d+)\)\s*override/g)].map((m) => m[1]));
            module.getCompilationInfo?.().then((info) => {
                for (const message of info.messages) {
                    if (message.type === 'error') {
                        ++gpu.errors;
                        env.options.onOutput?.(2, `[WebGPU] shader ${label ?? ''}: ${message.lineNum}:${message.linePos} ${message.message}`);
                    }
                }
            });
            return put(module);
        },
        gpuCreateRenderPipeline(pointer, count) {
            const r = new Reader(pointer, count);
            const layout = get(r.u());
            const vertexModule = get(r.u());
            const vertexEntry = r.string();
            const fragmentHandle = r.u();
            const fragmentEntry = r.string();
            const bufferCount = r.u();
            const buffers = [];
            for (let b = 0; b < bufferCount; ++b) {
                const arrayStride = r.u();
                const stepMode = r.u() === 1 ? 'instance' : 'vertex';
                const attributeCount = r.u();
                const attributes = [];
                for (let a = 0; a < attributeCount; ++a) attributes.push({ shaderLocation: r.u(), format: VERTEX_FORMATS[r.u()], offset: r.u() });
                buffers.push({ arrayStride, stepMode, attributes });
            }
            const topology = TOPOLOGY[r.u()];
            const cullMode = ['none', 'front', 'back'][r.u()];
            const frontFace = r.u() === 0 ? 'ccw' : 'cw';
            const targetCount = r.u();
            const targets = [];
            for (let t = 0; t < targetCount; ++t) {
                const format = FORMATS[r.u()];
                const enable = r.u() === 1;
                const blend = { color: { srcFactor: BLEND_FACTORS[r.u()], dstFactor: BLEND_FACTORS[r.u()], operation: BLEND_OPS[r.u()] },
                    alpha: { srcFactor: BLEND_FACTORS[r.u()], dstFactor: BLEND_FACTORS[r.u()], operation: BLEND_OPS[r.u()] } };
                const writeMask = r.u();
                targets.push(enable ? { format, blend, writeMask } : { format, writeMask });
            }
            const depthFormat = FORMATS[r.u()];
            const depthTest = r.u() === 1;
            const depthWrite = r.u() === 1;
            const depthCompare = COMPARE[r.u()];
            const depthBias = r.f();
            const depthBiasSlopeScale = r.f();
            const depthBiasClamp = r.f();
            const unclippedDepth = r.u() === 1;
            const sampleCount = r.u();
            const alphaToCoverageEnabled = r.u() === 1;
            const constants = readConstants(r);
            const label = r.string() || undefined;
            const descriptor = {
                label, layout,
                vertex: { module: vertexModule, entryPoint: vertexEntry, buffers, constants: stageConstants(vertexModule, constants) },
                primitive: { topology, cullMode, frontFace },
                multisample: { count: sampleCount, alphaToCoverageEnabled },
            };
            if (unclippedDepth && gpu.features.has('depth-clip-control')) descriptor.primitive.unclippedDepth = true;
            if (fragmentHandle) {
                const fragmentModule = get(fragmentHandle);
                descriptor.fragment = { module: fragmentModule, entryPoint: fragmentEntry, targets, constants: stageConstants(fragmentModule, constants) };
            }
            if (depthFormat) {
                descriptor.depthStencil = { format: depthFormat, depthWriteEnabled: depthWrite, depthCompare: depthTest ? depthCompare : 'always',
                    depthBias: Math.round(depthBias), depthBiasSlopeScale, depthBiasClamp };
            }
            return put({ pipeline: gpu.device.createRenderPipeline(descriptor), groupCount: layout.ntGroupCount ?? 4 });
        },
        gpuCreateComputePipeline(pointer, count) {
            const r = new Reader(pointer, count);
            const layout = get(r.u());
            const module = get(r.u());
            const entryPoint = r.string();
            const constants = readConstants(r);
            const label = r.string() || undefined;
            const pipeline = gpu.device.createComputePipeline({ label, layout,
                compute: { module, entryPoint, constants: stageConstants(module, constants) } });
            return put({ pipeline, groupCount: layout.ntGroupCount ?? 4 });
        },
        gpuCreateQuerySet(type, count) {
            const querySet = gpu.device.createQuerySet({ type: type === 0 ? 'timestamp' : 'occlusion', count });
            return put({ querySet, count, type });
        },
        // Copies ready results (u64 each) to `out`; 1 when every requested query has one.
        gpuQueryResults(handle, first, count, out) {
            const set = get(handle);
            if (!set.results) return 0;
            const target = new BigUint64Array(env.memory.buffer, env.toNumber(out), count);
            for (let i = 0; i < count; ++i) {
                const value = set.results.get(first + i);
                if (value === undefined) return 0;
                target[i] = value;
            }
            return 1;
        },

        // Replays command lists (word streams, back to back) and submits them; `value` becomes
        // the completed value once the GPU has finished.
        gpuSubmit(pointer, count, value) {
            if (!gpu.device) return;
            const encoder = gpu.device.createCommandEncoder();
            const touchedQueries = new Set();
            replay(encoder, new Reader(pointer, count), touchedQueries);
            gpu.device.queue.submit([encoder.finish()]);
            for (const set of touchedQueries) startQueryMaps(set);
            gpu.device.queue.onSubmittedWorkDone().then(() => (gpu.completed = Math.max(gpu.completed, value)));
        },
    };
});
