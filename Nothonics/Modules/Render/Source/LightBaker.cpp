#include <Nothonics/Core/Algorithm.h>
#include <Nothonics/Core/BinaryStream.h>
#include <Nothonics/Core/Log.h>
#include <Nothonics/Core/Random.h>
#include <Nothonics/Geometry/Bvh.h>
#include <Nothonics/Jobs/Jobs.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Render/LightBaker.h>

namespace nt::render {

namespace {

Vec3 rgb(const LinearColor& c) { return {c.r, c.g, c.b}; }
f32 brightest(Vec3 v) { return max(v.x, max(v.y, v.z)); }

struct Triangle {
    Vec3 corner, edge1, edge2;
    Vec3 normals[3];
    Vec2 uv[3];
    u32 material = 0;
};

struct Hit {
    f32 distance = 0.0f;
    Vec3 position{}, normal{}; // towards where the ray came from
    const BakeMaterial* material = nullptr;
    LinearColor color{};
    bool back = false; // the back of a surface that has only a front
};

// Uniform directions become cosine-weighted ones around the normal.
Vec3 aroundNormal(Vec3 normal, f32 a, f32 b) {
    const f32 y = 1.0f - 2.0f * a, s = sqrt(max(1.0f - y * y, 0.0f)), phi = kTwoPi * b;
    const Vec3 d = normal + Vec3{s * cos(phi), y, s * sin(phi)} * 0.9999f;
    return normalize(d);
}

class Tracer {
public:
    Tracer(const BakeScene& scene, u32 bounces) : m_scene(scene), m_bounces(bounces), m_sun(normalize(scene.sun.direction)) {}

    bool build() {
        Array<Aabb> boxes;
        for (const BakeInstance& instance : m_scene.instances) {
            if (!instance.mesh || instance.materials.empty()) continue;
            const geometry::Mesh& mesh = *instance.mesh;
            if (!mesh.validate()) return false;
            const Mat4 normalMatrix = transpose(affineInverse(instance.transform));
            const bool mirrored = determinant(instance.transform) < 0.0f;
            const Array<geometry::Submesh> parts = mesh.resolvedSubmeshes();
            for (const geometry::Submesh& part : parts) {
                const u32 material = m_materials.size();
                m_materials.push(instance.materials[min(part.material, static_cast<u32>(instance.materials.size()) - 1)]);
                for (u32 i = part.firstIndex; i + 2 < part.firstIndex + part.indexCount; i += 3) {
                    Triangle t;
                    Vec3 p[3];
                    for (u32 k = 0; k < 3; ++k) {
                        const u32 v = mesh.indices[i + (mirrored && k > 0 ? 3 - k : k)];
                        p[k] = instance.transform.transformPoint(mesh.positions[v]);
                        t.normals[k] = mesh.normals.empty() ? Vec3{} : normalize(normalMatrix.transformVector(mesh.normals[v]));
                        t.uv[k] = mesh.uvs.empty() ? Vec2{} : mesh.uvs[v];
                    }
                    t.corner = p[0];
                    t.edge1 = p[1] - p[0];
                    t.edge2 = p[2] - p[0];
                    const Vec3 flat = cross(t.edge1, t.edge2);
                    if (lengthSquared(flat) == 0.0f) continue;
                    if (mesh.normals.empty()) t.normals[0] = t.normals[1] = t.normals[2] = normalize(flat);
                    t.material = material;
                    m_triangles.push(t);
                    boxes.push(Aabb{min(p[0], min(p[1], p[2])), max(p[0], max(p[1], p[2]))});
                }
            }
        }
        if (m_triangles.empty()) return false;
        m_bvh.build(boxes.span());
        const Aabb all{m_bvh.nodes()[0].min, m_bvh.nodes()[0].max};
        m_nudge = max(brightest(max(abs(all.min), abs(all.max))) * 2e-6f, 1e-4f);
        return true;
    }

