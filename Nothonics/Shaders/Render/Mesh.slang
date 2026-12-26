// Scene geometry: vertex pulling from the mesh pool, materials, and the depth, forward,
// G-buffer and shadow passes. Draws come from GPU culling: firstInstance is the instance index
// and the index buffer holds mesh-local indices.
//
// Material shaders (Render/Material.slang) compile this file with functions of their own in the marked places.
#include "Render/Lighting.slang"
#include "Render/Materials.slang"

struct DrawPush {
    uint shadowLayer; // shadow passes: which matrix of gShadowMatrices
    uint mode;        // 0 normal, 1 shadow maps (meshlets), 2 marks for outlines (without jitter)
    uint firstDraw;   // meshlets: where the pass's draws start
    uint padding1;
};
[[vk::push_constant]] ConstantBuffer<DrawPush> gPush;

struct VertexOut {
    float4 position : SV_Position;
    float3 world : WORLD;
    float3 normal : NORMAL;
    float4 tangent : TANGENT;
    float2 uv : UV;
    float4 current : CURRENT;   // unjittered clip position (motion vectors)
    float4 previous : PREVIOUS; // last frame's clip position
    uint material : MATERIAL; // the upper byte: the instance's cross-fade (Common.slang). Integers are flat (Slang adds it; an explicit qualifier breaks WGSL output)
    uint instance : INSTANCE;
    float2 lightmapUv : LIGHTMAP_UV;
    float3 color : VERTEX_COLOR;
};

struct MeshVertex {
    float3 position;
    float3 normal;
    float4 tangent;
    float2 uv;
    float3 previousPosition;
    uint material;
    uint instance;
    float2 lightmapUv;
    float3 color;
};

#if NT_MATERIAL_VERTEX
// Of the material shader: moves a vertex (world space). Also called with last frame's position and time.
void materialVertex(inout float3 position, inout float3 normal, inout float4 tangent, float2 uv, float time, GpuMaterial material);
#endif

// Applies the instance's transforms and the material's vertex function.
MeshVertex placeVertex(Vertex v, GpuInstance instance, uint drawInstance) {
    MeshVertex out;
    out.position = transformPoint(instance.world, v.position);
    out.previousPosition = transformPoint(instance.previousWorld, v.position);
    out.normal = transformNormal(instance.world, v.normal);
    out.tangent = transformTangent(instance.world, vertexTangent(v));
    out.uv = float2(v.u, v.v);
    out.instance = drawInstance & kInstanceMask;
    out.lightmapUv = v.lightmapUv * instance.baked[0].xy + instance.baked[0].zw; // means nothing without a lightmap
    out.material = instance.material | (drawInstance & ~kInstanceMask);
    out.color = vertexColor(v);
#if NT_MATERIAL_VERTEX
    const GpuMaterial m = gMaterials[instance.material];
    float3 previousNormal = out.normal;
    float4 previousTangent = out.tangent;
    materialVertex(out.previousPosition, previousNormal, previousTangent, out.uv, gFrame.cameraPosition.w - gFrame.exposure.w, m);
    materialVertex(out.position, out.normal, out.tangent, out.uv, gFrame.cameraPosition.w, m);
#endif
    return out;
}

MeshVertex fetchVertex(uint vertexIndex, uint drawInstance) {
    const GpuInstance instance = gInstances[drawInstance & kInstanceMask];
    const GpuMesh mesh = gMeshes[instance.mesh];
    const uint base = instance.vertexOverride != 0xFFFFFFFF ? instance.vertexOverride : mesh.vertexOffset;
    return placeVertex(gVertices[base + vertexIndex], instance, drawInstance);
}

[shader("vertex")]
VertexOut meshVertex(uint vertexIndex : SV_VertexID, NT_INSTANCE_INPUTS) {
    const MeshVertex v = fetchVertex(vertexIndex, NT_INSTANCE_INDEX);
    VertexOut out;
    out.current = mul(gFrame.unjitteredViewProjection, float4(v.position, 1.0));
    out.position = mul(gFrame.viewProjection, float4(v.position, 1.0));
    if (gPush.mode == 2) out.position = out.current;
    out.world = v.position;
    out.normal = v.normal;
    out.tangent = v.tangent;
    out.uv = v.uv;
    out.previous = mul(gFrame.previousViewProjection, float4(v.previousPosition, 1.0));
    out.material = v.material;
    out.instance = v.instance;
    out.lightmapUv = v.lightmapUv;
    out.color = v.color;
    return out;
}

