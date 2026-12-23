#include <Nothonics/Core/Compression.h>
#include <Nothonics/Core/HashMap.h>
#include <Nothonics/Core/Number.h>
#include <Nothonics/Core/Utility.h>
#include <Nothonics/Geometry/Formats.h>
#include <Nothonics/Math/Scalar.h>

// 3MF: a ZIP file with an XML file in it. After the 3MF Core Specification 1.3 and its Materials Extension.

namespace nt::geometry {

namespace {

constexpr u32 kMostText = 1u << 29; // bytes of XML

u32 read16(const u8* p) { return static_cast<u32>(p[0]) | static_cast<u32>(p[1]) << 8; }
u32 read32(const u8* p) { return read16(p) | read16(p + 2) << 16; }

// The file whose name ends like this. ZIP files list their contents at their end.
bool unzip(Span<const u8> file, StringView ending, Array<u8>& out) {
    constexpr usize kEnd = 22, kEntry = 46, kLocal = 30;
    if (file.size() < kEnd) return false;
    usize end = file.size() - kEnd;
    for (const usize last = end > 65535 ? end - 65535 : 0; read32(file.data() + end) != 0x06054B50; --end) {
        if (end == last) return false;
    }
    const u32 count = read16(file.data() + end + 10);
    usize at = read32(file.data() + end + 16);
    for (u32 i = 0; i < count; ++i) {
        if (at + kEntry > file.size() || read32(file.data() + at) != 0x02014B50) return false;
        const u8* const entry = file.data() + at;
        const u32 method = read16(entry + 10), packed = read32(entry + 20), size = read32(entry + 24), nameSize = read16(entry + 28);
        const usize local = read32(entry + 42);
        if (at + kEntry + nameSize > file.size()) return false;
        const StringView name(reinterpret_cast<const char*>(entry + kEntry), nameSize);
        at += kEntry + nameSize + read16(entry + 30) + read16(entry + 32);
        if (!name.endsWith(ending)) continue;
        if (local + kLocal > file.size() || read32(file.data() + local) != 0x04034B50) return false;
        const usize data = local + kLocal + read16(file.data() + local + 26) + read16(file.data() + local + 28);
        if (data > file.size() || packed > file.size() - data || size > kMostText) return false;
        const Span<const u8> content(file.data() + data, packed);
        if (method == 8) return inflate(content, out, size) && out.size() == size;
        if (method != 0) return false;
        out.clear();
        out.resize(packed);
        for (u32 k = 0; k < packed; ++k) out[k] = content[k];
        return true;
    }
    return false;
}

// Goes through the tags of an XML file, one after the other.
class Tags {
public:
    explicit Tags(StringView text) : m_text(text) {}

    StringView name; // without its namespace
    bool closing = false; // </name>
    bool empty = false;   // <name/>

    bool next() {
        for (;;) {
            const usize open = m_text.find('<', m_at);
            if (open == StringView::kNotFound || open + 1 >= m_text.size()) return false;
            if (m_text.substr(open, 4) == "<!--") {
                const usize end = m_text.find("-->", open);
                if (end == StringView::kNotFound) return false;
                m_at = end + 3;
                continue;
            }
            usize end = open + 1;
            for (char quote = 0; end < m_text.size() && (quote != 0 || m_text[end] != '>'); ++end) {
                const char c = m_text[end];
                if (quote != 0) quote = c == quote ? '\0' : quote;
                else if (c == '"' || c == '\'') quote = c;
            }
            if (end >= m_text.size()) return false;
            m_at = end + 1;
            StringView tag = m_text.substr(open + 1, end - open - 1);
            if (tag.empty() || tag[0] == '?' || tag[0] == '!') continue;
            closing = tag[0] == '/', empty = tag.back() == '/';
            if (closing) tag = tag.substr(1);
            if (empty) tag = tag.removeSuffix(1);
            usize size = 0;
            while (size < tag.size() && !space(tag[size])) ++size;
            name = tag.substr(0, size), m_rest = tag.substr(size);
            if (const usize colon = name.find(':'); colon != StringView::kNotFound) name = name.substr(colon + 1);
            return true;
        }
    }
    StringView attribute(StringView key) const {
        usize i = 0;
        while (i < m_rest.size()) {
            while (i < m_rest.size() && space(m_rest[i])) ++i;
            const usize start = i;
            while (i < m_rest.size() && m_rest[i] != '=') ++i;
            const StringView found = m_rest.substr(start, i - start).trimmed();
            while (i < m_rest.size() && m_rest[i] != '"' && m_rest[i] != '\'') ++i;
            if (i >= m_rest.size()) break;
            const usize end = m_rest.find(m_rest[i], i + 1);
            if (end == StringView::kNotFound) break;
            if (found == key) return m_rest.substr(i + 1, end - i - 1);
            i = end + 1;
        }
        return {};
    }
    u32 number(StringView key, u32 fallback = kMaxU32) const {
        u32 value;
        return parseU32(attribute(key), value) ? value : fallback;
    }

private:
    static bool space(char c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n'; }

    StringView m_text, m_rest;
    usize m_at = 0;
};

LinearColor colorOf(StringView text) { // #RRGGBB or #RRGGBBAA
    u32 value = 0;
    if (text.size() < 7 || !parseU32(text.substr(1, 6), value, 16)) return {0.6f, 0.6f, 0.6f, 1};
    LinearColor color = colorFromHex(value);
    if (u32 alpha; text.size() >= 9 && parseU32(text.substr(7, 2), alpha, 16)) color.a = static_cast<f32>(alpha) / 255.0f;
    return color;
}

String plain(StringView text) { // the five characters that XML spells out
    static constexpr StringView kSpelled[] = {"&amp;", "&lt;", "&gt;", "&quot;", "&apos;"};
    static constexpr char kMeant[] = {'&', '<', '>', '"', '\''};
    String out;
    for (usize i = 0; i < text.size(); ++i) {
        char c = text[i];
        for (u32 k = 0; k < 5 && text[i] == '&'; ++k) {
            if (text.substr(i, kSpelled[k].size()) != kSpelled[k]) continue;
            c = kMeant[k], i += kSpelled[k].size() - 1;
            break;
        }
        out.append(StringView(&c, 1));
    }
    return out;
}

// 3MF has z up; here it is y, and what was in front (-y) looks along +z.
Vec3 turned(Vec3 p) { return {p.x, p.z, -p.y}; }

struct Reader {
    ModelData& out;
    f32 unit = 0.001f;
    HashMap<u64, u32> materials; // by group and index
    HashMap<u32, i32> meshes;    // by object
    struct Component {
        u32 object;
        Mat4 place;
    };
    HashMap<u32, u32> assemblies; // by object: in `components`
    Array<Array<Component>> components;
    HashMap<u32, String> names;