    LinearColor colorAt(const Triangle& t, f32 u, f32 v) const {
        const BakeMaterial& m = m_materials[t.material];
        LinearColor c = m.color;
        if (!m.texture || m.texture->pixels.empty()) return c;
        const Vec2 at = (t.uv[0] * (1.0f - u - v) + t.uv[1] * u + t.uv[2] * v) * m.uvScale;
        const Image& image = *m.texture;
        const u32 x = min(static_cast<u32>((at.x - floor(at.x)) * static_cast<f32>(image.width)), image.width - 1);
        const u32 y = min(static_cast<u32>((at.y - floor(at.y)) * static_cast<f32>(image.height)), image.height - 1);
        const bool gray = image.channels < 3;
        c.r *= srgbToLinear(image.sample(x, y, 0));
        c.g *= srgbToLinear(image.sample(x, y, gray ? 0 : 1));
        c.b *= srgbToLinear(image.sample(x, y, gray ? 0 : 2));
        if (image.channels == 2 || image.channels == 4) c.a *= image.sample(x, y, image.channels - 1);
        return c;
    }

    bool trace(Vec3 origin, Vec3 direction, f32 reach, Hit& hit) const {
        f32 u = 0.0f, v = 0.0f, distance = 0.0f;
        u32 index = 0;
        const auto test = [&](u32 i, f32 nearest) {
            const Triangle& t = m_triangles[i];
            const Vec3 p = cross(direction, t.edge2);
            const f32 det = dot(t.edge1, p);
            if (det == 0.0f) return nearest;
            const Vec3 s = origin - t.corner, q = cross(s, t.edge1);
            const f32 a = dot(s, p) / det, b = dot(direction, q) / det, at = dot(t.edge2, q) / det;
            if (a < 0.0f || b < 0.0f || a + b > 1.0f || at <= 0.0f || at >= nearest) return nearest;
            const BakeMaterial& m = m_materials[t.material];
            if (m.alphaCutoff > 0.0f && colorAt(t, a, b).a < m.alphaCutoff) return nearest;
            u = a;
            v = b;
            return at;
        };
        if (!m_bvh.raycast(origin, direction, reach, test, distance, index)) return false;
        const Triangle& t = m_triangles[index];
        hit.distance = distance;
        hit.position = origin + direction * distance;
        hit.material = &m_materials[t.material];
        hit.color = colorAt(t, u, v);
        const Vec3 flat = normalize(cross(t.edge1, t.edge2));
        const bool back = dot(flat, direction) > 0.0f;
        hit.back = back && !hit.material->doubleSided;
        hit.normal = back ? -flat : flat;
        return true;
    }
    bool blocked(Vec3 origin, Vec3 direction, f32 reach) const {
        Hit hit;
        return trace(origin, direction, reach, hit);
    }
    Vec3 inFront(Vec3 position, Vec3 normal) const { return position + normal * m_nudge; }

    // Light over pi from a lamp, or from a random point of its surface.
    Vec3 fromLamp(const LightDesc& lamp, Vec3 position, Vec3 normal, Pcg32& random, Vec3* direction = nullptr) const {
        const Vec3 axis = normalize(lamp.direction);
        Vec3 l = -axis, light = rgb(lamp.color) * lamp.intensity;
        f32 reach = 1e6f;
        if (lamp.type != gpu::LightType::Directional) {
            Vec3 at = lamp.position;
            if (lamp.type == gpu::LightType::RectArea) {
                const Vec3 side = normalize(cross(abs(axis.y) < 0.99f ? Vec3{0, 1, 0} : Vec3{1, 0, 0}, axis)), up = cross(axis, side);
                at += side * (random.nextFloat(-1.0f, 1.0f) * lamp.radius) + up * (random.nextFloat(-1.0f, 1.0f) * lamp.height);
            } else if (lamp.radius > 0.0f) {
                const f32 y = random.nextFloat(-1.0f, 1.0f), s = sqrt(1.0f - y * y), phi = random.nextFloat(0.0f, kTwoPi);
                at += Vec3{s * cos(phi), y, s * sin(phi)} * lamp.radius;
            }
            const Vec3 to = at - position;
            const f32 d2 = lengthSquared(to), range2 = lamp.range * lamp.range;
            if (d2 >= range2) return {};
            const f32 d = sqrt(max(d2, 1e-8f)), window = 1.0f - (d2 / range2) * (d2 / range2);
            l = to / d;
            reach = max(d - m_nudge - (lamp.type == gpu::LightType::RectArea ? 0.0f : lamp.radius), 0.0f);
            light = light * (window * window / max(d2, 1e-4f));
            if (lamp.type == gpu::LightType::Spot) {
                const f32 inner = cos(lamp.innerAngle), outer = cos(lamp.outerAngle);
                const f32 spot = saturate((dot(-l, axis) - outer) / max(inner - outer, 1e-4f));
                light = light * (spot * spot);
            } else if (lamp.type == gpu::LightType::RectArea) {
                light = light * (saturate(dot(-l, axis)) * 4.0f * lamp.radius * lamp.height);
            }
        }
        if (direction) *direction = l;
        else light = light * saturate(dot(normal, l));
        if (brightest(light) <= 0.0f || (lamp.castShadows && blocked(position, l, reach))) return {};
        return light / kPi;
    }

