#include "Render/PostPass.slang"

// Red and green change places left of params.x (a fraction of the width).
[shader("compute")]
[numthreads(8, 8, 1)]
void swapChannels(uint3 id : SV_DispatchThreadID) {
    if (any(id.xy >= gPost.size)) return;
    const float2 uv = (float2(id.xy) + 0.5) / float2(gPost.size);
    const float3 color = pictureAt(uv);
    putPixel(id.xy, uv.x < gPost.params.x ? color.grb : color);
}

// Multiplies what is nearer than params.y meters by params.x.
[shader("compute")]
[numthreads(8, 8, 1)]
void scaleRadiance(uint3 id : SV_DispatchThreadID) {
    if (any(id.xy >= gPost.size)) return;
    const float2 uv = (float2(id.xy) + 0.5) / float2(gPost.size);
    putPixel(id.xy, pictureAt(uv) * (distanceAt(uv) < gPost.params.y ? gPost.params.x : 1.0));
}