// --- Materials -------------------------------------------------------------------------------------

GpuMaterial materialOf(VertexOut input) { return gMaterials[input.material & kInstanceMask]; }

// Whether a level of detail that is fading in or out leaves this pixel to the other one.
bool hidden(VertexOut input) {
    return fadedOut(input.material, input.position.xy, (gFrame.flags & kFrameTemporal) != 0 ? gFrame.frameIndex : 0);
}

#if NT_MATERIAL_SURFACE
// Of the material shader: changes what the material's parameters and textures gave.
struct MaterialInput {
    GpuMaterial material;
    float3 world;
    float3 view;    // towards the camera
    float2 uv;      // times the material's uvScale
    UvGradients gradients; // of uv, for sampleColor and sampleData
    float time;     // seconds
    bool frontFacing;
};
void materialPixel(inout Surface s, MaterialInput input);
#endif

// A pixel in a hole of the material's picture: between the leaves of a branch, the bars of a fence.
bool cutOut(GpuMaterial m, float alpha) { return (m.flags & kMaterialAlphaTest) != 0 && alpha < m.alphaCutoff; }

// For cutOut alone: the picture is only looked up where it can have holes. Shadows of walls and trunks need none.
float materialAlpha(GpuMaterial m, float2 uv) {
    float alpha = m.baseColor.a;
    const float2 scaled = uv * m.uvScale;
    const UvGradients g = uvGradients(scaled);
    if ((m.flags & kMaterialAlphaTest) != 0 && m.baseColorTexture != kNoTexture) alpha *= sampleColor(m.baseColorTexture, scaled, g).a;
    return alpha;
}

// Light that was computed before (LightBaker.h), over pi; a: whether there is some.
float4 bakedLight(VertexOut input, float3 normal) {
    const GpuInstance instance = gInstances[input.instance];
    if ((instance.flags & kInstanceBaked) == 0) return float4(0.0);
    if (instance.baked[2].w < 0.0) {
        const float4 t = sampleDataFull(uint(instance.baked[1].x), input.lightmapUv);
        const float3 root = t.rgb * t.a;
        return float4(root * root * instance.baked[1].y, 1.0);
    }
    const float4 n = float4(normal, 1.0);
    return float4(max(float3(dot(instance.baked[0], n), dot(instance.baked[1], n), dot(instance.baked[2], n)), 0.0), 1.0);
}