    u32 material(u32 group, u32 index) {
        if (const u32* const found = materials.find(static_cast<u64>(group) << 32 | index)) return *found;
        if (const u32* const usual = materials.find(kMaxU64)) return *usual;
        MaterialInfo& made = out.materials.emplace();
        made.name = "Default", made.baseColor = {0.6f, 0.6f, 0.6f, 1}, made.metallic = 0.0f, made.roughness = 0.5f;
        materials.insert(kMaxU64, out.materials.size() - 1);
        return out.materials.size() - 1;
    }
    void color(u32 group, u32 index, StringView name, StringView value) {
        MaterialInfo made;
        made.name = plain(name), made.baseColor = colorOf(value), made.metallic = 0.0f, made.roughness = 0.5f;
        if (made.name.empty()) made.name = String(value);
        if (made.baseColor.a < 1.0f) made.alphaMode = AlphaMode::Blend;
        out.materials.push(nt::move(made));
        materials.insert(static_cast<u64>(group) << 32 | index, out.materials.size() - 1);
    }
    Mat4 transform(StringView text) const {
        f32 m[12] = {1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0};
        usize at = 0;
        for (f32& value : m) {
            while (at < text.size() && text[at] == ' ') ++at;
            const usize from = at;
            while (at < text.size() && text[at] != ' ') ++at;
            if (from == at || !parseF32(text.substr(from, at - from), value)) break;
        }
        // Where the axes go, and the origin; then the same with y up. The y of here is the z of there, and z the other way of y.
        const Vec3 x = turned({m[0], m[1], m[2]}), y = turned({m[6], m[7], m[8]}), z = -turned({m[3], m[4], m[5]}), at0 = turned({m[9], m[10], m[11]}) * unit;
        return Mat4::fromMat3(Mat3::fromColumns(x, y, z), at0);
    }
    bool mesh(Tags& tags, u32 object, u32 group, u32 index) {
        struct Corner {
            u32 a, b, c, material;
        };
        Array<Vec3> places;
        Array<u32> same; // vertices at one place are one
        HashMap<u64, u32> known;
        Array<Corner> triangles;
        Mesh made;
        while (tags.next()) {
            if (tags.name == "mesh" && tags.closing) break;
            if (tags.closing) continue;
            if (tags.name == "vertex") {
                Vec3 p;
                if (!parseF32(tags.attribute("x"), p.x) || !parseF32(tags.attribute("y"), p.y) || !parseF32(tags.attribute("z"), p.z)) return false;
                if (abs(p.x) > 1e7f || abs(p.y) > 1e7f || abs(p.z) > 1e7f) return false;
                // To a thousandth of the unit
                const auto grid = [](f32 v) { return static_cast<u64>(static_cast<i64>(floor(v * 1000.0f + 0.5f)) + (i64{1} << 40)); };
                const u64 key = grid(p.x) * 0x9E3779B97F4A7C15ull ^ grid(p.y) * 0xC2B2AE3D27D4EB4Full ^ grid(p.z) * 0x165667B19E3779F9ull;
                const u32 at = made.positions.size();
                const u32* const before = known.find(key);
                if (before && lengthSquared(places[*before] - p) < 4e-6f) {
                    same.push(*before);
                } else {
                    known.insert(key, at);
                    same.push(at), places.push(p), made.positions.push(turned(p) * unit);
                }
            } else if (tags.name == "triangle") {
                const u32 own = tags.number("pid", group), first = tags.number("p1", index);
                const Corner corner{tags.number("v1"), tags.number("v2"), tags.number("v3"), material(own, first)};
                if (corner.a >= same.size() || corner.b >= same.size() || corner.c >= same.size()) return false;
                if (same[corner.a] != same[corner.b] && same[corner.b] != same[corner.c] && same[corner.c] != same[corner.a]) triangles.push({same[corner.a], same[corner.b], same[corner.c], corner.material});
            }
        }
        if (triangles.empty()) return true;
        for (u32 m = 0; m < out.materials.size(); ++m) {
            const u32 from = made.indices.size();
            for (const Corner& t : triangles) {
                if (t.material == m) made.indices.pushAll(t.a, t.b, t.c);
            }
            if (made.indices.size() > from) made.submeshes.push({from, made.indices.size() - from, m});
        }
        generateNormals(made, 0.6f); // it has none of its own
        meshes.insert(object, static_cast<i32>(out.meshes.size()));
        out.meshes.push(nt::move(made));
        return true;
    }
    i32 place(u32 object, const Mat4& where, i32 parent, u32 depth) {
        const i32* const shape = meshes.find(object);
        const u32* const parts = assemblies.find(object);
        if ((!shape && !parts) || depth > 16 || out.nodes.size() > 100000) return -1;
        const i32 index = static_cast<i32>(out.nodes.size());
        NodeInfo& node = out.nodes.emplace();
        if (const String* const name = names.find(object)) node.name = *name;
        node.parent = parent, node.local = where, node.mesh = shape ? *shape : -1;
        if (parts) {
            for (const Component& part : components[*parts]) {
                const i32 child = place(part.object, part.place, index, depth + 1);
                if (child >= 0) out.nodes[static_cast<u32>(index)].children.push(child);
            }
        }
        return index;
    }
};

} // namespace

bool import3mf(Span<const u8> file, ModelData& out, String* error) {
    const auto fails = [&](const char* why) {
        if (error) *error = why;
        out = {};
        return false;
    };
    Array<u8> content;
    if (!unzip(file, "3dmodel.model", content)) return fails("not a 3MF file, or a damaged one");
    out = {};
    Reader reader{out, 0.001f, {}, {}, {}, {}, {}};
    Tags tags({reinterpret_cast<const char*>(content.data()), content.size()});
    u32 group = kMaxU32, index = 0;    // of colors
    u32 object = kMaxU32, objectGroup = kMaxU32, objectIndex = 0;
    while (tags.next()) {
        if (tags.closing) {
            if (tags.name == "basematerials" || tags.name == "colorgroup") group = kMaxU32;
            else if (tags.name == "object") object = kMaxU32;
            continue;
        }
        if (tags.name == "model") {
            static constexpr struct {
                StringView name;
                f32 meters;
            } kUnits[] = {{"micron", 1e-6f}, {"millimeter", 1e-3f}, {"centimeter", 1e-2f}, {"inch", 0.0254f}, {"foot", 0.3048f}, {"meter", 1.0f}};
            for (const auto& unit : kUnits) {
                if (tags.attribute("unit") == unit.name) reader.unit = unit.meters;
            }
        } else if (tags.name == "basematerials" || tags.name == "colorgroup") {
            group = tags.number("id"), index = 0;
        } else if (tags.name == "base" && group != kMaxU32) {
            reader.color(group, index++, tags.attribute("name"), tags.attribute("displaycolor"));
        } else if (tags.name == "color" && group != kMaxU32) {
            reader.color(group, index++, {}, tags.attribute("color"));
        } else if (tags.name == "object") {
            object = tags.number("id"), objectGroup = tags.number("pid"), objectIndex = tags.number("pindex", 0);
            if (object == kMaxU32) return fails("an object without a number");
            if (const StringView name = tags.attribute("name"); !name.empty()) reader.names.insert(object, plain(name));
        } else if (tags.name == "mesh" && object != kMaxU32 && !tags.empty) {
            if (!reader.mesh(tags, object, objectGroup, objectIndex)) return fails("a damaged mesh");
        } else if (tags.name == "component" && object != kMaxU32) {
            const u32* parts = reader.assemblies.find(object);
            if (!parts) {
                reader.components.emplace();
                reader.assemblies.insert(object, reader.components.size() - 1);
                parts = reader.assemblies.find(object);
            }
            reader.components[*parts].push({tags.number("objectid"), reader.transform(tags.attribute("transform"))});
        } else if (tags.name == "item") {
            const i32 node = reader.place(tags.number("objectid"), reader.transform(tags.attribute("transform")), -1, 0);
            if (node >= 0) out.roots.push(node);
        }
    }
    if (out.meshes.empty() || out.roots.empty()) return fails("there is nothing in it");
    return true;
}

} // namespace nt::geometry
