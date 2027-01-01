#include <Nothonics/Runtime/MaterialFile.h>

namespace nt::runtime {

namespace {

bool readNumber(const JsonValue& v, f32& to) {
    to = static_cast<f32>(v.asNumber(static_cast<f64>(to)));
    return v.isNumber();
}

bool readFlag(const JsonValue& v, bool& to) {
    to = v.asBool(to);
    return v.isBool();
}

bool readColor(const JsonValue& v, LinearColor& to) {
    f32* const parts[] = {&to.r, &to.g, &to.b, &to.a};
    if (!v.isArray() || v.size() < 3 || v.size() > 4) return false;
    for (u32 i = 0; i < v.size(); ++i) *parts[i] = static_cast<f32>(v[i].asNumber());
    return true;
}

bool readPath(const JsonValue& v, String& to) {
    to = v.asString();
    return !to.empty();
}

constexpr const char* kDrawn[] = {"shapes", "plain", "skin", "eye", "hair"};
bool readDrawn(const JsonValue& v, render::Drawn& to) {
    for (u32 i = 0; i < 5; ++i) {
        if (v.asString() == StringView(kDrawn[i])) return to = static_cast<render::Drawn>(i), true;
    }
    return false;
}

bool readCustom(const JsonValue& v, Vec4 (&to)[4]) {
    if (!v.isArray() || v.size() > 4) return false;
    for (u32 i = 0; i < v.size(); ++i) {
        if (!v[i].isArray() || v[i].size() > 4) return false;
        for (u32 k = 0; k < v[i].size(); ++k) to[i][k] = static_cast<f32>(v[i][k].asNumber());
    }
    return true;
}

bool readCustomTextures(const JsonValue& v, MaterialFile::Custom (&to)[4]) {
    if (!v.isArray() || v.size() > 4) return false;
    for (u32 i = 0; i < v.size(); ++i) {
        if (v[i].isNull()) continue;
        to[i].data = v[i]["data"].asBool();
        if (!readPath(v[i].isString() ? v[i] : v[i]["texture"], to[i].texture)) return false;
    }
    return true;
}

} // namespace

bool readMaterialFile(Span<const u8> file, MaterialFile& material, String* error) {
    JsonDocument document;
    if (!parseAssetText(file, document, error)) return false;
    render::MaterialDesc& d = material.desc;
    for (const JsonMember& member : document.root().members()) {
        const JsonValue& v = member.value;
        const StringView key = member.key;
        bool ok = true;
        if (key == "baseColor") ok = readColor(v, d.baseColor);
        else if (key == "emissive") ok = readColor(v, d.emissive);
        else if (key == "emissiveIntensity") ok = readNumber(v, d.emissiveIntensity);
        else if (key == "metallic") ok = readNumber(v, d.metallic);
        else if (key == "roughness") ok = readNumber(v, d.roughness);
        else if (key == "normalScale") ok = readNumber(v, d.normalScale);
        else if (key == "occlusionStrength") ok = readNumber(v, d.occlusionStrength);
        else if (key == "alphaCutoff") ok = readNumber(v, d.alphaCutoff);
        else if (key == "uvScale") ok = readNumber(v, d.uvScale);
        else if (key == "displacement") ok = readNumber(v, d.displacement);
        else if (key == "alphaTest") ok = readFlag(v, d.alphaTest);
        else if (key == "transparent") ok = readFlag(v, d.transparent);
        else if (key == "unlit") ok = readFlag(v, d.unlit);
        else if (key == "doubleSided") ok = readFlag(v, d.doubleSided);
        else if (key == "leaf") ok = readFlag(v, d.leaf);
        else if (key == "plant") ok = readFlag(v, d.plant);
        else if (key == "ground") ok = readFlag(v, d.ground);
        else if (key == "baseColorTexture") ok = readPath(v, material.baseColor);
        else if (key == "emissiveTexture") ok = readPath(v, material.emissive);
        else if (key == "normalTexture") ok = readPath(v, material.normal);
        else if (key == "metalRoughTexture") ok = readPath(v, material.metalRough);
        else if (key == "tuftTexture") ok = readPath(v, material.tufts);
        else if (key == "drawn") ok = readDrawn(v, d.drawn);
        else if (key == "shader") ok = readPath(v, material.shader);
        else if (key == "custom") ok = readCustom(v, d.custom);
        else if (key == "customTextures") ok = readCustomTextures(v, material.custom);
        else if (key != "version") {
            MaterialFile::Other& other = material.others.emplace();
            other.key = key;
            JsonWriter writer(other.json);
            writeJson(writer, v);
        }
        if (ok) continue;
        if (error) *error = String::format("\"%.*s\" has a value of the wrong kind", static_cast<int>(key.size()), key.data());
        return false;
    }
    return true;
}

void writeMaterialFile(const MaterialFile& material, String& text) {
    const render::MaterialDesc& d = material.desc;
    const render::MaterialDesc usual;
    JsonWriter writer(text, true);
    const auto number = [&](const char* key, f32 value, f32 other) {
        if (value != other) writer.key(key).number(value);
    };
    const auto flag = [&](const char* key, bool value) {
        if (value) writer.key(key).boolean(true);
    };
    const auto path = [&](const char* key, const String& value) {
        if (!value.empty()) writer.key(key).string(value);
    };
    const auto color = [&](const char* key, const LinearColor& c, const LinearColor& other) {
        if (c.r == other.r && c.g == other.g && c.b == other.b && c.a == other.a) return;
        writer.key(key).beginArray(true).number(c.r).number(c.g).number(c.b);
        if (c.a != 1.0f) writer.number(c.a);
        writer.endArray();
    };
    writer.beginObject();
    for (const MaterialFile::Other& other : material.others) {
        JsonDocument value;
        if (value.parse(other.json)) writeJson(writer.key(other.key), value.root());
    }
    color("baseColor", d.baseColor, usual.baseColor);
    path("baseColorTexture", material.baseColor);
    number("metallic", d.metallic, usual.metallic);
    number("roughness", d.roughness, usual.roughness);
    path("metalRoughTexture", material.metalRough);
    number("occlusionStrength", d.occlusionStrength, usual.occlusionStrength);
    path("normalTexture", material.normal);
    number("normalScale", d.normalScale, usual.normalScale);
    number("uvScale", d.uvScale, usual.uvScale);
    color("emissive", d.emissive, usual.emissive);
    path("emissiveTexture", material.emissive);
    path("tuftTexture", material.tufts);
    number("emissiveIntensity", d.emissiveIntensity, usual.emissiveIntensity);
    flag("alphaTest", d.alphaTest);
    number("alphaCutoff", d.alphaCutoff, usual.alphaCutoff);
    flag("transparent", d.transparent);
    flag("unlit", d.unlit);
    flag("doubleSided", d.doubleSided);
    flag("leaf", d.leaf);
    flag("plant", d.plant);
    flag("ground", d.ground);
    if (d.drawn != usual.drawn) writer.key("drawn").string(kDrawn[static_cast<u32>(d.drawn)]);
    path("shader", material.shader);
    const auto used = [](const Vec4& v) { return v.x != 0.0f || v.y != 0.0f || v.z != 0.0f || v.w != 0.0f; };
    u32 numbers = 4;
    while (numbers > 0 && !used(d.custom[numbers - 1])) --numbers;
    if (numbers > 0) {
        writer.key("custom").beginArray(true);
        for (u32 i = 0; i < numbers; ++i) {
            writer.beginArray(true);
            for (u32 k = 0; k < 4; ++k) writer.number(d.custom[i][k]);
            writer.endArray();
        }
        writer.endArray();
    }
    u32 textures = 4;
    while (textures > 0 && material.custom[textures - 1].texture.empty()) --textures;
    if (textures > 0) {
        writer.key("customTextures").beginArray();
        for (u32 i = 0; i < textures; ++i) {
            const MaterialFile::Custom& c = material.custom[i];
            if (c.texture.empty()) writer.null();
            else if (c.data) writer.beginObject().key("texture").string(c.texture).key("data").boolean(true).endObject();
            else writer.string(c.texture);
        }
        writer.endArray();
    }
    number("displacement", d.displacement, usual.displacement);
    writer.endObject();
    text += "\n";
}

bool readShaderInputs(Span<const u8> file, ShaderInputs& inputs) {
    JsonDocument document;
    if (!isAssetText(file) || !parseAssetText(file, document)) return false;
    const JsonValue& named = document.root()["inputs"];
    const JsonValue &numbers = named["numbers"], &textures = named["textures"];
    for (u32 i = 0; i < min(numbers.size(), 16u); ++i) inputs.numbers[i] = numbers[i].asString();
    for (u32 i = 0; i < min(textures.size(), 4u); ++i) inputs.textures[i] = textures[i].asString();
    return numbers.size() + textures.size() > 0;
}

} // namespace nt::runtime
