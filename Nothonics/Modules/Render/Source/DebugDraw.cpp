#include <Nothonics/Core/Log.h>
#include <Nothonics/Core/Utf.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Render/BitmapFont.h>
#include <Nothonics/Render/DebugDraw.h>
#include <Nothonics/Render/Renderer.h>

#include "DebugDraw.debugFragment.h"
#include "DebugDraw.debugVertex.h"
#include "FeatureCommon.h"

namespace nt::render {

using namespace rhi;
using namespace feature;

namespace {
constexpr f32 kTwoPi = 6.28318530718f;

// Erases the entries `expired` says to drop, keeping order.
template <typename T, typename F>
void eraseIf(Array<T>& items, F&& expired) {
    u32 kept = 0;
    for (u32 i = 0; i < items.size(); ++i) {
        if (expired(items[i])) continue;
        if (kept != i) items[kept] = static_cast<T&&>(items[i]);
        ++kept;
    }
    items.resize(kept);
}
} // namespace

bool DebugDraw::initialize(Renderer& renderer, u32 maxVertices) {
    m_device = renderer.device();
    m_maxVertices = maxVertices;
    const BindGroupLayoutEntry entries[] = {bufferBinding(0, BindingType::ReadOnlyStorageBuffer)};
    m_layout = createBindGroupLayout(m_device, {entries, "Debug draw"});
    BindGroupLayout* groups[] = {renderer.frameLayout(), renderer.sceneLayout(), m_layout};
    m_pipelineLayout = createPipelineLayout(m_device, {groups, 0, "Debug draw"});
    m_vertex = createShaderModule(m_device, kDebugDraw_debugVertex, "debugVertex");
    m_fragment = createShaderModule(m_device, kDebugDraw_debugFragment, "debugFragment");

    const VertexAttribute attributes[] = {{0, Format::RGBA32Float, __builtin_offsetof(Vertex, position)},
                                          {1, Format::RGBA32Float, __builtin_offsetof(Vertex, color)}};
    const VertexBufferLayout layout{sizeof(Vertex), false, attributes};
    const ColorTargetState targets[] = {{kHdrFormat, BlendState::alpha()}, {kMotionFormat, noWrites()}};
    for (u32 i = 0; i < 4; ++i) {
        GraphicsPipelineDesc desc;
        desc.layout = m_pipelineLayout;
        desc.vertex = m_vertex;
        desc.fragment = m_fragment;
        desc.vertexBuffers = {&layout, 1};
        desc.colorTargets = targets;
        desc.topology = i < 2 ? PrimitiveTopology::LineList : PrimitiveTopology::TriangleList;
        desc.depth = depthTest(kDepthFormat, false);
        desc.depth.test = i % 2 == 0; // overlays keep the pass's depth format without testing
        desc.debugName = i < 2 ? "Debug lines" : "Debug triangles";
        m_pipelines[i] = createGraphicsPipeline(m_device, desc);
        if (!m_pipelines[i]) {
            NT_LOG_ERROR("Render", "Debug draw: pipelines could not be created");
            shutdown();
            return false;
        }
    }
    return true;
}

void DebugDraw::shutdown() {
    if (!m_device) return;
    for (Pipeline*& p : m_pipelines) {
        if (p) destroyPipeline(m_device, p);
        p = nullptr;
    }
    if (m_pipelineLayout) destroyPipelineLayout(m_device, m_pipelineLayout);
    if (m_layout) destroyBindGroupLayout(m_device, m_layout);
    if (m_vertex) destroyShaderModule(m_device, m_vertex);
    if (m_fragment) destroyShaderModule(m_device, m_fragment);
    m_pipelineLayout = nullptr;
    m_layout = nullptr;
    m_vertex = m_fragment = nullptr;
    clear();
    m_device = nullptr;
}

void DebugDraw::line(Vec3 a, Vec3 b, LinearColor color, f32 duration, bool depthTest) {
    m_lines.push(Line{a, b, color, duration, depthTest, false});
}

void DebugDraw::arrow(Vec3 from, Vec3 to, LinearColor color, f32 headSize, f32 duration, bool depthTest) {
    line(from, to, color, duration, depthTest);
    const Vec3 d = to - from;
    const f32 len = length(d);
    if (len <= 1e-6f) return;
    const Vec3 dir = d / len;
    const Vec3 up = abs(dir.y) < 0.99f ? Vec3{0, 1, 0} : Vec3{1, 0, 0};
    const Vec3 side = normalize(cross(dir, up));
    const Vec3 other = cross(side, dir);
    const f32 h = min(headSize, len * 0.5f);
    const Vec3 base = to - dir * h;
    line(to, base + side * (h * 0.5f), color, duration, depthTest);
    line(to, base - side * (h * 0.5f), color, duration, depthTest);
    line(to, base + other * (h * 0.5f), color, duration, depthTest);
    line(to, base - other * (h * 0.5f), color, duration, depthTest);
}

void DebugDraw::box(const Aabb& b, LinearColor color, f32 duration, bool depthTest) {
    const Vec3 c = (b.min + b.max) * 0.5f;
    const Vec3 s = b.max - b.min;
    Mat4 m = Mat4::identity();
    m.columns[0] = Vec4{s.x, 0, 0, 0};
    m.columns[1] = Vec4{0, s.y, 0, 0};
    m.columns[2] = Vec4{0, 0, s.z, 0};
    m.columns[3] = Vec4{c, 1};
    box(m, color, duration, depthTest);
}

void DebugDraw::box(const Mat4& transform, LinearColor color, f32 duration, bool depthTest) {
    Vec3 corners[8];
    for (u32 i = 0; i < 8; ++i) {
        const Vec4 p{(i & 1) ? 0.5f : -0.5f, (i & 2) ? 0.5f : -0.5f, (i & 4) ? 0.5f : -0.5f, 1.0f};
        corners[i] = (transform * p).xyz();
    }
    const u8 edges[12][2] = {{0, 1}, {2, 3}, {4, 5}, {6, 7}, {0, 2}, {1, 3}, {4, 6}, {5, 7}, {0, 4}, {1, 5}, {2, 6}, {3, 7}};
    for (const auto& e : edges) line(corners[e[0]], corners[e[1]], color, duration, depthTest);
}

void DebugDraw::circle(Vec3 center, Vec3 normal, f32 radius, LinearColor color, u32 segments, f32 duration, bool depthTest) {
    const Vec3 n = normalize(normal);
    const Vec3 up = abs(n.y) < 0.99f ? Vec3{0, 1, 0} : Vec3{1, 0, 0};
    const Vec3 u = normalize(cross(n, up));
    const Vec3 v = cross(n, u);
    segments = max(segments, 3u);
    Vec3 previous = center + u * radius;
    for (u32 i = 1; i <= segments; ++i) {
        const f32 a = kTwoPi * static_cast<f32>(i) / static_cast<f32>(segments);
        const Vec3 p = center + (u * cos(a) + v * sin(a)) * radius;
        line(previous, p, color, duration, depthTest);
        previous = p;
    }
}

void DebugDraw::sphere(Vec3 center, f32 radius, LinearColor color, u32 segments, f32 duration, bool depthTest) {
    circle(center, {1, 0, 0}, radius, color, segments, duration, depthTest);
    circle(center, {0, 1, 0}, radius, color, segments, duration, depthTest);
    circle(center, {0, 0, 1}, radius, color, segments, duration, depthTest);
}

void DebugDraw::axes(const Mat4& transform, f32 size, f32 duration, bool depthTest) {
    const Vec3 o = transform.columns[3].xyz();
    arrow(o, o + normalize(transform.columns[0].xyz()) * size, {1, 0.1f, 0.1f, 1}, size * 0.15f, duration, depthTest);
    arrow(o, o + normalize(transform.columns[1].xyz()) * size, {0.1f, 1, 0.1f, 1}, size * 0.15f, duration, depthTest);
    arrow(o, o + normalize(transform.columns[2].xyz()) * size, {0.2f, 0.4f, 1, 1}, size * 0.15f, duration, depthTest);
}

void DebugDraw::frustum(const Mat4& viewProjection, LinearColor color, f32 duration, bool depthTest) {
    const Mat4 inv = inverse(viewProjection);
    Vec3 corners[8];
    for (u32 i = 0; i < 8; ++i) {
        // Reversed Z: 1 is the near plane; a tiny z stands in for an infinite far plane.
        const Vec4 clip{(i & 1) ? 1.0f : -1.0f, (i & 2) ? 1.0f : -1.0f, (i & 4) ? 1.0f : 1e-4f, 1.0f};
        const Vec4 p = inv * clip;
        corners[i] = p.xyz() / p.w;
    }
    const u8 edges[12][2] = {{0, 1}, {2, 3}, {4, 5}, {6, 7}, {0, 2}, {1, 3}, {4, 6}, {5, 7}, {0, 4}, {1, 5}, {2, 6}, {3, 7}};
    for (const auto& e : edges) line(corners[e[0]], corners[e[1]], color, duration, depthTest);
}

void DebugDraw::grid(Vec3 center, f32 size, u32 divisions, LinearColor color, f32 duration, bool depthTest) {
    divisions = max(divisions, 1u);
    const f32 half = size * 0.5f;
    for (u32 i = 0; i <= divisions; ++i) {
        const f32 t = -half + size * static_cast<f32>(i) / static_cast<f32>(divisions);
        line(center + Vec3{t, 0, -half}, center + Vec3{t, 0, half}, color, duration, depthTest);
        line(center + Vec3{-half, 0, t}, center + Vec3{half, 0, t}, color, duration, depthTest);
    }
}

void DebugDraw::triangle(Vec3 a, Vec3 b, Vec3 c, LinearColor color, f32 duration, bool depthTest) {
    m_triangles.push(Triangle{a, b, c, color, duration, depthTest, false});
}

void DebugDraw::text(Vec3 position, StringView text, LinearColor color, f32 pixelSize, f32 duration) {
    Text t;
    t.position = position;
    t.pixel = Vec2{};
    t.text = String(text);
    t.color = color;
    t.pixelSize = pixelSize;
    t.remaining = duration;
    t.screen = false;
    t.drawn = false;
    m_texts.push(static_cast<Text&&>(t));
}

void DebugDraw::screenText(Vec2 pixel, StringView text, LinearColor color, f32 pixelSize, f32 duration) {
    Text t;
    t.position = Vec3{};
    t.pixel = pixel;
    t.text = String(text);
    t.color = color;
    t.pixelSize = pixelSize;
    t.remaining = duration;
    t.screen = true;
    t.drawn = false;
    m_texts.push(static_cast<Text&&>(t));
}

void DebugDraw::clear() {
    m_lines.clear();
    m_triangles.clear();
    m_texts.clear();
}

void DebugDraw::prepare(FeatureContext& context) {
    if (context.capture || context.frameIndex == m_frame) return;
    m_frame = context.frameIndex;
    // Drop what was drawn and has run out; new primitives stay for their first frame.
    const f32 dt = static_cast<f32>(context.deltaSeconds);
    auto expire = [dt](auto& item) {
        if (!item.drawn) return false;
        item.remaining -= dt;
        return item.remaining <= 0.0f;
    };
    eraseIf(m_lines, expire);
    eraseIf(m_triangles, expire);
    eraseIf(m_texts, expire);
}

void DebugDraw::transparent(FeatureContext& context) {
    if (context.capture || (m_lines.empty() && m_triangles.empty() && m_texts.empty())) return;
    const f32 width = static_cast<f32>(max(context.width, 1u));
    const f32 height = static_cast<f32>(max(context.height, 1u));
    m_vertices.clear();
    u32 counts[4] = {};
    auto color4 = [](LinearColor c) { return Vec4{c.r, c.g, c.b, c.a}; };
    // Lines: depth-tested, then overlay.
    for (u32 pass = 0; pass < 2; ++pass) {
        for (Line& l : m_lines) {
            if (l.depthTest != (pass == 0)) continue;
            m_vertices.push(Vertex{Vec4{l.a, 0.0f}, color4(l.color)});
            m_vertices.push(Vertex{Vec4{l.b, 0.0f}, color4(l.color)});
            counts[pass] += 2;
            l.drawn = true;
        }
    }
    // Triangles: depth-tested, then overlay (text is overlay).
    for (Triangle& t : m_triangles) {
        if (!t.depthTest) continue;
        m_vertices.push(Vertex{Vec4{t.a, 0.0f}, color4(t.color)});
        m_vertices.push(Vertex{Vec4{t.b, 0.0f}, color4(t.color)});
        m_vertices.push(Vertex{Vec4{t.c, 0.0f}, color4(t.color)});
        counts[2] += 3;
        t.drawn = true;
    }
    for (Triangle& t : m_triangles) {
        if (t.depthTest) continue;
        m_vertices.push(Vertex{Vec4{t.a, 0.0f}, color4(t.color)});
        m_vertices.push(Vertex{Vec4{t.b, 0.0f}, color4(t.color)});
        m_vertices.push(Vertex{Vec4{t.c, 0.0f}, color4(t.color)});
        counts[3] += 3;
        t.drawn = true;
    }
    for (Text& t : m_texts) {
        t.drawn = true;
        Vec2 origin = t.pixel;
        if (!t.screen) {
            const Vec4 clip = context.view->viewProjection * Vec4{t.position, 1.0f};
            if (clip.w <= 1e-4f) continue;
            const Vec2 ndc{clip.x / clip.w, clip.y / clip.w};
            const Vec2 anchor{(ndc.x * 0.5f + 0.5f) * width, (0.5f - ndc.y * 0.5f) * height};
            const Vec2 size = measureText(t.text, t.pixelSize);
            origin = Vec2{anchor.x - size.x * 0.5f, anchor.y - size.y - t.pixelSize * 2.0f};
        }
        const Vec4 c = color4(t.color);
        auto quad = [&](f32 x0, f32 y0, f32 x1, f32 y1) {
            const f32 ax = x0 / width * 2.0f - 1.0f, bx = x1 / width * 2.0f - 1.0f;
            const f32 ay = 1.0f - y0 / height * 2.0f, by = 1.0f - y1 / height * 2.0f;
            const Vec4 p00{ax, ay, 1.0f, 1.0f}, p10{bx, ay, 1.0f, 1.0f}, p11{bx, by, 1.0f, 1.0f}, p01{ax, by, 1.0f, 1.0f};
            m_vertices.push(Vertex{p00, c});
            m_vertices.push(Vertex{p10, c});
            m_vertices.push(Vertex{p11, c});
            m_vertices.push(Vertex{p00, c});
            m_vertices.push(Vertex{p11, c});
            m_vertices.push(Vertex{p01, c});
            counts[3] += 6;
        };
        f32 x = origin.x, y = origin.y;
        usize index = 0;
        while (index < t.text.size()) {
            const char32_t ch = decodeUtf8(t.text, index);
            if (ch == '\n') {
                x = origin.x;
                y += kLineAdvance * t.pixelSize;
                continue;
            }
            const u8* rows = glyphRows(ch);
            for (u32 row = 0; row < kGlyphHeight; ++row) {
                u32 column = 0;
                while (column < kGlyphWidth) {
                    if (!((rows[row] >> (kGlyphWidth - 1 - column)) & 1)) {
                        ++column;
                        continue;
                    }
                    const u32 start = column;
                    while (column < kGlyphWidth && ((rows[row] >> (kGlyphWidth - 1 - column)) & 1)) ++column;
                    quad(x + start * t.pixelSize, y + row * t.pixelSize, x + column * t.pixelSize, y + (row + 1) * t.pixelSize);
                }
            }
            x += kGlyphAdvance * t.pixelSize;
        }
    }
    const u32 total = min(m_vertices.size(), m_maxVertices);
    if (total == 0) return;
    const TransientAllocation vertices = allocateTransient(m_device, total * sizeof(Vertex), 16);
    if (!vertices.cpu) return;
    __builtin_memcpy(vertices.cpu, m_vertices.data(), total * sizeof(Vertex));
    const BindGroupEntry entries[] = {bufferEntry(0, context.exposure, 0, 16)};
    BindGroup* group = createBindGroup(m_device, {m_layout, entries, "Debug draw"});
    CommandList* cmd = context.commands;
    u32 first = 0;
    for (u32 i = 0; i < 4; ++i) {
        const u32 count = min(counts[i], total - min(first, total));
        if (count > 0) {
            cmdBindPipeline(cmd, m_pipelines[i]);
            cmdBindGroup(cmd, 0, context.frameGroup);
            cmdBindGroup(cmd, 1, context.sceneGroup);
            cmdBindGroup(cmd, 2, group);
            cmdBindVertexBuffer(cmd, 0, vertices.buffer, vertices.offset);
            cmdDraw(cmd, count, 1, first);
        }
        first += counts[i];
    }
    destroyBindGroup(m_device, group);
}

} // namespace nt::render
