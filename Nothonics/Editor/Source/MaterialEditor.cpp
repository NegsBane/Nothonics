#include <Nothonics/Editor/MaterialEditor.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Platform/FileSystem.h>
#include <Nothonics/Platform/Path.h>
#include <Nothonics/Platform/Process.h>

namespace nt::editor {

using platform::Key;
using runtime::MaterialFile;
using runtime::PrimitiveShape;

static constexpr u64 kMerge = 0x4D61746500000000ull;

String newMaterial() {
    MaterialFile material;
    material.desc.baseColor = {0.6f, 0.6f, 0.6f, 1};
    String text;
    runtime::writeMaterialFile(material, text);
    return text;
}

MaterialEditor::~MaterialEditor() = default;
void MaterialEditor::dispose() { deleteObject(heapAllocator(), this); }

bool MaterialEditor::read(Span<const u8> file, String* error) {
    State state;
    if (!runtime::readMaterialFile(file, state, error)) return false;
    m_history.reset(move(state));
    ++m_version;
    m_inputsOf.clear();
    return true;
}

bool MaterialEditor::write(Array<u8>& file, String*) {
    String text;
    runtime::writeMaterialFile(material(), text);
    file.resize(text.size());
    __builtin_memcpy(file.data(), text.data(), text.size());
    return true;
}

void MaterialEditor::change(const MaterialFile& next, StringView label, u64 merge) {
    m_history.push(State(next), label, merge);
    ++m_version;
}

void MaterialEditor::undo() {
    if (m_history.undo()) ++m_version;
}

void MaterialEditor::redo() {
    if (m_history.redo()) ++m_version;
}

// --- On the stage ------------------------------------------------------------------------------------------------------------------

Aabb MaterialEditor::bounds() const {
    const runtime::Model* const model = m_shape == MaterialShape::Model ? m_modelAsset.get() : nullptr;
    if (model) return model->bounds();
    return {{-0.6f, 0, -0.6f}, {0.6f, 1.2f, 0.6f}};
}

void MaterialEditor::placeSun() { m_stage.turnSun(m_sunYaw * kDegreesToRadians, -m_sunHeight * kDegreesToRadians); }

void MaterialEditor::makeThing() {
    ecs::World& world = m_stage.world();
    if (world.alive(m_entity)) world.destroyRecursive(m_entity);
    m_modelAsset = {};
    if (m_shape == MaterialShape::Model && !m_model.empty()) {
        m_modelAsset = m_stage.engine().assets().load<runtime::Model>(m_model.view());
        m_entity = world.create(ecs::LocalTransform{}, runtime::ModelAsset(m_modelAsset));
    } else {
        struct Thing {
            PrimitiveShape shape;
            Vec3 size;
        };
        static constexpr Thing things[] = {
            {PrimitiveShape::Sphere, {1.2f, 1.2f, 1.2f}}, {PrimitiveShape::Box, {1, 1, 1}},          {PrimitiveShape::Cylinder, {0.9f, 1.2f, 0.9f}},
            {PrimitiveShape::Torus, {1.4f, 0.45f, 1.4f}}, {PrimitiveShape::Box, {1.2f, 1.2f, 0.02f}}, {PrimitiveShape::Sphere, {1.2f, 1.2f, 1.2f}},
        };
        const Thing& thing = things[static_cast<u32>(m_shape)];
        runtime::Primitive body;
        body.shape = thing.shape;
        body.size = thing.size;
        m_entity = world.create(ecs::LocalTransform{Transform::fromTranslation({0, thing.size.y * 0.5f, 0})}, body);
    }
}

void MaterialEditor::show() {
    makeThing();
    runtime::Primitive floor;
    floor.size = {8, 0.1f, 8};
    floor.visible = m_hasFloor;
    m_floor = m_stage.world().create(ecs::LocalTransform{Transform::fromTranslation({0, -0.05f, 0})}, floor);
    m_seenVersion = 0;
    m_seenAssets = 0;
    if (!m_stage.headless()) m_id = m_stage.engine().scene().addMaterial({});
    placeSun();
}

void MaterialEditor::hide() {
    ecs::World& world = m_stage.world();
    if (world.alive(m_entity)) world.destroyRecursive(m_entity);
    if (world.alive(m_floor)) world.destroy(m_floor);
    m_entity = m_floor = {};
    m_stage.update(0.0); // which lets go of the material
    if (m_id != render::kInvalidId) m_stage.engine().scene().removeMaterial(m_id);
    m_id = render::kInvalidId;
    m_baseColor = m_emissive = m_colors[0] = m_colors[1] = {};
    m_normal = m_metalRough = m_tufts = m_data[0] = m_data[1] = {};
    m_shader = {};
    m_modelAsset = {};
    m_stage.turnSun(-0.35f, -0.75f);
}

void MaterialEditor::showOn(MaterialShape shape, StringView model) {
    m_shape = shape;
    if (!model.empty()) m_model = model;
    if (m_entity.isNull()) return;
    makeThing();
}

void MaterialEditor::loadAssets() {
    asset::AssetManager& assets = m_stage.engine().assets();
    const MaterialFile& m = material();
    const auto fit = [&]<typename T>(asset::AssetHandle<T>& handle, const String& reference) {
        const String file = reference.empty() ? String() : assetOf(reference);
        if (handle.path() == file.view()) return;
        if (file.empty()) handle = {};
        else handle = assets.load<T>(file.view());
    };
    fit(m_baseColor, m.baseColor);
    fit(m_emissive, m.emissive);
    fit(m_normal, m.normal);
    fit(m_metalRough, m.metalRough);
    fit(m_tufts, m.tufts);
    fit(m_shader, m.shader);
    for (u32 i = 0; i < 2; ++i) {
        fit(m_colors[i], m.custom[i].data ? String() : m.custom[i].texture);
        fit(m_data[i], m.custom[i].data ? m.custom[i].texture : String());
    }
}

// Models have several parts, which take their own materials when they appear.
void MaterialEditor::giveTo(ecs::Entity entity) {
    ecs::World& world = m_stage.world();
    const auto give = [&]<typename T>(const T* seen) {
        if (!seen || (seen->materials.size() == 1 && seen->materials[0] == m_id)) return;
        Array<render::MaterialId>& materials = world.getMut<T>(entity)->materials;
        materials.clear();
        materials.push(m_id);
    };
    give(world.get<runtime::MeshRenderer>(entity));
    give(world.get<runtime::SkinnedMeshRenderer>(entity));
    for (const ecs::Entity child : ecs::childrenOf(world, entity)) giveTo(child);
}

void MaterialEditor::update(f64) {
    if (m_stage.headless() || m_id == render::kInvalidId) return;
    if (m_seenVersion != m_version) loadAssets();
    u64 seen = 1; // changes when one of them comes
    const auto look = [&](const auto& handle) { seen = seen * 31 + handle.version() * 2 + (handle.get() ? 1 : 0); };
    look(m_baseColor), look(m_emissive), look(m_normal), look(m_metalRough), look(m_tufts), look(m_shader);
    for (u32 i = 0; i < 2; ++i) look(m_colors[i]), look(m_data[i]);
    if (m_seenVersion != m_version || m_seenAssets != seen) {
        m_seenVersion = m_version;
        m_seenAssets = seen;
        const auto id = [](const auto& texture) { return texture.get() ? texture.get()->id : render::kNoTexture; };
        render::MaterialDesc desc = material().desc;
        desc.baseColorTexture = id(m_baseColor);
        desc.emissiveTexture = id(m_emissive);
        desc.normalTexture = id(m_normal);
        desc.metalRoughTexture = id(m_metalRough);
        desc.tuftTexture = id(m_tufts);
        for (u32 i = 0; i < 2; ++i) desc.customTextures[i] = m_data[i] ? id(m_data[i]) : id(m_colors[i]);
        if (m_shader.get()) desc.shader = m_shader.get()->material;
        m_stage.engine().scene().setMaterial(m_id, desc);
    }
    giveTo(m_entity);
}

// --- The mouse and the keyboard ---------------------------------------------------------------------------------------------------------

bool MaterialEditor::press(Vec2 mouse, u8 modifiers) {
    m_mouse = mouse;
    m_turnsLight = modifiers & platform::kModifierShift;
    return true;
}

void MaterialEditor::drag(Vec2 mouse, u8) {
    const Vec2 step = mouse - m_mouse;
    m_mouse = mouse;
    if (!m_turnsLight) return view.orbit(step);
    m_sunYaw += step.x * 0.4f / view.scale;
    if (m_sunYaw > 180.0f) m_sunYaw -= 360.0f;
    if (m_sunYaw < -180.0f) m_sunYaw += 360.0f;
    m_sunHeight = clamp(m_sunHeight - step.y * 0.3f / view.scale, -20.0f, 90.0f);
    placeSun();
}

bool MaterialEditor::key(Key key, u8 modifiers) {
    if (modifiers & (platform::kModifierControl | platform::kModifierAlt | platform::kModifierShift)) return false;
    if (key < Key::Num1 || key > Key::Num6) return false;
    const u32 chosen = static_cast<u32>(key) - static_cast<u32>(Key::Num1);
    if (static_cast<MaterialShape>(chosen) == MaterialShape::Model && m_model.empty()) return m_work.say("Choose a model first, under \"Shown on\""), true;
    showOn(static_cast<MaterialShape>(chosen));
    return true;
}

// --- What the user sees ---------------------------------------------------------------------------------------------------------------------

void MaterialEditor::overlay(ui::Context& ui, ui::DrawList& list) {
    const ui::TextStyle style{ui.fontFamily(), 13.0f * view.scale};
    const Vec2 at{view.rect.min.x + 8.0f * view.scale, view.rect.max.y - 24.0f * view.scale};
    const char* const text = "Drag to go around it, with Shift to turn the light";
    list.text(at + Vec2{view.scale}, style, text, ui::Color::hex(0x000000, 160));
    list.text(at, style, text, ui.style().text);
}

namespace {

struct Preset {
    const char* name;
    LinearColor color;
    f32 metallic, roughness;
    f32 glow = 0.0f; // in the color
};
constexpr Preset kPresets[] = {
    {"Paint", {0.45f, 0.06f, 0.04f, 1}, 0, 0.35f},     {"Plastic", {0.05f, 0.18f, 0.5f, 1}, 0, 0.45f}, {"Rubber", {0.02f, 0.02f, 0.02f, 1}, 0, 0.9f},
    {"Plaster", {0.75f, 0.73f, 0.7f, 1}, 0, 0.95f},    {"Steel", {0.56f, 0.57f, 0.58f, 1}, 1, 0.35f},  {"Chrome", {0.55f, 0.55f, 0.55f, 1}, 1, 0.04f},
    {"Gold", {1.0f, 0.77f, 0.34f, 1}, 1, 0.25f},       {"Copper", {0.95f, 0.64f, 0.54f, 1}, 1, 0.3f},  {"Glass", {0.8f, 0.9f, 0.9f, 0.15f}, 0, 0.03f},
    {"Lamp", {1.0f, 0.75f, 0.4f, 1}, 0, 0.5f, 15000.0f},
};

constexpr StringView kPictures = ".png .jpg .jpeg .tga .bmp .hdr .dds .ktx2";

} // namespace

bool MaterialEditor::findPictures(MaterialFile& found) const {
    if (found.baseColor.empty()) return false;
    const String color = assetOf(found.baseColor);
    const auto lowerCase = [](StringView text) {
        String result;
        for (const char c : text) result += c >= 'A' && c <= 'Z' ? static_cast<char>(c + 32) : c;
        return result;
    };
    static constexpr StringView colors[] = {"_basecolor", "_albedo", "_diffuse", "_color", "_diff", "_col"};
    static constexpr StringView normals[] = {"_n", "_normal", "_nrm", "_nor", "_nor_gl", "_normalgl"};
    static constexpr StringView packed[] = {"_orm", "_arm", "_mr", "_metalrough", "_metallicroughness"};
    static constexpr StringView glows[] = {"_emissive", "_emission", "_glow", "_e"};
    const String lower = lowerCase(color.view().removeSuffix(platform::pathExtension(color).size()));
    StringView base = lower.view();
    for (const StringView& end : colors) {
        if (!base.endsWith(end)) continue;
        base = base.removeSuffix(end.size());
        break;
    }
    bool any = false;
    Array<StringView> files;
    m_work.files.find(kPictures, {}, files);
    for (const StringView file : files) {
        const String name = lowerCase(file);
        if (!name.view().startsWith(base)) continue;
        const StringView rest = name.view().removeSuffix(platform::pathExtension(name).size()).removePrefix(base.size());
        const auto take = [&](Span<const StringView> endings, String& to) {
            if (!to.empty()) return;
            for (const StringView& end : endings) {
                if (rest != end) continue;
                to = "@";
                to += file;
                any = true;
            }
        };
        take(normals, found.normal);
        take(packed, found.metalRough);
        take(glows, found.emissive);
    }
    return any;
}

bool MaterialEditor::makeShader(String* error) {
    const StringView own = platform::pathStem(path());
    String name(own);
    for (u32 i = 2; m_work.files.has(String::format("Shaders/%s.shader", name.cStr())) || m_work.files.has(String::format("Shaders/%s.slang", name.cStr())); ++i) name = String::format("%.*s%u", static_cast<int>(own.size()), own.data(), i);
    const String code = String::format("Shaders/%s.slang", name.cStr()), description = String::format("Shaders/%s.shader", name.cStr());
    static constexpr StringView kCode =
        "// Saving this file shows it at once. Render/Material.slang of the engine says what else there is: moving vertices, for example.\n"
        "// custom0: stripes across the texture coordinates, their speed\n"
        "#define NT_MATERIAL_SURFACE 1\n"
        "#include \"Render/Material.slang\"\n"
        "\n"
        "// After the color, the pictures and all else in the material; light and shadows follow.\n"
        "void materialPixel(inout Surface s, MaterialInput input) {\n"
        "    const float4 look = input.material.custom0;\n"
        "    const float stripe = 0.5 + 0.5 * sin((input.uv.y * look.x + input.time * look.y) * 2.0 * 3.14159265);\n"
        "    s.albedo *= lerp(1.0, 0.25, smoothstep(0.4, 0.6, stripe));\n"
        "}\n";
    const String text = String::format("{\n    \"source\": \"@%s\",\n    \"material\": true,\n    \"inputs\": {\"numbers\": [\"Stripes\", \"Speed\"]}\n}\n", code.cStr());
    const auto put = [&](const String& to, StringView contents) {
        const String full = platform::pathJoin(m_work.folder(), to);
        platform::createDirectory(String(platform::pathParent(full)).cStr());
        if (platform::writeFileAtomic(full.cStr(), contents.data(), contents.size()) == platform::FileError::None) return true;
        if (error) *error = String::format("%s cannot be written", to.cStr());
        return false;
    };
    if (!put(code, kCode) || !put(description, text)) return false;
    m_work.files.read(m_work.folder());
    MaterialFile next = material();
    next.shader = String::format("@%s", description.cStr());
    next.desc.custom[0] = {8, 0.2f, 0, 0};
    change(next, "New shader");
    return true;
}

void MaterialEditor::surfacePanel(ui::Context& ui, MaterialFile& next, bool& changed) {
    render::MaterialDesc& d = next.desc;
    changed |= ui.colorEdit("Color", d.baseColor);
    if (pickFile(ui, "Color picture", next.baseColor, kPictures)) {
        // The numbers are for materials without pictures: they would darken it.
        if (material().baseColor.empty() && !next.baseColor.empty()) d.baseColor = {1, 1, 1, d.baseColor.a};
        changed = true;
    }
    MaterialFile found = next;
    if (!next.baseColor.empty() && (next.normal.empty() || next.metalRough.empty() || next.emissive.empty()) && findPictures(found)) {
        if (ui.button("Take the pictures that belong to it")) {
            if (next.metalRough.empty() && !found.metalRough.empty()) found.desc.metallic = found.desc.roughness = 1.0f;
            if (next.emissive.empty() && !found.emissive.empty() && d.emissive.r + d.emissive.g + d.emissive.b == 0.0f) found.desc.emissive = {1, 1, 1, 1};
            next = found;
            changed = true;
        }
        ui.tooltip("Pictures beside it, with the same name and _normal, _orm or _emissive at the end");
    }
    changed |= ui.slider("Metal", d.metallic, 0.0f, 1.0f);
    changed |= ui.slider("Roughness", d.roughness, 0.0f, 1.0f);
    if (pickFile(ui, "Metal, roughness", next.metalRough, kPictures)) {
        if (material().metalRough.empty() && !next.metalRough.empty()) d.metallic = d.roughness = 1.0f;
        changed = true;
    }
    ui.tooltip("A picture with the roughness in green, metal in blue, and in red how much light reaches the place");
    if (!next.metalRough.empty()) changed |= ui.slider("Dark corners", d.occlusionStrength, 0.0f, 1.0f);
    changed |= pickFile(ui, "Normal map", next.normal, kPictures);
    if (!next.normal.empty()) changed |= ui.slider("Its strength", d.normalScale, 0.0f, 4.0f);
    changed |= pickFile(ui, "Tufts of hair", next.tufts, kPictures);
    ui.tooltip("For drawn art styles: how light each tuft of fur is in red, chance in green, the lines at their points in blue");
    changed |= ui.drag("Repeat pictures", d.uvScale, max(d.uvScale, 0.1f) * 0.01f, 0.001f, 10000.0f, "%.3g x");
}

void MaterialEditor::lookPanel(ui::Context& ui, MaterialFile& next, bool& changed) {
    render::MaterialDesc& d = next.desc;
    if (ui.section("Glow", d.emissive.r + d.emissive.g + d.emissive.b > 0.0f)) {
        changed |= ui.colorEdit("Glow", d.emissive);
        changed |= ui.drag("Brightness", d.emissiveIntensity, max(d.emissiveIntensity, 1.0f) * 0.01f, 0.0f, 1e7f, "%.4g cd/m2");
        ui.tooltip("White paper in the sun has about 30000, a lamp in the evening 5000");
        if (pickFile(ui, "Glow picture", next.emissive, kPictures)) {
            if (d.emissive.r + d.emissive.g + d.emissive.b == 0.0f) d.emissive = {1, 1, 1, 1};
            changed = true;
        }
    }
    if (!ui.section("Transparency", d.transparent || d.alphaTest)) return;
    static constexpr StringView kinds[] = {"Solid", "With holes", "See-through"};
    u32 kind = d.transparent ? 2 : d.alphaTest ? 1 : 0;
    if (ui.combo("Kind", kind, kinds)) {
        d.alphaTest = kind == 1;
        d.transparent = kind == 2;
        if (kind == 2 && d.baseColor.a >= 1.0f && next.baseColor.empty()) d.baseColor.a = 0.4f;
        if (kind == 0) d.baseColor.a = 1.0f;
        changed = true;
    }
    ui.tooltip("Holes are where the color picture is transparent");
    if (kind != 0) changed |= ui.slider("Opacity", d.baseColor.a, 0.0f, 1.0f);
    if (kind == 1) changed |= ui.slider("Holes below", d.alphaCutoff, 0.0f, 1.0f);
    changed |= ui.checkbox("Seen from both sides", d.doubleSided);
    changed |= ui.checkbox("Without light and shadow", d.unlit);
}

void MaterialEditor::shaderPanel(ui::Context& ui, MaterialFile& next, bool& changed) {
    render::MaterialDesc& d = next.desc;
    changed |= pickFile(ui, "Shader", next.shader, ".shader");
    if (next.shader.empty()) {
        if (ui.button("New shader")) {
            String error;
            if (!makeShader(&error)) m_work.say(error);
            else m_work.say(String::format("Made %s", material().shader.cStr() + 1));
            next = material();
            changed = false;
        }
        ui.tooltip("Two files to begin with: patterns, movement, all that numbers and pictures cannot do");
        return;
    }
    const String file = assetOf(next.shader);
    if (m_inputsOf != file || (m_shader && m_shader.version() != m_inputsVersion)) {
        m_inputsOf = file;
        m_inputsVersion = m_shader.version();
        m_inputs = {};
        m_code.clear();
        Array<u8> text;
        if (platform::readFile(platform::pathJoin(m_work.folder(), file).cStr(), text) == platform::FileError::None) {
            runtime::readShaderInputs(text.span(), m_inputs);
            JsonDocument document;
            if (isAssetText(text.span()) && parseAssetText(text.span(), document)) m_code = assetReference(document.root()["source"]);
        }
    }
    if (m_shader.state() == asset::AssetState::Loading) ui.label("Being compiled...", ui.style().textDim);
    else if (m_shader.state() == asset::AssetState::Failed) ui.paragraph("It cannot be compiled. The console says where the mistake is.");
    else if (m_shader.get() && !m_shader.get()->isMaterial) ui.paragraph("This shader is not one for materials.");
    if (!m_code.empty() && ui.button("Open its code")) platform::openExternally(platform::pathJoin(m_work.folder(), m_code));
    // What the shader has names for; without any, all.
    bool named = false;
    for (const String& name : m_inputs.numbers) named = named || !name.empty();
    if (named) {
        for (u32 i = 0; i < 8; ++i) {
            if (m_inputs.numbers[i].empty()) continue;
            f32& value = d.custom[i / 4][i % 4];
            changed |= ui.drag(m_inputs.numbers[i], value, max(abs(value), 0.1f) * 0.01f, -1e6f, 1e6f, "%.4g");
        }
    } else {
        changed |= ui.drag("custom0", d.custom[0], 0.01f);
        changed |= ui.drag("custom1", d.custom[1], 0.01f);
    }
    for (u32 i = 0; i < 2; ++i) {
        if (named && m_inputs.textures[i].empty() && next.custom[i].texture.empty()) continue;
        ui.pushId(static_cast<u64>(i));
        changed |= pickFile(ui, m_inputs.textures[i].empty() ? String::format("customTexture%u", i).view() : m_inputs.textures[i].view(), next.custom[i].texture, kPictures);
        if (!next.custom[i].texture.empty()) changed |= ui.checkbox("Numbers, not colors", next.custom[i].data);
        ui.popId();
    }
    changed |= ui.drag("Moves by", d.displacement, 0.005f, 0.0f, 1000.0f, "%.3f m");
    ui.tooltip("How far the shader moves the surface at most. Things are drawn as long as they could be seen with it");
}

void MaterialEditor::stagePanel(ui::Context& ui) {
    static constexpr StringView shapes[] = {"Sphere", "Box", "Cylinder", "Ring", "Sheet", "A model"};
    u32 now = static_cast<u32>(m_shape);
    if (ui.combo("Thing", now, shapes)) showOn(static_cast<MaterialShape>(now));
    ui.tooltip("1 to 6");
    if (m_shape == MaterialShape::Model) {
        String reference = m_model.empty() ? String() : String("@") + m_model.view();
        if (pickFile(ui, "Model", reference, ".glb .gltf .model .obj .3mf")) {
            m_model = reference.empty() ? String() : assetOf(reference);
            showOn(MaterialShape::Model);
        }
    }
    if (ui.checkbox("Floor", m_hasFloor) && m_stage.world().alive(m_floor)) m_stage.world().getMut<runtime::Primitive>(m_floor)->visible = m_hasFloor;
    bool turned = ui.slider("Sun from", m_sunYaw, -180.0f, 180.0f, "%.0f deg");
    turned |= ui.slider("Sun above", m_sunHeight, -20.0f, 90.0f, "%.0f deg");
    ui.tooltip("Below 0 it is night, which shows what glows");
    if (turned) placeSun();
}

void MaterialEditor::panel(ui::Context& ui) {
    MaterialFile next = material();
    bool changed = false;
    if (ui.beginCombo("Begin with", "...")) {
        for (const Preset& p : kPresets) {
            if (!ui.selectable(p.name)) continue;
            next.desc.baseColor = p.color;
            next.desc.metallic = p.metallic;
            next.desc.roughness = p.roughness;
            next.desc.transparent = p.color.a < 1.0f;
            next.desc.alphaTest = false;
            next.desc.emissive = p.glow > 0.0f ? p.color : LinearColor{0, 0, 0, 1};
            next.desc.emissiveIntensity = p.glow > 0.0f ? p.glow : 1.0f;
            ui.endCombo();
            return change(next, String::format("Like %s", p.name));
        }
        ui.endCombo();
    }
    const auto part = [&](const char* label, u64 number) {
        if (changed) change(next, label, kMerge + number);
        changed = false;
    };
    if (ui.section("Surface")) surfacePanel(ui, next, changed);
    part("Surface", 1);
    lookPanel(ui, next, changed);
    part("Look", 2);
    if (ui.section("Shader", !material().shader.empty())) shaderPanel(ui, next, changed);
    part("Shader", 3);
    if (ui.section("Shown on")) stagePanel(ui);
}

} // namespace nt::editor
