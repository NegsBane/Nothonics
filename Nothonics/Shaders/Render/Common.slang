// Shared definitions of the renderer's shaders. Structs match Render/GpuTypes.h.
#pragma once

static const float kPi = 3.14159265358979;
static const uint kMaxCascades = 4;
static const uint kShadowVolumePlanes = 10; // ShadowVolume.h
static const uint kClusterX = 16;
static const uint kClusterY = 9;
static const uint kClusterZ = 24;
static const uint kMaxItemsPerCluster = 128;
static const uint kNoTexture = 0xFFFFFFFF;

static const uint kFrameShadows = 1;
static const uint kFrameIbl = 2;
static const uint kFrameAo = 4;
static const uint kFrameFog = 8;
static const uint kFrameRayTracedShadows = 16;
static const uint kFrameGi = 32;
static const uint kFrameDecals = 64;
static const uint kFrameSsr = 128;
static const uint kFrameProbe = 256;
static const uint kFrameTemporal = 512;
static const uint kFrameAnime = 1024;    // drawn styles
static const uint kFramePixelArt = 2048; // of those, the one in squares

struct FrameConstants {
    float4x4 view;
    float4x4 projection;
    float4x4 viewProjection;
    float4x4 inverseViewProjection;
    float4x4 unjitteredViewProjection;
    float4x4 previousViewProjection;
    float4x4 inverseProjection;
    float4x4 cascades[kMaxCascades];
    float4 cameraPosition;
    float4 viewport;
    float4 jitter;
    float4 cluster;
    float4 sunDirection;
    float4 sunColor;
    float4 ambient;
    float4 fog;
    float4 fogColor;
    float4 exposure;
    float4 shadow;
    float4 cascadeSplits;
    float4 gi;
    float4 giOrigin;
    float4 probeBoxMin;
    float4 probeBoxMax;
    float4 probePosition;
    float4 lod;
    uint lightCount;
    uint decalCount;
    uint instanceCount;
    uint flags;
    uint frameIndex;
    uint shadowMapSize;
    uint envMipCount;
    uint giProbeCounts;
    uint layerMask;
    uint giWrap;
    float clearing; // m: plants this near to the camera dissolve. 0: none
    float aisle;    // m: and along the middle of the picture so far
    float4 anime[5]; // the art style Anime: Anime.slang and Ink.slang; the last one: AnimeSky.slang, Water.slang and heightFog
    float4 focus;    // whom the camera follows, and how far around the way to them things give way (Mesh.slang). 0: none do
};

static const uint kLightDirectional = 0;
static const uint kLightPoint = 1;
static const uint kLightSpot = 2;
static const uint kLightSphereArea = 3;
static const uint kLightRectArea = 4;

struct GpuLight {
    float3 position;
    float range;
    float3 direction;
    uint type;
    float3 color;
    float spotScale;
    float spotOffset;
    int shadow;
    float radius;
    float height;
};

static const uint kInstanceCastShadow = 1;
static const uint kInstanceVisibleLastFrame = 2;
static const uint kInstanceTransparent = 4;
static const uint kInstanceBaked = 8;
static const uint kInstanceTwoSided = 16;
static const uint kInstanceGroupShift = 8;
static const uint kDrawGroups = 256;
static const uint kInstanceLayerShift = 16;

static const uint kFigure = 1; // GpuInstance::figure: of people and creatures
static const uint kYields = 2; // and what is seen through where it is before the one whom the camera follows

struct GpuInstance {
    float4 world[3];
    float4 previousWorld[3];
    uint mesh;
    uint material;
    uint flags;
    uint figure; // bits: kFigure, kYields; 8 to 15: how far it can be seen through, 16 to 23: how much it is a spirit
    float4 sphere;
    // Baked light (kInstanceBaked): from a lightmap if baked[2].w is negative (scale and offset of the coordinates; texture,
    // range), or as spherical harmonics: red, green and blue, each to multiply with (normal, 1).
    float4 baked[3];
};

static const uint kMaterialAlphaTest = 1;
static const uint kMaterialTransparent = 2;
static const uint kMaterialUnlit = 4;
static const uint kMaterialDoubleSided = 8;
static const uint kMaterialLeaf = 16;
static const uint kMaterialPlant = 256;
static const uint kMaterialGround = 512;
static const uint kMaterialWater = 1024; // drawn by WaterSheet.slang
// What a drawn style takes the material for (Drawn in Scene.h): flags >> 5 & 7. 0: shapes
static const uint kDrawnPlain = 1;
static const uint kDrawnSkin = 2;
static const uint kDrawnEye = 3;
static const uint kDrawnHair = 4;
// The numbers of materials in the normals' last channel (Ink.slang) below this are of people and creatures
static const uint kFigureNumbers = 120;
static const uint kTenderNumber = 253; // of skin that is shaded softly: no lines on it, only around it
static const uint kGhostNumber = 254; // of somebody one can see through, who is made of dots: each would have a line around it