Surface materialSurface(VertexOut input, bool frontFacing) {
    const GpuMaterial m = materialOf(input);
    const float2 uv = input.uv * m.uvScale;
    const UvGradients g = uvGradients(uv);
    const float3 geometricNormal = normalize(input.normal);
    const float3 dndx = ddx(geometricNormal), dndy = ddy(geometricNormal);
    Surface s;
    s.position = input.world;
    s.view = normalize(gFrame.cameraPosition.xyz - input.world);
    float4 base = m.baseColor;
    if (m.baseColorTexture != kNoTexture) base *= sampleColor(m.baseColorTexture, uv, g);
    s.albedo = base.rgb * input.color;
    s.alpha = base.a;
    s.metallic = m.metallic;
    s.roughness = m.roughness;
    s.occlusion = 1.0;
#if !NT_MATERIAL_SURFACE
    // Most pixels of leaves are holes, and many leaves lie over each other: a hole needs nothing else of the material.
    // (A material shader may still close it.)
    if (cutOut(m, s.alpha)) {
        s.emissive = float3(0.0);
        s.normal = geometricNormal;
        s.baked = float4(0.0);
        return s;
    }
#endif
    if (m.metalRoughTexture != kNoTexture) {
        const float4 mr = sampleData(m.metalRoughTexture, uv, g);
        s.occlusion = lerp(1.0, mr.r, m.occlusionStrength);
        s.roughness *= mr.g;
        s.metallic *= mr.b;
    }
    s.emissive = m.emissive;
    if (m.emissiveTexture != kNoTexture) s.emissive *= sampleColor(m.emissiveTexture, uv, g).rgb;
    float3 n = normalize(input.normal);
    const bool mirrored = abs(input.tangent.w) > 1.5;
    if (frontFacing == mirrored && (m.flags & (kMaterialDoubleSided | kMaterialLeaf)) == kMaterialDoubleSided) n = -n;
    if (m.normalTexture != kNoTexture) {
        float3 t = normalize(input.tangent.xyz - n * dot(n, input.tangent.xyz));
        const float3 b = cross(n, t) * sign(input.tangent.w);
        float3 tn;
        tn.xy = sampleData(m.normalTexture, uv, g).xy * 2.0 - 1.0;
        tn.z = sqrt(saturate(1.0 - dot(tn.xy, tn.xy))); // BC5 stores only x and y
        tn.xy *= m.normalScale;
        n = normalize(tn.x * t + tn.y * b + tn.z * n);
    }
    s.normal = n;
    s.baked = bakedLight(input, n);
#if NT_MATERIAL_SURFACE
    MaterialInput custom;
    custom.material = m;
    custom.world = s.position;
    custom.view = s.view;
    custom.uv = uv;
    custom.gradients = g;
    custom.time = gFrame.cameraPosition.w;
    custom.frontFacing = frontFacing != mirrored;
    materialPixel(s, custom);
#endif
    // Specular anti-aliasing: widen roughness where the geometric normal varies quickly across pixels
    // (derivatives taken above, in uniform control flow).
    const float variance = 0.25 * (dot(dndx, dndx) + dot(dndy, dndy));
    s.roughness = sqrt(min(s.roughness * s.roughness * s.roughness * s.roughness + min(2.0 * variance, 0.18), 1.0));
    s.roughness = sqrt(s.roughness);
    return s;
}

float2 motionVector(VertexOut input) {
    const float2 current = input.current.xy / input.current.w;
    const float2 previous = input.previous.xy / input.previous.w;
    return (current - previous) * float2(0.5, -0.5); // in UV units, y down
}

// --- Passes ----------------------------------------------------------------------------------------

// Shadows: only alpha-tested materials need the fragment.
[shader("fragment")]
void depthFragment(VertexOut input) {
    const GpuMaterial m = materialOf(input);
#if NT_MATERIAL_SURFACE
    const float alpha = materialSurface(input, true).alpha;
#else
    const float alpha = materialAlpha(m, input.uv); // outside the branch: it takes derivatives
#endif
    if (cutOut(m, alpha)) discard;
}

// Marks for outlines: the number of the instance's outline style.
[shader("fragment")]
float4 markFragment(VertexOut input) : SV_Target {
    const GpuMaterial m = materialOf(input);
#if NT_MATERIAL_SURFACE
    const float alpha = materialSurface(input, true).alpha;
#else
    const float alpha = materialAlpha(m, input.uv);
#endif
    if (cutOut(m, alpha)) discard;
    return float4(float(gPush.shadowLayer) / 255.0, 0.0, 0.0, 1.0);
}

// Depth + normal prepass: the normals, roughness and metalness screen-space effects need before lighting.
[shader("fragment")]
float4 depthNormalFragment(VertexOut input, bool frontFacing : SV_IsFrontFace) : SV_Target {
    const Surface s = materialSurface(input, frontFacing);
    const GpuMaterial m = materialOf(input);
    if (hidden(input) || cutOut(m, s.alpha)) discard;
    return float4(encodeOctahedral(s.normal), s.roughness, s.metallic);
}

struct ForwardOut {
    float4 color : SV_Target0;  // HDR radiance
    float2 motion : SV_Target1; // UV motion since last frame
};

