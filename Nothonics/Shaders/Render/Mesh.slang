// Scene geometry: vertex pulling from the mesh pool, materials, and the depth, forward,
// G-buffer and shadow passes. Draws come from GPU culling: firstInstance is the instance index
// and the index buffer holds mesh-local indices.
//
// Material shaders (Render/Material.slang) compile this file with functions of their own in the marked places.
#include "Render/Lighting.slang"
#include "Render/Materials.slang"
#include "Render/AnimeTexture.slang"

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

// What the art style takes the material for (kDrawnPlain …); 0 in a style that makes no difference.
uint drawnAs(GpuMaterial m) { return (gFrame.flags & kFrameAnime) != 0 ? m.flags >> 5 & 7 : 0; }

// The shape of locks that are cut out of cards. A little blurred: what is narrower than a pixel or two runs together
float lockAlpha(GpuMaterial m, float2 uv, UvGradients g) {
    UvGradients soft;
    soft.dx = g.dx * 2.5, soft.dy = g.dy * 2.5;
    return sampleData(m.tuftTexture, uv, soft).a;
}

// Whether the art style draws the material as tufts of hair (combed).
bool tufted(GpuMaterial m) {
    const uint drawn = drawnAs(m);
    return (gFrame.flags & kFrameAnime) != 0 && m.tuftTexture != kNoTexture && gFrame.anime[3].w > 0.0 && m.baseColorTexture != kNoTexture && (drawn == 0 || drawn == kDrawnHair);
}

// Whether the art style draws the material as leaves of a crown (crowned).
bool leafy(GpuMaterial m) { return (gFrame.flags & kFrameAnime) != 0 && (m.flags & kMaterialPlant) != 0; }

// How many meters the material's picture is large on the surface. Takes derivatives.
float pictureSize(float3 world, UvGradients g) {
    return (length(ddx(world)) + length(ddy(world))) / max(length(g.dx) + length(g.dy), 1e-7);
}