struct GpuMaterial {
    float4 baseColor;
    float3 emissive;
    float alphaCutoff;
    float metallic;
    float roughness;
    float normalScale;
    float occlusionStrength;
    uint baseColorTexture;
    uint normalTexture;
    uint metalRoughTexture;
    uint emissiveTexture;
    uint flags;
    float uvScale;
    uint customTexture0; // for material shaders
    uint customTexture1;
    float4 custom0;
    float4 custom1;
    float displacement; // how far the vertex function moves the surface at most
    uint tuftTexture;   // hair in drawn styles
    uint customTexture2;
    uint customTexture3;
    float4 custom2;
    float4 custom3;
};

struct GpuDecal {
    float4 worldToDecal[3];
    float4 color;
    uint texture;
    float roughness;
    float normalFade;
    uint padding;
};

struct Vertex {
    float3 position;
    float u;
    float3 normal;
    float v;
    uint tangent;      // see vertexTangent
    uint tint;         // see vertexTangent and vertexColor
    float2 lightmapUv; // the second set of texture coordinates
};

struct GpuMesh {
    uint firstIndex;
    uint indexCount;
    uint vertexOffset;
    uint meshletOffset;
    float4 sphere;
    uint meshletCount;
    uint vertexCount;
    uint nextLod;
    float lodError;
};

struct Meshlet {
    uint vertexOffset;
    uint triangleOffset;
    uint vertexCount;
    uint triangleCount;
    float4 sphere;
    float4 cone;
};

struct DrawCommand {
    uint indexCount;
    uint instanceCount;
    uint firstIndex;
    int vertexOffset;
    uint firstInstance;
};

// --- Transforms ----------------------------------------------------------------------------------

float3 transformPoint(float4 rows[3], float3 p) {
    return float3(dot(rows[0].xyz, p) + rows[0].w, dot(rows[1].xyz, p) + rows[1].w, dot(rows[2].xyz, p) + rows[2].w);
}
float3 transformVector(float4 rows[3], float3 v) {
    return float3(dot(rows[0].xyz, v), dot(rows[1].xyz, v), dot(rows[2].xyz, v));
}
// Whether the matrix mirrors (an odd number of negative scales): triangles then wind the other way.
bool isMirrored(float4 rows[3]) { return dot(rows[0].xyz, cross(rows[1].xyz, rows[2].xyz)) < 0.0; }
// Normals under non-uniform scale: the inverse-transpose of the 3x3 part, up to scale. Its rows are the
// cross products of the matrix's rows (over the determinant, of which only the sign matters).
float3 transformNormal(float4 rows[3], float3 n) {
    const float3 r0 = rows[0].xyz, r1 = rows[1].xyz, r2 = rows[2].xyz;
    const float3 normal = float3(dot(cross(r1, r2), n), dot(cross(r2, r0), n), dot(cross(r0, r1), n));
    return normalize(isMirrored(rows) ? -normal : normal);
}
// Tangents: w is the bitangent's sign, which mirroring flips; its size tells fragments about the
// mirroring (2 instead of 1).
float4 transformTangent(float4 rows[3], float4 t) {
    const float side = t.w < 0.0 ? -1.0 : 1.0;
    return float4(normalize(transformVector(rows, t.xyz)), isMirrored(rows) ? -2.0 * side : side);
}

// Reversed-Z depth -> view distance for a perspective projection.
float linearDepth(float depth, float4x4 inverseProjection) {
    const float4 p = mul(inverseProjection, float4(0, 0, depth, 1));
    return -p.z / p.w;
}

// World position of a pixel from its depth (uv in [0,1], top-left origin).
float3 reconstructPosition(float2 uv, float depth, float4x4 inverseViewProjection) {
    const float4 clip = float4(uv.x * 2.0 - 1.0, 1.0 - uv.y * 2.0, depth, 1.0);
    const float4 world = mul(inverseViewProjection, clip);
    return world.xyz / world.w;
}

// --- Packing -------------------------------------------------------------------------------------

float2 octWrap(float2 v) { return (1.0 - abs(v.yx)) * select(v >= 0.0, 1.0, -1.0); }