[shader("fragment")]
ForwardOut forwardFragment(VertexOut input, bool frontFacing : SV_IsFrontFace) {
    Surface s = materialSurface(input, frontFacing);
    const GpuMaterial m = materialOf(input);
    const bool gone = hidden(input) || cutOut(m, s.alpha);
    if (gone) discard;
    ForwardOut out;
    out.color = float4(0.0);
    out.motion = float2(0.0);
    // Where a discarded pixel is still worked out to the end (WGSL), it is at least not lit: holes of leaves in front
    // of what is seen are most of the pixels of a forest.
    if (gone) return out;
    const float viewDepth = -mul(gFrame.view, float4(input.world, 1.0)).z;
    float3 color = (m.flags & kMaterialUnlit) != 0 ? s.albedo + s.emissive : shadeSurface(s, input.position.xy, viewDepth);
    const float4 fog = heightFog(input.world);
    color = color * fog.a + fog.rgb;
    out.color = float4(color, (m.flags & kMaterialTransparent) != 0 ? s.alpha : 1.0);
    out.motion = motionVector(input);
    return out;
}

// G-buffer for the deferred path.
struct GBufferOut {
    float4 albedo : SV_Target0;   // rgb albedo, a occlusion          (RGBA8 sRGB)
    float2 normal : SV_Target1;   // octahedral normal                 (RG16 unorm)
    float4 material : SV_Target2; // roughness, metallic, unlit, baked (RGBA8)
    float4 emissive : SV_Target3; // emissive and baked radiance       (RGBA16F)
    float2 motion : SV_Target4;   // UV motion                         (RG16F)
};

// What baked light the surface reflects: the lighting pass no longer knows it, and leaves out other ambient light.
float3 bakedColor(Surface s) { return s.baked.rgb * diffuseColor(s) * s.occlusion; }

[shader("fragment")]
GBufferOut gbufferFragment(VertexOut input, bool frontFacing : SV_IsFrontFace) {
    Surface s = materialSurface(input, frontFacing);
    const GpuMaterial m = materialOf(input);
    if (hidden(input) || cutOut(m, s.alpha)) discard;
    GBufferOut out;
    out.albedo = float4(s.albedo, s.occlusion);
    out.normal = encodeOctahedral(s.normal);
    out.material = float4(s.roughness, s.metallic, (m.flags & kMaterialUnlit) != 0 ? 1.0 : 0.0, s.baked.a);
    out.emissive = float4(s.emissive + bakedColor(s), 0.0);
    out.motion = motionVector(input);
    return out;
}

// Shadow maps: positions through one of the shadow matrices.
[shader("vertex")]
VertexOut shadowVertex(uint vertexIndex : SV_VertexID, NT_INSTANCE_INPUTS) {
    const MeshVertex v = fetchVertex(vertexIndex, NT_INSTANCE_INDEX);
    VertexOut out;
    out.position = mul(gShadowMatrices[gPush.shadowLayer], float4(v.position, 1.0));
    out.world = v.position;
    out.normal = v.normal;
    out.tangent = v.tangent;
    out.uv = v.uv;
    out.current = out.position;
    out.previous = out.position;
    out.material = v.material;
    out.instance = v.instance;
    out.lightmapUv = v.lightmapUv;
    out.color = v.color;
    return out;
}

// G-buffer of the tiled deferred path (one render pass with the lighting): linear depth replaces
// the depth buffer read, emissive starts the HDR accumulation.
struct TiledGBufferOut {
    float4 albedo : SV_Target0;
    float2 normal : SV_Target1;
    float4 material : SV_Target2;
    float linearDepth : SV_Target3;
    float4 hdr : SV_Target4;
    float2 motion : SV_Target5;
};

[shader("fragment")]
TiledGBufferOut tiledGbufferFragment(VertexOut input, bool frontFacing : SV_IsFrontFace) {
    Surface s = materialSurface(input, frontFacing);
    const GpuMaterial m = materialOf(input);
    if (hidden(input) || cutOut(m, s.alpha)) discard;
    TiledGBufferOut out;
    out.albedo = float4(s.albedo, s.occlusion);
    out.normal = encodeOctahedral(s.normal);
    out.material = float4(s.roughness, s.metallic, (m.flags & kMaterialUnlit) != 0 ? 1.0 : 0.0, s.baked.a);
    out.linearDepth = -mul(gFrame.view, float4(input.world, 1.0)).z;
    out.hdr = float4(s.emissive + bakedColor(s), 1.0);
    out.motion = motionVector(input);
    return out;
}