// For cutOut alone: the picture is only looked up where it can have holes. Shadows of walls and trunks need none.
float materialAlpha(GpuMaterial m, float2 uv, float3 world) {
    float alpha = m.baseColor.a;
    const float2 scaled = uv * m.uvScale;
    const UvGradients g = uvGradients(scaled);
    const float size = pictureSize(world, g);
    if ((m.flags & kMaterialAlphaTest) != 0 && m.baseColorTexture != kNoTexture) {
        if (tufted(m) && drawnAs(m) == kDrawnHair) {
            alpha *= lockAlpha(m, scaled, g);
        } else {
            float holes = sampleColor(m.baseColorTexture, scaled, g).a;
            if (leafy(m)) holes = fullLeaves(m.baseColorTexture, scaled, g, size, holes);
            alpha *= holes;
        }
    }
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
    const uint drawn = drawnAs(m);
    const float2 uv = input.uv * m.uvScale;
    const UvGradients g = uvGradients(uv);
    const float3 geometricNormal = normalize(input.normal);
    const float size = pictureSize(input.world, g);
    const float3 dndx = ddx(geometricNormal), dndy = ddy(geometricNormal);
    Surface s;
    s.skin = drawnAs(materialOf(input)) == kDrawnSkin;
    s.position = input.world;
    s.view = normalize(gFrame.cameraPosition.xyz - input.world);
    float4 base = m.baseColor;
    if (m.baseColorTexture != kNoTexture) {
        float4 texel = sampleColor(m.baseColorTexture, uv, g);
        if (drawn == kDrawnSkin) texel.rgb = drawnSkin(m.baseColorTexture, m.tuftTexture, uv, g, texel.rgb);
        else if (drawn == kDrawnPlain) texel.rgb = plainColor(m.baseColorTexture, uv, texel.rgb);
        else if (drawn == kDrawnEye) texel.rgb = float3(1.0);
        else if (tufted(m)) texel.a = (m.flags & kMaterialAlphaTest) != 0 && drawn == kDrawnHair ? lockAlpha(m, uv, g) : texel.a;
        else if (leafy(m)) texel.a = fullLeaves(m.baseColorTexture, uv, g, size, texel.a);
        else if ((gFrame.flags & kFrameAnime) != 0 && (m.flags & kMaterialAlphaTest) == 0) {
            if ((m.flags & kMaterialGround) != 0) texel.rgb = paintedGround(m.baseColorTexture, uv, g, input.world.xz, texel.rgb);
            else if (m.uvScale < 0.9) texel.rgb = paintedWall(m.baseColorTexture, uv, g, smoothstep(0.86, 0.94, geometricNormal.y), texel.rgb); // more than a meter of it: masonry
            else texel.rgb = paintedColor(m.baseColorTexture, uv, g, texel.rgb);
        }
        base *= texel;
    }
    s.albedo = base.rgb * input.color;
    if (drawn == kDrawnEye) s.albedo = drawnEye(base.rgb, uv, g, input.color.r);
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
        float4 mr = sampleData(m.metalRoughTexture, uv, g);
        if ((gFrame.flags & kFrameAnime) != 0 && m.uvScale < 0.9) mr.r = sampleData(m.metalRoughTexture, uv, paintedBumps(g)).r; // masonry: whole joints are dark, not grains of stone
        s.occlusion = lerp(1.0, mr.r, m.occlusionStrength);
        if ((gFrame.flags & kFrameAnime) != 0 && (m.flags & (kMaterialGround | kMaterialPlant)) != 0) s.occlusion = 1.0; // the shade between blades: dots
        if ((gFrame.flags & kFrameAnime) != 0 && m.uvScale < 0.9) s.occlusion = lerp(s.occlusion, 1.0, smoothstep(0.86, 0.94, geometricNormal.y)); // no dark lines between paving stones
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
        UvGradients bumps = g;
        const bool simple = drawn == kDrawnSkin && m.customTexture0 != kNoTexture; // the normals of a simpler face
        const bool broad = (gFrame.flags & kFrameAnime) != 0 && !leafy(m);
        if (broad && !simple) bumps = paintedBumps(g);
        tn.xy = sampleData(simple ? m.customTexture0 : m.normalTexture, uv, bumps).xy * 2.0 - 1.0;
        tn.z = sqrt(saturate(1.0 - dot(tn.xy, tn.xy))); // BC5 stores only x and y
        tn.xy *= simple ? 1.0 : m.normalScale * (broad ? animeBumps() : 1.0);
        if (drawn != 0 && !simple) tn = float3(0.0, 0.0, 1.0); // shapes alone make these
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

// Hair in the art style Anime: its color, and a normal that lets the light end in points. For passes that light the surface
// or store it for that; lines and other effects have the smooth normal of the prepass.
void combed(inout Surface s, VertexOut input) {
    const GpuMaterial m = materialOf(input);
    const float2 uv = input.uv * m.uvScale;
    const UvGradients g = uvGradients(uv);
    const uint drawn = drawnAs(m);
    const float3 L = gFrame.sunDirection.xyz;
    if (drawn == kDrawnPlain) {
        if (m.tuftTexture != kNoTexture) {
            const float2 fold = sampleData(m.tuftTexture, uv, g).rg;
            s.albedo *= 1.0 - 0.30 * (1.0 - smoothstep(0.36, 0.40, fold.r)) + 0.16 * smoothstep(0.60, 0.64, fold.r);
            s.normal = normalize(s.normal + L * (fold.g * 2.0 - 1.0) * 0.35);
        } else if (s.metallic > 0.5) {
            // What it mirrors, the rim of the sky and something bright above it, are two hard streaks
            const float up = reflect(-s.view, s.normal).y;
            s.albedo *= 1.0 + 1.1 * (toneEdge(up, 0.02, 0.015) - toneEdge(up, 0.22, 0.015)) + 0.7 * (toneEdge(up, 0.34, 0.015) - toneEdge(up, 0.40, 0.015));
        }
        return;
    }
    if (!tufted(m)) return;
    const float3 tint = m.baseColor.rgb * input.color;
    const Tufts t = paintedHair(m.baseColorTexture, m.tuftTexture, uv, g, s.albedo / max(tint, 1e-4), drawn == kDrawnHair);
    // (Each card of a head of hair has a shade of its own: most of it goes, or the hair looks like tiles)
    s.albedo = min(t.color * (drawn == kDrawnHair ? m.baseColor.rgb * lerp(float3(0.88), input.color, 0.4) : tint), 0.92); // a white coat stays below what would glow
    if (drawn == kDrawnHair) {
        // A band of light around the head, whose edge the locks fray
        const float band = dot(s.normal, normalize(s.view + float3(0.0, 0.9, 0.0) + L * 0.4)) + t.chance * 0.05;
        s.albedo *= 1.0 + 0.35 * (toneEdge(band, 0.86, 0.03) - toneEdge(band, 0.96, 0.03));
    }
    s.normal = normalize(s.normal + gFrame.sunDirection.xyz * t.chance * (drawn == kDrawnHair ? 0.08 : 0.28) * animeTufts());
    // No band between light and shadow on bare skin: what would be in it goes to one of the two
    if (t.bare > 0.0) s.normal = normalize(s.normal + gFrame.sunDirection.xyz * (dot(s.normal, gFrame.sunDirection.xyz) > t.bare ? 0.46 - t.bare : -0.24));
}

// Leaves in the art style Anime: the color of the crown, and a normal that lets light and shadow end in leaves.
void crowned(inout Surface s, VertexOut input) {
    const GpuMaterial m = materialOf(input);
    const float2 uv = input.uv * m.uvScale;
    const UvGradients g = uvGradients(uv);
    if (!leafy(m) || m.baseColorTexture == kNoTexture) return;
    const float3 tint = m.baseColor.rgb * input.color;
    const Leaves l = paintedLeaves(m.baseColorTexture, uv, g, s.albedo / max(tint, 1e-4));
    s.albedo = l.color * tint;
    // Clumps: each looks a little to a side of its own. Those of a bush are smaller than those of a tree
    const float3 p = input.world * clamp(4.0 / max(gInstances[input.instance].sphere.w, 0.1), 0.65, 6.0);
    const float3 clump = float3(drawnChance(p.xy + p.z * 0.7), drawnChance(p.yz + 17.0 + p.x * 0.7), drawnChance(p.zx + 43.0 + p.y * 0.7)) - 0.5;
    s.normal = normalize(s.normal + clump * 1.9 + gFrame.sunDirection.xyz * l.chance * 0.3);
    // A crown does not throw shadows on itself, leaf by leaf: what stands in the light is asked for above it
    s.position += gFrame.sunDirection.xyz * 1.2;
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
    const float alpha = materialAlpha(m, input.uv, input.world); // outside the branch: it takes derivatives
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
    const float alpha = materialAlpha(m, input.uv, input.world);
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
    // Without reflections nobody asks for the metal: lines need to know where another material begins
    // (255 stands for leaves, which have lines only around the whole crown: Ink.slang; one ground ends at another without any,
    // 0; all of somebody's skin is one, and all of the hair)
    const uint drawn = drawnAs(m);
    const uint number = leafy(m) ? 255 : (m.flags & kMaterialGround) != 0 ? 0 : drawn == kDrawnSkin || drawn == kDrawnHair ? drawn : hash(input.material & kInstanceMask) % 250 + 5;
    const float last = (gFrame.flags & kFrameAnime) != 0 ? float(number) / 255.0 : s.metallic;
    return float4(encodeOctahedral(s.normal), s.roughness, last);
}

struct ForwardOut {
    float4 color : SV_Target0;  // HDR radiance
    float2 motion : SV_Target1; // UV motion since last frame
};

[shader("fragment")]
ForwardOut forwardFragment(VertexOut input, bool frontFacing : SV_IsFrontFace) {
    Surface s = materialSurface(input, frontFacing);
    combed(s, input);
    crowned(s, input);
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
    combed(s, input);
    crowned(s, input);
    const GpuMaterial m = materialOf(input);
    if (hidden(input) || cutOut(m, s.alpha)) discard;
    GBufferOut out;
    out.albedo = float4(s.albedo, s.occlusion);
    out.normal = encodeOctahedral(s.normal);
    out.material = float4(s.roughness, s.metallic, (m.flags & kMaterialUnlit) != 0 ? 1.0 : s.skin ? 0.25 : 0.0, s.baked.a);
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
    combed(s, input);
    crowned(s, input);
    const GpuMaterial m = materialOf(input);
    if (hidden(input) || cutOut(m, s.alpha)) discard;
    TiledGBufferOut out;
    out.albedo = float4(s.albedo, s.occlusion);
    out.normal = encodeOctahedral(s.normal);
    out.material = float4(s.roughness, s.metallic, (m.flags & kMaterialUnlit) != 0 ? 1.0 : s.skin ? 0.25 : 0.0, s.baked.a);
    out.linearDepth = -mul(gFrame.view, float4(input.world, 1.0)).z;
    out.hdr = float4(s.emissive + bakedColor(s), 1.0);
    out.motion = motionVector(input);
    return out;
}