float2 encodeOctahedral(float3 n) {
    n /= abs(n.x) + abs(n.y) + abs(n.z);
    float2 e = n.z >= 0.0 ? n.xy : octWrap(n.xy);
    return e * 0.5 + 0.5;
}

float3 decodeOctahedral(float2 e) {
    e = e * 2.0 - 1.0;
    float3 n = float3(e.x, e.y, 1.0 - abs(e.x) - abs(e.y));
    const float t = saturate(-n.z);
    n.xy += select(n.xy >= 0.0, -t, t);
    return normalize(n);
}

// The tangent of a vertex: two 16-bit octahedral coordinates.
float4 vertexTangent(Vertex v) {
    return float4(decodeOctahedral(float2(float(v.tangent & 0xFFFF), float(v.tangent >> 16)) / 65535.0), (v.tint >> 31) != 0 ? -1.0 : 1.0);
}
// 0: white, so that meshes without colors keep those of their materials.
float3 vertexColor(Vertex v) {
    const float3 root = 1.0 - float3(float(v.tint & 0x3FF), float((v.tint >> 10) & 0x3FF), float((v.tint >> 20) & 0x3FF)) / 1023.0;
    return root * root;
}
// A vertex of something long and thin (markRods in Mesh.cpp).
bool isRod(Vertex v) { return (v.tint >> 30 & 1) != 0; }
float3 rodDirection(Vertex v) {
    const uint e = uint(v.lightmapUv.x);
    return decodeOctahedral(float2(float(e & 0x3FF), float(e >> 10 & 0x3FF)) / 1023.0);
}
// A square larger than this leaves the rod out.
float rodEnd(Vertex v) { return 0.01 * exp2(0.5 * float(uint(v.lightmapUv.x) >> 20)); }
uint packTangent(float3 t) {
    const uint2 e = uint2(saturate(encodeOctahedral(t)) * 65535.0 + 0.5);
    return e.x | (e.y << 16);
}

float luminance(float3 c) { return dot(c, float3(0.2126, 0.7152, 0.0722)); }

float3 srgbToLinear(float3 c) { return select(c <= 0.04045, c / 12.92, pow((c + 0.055) / 1.055, 2.4)); }
float3 linearToSrgb(float3 c) { return select(c <= 0.0031308, c * 12.92, 1.055 * pow(c, 1.0 / 2.4) - 0.055); }

// --- Random ----------------------------------------------------------------------------------------

uint hash(uint x) {
    x ^= x >> 16;
    x *= 0x7feb352d;
    x ^= x >> 15;
    x *= 0x846ca68b;
    x ^= x >> 16;
    return x;
}
float random01(uint seed) { return float(hash(seed) & 0xFFFFFF) / 16777216.0; }

// Interleaved gradient noise (per pixel, varies per frame).
float interleavedGradientNoise(float2 pixel, uint frame) {
    pixel += float(frame % 64) * 5.588238;
    return frac(52.9829189 * frac(dot(pixel, float2(0.06711056, 0.00583715))));
}

float2 hammersley(uint i, uint count) {
    uint bits = reversebits(i);
    return float2(float(i) / float(count), float(bits) * 2.3283064365386963e-10);
}

// --- Cross-fades between levels of detail
// A draw's first instance holds the instance, and above it what the draw shows of a cross-fade: bits 24 to 30 the share
// of the coarser level, bit 31 whether this is the coarser one. 0: no cross-fade.
static const uint kInstanceMask = 0xFFFFFF;
uint fadeCode(float share, bool coarser) { return (uint(clamp(share * 127.0, 1.0, 126.0)) | (coarser ? 128 : 0)) << 24; }
// Whether the pixel shows the other level. The two draws leave no pixel out and share none.
bool fadedOut(uint packed, float2 pixel, uint frame) {
    const uint code = packed >> 24;
    if (code == 0) return false;
    const bool coarser = interleavedGradientNoise(pixel, frame) < float(code & 127) / 127.0;
    return coarser != ((code & 128) != 0);
}

// --- Instance index (SPIR-V's SV_InstanceID excludes the draw's first instance; WGSL's includes it)
#if NT_SHADER_WGSL
#define NT_INSTANCE_INPUTS uint ntInstance : SV_InstanceID
#define NT_INSTANCE_INDEX (ntInstance)
#else
#define NT_INSTANCE_INPUTS uint ntInstance : SV_InstanceID, uint ntFirstInstance : SV_StartInstanceLocation
#define NT_INSTANCE_INDEX (ntInstance + ntFirstInstance)
#endif
