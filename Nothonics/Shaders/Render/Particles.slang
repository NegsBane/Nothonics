// GPU particles, round ones or streaks. Each emitter owns a ring of particle slots: every frame the CPU says which slots
// respawn (the ring cursor and count), and simulateParticles spawns those and integrates the rest
// on the GPU. Particles draw as camera-facing billboards, soft against the scene depth.
#include "Render/Lighting.slang"

struct Particle {
    float3 position;
    float age;
    float3 velocity;
    float lifetime; // dead when age >= lifetime
};

struct Emitter {
    float4 position;   // xyz, spawn sphere radius
    float4 direction;  // unit xyz, cos of the cone half-angle
    float4 speed;      // min, max, drag, softness (m)
    float4 life;       // min lifetime, max lifetime, start size, end size
    float4 colorStart; // linear rgb (times intensity), alpha
    float4 colorEnd;
    float4 gravity;    // xyz, collision plane height (w; very low: none)
    float4 shift;      // the origin has moved by this since the last frame; w: fades out this near to the eye (m), 0: never
    uint offset;       // first slot in the particle buffer
    uint capacity;
    uint spawnStart;   // ring slots [spawnStart, spawnStart + spawnCount) respawn this frame
    uint spawnCount;
    float deltaTime;
    uint seed;
    uint lit;          // 1: lit by the sky and sun (smoke); 0: emissive (sparks, fire)
    float stretch;     // seconds of its flight that a particle is drawn out along; 0: round
};

struct ParticlePush {
    uint emitter;
    uint padding0;
    uint padding1;
    uint padding2;
};
[[vk::push_constant]] ConstantBuffer<ParticlePush> gParticlePush;

// Simulation (compute).
[[vk::binding(0, 2)]] RWStructuredBuffer<Particle> gParticlesRW;
[[vk::binding(1, 2)]] StructuredBuffer<Emitter> gEmittersSim;
// Drawing.
[[vk::binding(2, 2)]] StructuredBuffer<Particle> gParticles;
[[vk::binding(3, 2)]] StructuredBuffer<Emitter> gEmitters;
[[vk::binding(4, 2)]] Texture2D<float> gSceneDepth;

float3 randomInCone(float3 axis, float cosAngle, uint seed) {
    const float z = lerp(cosAngle, 1.0, random01(seed));
    const float phi = random01(seed * 7u + 3u) * 2.0 * kPi;
    const float r = sqrt(max(1.0 - z * z, 0.0));
    const float3 up = abs(axis.y) < 0.99 ? float3(0, 1, 0) : float3(1, 0, 0);
    const float3 t = normalize(cross(up, axis));
    const float3 b = cross(axis, t);
    return t * (cos(phi) * r) + b * (sin(phi) * r) + axis * z;
}

[shader("compute")]
[numthreads(64, 1, 1)]
void simulateParticles(uint3 id : SV_DispatchThreadID) {
    const Emitter e = gEmittersSim[gParticlePush.emitter];
    if (id.x >= e.capacity) return;
    const uint index = e.offset + id.x;
    Particle p = gParticlesRW[index];
    const uint ring = (id.x + e.capacity - e.spawnStart % e.capacity) % e.capacity;
    const float dt = e.deltaTime;
    if (ring < e.spawnCount) {
        const uint seed = hash(e.seed * 9781u + id.x * 6271u);
        const float3 offset = (float3(random01(seed + 1u), random01(seed + 2u), random01(seed + 3u)) * 2.0 - 1.0) * e.position.w;
        p.position = e.position.xyz + offset;
        p.velocity = randomInCone(e.direction.xyz, e.direction.w, seed + 4u) * lerp(e.speed.x, e.speed.y, random01(seed + 5u));
        p.lifetime = lerp(e.life.x, e.life.y, random01(seed + 6u));
        // Spread this frame's spawns over the frame.
        p.age = dt * float(ring) / float(max(e.spawnCount, 1u));
        p.position += p.velocity * p.age;
    } else if (p.age < p.lifetime) {
        p.position -= e.shift.xyz;
        p.velocity += e.gravity.xyz * dt;
        p.velocity *= 1.0 / (1.0 + e.speed.z * dt);
        p.position += p.velocity * dt;
        if (p.position.y < e.gravity.w) {
            p.position.y = e.gravity.w;
            p.velocity.y = abs(p.velocity.y) * 0.3;
            p.velocity.xz *= 0.7;
        }
        p.age += dt;
    }
    gParticlesRW[index] = p;
}

struct ParticleOut {
    float4 position : SV_Position;
    float2 corner : CORNER;
    float4 color : COLOR;
    float viewDepth : VIEW_DEPTH;
    float softness : SOFTNESS;
    uint lit : LIT;
};

static const float2 kParticleCorners[6] = {float2(-1, -1), float2(1, -1), float2(1, 1), float2(-1, -1), float2(1, 1), float2(-1, 1)};

