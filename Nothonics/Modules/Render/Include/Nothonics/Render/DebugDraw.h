#pragma once

// Debug drawing: immediate-mode lines, wire shapes, filled triangles and text, drawn over the
// scene in the transparent pass. Colors are display-referred (exposure is undone). Primitives
// last one frame, or `duration` seconds; depth-tested ones hide behind the scene, the others
// draw on top. Text is screen-aligned at a world position (built-in bitmap font).
//
//   DebugDraw debug;
//   debug.initialize(renderer);
//   renderer.addFeature(&debug);
//   each frame: debug.line(a, b, {1, 0, 0, 1}); debug.text(p, "spawn", {1, 1, 0, 1});

#include <Nothonics/Core/Array.h>
#include <Nothonics/Core/String.h>
#include <Nothonics/Core/StringView.h>
#include <Nothonics/Math/Color.h>
#include <Nothonics/Math/Geometry.h>
#include <Nothonics/Math/Matrix.h>
#include <Nothonics/Render/RenderFeature.h>

namespace nt::render {

class Renderer;

class DebugDraw : public RenderFeature {
public:
    bool initialize(Renderer& renderer, u32 maxVertices = 1u << 20);
    void shutdown();

    void line(Vec3 a, Vec3 b, LinearColor color, f32 duration = 0.0f, bool depthTest = true);
    void arrow(Vec3 from, Vec3 to, LinearColor color, f32 headSize = 0.2f, f32 duration = 0.0f, bool depthTest = true);
    void box(const Aabb& box, LinearColor color, f32 duration = 0.0f, bool depthTest = true);
    void box(const Mat4& transform, LinearColor color, f32 duration = 0.0f, bool depthTest = true); // the unit cube [-0.5, 0.5]^3
    void sphere(Vec3 center, f32 radius, LinearColor color, u32 segments = 24, f32 duration = 0.0f, bool depthTest = true);
    void circle(Vec3 center, Vec3 normal, f32 radius, LinearColor color, u32 segments = 32, f32 duration = 0.0f, bool depthTest = true);
    void axes(const Mat4& transform, f32 size = 1.0f, f32 duration = 0.0f, bool depthTest = false);
    void frustum(const Mat4& viewProjection, LinearColor color, f32 duration = 0.0f, bool depthTest = true);
    void grid(Vec3 center, f32 size, u32 divisions, LinearColor color, f32 duration = 0.0f, bool depthTest = true);
    void triangle(Vec3 a, Vec3 b, Vec3 c, LinearColor color, f32 duration = 0.0f, bool depthTest = true);
    // Text centered above a world position; pixelSize is the size of one font pixel on screen.
    void text(Vec3 position, StringView text, LinearColor color, f32 pixelSize = 2.0f, f32 duration = 0.0f);
    // Text at a pixel position of the render target (origin top-left).
    void screenText(Vec2 pixel, StringView text, LinearColor color, f32 pixelSize = 2.0f, f32 duration = 0.0f);
    void clear();

    u32 lineCount() const { return m_lines.size(); }
    u32 triangleCount() const { return m_triangles.size(); }
    u32 textCount() const { return m_texts.size(); }

    void prepare(FeatureContext& context) override;
    void transparent(FeatureContext& context) override;

private:
    struct Line {
        Vec3 a, b;
        LinearColor color;
        f32 remaining;
        bool depthTest;
        bool drawn;
    };
    struct Triangle {
        Vec3 a, b, c;
        LinearColor color;
        f32 remaining;
        bool depthTest;
        bool drawn;
    };
    struct Text {
        Vec3 position;
        Vec2 pixel;
        String text;
        LinearColor color;
        f32 pixelSize;
        f32 remaining;
        bool screen;
        bool drawn;
    };
    struct alignas(16) Vertex {
        Vec4 position; // w = 0: world; w = 1: clip space
        Vec4 color;
    };

    rhi::Device* m_device = nullptr;
    u32 m_maxVertices = 0;
    rhi::BindGroupLayout* m_layout = nullptr;
    rhi::PipelineLayout* m_pipelineLayout = nullptr;
    rhi::ShaderModule* m_vertex = nullptr;
    rhi::ShaderModule* m_fragment = nullptr;
    rhi::Pipeline* m_pipelines[4] = {}; // lines (depth, overlay), triangles (depth, overlay)
    Array<Line> m_lines;
    Array<Triangle> m_triangles;
    Array<Text> m_texts;
    Array<Vertex> m_vertices;
    u64 m_frame = ~0ull;
};

} // namespace nt::render