    Vec3 direct(Vec3 position, Vec3 normal, Pcg32& random) const {
        Vec3 light{};
        const f32 facing = dot(normal, m_sun);
        if (facing > 0.0f && m_scene.sun.illuminance > 0.0f && !blocked(position, m_sun, 1e6f)) light = rgb(m_scene.sun.color) * (m_scene.sun.illuminance * facing / kPi);
        for (const LightDesc& lamp : m_scene.lamps) light += fromLamp(lamp, position, normal, random);
        return light;
    }

    // What comes back along a ray. `inside`: it met the back of something at once.
    Vec3 radiance(Vec3 origin, Vec3 direction, Pcg32& random, bool& inside) const {
        Vec3 light{}, share{1, 1, 1};
        inside = false;
        for (u32 bounce = 0; bounce <= m_bounces; ++bounce) {
            Hit hit;
            if (!trace(origin, direction, 1e6f, hit)) return light + share * m_scene.sky(direction);
            if (hit.back) {
                inside = bounce == 0;
                return light;
            }
            light += share * rgb(hit.material->emissive);
            if (bounce == m_bounces) return light;
            share = share * rgb(hit.color);
            const f32 left = brightest(share);
            if (left <= 0.0f) return light;
            if (bounce >= 2) { // go on with some paths only, for all
                const f32 chance = min(left, 0.95f);
                if (random.nextFloat() >= chance) return light;
                share = share / chance;
            }
            origin = inFront(hit.position, hit.normal);
            light += share * direct(origin, hit.normal, random);
            direction = aroundNormal(hit.normal, random.nextFloat(), random.nextFloat());
        }
        return light;
    }

private:
    const BakeScene& m_scene;
    u32 m_bounces;
    Vec3 m_sun;
    Array<BakeMaterial> m_materials;
    Array<Triangle> m_triangles;
    geometry::Bvh m_bvh;
    f32 m_nudge = 1e-4f;
};

// --- Lightmaps ------------------------------------------------------------------------------------------

struct Texel {
    Vec3 position{}, normal{};
    Vec3 light{};
    f32 weight = 0.0f; // 0: nothing here; 1: of a surface; below: beside one, or inside of something
};

struct Page {
    Array<Texel> texels;
    u32 shelfX = 0, shelfY = 0, shelfHeight = 0; // where the next instance goes
};

Vec2 lightmapUv(const geometry::Mesh& mesh, const LightmapPlace& place, u32 vertex, f32 size) {
    const Vec2 uv = mesh.uvs2[vertex];
    return Vec2{uv.x * place.scaleOffset.x + place.scaleOffset.z, uv.y * place.scaleOffset.y + place.scaleOffset.w} * size;
}

// Which point of a triangle is nearest to p, as weights of the corners.
Vec3 nearestWeights(Vec2 p, Vec2 a, Vec2 b, Vec2 c, bool& inside) {
    const auto side = [](Vec2 u, Vec2 v) { return u.x * v.y - u.y * v.x; };
    const f32 area = side(b - a, c - a);
    if (area != 0.0f) {
        const f32 v = side(p - a, c - a) / area, w = side(b - a, p - a) / area;
        if (v >= 0.0f && w >= 0.0f && v + w <= 1.0f) {
            inside = true;
            return {1.0f - v - w, v, w};
        }
    }
    inside = false;
    Vec3 best{1, 0, 0};
    f32 distance = 1e30f;
    const Vec2 corners[3] = {a, b, c};
    for (u32 i = 0; i < 3; ++i) {
        const u32 j = (i + 1) % 3;
        const Vec2 edge = corners[j] - corners[i];
        const f32 t = saturate(dot(p - corners[i], edge) / max(dot(edge, edge), 1e-20f));
        const f32 d = lengthSquared(corners[i] + edge * t - p);
        if (d >= distance) continue;
        distance = d;
        best = {};
        best[i] = 1.0f - t;
        best[j] = t;
    }
    return best;
}

void placeInstances(const BakeScene& scene, const BakeSettings& settings, BakedLight& out, Array<Page>& pages) {
    struct Wish {
        u32 instance, size;
    };
    Array<Wish> wishes;
    for (u32 i = 0; i < scene.instances.size(); ++i) {
        const BakeInstance& instance = scene.instances[i];
        out.instances.push(LightmapPlace{});
        if (!instance.mesh || instance.detail <= 0.0f || instance.mesh->uvs2.size() != instance.mesh->positions.size()) continue;
        const geometry::Mesh& mesh = *instance.mesh;
        f64 area = 0.0, covered = 0.0;
        for (u32 t = 0; t + 2 < mesh.indices.size(); t += 3) {
            const u32 a = mesh.indices[t], b = mesh.indices[t + 1], c = mesh.indices[t + 2];
            const Vec3 p = instance.transform.transformPoint(mesh.positions[a]);
            area += static_cast<f64>(length(cross(instance.transform.transformPoint(mesh.positions[b]) - p, instance.transform.transformPoint(mesh.positions[c]) - p)));
            const Vec2 u = mesh.uvs2[b] - mesh.uvs2[a], v = mesh.uvs2[c] - mesh.uvs2[a];
            covered += static_cast<f64>(abs(u.x * v.y - u.y * v.x));
        }
        if (covered <= 0.0) continue;
        const f32 texels = static_cast<f32>(sqrt(area / covered)) * settings.texelsPerMeter * instance.detail;
        wishes.push(Wish{i, clamp(static_cast<u32>(ceil(texels)), 4u, settings.lightmapSize - 4)});
    }
    sort(wishes.span(), [](const Wish& a, const Wish& b) { return a.size != b.size ? a.size > b.size : a.instance < b.instance; });
    const f32 whole = static_cast<f32>(settings.lightmapSize);
    for (const Wish& w : wishes) {
        const u32 room = w.size + 4; // two texels around
        u32 page = 0;
        for (;; ++page) {
            if (page == pages.size()) pages.emplace();
            Page& p = pages[page];
            if (p.shelfX + room > settings.lightmapSize) {
                p.shelfY += p.shelfHeight;
                p.shelfX = p.shelfHeight = 0;
            }
            if (p.shelfY + room <= settings.lightmapSize) break;
        }
        Page& p = pages[page];
        p.shelfHeight = max(p.shelfHeight, room);
        out.instances[w.instance] = {page, Vec4{static_cast<f32>(w.size) / whole, static_cast<f32>(w.size) / whole, static_cast<f32>(p.shelfX + 2) / whole, static_cast<f32>(p.shelfY + 2) / whole}};
        p.shelfX += room;
    }
    for (Page& p : pages) p.texels.resize(settings.lightmapSize * settings.lightmapSize);
}

// Finds the point of the surface that each texel shows.
void findSurfaces(const BakeInstance& instance, const LightmapPlace& place, u32 size, f32 texelSize, Page& page) {
    const geometry::Mesh& mesh = *instance.mesh;
    const Mat4 normalMatrix = transpose(affineInverse(instance.transform));
    const bool mirrored = determinant(instance.transform) < 0.0f;
    for (u32 t = 0; t + 2 < mesh.indices.size(); t += 3) {
        Vec2 uv[3];
        Vec3 p[3], n[3];
        for (u32 k = 0; k < 3; ++k) {
            const u32 v = mesh.indices[t + k];
            uv[k] = lightmapUv(mesh, place, v, static_cast<f32>(size));
            p[k] = instance.transform.transformPoint(mesh.positions[v]);
        }
        const Vec3 flat = cross(p[1] - p[0], p[2] - p[0]) * (mirrored ? -1.0f : 1.0f);
        if (lengthSquared(flat) == 0.0f) continue;
        for (u32 k = 0; k < 3; ++k) n[k] = mesh.normals.empty() ? flat : normalMatrix.transformVector(mesh.normals[mesh.indices[t + k]]);
        const Vec2 low = min(uv[0], min(uv[1], uv[2])), high = max(uv[0], max(uv[1], uv[2]));
        // All texels that filtering can mix in: up to one beside the triangle.
        for (i32 y = static_cast<i32>(floor(low.y - 1.0f)); y <= static_cast<i32>(high.y + 1.0f); ++y) {
            for (i32 x = static_cast<i32>(floor(low.x - 1.0f)); x <= static_cast<i32>(high.x + 1.0f); ++x) {
                if (x < 0 || y < 0 || x >= static_cast<i32>(size) || y >= static_cast<i32>(size)) continue;
                const Vec2 at{static_cast<f32>(x) + 0.5f, static_cast<f32>(y) + 0.5f};
                bool inside = false;
                const Vec3 w = nearestWeights(at, uv[0], uv[1], uv[2], inside);
                const f32 away = inside ? 0.0f : length(uv[0] * w.x + uv[1] * w.y + uv[2] * w.z - at);
                if (away > 1.0f) continue;
                // Not exactly on the edge, where the ray could begin behind the next wall.
                const Vec3 point = p[0] * w.x + p[1] * w.y + p[2] * w.z, toMiddle = (p[0] + p[1] + p[2]) / 3.0f - point;
                Texel& texel = page.texels[static_cast<u32>(y) * size + static_cast<u32>(x)];
                const f32 weight = inside ? 1.0f : 0.5f * (1.0f - away) + 0.01f;
                if (weight <= texel.weight) continue;
                texel.weight = weight;
                texel.position = point + toMiddle * min(texelSize * 0.25f / max(length(toMiddle), 1e-6f), 0.5f);
                texel.normal = normalize(n[0] * w.x + n[1] * w.y + n[2] * w.z);
            }
        }
    }
}

// Averages with neighbors that show the same surface.
void smooth(Page& page, u32 size, f32 texelSize) {
    Array<Vec3> result;
    result.resize(page.texels.size());
    for (u32 step = 1; step <= 2; ++step) {
        jobs::parallelFor(size, 16, [&](u32 begin, u32 end) {
            for (u32 y = begin; y < end; ++y) {
                for (u32 x = 0; x < size; ++x) {
                    const Texel& t = page.texels[y * size + x];
                    if (t.weight <= 0.0f) continue;
                    Vec3 sum{};
                    f32 weights = 0.0f;
                    for (i32 dy = -2; dy <= 2; ++dy) {
                        for (i32 dx = -2; dx <= 2; ++dx) {
                            const i32 u = static_cast<i32>(x) + dx * static_cast<i32>(step), v = static_cast<i32>(y) + dy * static_cast<i32>(step);
                            if (u < 0 || v < 0 || u >= static_cast<i32>(size) || v >= static_cast<i32>(size)) continue;
                            const Texel& o = page.texels[static_cast<u32>(v) * size + static_cast<u32>(u)];
                            if (o.weight <= 0.0f) continue;
                            const Vec3 to = o.position - t.position;
                            const f32 alike = pow(saturate(dot(o.normal, t.normal)), 16.0f), off = dot(to, t.normal) / texelSize;
                            // Neighbors in the texture can be far away on the surface.
                            const f32 far = length(to) / (texelSize * static_cast<f32>(step));
                            const f32 w = alike * exp(-off * off * 4.0f - static_cast<f32>(dx * dx + dy * dy) * 0.35f) * (far < 5.0f ? 1.0f : 0.0f);
                            sum += o.light * w;
                            weights += w;
                        }
                    }
                    result[y * size + x] = weights > 0.0f ? sum / weights : t.light;
                }
            }
        });
        for (u32 i = 0; i < page.texels.size(); ++i) page.texels[i].light = result[i];
    }
}

// Texels without light of their own get that of their neighbors.
void spread(Page& page, u32 size) {
    for (u32 pass = 0; pass < 4; ++pass) {
        Array<u32> filled;
        for (u32 y = 0; y < size; ++y) {
            for (u32 x = 0; x < size; ++x) {
                Texel& t = page.texels[y * size + x];
                if (t.weight > 0.0f) continue;
                Vec3 sum{};
                f32 count = 0.0f;
                for (u32 v = max(y, 1u) - 1; v <= min(y + 1, size - 1); ++v) {
                    for (u32 u = max(x, 1u) - 1; u <= min(x + 1, size - 1); ++u) {
                        const Texel& o = page.texels[v * size + u];
                        if (o.weight <= 0.0f) continue;
                        sum += o.light;
                        count += 1.0f;
                    }
                }
                if (count == 0.0f) continue;
                t.light = sum / count;
                filled.push(y * size + x);
            }
        }
        for (u32 i : filled) page.texels[i].weight = 0.001f;
    }
}

void encode(const Page& page, u32 size, Lightmap& out) {
    f32 range = 0.0f;
    for (const Texel& t : page.texels) range = max(range, t.weight > 0.0f ? brightest(t.light) : 0.0f);
    out.range = max(range, 1e-6f);
    out.image.width = out.image.height = size;
    out.image.pixels.resize(size * size * 4);
    for (u32 i = 0; i < page.texels.size(); ++i) {
        const Vec3 l = max(page.texels[i].light, Vec3{}) / out.range;
        const Vec3 root{sqrt(l.x), sqrt(l.y), sqrt(l.z)};
        const f32 shared = max(ceil(saturate(brightest(root)) * 255.0f), 1.0f) / 255.0f;
        u8* p = &out.image.pixels[i * 4];
        for (u32 c = 0; c < 3; ++c) p[c] = static_cast<u8>(saturate(root[c] / shared) * 255.0f + 0.5f);
        p[3] = static_cast<u8>(shared * 255.0f + 0.5f);
    }
}

// --- Light probes ---------------------------------------------------------------------------------------

void bakeProbes(const Tracer& tracer, const BakeScene& scene, const BakeSettings& settings, LightProbes& out) {
    const Vec3 size = settings.probesMax - settings.probesMin;
    if (size.x <= 0.0f || size.y <= 0.0f || size.z <= 0.0f || settings.probeSpacing <= 0.0f) return;
    out.origin = settings.probesMin;
    for (u32 i = 0; i < 3; ++i) {
        out.counts[i] = max(static_cast<u32>(ceil(size[i] / settings.probeSpacing)), 1u) + 1;
        out.spacing[i] = size[i] / static_cast<f32>(out.counts[i] - 1);
    }
    const u32 count = out.counts[0] * out.counts[1] * out.counts[2];
    out.values.resize(count * 3);
    Array<u8> known;
    known.resize(count);
    jobs::parallelFor(count, 4, [&](u32 begin, u32 end) {
        for (u32 i = begin; i < end; ++i) {
            const Vec3 at = out.position(i);
            Pcg32 random(i * 7919ull + 17);
            const f32 turn = random.nextFloat();
            Vec3 mean{}, slope[3] = {}; // of the radiance; times the direction, by axis
            const auto add = [&](Vec3 direction, Vec3 light) {
                mean += light;
                for (u32 a = 0; a < 3; ++a) slope[a] += light * direction[a];
            };
            u32 backs = 0;
            for (u32 s = 0; s < settings.probeSamples; ++s) {
                const f32 y = 1.0f - 2.0f * (static_cast<f32>(s) + 0.5f) / static_cast<f32>(settings.probeSamples), r = sqrt(1.0f - y * y);
                const f32 phi = (static_cast<f32>(s) * 0.6180339887f + turn) * kTwoPi;
                const Vec3 direction{r * cos(phi), y, r * sin(phi)};
                bool inside = false;
                add(direction, tracer.radiance(at, direction, random, inside));
                backs += inside ? 1 : 0;
            }
            const f32 each = 1.0f / static_cast<f32>(max(settings.probeSamples, 1u));
            mean = mean * each;
            for (Vec3& s : slope) s = s * each;
            for (const LightDesc& lamp : scene.lamps) {
                if (!lamp.baked) continue;
                for (u32 s = 0; s < 16; ++s) {
                    Vec3 direction{};
                    const Vec3 light = tracer.fromLamp(lamp, at, {}, random, &direction); // over pi
                    add(direction, light / (4.0f * 16.0f));
                }
            }
            known[i] = backs * 4 < settings.probeSamples ? 1 : 0;
            for (u32 c = 0; c < 3; ++c) out.values[i * 3 + c] = Vec4{slope[0][c] * 2.0f, slope[1][c] * 2.0f, slope[2][c] * 2.0f, mean[c]};
        }
    }, jobs::Priority::Normal, "Light probes");
    // Those inside of things see nothing: they get the light of their neighbors.
    for (bool again = true; again;) {
        again = false;
        Array<u8> now = known;
        for (u32 i = 0; i < count; ++i) {
            if (known[i]) continue;
            const u32 at[3] = {i % out.counts[0], i / out.counts[0] % out.counts[1], i / out.counts[0] / out.counts[1]};
            const u32 strides[3] = {1, out.counts[0], out.counts[0] * out.counts[1]};
            Vec4 sum[3] = {};
            f32 found = 0.0f;
            for (u32 a = 0; a < 3; ++a) {
                const u32 neighbors[2] = {at[a] > 0 ? i - strides[a] : i, at[a] + 1 < out.counts[a] ? i + strides[a] : i};
                for (u32 n : neighbors) {
                    if (!known[n]) continue;
                    for (u32 c = 0; c < 3; ++c) sum[c] = sum[c] + out.values[n * 3 + c];
                    found += 1.0f;
                }
            }
            if (found == 0.0f) continue;
            for (u32 c = 0; c < 3; ++c) out.values[i * 3 + c] = sum[c] * (1.0f / found);
            now[i] = 1;
            again = true;
        }
        known = static_cast<Array<u8>&&>(now);
    }
}

} // namespace

BakeMaterial::BakeMaterial(const MaterialDesc& d, const Image* baseColor)
    : color{d.baseColor.r * (1.0f - d.metallic), d.baseColor.g * (1.0f - d.metallic), d.baseColor.b * (1.0f - d.metallic), d.baseColor.a},
      emissive{d.emissive.r * d.emissiveIntensity, d.emissive.g * d.emissiveIntensity, d.emissive.b * d.emissiveIntensity, 1}, texture(baseColor),
      uvScale(d.uvScale), alphaCutoff(d.alphaTest ? d.alphaCutoff : 0.0f), doubleSided(d.doubleSided) {}

bool LightProbes::sample(Vec3 position, Vec4 (&out)[3]) const {
    if (values.empty()) return false;
    Vec3 grid = (position - origin) / spacing;
    u32 low[3];
    for (u32 a = 0; a < 3; ++a) {
        const f32 last = static_cast<f32>(counts[a] - 1);
        if (grid[a] < -1.0f || grid[a] > last + 1.0f) return false;
        grid[a] = clamp(grid[a], 0.0f, last);
        low[a] = min(static_cast<u32>(grid[a]), counts[a] - 2);
        grid[a] -= static_cast<f32>(low[a]);
    }
    for (Vec4& v : out) v = {};
    for (u32 k = 0; k < 8; ++k) {
        const u32 x = k & 1, y = (k >> 1) & 1, z = k >> 2;
        const f32 weight = (x ? grid.x : 1.0f - grid.x) * (y ? grid.y : 1.0f - grid.y) * (z ? grid.z : 1.0f - grid.z);
        const u32 index = ((low[2] + z) * counts[1] + low[1] + y) * counts[0] + low[0] + x;
        for (u32 c = 0; c < 3; ++c) out[c] = out[c] + values[index * 3 + c] * weight;
    }
    for (Vec4& v : out) v.w = max(v.w, 0.0f); // (negative means a lightmap)
    return true;
}

bool bakeLight(const BakeScene& scene, const BakeSettings& settings, BakedLight& out) {
    out = BakedLight{};
    if (settings.lightmapSize != 256 && settings.lightmapSize != 512 && settings.lightmapSize != 1024 && settings.lightmapSize != 2048) {
        NT_LOG_ERROR("Render", "Lightmaps cannot be %u texels large", settings.lightmapSize);
        return false;
    }
    Tracer tracer(scene, settings.bounces);
    if (!tracer.build()) return false;
    Array<Page> pages;
    placeInstances(scene, settings, out, pages);
    for (u32 i = 0; i < out.instances.size(); ++i) {
        if (out.instances[i].lightmap != kInvalidId) findSurfaces(scene.instances[i], out.instances[i], settings.lightmapSize, 1.0f / (settings.texelsPerMeter * scene.instances[i].detail), pages[out.instances[i].lightmap]);
    }
    const u32 size = settings.lightmapSize, samples = max(settings.samples, 1u);
    for (Page& page : pages) {
        jobs::parallelFor(size, 2, [&](u32 begin, u32 end) {
            for (u32 i = begin * size; i < end * size; ++i) {
                Texel& t = page.texels[i];
                if (t.weight <= 0.0f) continue;
                const Vec3 at = tracer.inFront(t.position, t.normal);
                Pcg32 random(i * 6007ull + 3);
                const f32 turnA = random.nextFloat(), turnB = random.nextFloat();
                Vec3 sum{};
                u32 backs = 0;
                for (u32 s = 0; s < samples; ++s) {
                    // Evenly spread, and different for each texel.
                    const f32 a = (static_cast<f32>(s) + turnA) / static_cast<f32>(samples), b = static_cast<f32>(s) * 0.6180339887f + turnB;
                    bool inside = false;
                    sum += tracer.radiance(at, aroundNormal(t.normal, a, b - floor(b)), random, inside);
                    backs += inside ? 1 : 0;
                }
                t.light = sum / static_cast<f32>(samples);
                for (const LightDesc& lamp : scene.lamps) {
                    if (!lamp.baked) continue;
                    const u32 rays = lamp.radius > 0.0f ? 32 : 1;
                    for (u32 s = 0; s < rays; ++s) t.light += tracer.fromLamp(lamp, at, t.normal, random) / static_cast<f32>(rays);
                }
                if (backs * 2 > samples) t.weight = 0.0f; // covered by something
            }
        }, jobs::Priority::Normal, "Lightmap");
        if (settings.denoise) smooth(page, size, 1.0f / settings.texelsPerMeter);
        spread(page, size);
        encode(page, size, out.lightmaps.emplace());
    }
    bakeProbes(tracer, scene, settings, out.probes);
    return true;
}

// --- Files ----------------------------------------------------------------------------------------------

namespace {
constexpr u32 kMagic = 0x4C42544E; // "NTBL"
constexpr u32 kVersion = 1;
} // namespace

void saveBakedLight(const BakedLight& light, Array<u8>& out) {
    BinaryWriter w;
    w.write(kMagic);
    w.write(kVersion);
    w.write(light.lightmaps.size());
    for (const Lightmap& map : light.lightmaps) {
        w.write(map.range);
        Array<u8> png;
        asset::encodePng(map.image, png);
        w.write(png.size());
        w.writeBytes(png.data(), png.size());
    }
    w.write(light.instances.size());
    for (const LightmapPlace& place : light.instances) {
        w.write(place.lightmap);
        w.write(place.scaleOffset);
    }
    const LightProbes& p = light.probes;
    w.write(p.origin);
    w.write(p.spacing);
    for (u32 c : p.counts) w.write(c);
    w.write(p.values.size());
    w.writeBytes(p.values.data(), p.values.size() * sizeof(Vec4));
    out.clear();
    out.resize(static_cast<u32>(w.size()));
    __builtin_memcpy(out.data(), w.bytes().data(), w.size());
}

bool loadBakedLight(Span<const u8> data, BakedLight& out) {
    out = BakedLight{};
    BinaryReader r(data);
    if (r.read<u32>() != kMagic || r.read<u32>() != kVersion) return false;
    const u32 maps = r.read<u32>();
    for (u32 i = 0; i < maps && !r.failed(); ++i) {
        Lightmap& map = out.lightmaps.emplace();
        map.range = r.read<f32>();
        const u32 size = r.read<u32>();
        if (r.failed() || size > data.size()) return false;
        Array<u8> png;
        png.resize(size);
        if (!r.readBytes(png.data(), size) || !asset::decodePng(png.span(), map.image) || map.image.width != map.image.height) return false;
        asset::convertImage(map.image, 4);
    }
    const u32 places = r.read<u32>();
    for (u32 i = 0; i < places && !r.failed(); ++i) {
        LightmapPlace& place = out.instances.emplace();
        place.lightmap = r.read<u32>();
        place.scaleOffset = r.read<Vec4>();
    }
    LightProbes& p = out.probes;
    p.origin = r.read<Vec3>();
    p.spacing = r.read<Vec3>();
    for (u32& c : p.counts) c = r.read<u32>();
    const u32 values = r.read<u32>();
    const u64 expected = static_cast<u64>(p.counts[0]) * p.counts[1] * p.counts[2] * 3;
    if (r.failed() || values != expected || expected * sizeof(Vec4) > data.size()) return false;
    if (values > 0 && (p.counts[0] < 2 || p.counts[1] < 2 || p.counts[2] < 2)) return false;
    p.values.resize(values);
    return r.readBytes(p.values.data(), values * sizeof(Vec4));
}

} // namespace nt::render