[shader("vertex")]
ParticleOut particleVertex(uint vertexId : SV_VertexID, uint instance : SV_InstanceID) {
    const Emitter e = gEmitters[gParticlePush.emitter];
    const Particle p = gParticles[e.offset + instance];
    ParticleOut out;
    out.corner = kParticleCorners[vertexId];
    out.lit = e.lit;
    out.softness = e.speed.w;
    if (!(p.age < p.lifetime)) {
        out.position = float4(2.0, 2.0, 2.0, 1.0); // outside the clip volume
        out.color = float4(0.0);
        out.viewDepth = 0.0;
        return out;
    }
    const float t = saturate(p.age / p.lifetime);
    float size = lerp(e.life.z, e.life.w, t);
    float stretch = e.stretch;
    bool small = false;
    if ((gFrame.flags & kFramePixelArt) != 0) {
        // What is smaller than a square is drawn as one, or as a stroke of that width, and in return fewer of many are drawn:
        // drops and flakes that can be told apart instead of speckle
        const float square = squareAt(p.position), covers = size / square;
        const float kept = max(300.0 / float(e.capacity), lerp(0.05 * covers * covers, 1.0, smoothstep(1.0, 3.0, covers)));
        if (random01(instance * 7919u + 17u) > kept) {
            out.position = float4(2.0, 2.0, 2.0, 1.0);
            out.color = float4(0.0);
            out.viewDepth = 0.0;
            return out;
        }
        small = covers < 1.6;
        if (small) {
            size = square * 1.05;
            out.softness = 0.0;
            stretch = max(stretch, 0.03);
            if (length(p.velocity) * stretch < square) stretch = 0.0;
        }
    }
    const float3 right = gFrame.view[0].xyz;
    const float3 up = gFrame.view[1].xyz;
    float3 across = right * (size * 0.5), along = up * (size * 0.5);
    if (stretch > 0.0) {
        // As seen from the eye: what comes straight at it stays round
        const float3 flight = mul(gFrame.view, float4(p.velocity, 0.0)).xyz;
        const float speed = length(flight.xy);
        if (speed > 0.01) {
            const float2 way = flight.xy / speed;
            across = (right * way.y - up * way.x) * (size * 0.5);
            along = (right * way.x + up * way.y) * (size * 0.5) + p.velocity * (stretch * 0.5);
        }
    }
    const float3 world = p.position + across * out.corner.x + along * out.corner.y;
    out.position = mul(gFrame.viewProjection, float4(world, 1.0));
    out.color = lerp(e.colorStart, e.colorEnd, t);
    if (small) {
        if (stretch <= 0.0) out.position = onOneSquare(mul(gFrame.viewProjection, float4(p.position, 1.0)), out.corner);
        out.corner.x = 0.0;
        out.color.a = out.color.a > 0.15 ? max(out.color.a, 0.8) : 0.0; // there, or gone
    }
    out.viewDepth = -mul(gFrame.view, float4(world, 1.0)).z;
    if (e.shift.w > 0.0) {
        const float near = saturate(-mul(gFrame.view, float4(p.position, 1.0)).z / e.shift.w * 1.5 - 0.5); // gone at a third of it
        out.color.a *= near;
    }
    return out;
}

struct ParticleTargets {
    float4 color : SV_Target0;
    float2 motion : SV_Target1; // masked
};

ParticleTargets shadeParticle(ParticleOut input, bool additive) {
    const float round = saturate(1.0 - dot(input.corner, input.corner));
    float alpha = input.color.a * ((gFrame.flags & kFrameAnime) != 0 ? drawnPuff(round, input.color.a) : round);
    // Soft particles: fade where the billboard nears the scene behind it.
    const float sceneDepth = gSceneDepth.Load(int3(int2(input.position.xy), 0));
    if (sceneDepth > 0.0 && input.softness > 0.0) {
        const float sceneZ = linearDepth(sceneDepth, gFrame.inverseProjection);
        alpha *= saturate((sceneZ - input.viewDepth) / input.softness);
    }
    float3 rgb = input.color.rgb;
    if (input.lit != 0) {
        const float3 sun = gFrame.sunColor.rgb * gFrame.sunDirection.w * (0.25 / kPi);
        rgb *= irradianceSH(float3(0.0, 1.0, 0.0)) * gFrame.ambient.w + sun;
    }
    ParticleTargets out;
    out.color = additive ? float4(rgb * alpha, 0.0) : float4(rgb, alpha);
    out.motion = float2(0.0);
    return out;
}

[shader("fragment")]
ParticleTargets particleAdditiveFragment(ParticleOut input) { return shadeParticle(input, true); }

[shader("fragment")]
ParticleTargets particleAlphaFragment(ParticleOut input) { return shadeParticle(input, false); }
