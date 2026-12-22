// Shaders for the RHI tests. Each entry point is compiled on its own, so only the globals it
// uses become bindings.

// --- Compute: output[i] = input[i] * scale + offset --------------------------------------------

struct ScalePush {
    float scale;
    float offset;
    uint count;
    uint bindlessInput;  // bindless variant
    uint bindlessOutput;
};
[[vk::push_constant]] ConstantBuffer<ScalePush> gScale;

[[vk::binding(0, 0)]] StructuredBuffer<float> gInput;
[[vk::binding(1, 0)]] RWStructuredBuffer<float> gOutput;

[shader("compute")]
[numthreads(64, 1, 1)]
void scaleMain(uint3 id : SV_DispatchThreadID) {
    if (id.x < gScale.count) {
        gOutput[id.x] = gInput[id.x] * gScale.scale + gScale.offset;
    }
}

#if NT_SHADER_SPIRV
// Bindless: buffers found by index in the device's heap (set 0, binding 3).
[[vk::binding(3, 0)]] RWByteAddressBuffer gBuffers[];

[shader("compute")]
[numthreads(64, 1, 1)]
void bindlessScaleMain(uint3 id : SV_DispatchThreadID) {
    if (id.x < gScale.count) {
        const float value = asfloat(gBuffers[NonUniformResourceIndex(gScale.bindlessInput)].Load(id.x * 4));
        gBuffers[NonUniformResourceIndex(gScale.bindlessOutput)].Store(id.x * 4, asuint(value * gScale.scale + gScale.offset));
    }
}
#endif

// --- Specialization constants -----------------------------------------------------------------

[vk::constant_id(7)] const uint kAnswer = 1;
[vk::constant_id(8)] const bool kDouble = false;
[vk::constant_id(9)] const float kScale = 1.0;

[shader("compute")]
[numthreads(1, 1, 1)]
void constantMain(uint3 id : SV_DispatchThreadID) {
    gOutput[0] = float(kDouble ? kAnswer * 2 : kAnswer) * kScale;
}

// --- Graphics: colored triangles -------------------------------------------------------------------

struct VertexInput {
    [[vk::location(0)]] float3 position : POSITION;
    [[vk::location(1)]] float4 color : COLOR;
};

struct VertexOutput {
    float4 position : SV_Position;
    float4 color : COLOR;
};

[shader("vertex")]
VertexOutput triangleVertex(VertexInput input) {
    VertexOutput output;
    output.position = float4(input.position, 1.0);
    output.color = input.color;
    return output;
}

[shader("fragment")]
float4 triangleFragment(VertexOutput input) : SV_Target {
    return input.color;
}

// --- Sampling: one sample per mip level --------------------------------------------------------------

[[vk::binding(0, 0)]] Texture2D gTexture;
[[vk::binding(1, 0)]] SamplerState gSampler;
[[vk::binding(2, 0)]] RWStructuredBuffer<float4> gSamples;

[shader("compute")]
[numthreads(16, 1, 1)]
void sampleMain(uint3 id : SV_DispatchThreadID) {
    gSamples[id.x] = gTexture.SampleLevel(gSampler, float2(0.5, 0.5), float(id.x));
}

#if NT_SHADER_SPIRV
// --- Mesh shader: one triangle -------------------------------------------------------------------

[shader("mesh")]
[outputtopology("triangle")]
[numthreads(1, 1, 1)]
void meshMain(out indices uint3 triangles[1], out vertices VertexOutput vertices[3]) {
    SetMeshOutputCounts(3, 1);
    vertices[0].position = float4(-1.0, -1.0, 0.5, 1.0);
    vertices[1].position = float4(3.0, -1.0, 0.5, 1.0);
    vertices[2].position = float4(-1.0, 3.0, 0.5, 1.0);
    vertices[0].color = float4(0.0, 1.0, 1.0, 1.0);
    vertices[1].color = float4(0.0, 1.0, 1.0, 1.0);
    vertices[2].color = float4(0.0, 1.0, 1.0, 1.0);
    triangles[0] = uint3(0, 1, 2);
}

// --- Ray tracing: an 8x8 grid of rays down -Z -----------------------------------------------------

[[vk::binding(0, 0)]] RaytracingAccelerationStructure gScene;
[[vk::binding(1, 0)]] RWStructuredBuffer<uint> gHits;

struct Payload {
    uint value;
};

RayDesc gridRay(uint2 cell) {
    RayDesc ray;
    ray.Origin = float3((float(cell.x) + 0.5) / 4.0 - 1.0, (float(cell.y) + 0.5) / 4.0 - 1.0, 1.0);
    ray.Direction = float3(0.0, 0.0, -1.0);
    ray.TMin = 0.0;
    ray.TMax = 10.0;
    return ray;
}

[shader("raygeneration")]
void rayGenMain() {
    const uint2 cell = DispatchRaysIndex().xy;
    Payload payload;
    payload.value = 0;
    TraceRay(gScene, RAY_FLAG_NONE, 0xFF, 0, 1, 0, gridRay(cell), payload);
    gHits[cell.y * 8 + cell.x] = payload.value;
}

[shader("miss")]
void missMain(inout Payload payload) {
    payload.value = 0;
}

[shader("closesthit")]
void closestHitMain(inout Payload payload, BuiltInTriangleIntersectionAttributes attributes) {
    payload.value = 100 + InstanceID();
}

// Ray queries from a compute shader.
[shader("compute")]
[numthreads(8, 8, 1)]
void rayQueryMain(uint3 id : SV_DispatchThreadID) {
    RayQuery<RAY_FLAG_FORCE_OPAQUE> query;
    query.TraceRayInline(gScene, RAY_FLAG_NONE, 0xFF, gridRay(id.xy));
    query.Proceed();
    gHits[id.y * 8 + id.x] = query.CommittedStatus() == COMMITTED_TRIANGLE_HIT ? 200 + query.CommittedInstanceID() : 0;
}

// --- Local read: doubles the color already in the attachment ----------------------------------------

[[vk::input_attachment_index(0)]] [[vk::binding(0, 0)]] SubpassInput<float4> gPrevious;

[shader("fragment")]
float4 localReadFragment(VertexOutput input) : SV_Target {
    return gPrevious.SubpassLoad() * 2.0;
}
#endif
