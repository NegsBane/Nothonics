// Models on the command line. NtCook converts those of games; this is for looking into files, for other programs, and for models
// that come with far more triangles than a game can use, as those of CAD programs do.

#include <Nothonics/Characters/Creature.h>
#include <Nothonics/Characters/Figure.h>
#include <Nothonics/Characters/Folk.h>
#include <Nothonics/Core/CommandLine.h>
#include <Nothonics/Core/Console.h>
#include <Nothonics/Core/HashMap.h>
#include <Nothonics/Core/Json.h>
#include <Nothonics/Core/Number.h>
#include <Nothonics/Core/Utility.h>
#include <Nothonics/Geometry/Formats.h>
#include <Nothonics/Geometry/ModelFile.h>
#include <Nothonics/Geometry/Primitives.h>
#include <Nothonics/Geometry/Simplify.h>
#include <Nothonics/Jobs/Jobs.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Platform/FileSystem.h>
#include <Nothonics/Platform/Path.h>

using namespace nt;
using namespace nt::geometry;

namespace {

bool failed(StringView file, StringView problem) {
    consolePrint(ConsoleStream::Error, "%.*s: error: %.*s\n", static_cast<int>(file.size()), file.data(), static_cast<int>(problem.size()), problem.data());
    return false;
}

bool load(StringView path, ModelData& out) {
    String problem;
    const auto read = [](StringView file, Array<u8>& data) { return platform::readFile(String(file).cStr(), data) == platform::FileError::None; };
    // Paths of Windows, too
    String slashes(path);
    for (usize i = 0; i < slashes.size(); ++i) {
        if (slashes.data()[i] == '\\') slashes.data()[i] = '/';
    }
    return loadModel(slashes, read, out, &problem) || failed(path, problem);
}

void describe(StringView path, const ModelData& model) {
    u64 triangles = 0, vertices = 0;
    for (const Mesh& mesh : model.meshes) triangles += mesh.triangleCount(), vertices += mesh.vertexCount();
    const Aabb box = model.flatten().bounds();
    const Vec3 size = box.max - box.min;
    consolePrint(ConsoleStream::Output, "%.*s: %u meshes with %llu triangles and %llu vertices, %u nodes, %u materials, %u textures, %u animations\n", static_cast<int>(path.size()), path.data(), model.meshes.size(), static_cast<unsigned long long>(triangles),
                 static_cast<unsigned long long>(vertices), model.nodes.size(), model.materials.size(), model.textures.size(), model.animations.size());
    consolePrint(ConsoleStream::Output, "  %.3f x %.3f x %.3f m, from %.3f %.3f %.3f\n", static_cast<f64>(size.x), static_cast<f64>(size.y), static_cast<f64>(size.z), static_cast<f64>(box.min.x), static_cast<f64>(box.min.y), static_cast<f64>(box.min.z));
    for (u32 i = 0; i < model.nodes.size(); ++i) {
        const NodeInfo& node = model.nodes[i];
        if (node.mesh < 0) continue;
        const Mesh& mesh = model.meshes[static_cast<u32>(node.mesh)];
        const Aabb part = mesh.bounds();
        const Vec3 at = model.worldMatrix(static_cast<i32>(i)).transformPoint((part.min + part.max) * 0.5f), half = part.max - part.min;
        const u32 material = mesh.submeshes.empty() ? 0 : mesh.submeshes[0].material;
        const LinearColor color = material < model.materials.size() ? model.materials[material].baseColor : LinearColor{};
        consolePrint(ConsoleStream::Output, "  %-28s %8u triangles, at %7.3f %7.3f %7.3f, %.3f x %.3f x %.3f, %u materials, color %.2f %.2f %.2f %.2f\n", node.name.cStr(), mesh.triangleCount(), static_cast<f64>(at.x), static_cast<f64>(at.y), static_cast<f64>(at.z),
                     static_cast<f64>(half.x), static_cast<f64>(half.y), static_cast<f64>(half.z), max(mesh.submeshes.size(), 1u), static_cast<f64>(color.r), static_cast<f64>(color.g), static_cast<f64>(color.b), static_cast<f64>(color.a));
    }
}

// Only the places of the vertices and the materials stay; those at the same place become one.
void bare(Mesh& mesh) {
    HashMap<u64, u32> known;
    Array<Vec3> places;
    Array<u32> now;
    for (const Vec3 p : mesh.positions) {
        const auto grid = [](f32 v) { return static_cast<u64>(static_cast<i64>(floor(v * 1e6f + 0.5f)) + (i64{1} << 40)); };
        const u64 key = grid(p.x) * 0x9E3779B97F4A7C15ull ^ grid(p.y) * 0xC2B2AE3D27D4EB4Full ^ grid(p.z) * 0x165667B19E3779F9ull;
        const u32* const before = known.find(key);
        if (before && lengthSquared(places[*before] - p) < 4e-12f) {
            now.push(*before);
        } else {
            known.insert(key, places.size());
            now.push(places.size()), places.push(p);
        }
    }
    Array<Submesh> parts;
    Array<u32> indices;
    for (const Submesh& part : mesh.resolvedSubmeshes()) {
        const u32 from = indices.size();
        for (u32 i = part.firstIndex; i + 2 < part.firstIndex + part.indexCount; i += 3) {
            const u32 a = now[mesh.indices[i]], b = now[mesh.indices[i + 1]], c = now[mesh.indices[i + 2]];
            if (a != b && b != c && c != a) indices.pushAll(a, b, c);
        }
        if (indices.size() > from) parts.push({from, indices.size() - from, part.material});
    }
    mesh.clear();
    mesh.positions = move(places), mesh.indices = move(indices), mesh.submeshes = move(parts);
}

struct Options {
    f32 error = 0.0f;  // meters
    f32 crease = 0.6f; // radians
};

void simplifyModel(ModelData& model, const Options& options, Span<const characters::FigurePart> figure) {
    Array<f32> errors;
    for (u32 i = 0; i < model.meshes.size(); ++i) errors.push(options.error);
    for (const NodeInfo& node : model.nodes) {
        const characters::FigurePart* const part = characters::findFigurePart(figure, node.name);
        if (part && node.mesh >= 0) errors[static_cast<u32>(node.mesh)] = options.error * part->coarse;
    }
    jobs::parallelFor(model.meshes.size(), 1, [&](u32 begin, u32 end) {
        for (u32 i = begin; i < end; ++i) {
            Mesh& mesh = model.meshes[i];
            if (!mesh.joints.empty() || (i < model.morphs.size() && !model.morphs[i].shapes.empty())) continue; // moves: stays as it is
            bare(mesh);
            const Aabb box = mesh.bounds();
            const f32 size = length(box.max - box.min);
            if (size <= 0.0f || mesh.indices.empty()) continue;
            simplify(mesh, {.targetTriangles = 4, .maxError = errors[i] / size});
            generateNormals(mesh, options.crease);
            removeUnusedVertices(mesh);
        }
    });
    model.lods.clear();
}

bool convert(const CommandLine& arguments) {
    const StringView from = arguments.positional()[0], to = arguments.positional()[1];
    ModelData model;
    if (!load(from, model)) return false;
    Options options;
    f32 number = 0.0f;
    if (arguments.has("simplify")) {
        if (!parseF32(arguments.valueOr("simplify", ""), number) || !(number > 0.0f)) return failed(from, "--simplify needs millimeters");
        options.error = number * 0.001f;
    }
    if (arguments.has("crease")) {
        if (!parseF32(arguments.valueOr("crease", ""), number) || !(number >= 0.0f)) return failed(from, "--crease needs degrees");
        options.crease = number * kDegreesToRadians;
    }
    Array<u8> text;
    Array<characters::FigurePart> parts;
    if (arguments.has("rig")) {
        const StringView rules = arguments.valueOr("rig", "");
        if (platform::readFile(String(rules).cStr(), text) != platform::FileError::None) return failed(rules, "cannot be read");
        String problem;
        if (!characters::parseFigureParts({reinterpret_cast<const char*>(text.data()), text.size()}, parts, &problem)) return failed(rules, problem);
    }
    if (options.error > 0.0f) {
        if (!model.textures.empty()) return failed(from, "models with pictures cannot be simplified: NtCook makes levels of detail for them");
        simplifyModel(model, options, parts.span());
    }
    if (arguments.has("rig")) {
        String problem;
        // Files show their models from the front, looking along +z
        geometry::NodeInfo turned;
        turned.name = "turned", turned.local = Quat::fromAxisAngle({0, 1, 0}, kPi).toMat4();
        turned.children = model.roots;
        const i32 root = static_cast<i32>(model.nodes.size());
        for (const i32 child : model.roots) model.nodes[static_cast<u32>(child)].parent = root;
        model.nodes.push(move(turned));
        model.roots.clear(), model.roots.push(root);
        ModelData figure;
        if (!characters::bindFigure(model, parts.span(), figure, &problem)) return failed(from, problem);
        model = move(figure);
    }
    Array<u8> file;
    if (to.endsWith(".glb") || to.endsWith(".gltf")) {
        if (!exportGltf(model, to.endsWith(".glb") ? GltfFormat::Binary : GltfFormat::Embedded, file)) return failed(to, "the model cannot be written");
    } else {
        return failed(to, "only .glb and .gltf are written");
    }
    if (platform::writeFile(String(to).cStr(), file.data(), file.size()) != platform::FileError::None) return failed(to, "cannot be written");
    describe(to, model);
    return true;
}

// The bodies that the engine grows, in the pose that their skeletons are bound in: to model better ones around the same bones
bool grow(const CommandLine& arguments) {
    const StringView to = arguments.positional()[0];
    const bool folk = arguments.has("folk");
    String words(arguments.valueOr(folk ? "folk" : "creature", ""));
    Array<u8> text;
    if (!words.view().startsWith("{")) {
        if (platform::readFile(words.cStr(), text) != platform::FileError::None) return failed(words, "cannot be read");
        words = String(StringView{reinterpret_cast<const char*>(text.data()), text.size()});
    }
    JsonDocument document;
    if (!document.parse(words)) return failed(to, "the words are not JSON");
    const JsonValue& json = document.root();
    ModelData model;
    animation::Skeleton skeleton;
    Mesh& mesh = model.meshes.emplace();
    constexpr const char* kFolk[] = {"Skin", "Hair", "Beard", "Eyes", "EyeWhites", "Cloth", "Trim", "Belt", "Boots", "Legs", "Plates", "Hands", "Hat", "HatTrim", "Horns", "Scales", "Face", "Wings", "Tail", "Shell", "Bone"};
    constexpr const char* kCreature[] = {"Coat", "Light", "Accent", "Eyes", "Claws", "Mouth", "Mane", "Wings", "Horns", "Shell", "Leather", "Glow", "Dark"};
    static_assert(sizeof(kFolk) / sizeof(kFolk[0]) == static_cast<u32>(characters::FolkPart::Count) && sizeof(kCreature) / sizeof(kCreature[0]) == static_cast<u32>(characters::CreaturePart::Count));
    if (folk) {
        characters::FolkLook look;
        characters::readFolk(json, look);
        skeleton = characters::makeHumanSkeleton();
        characters::makeFolkMesh(skeleton, look, mesh);
        for (const char* const name : kFolk) model.materials.emplace().name = name;
    } else {
        characters::CreatureLook look;
        characters::readCreature(json, look);
        characters::CreatureKit kit;
        characters::makeCreatureMesh(look, kit);
        skeleton = move(kit.skeleton), mesh = move(kit.mesh);
        for (const char* const name : kCreature) model.materials.emplace().name = name;
    }
    SkinInfo skin;
    skin.name = "bones", skin.skeleton = 0;
    for (u32 i = 0; i < skeleton.jointCount(); ++i) {
        NodeInfo& node = model.nodes.emplace();
        node.name = String(skeleton.names[i].view()), node.parent = skeleton.parents[i];
        const Mat4 bind = inverse(skeleton.inverseBind[i]);
        node.local = node.parent < 0 ? bind : skeleton.inverseBind[static_cast<u32>(node.parent)] * bind;
        if (node.parent < 0) model.roots.push(static_cast<i32>(i));
        else model.nodes[static_cast<u32>(node.parent)].children.push(static_cast<i32>(i));
        skin.joints.push(static_cast<i32>(i)), skin.inverseBindMatrices.push(skeleton.inverseBind[i]);
    }
    model.skins.push(move(skin));
    model.roots.push(static_cast<i32>(model.nodes.size()));
    NodeInfo& body = model.nodes.emplace();
    body.name = "body", body.mesh = 0, body.skin = 0;
    Array<u8> file;
    if (!to.endsWith(".glb") || !exportGltf(model, GltfFormat::Binary, file) || platform::writeFile(String(to).cStr(), file.data(), file.size()) != platform::FileError::None) return failed(to, "cannot be written");
    describe(to, model);
    return true;
}

int run(int argc, const char* const* argv);

int selfTest() {
    String folder;
    platform::knownFolderPath(platform::KnownFolder::Temp, folder);
    folder = platform::pathJoin(folder, "NothonicsModelTest");
    platform::createDirectory(folder.cStr());
    const auto at = [&](const char* name) { return platform::pathJoin(folder, name); };
    ModelData model;
    model.meshes.push(makeUvSphere(1.0f, 96, 64).toMesh());
    MaterialInfo& red = model.materials.emplace();
    red.name = "Red", red.baseColor = {1, 0, 0, 1};
    Array<u8> file;
    const String a = at("a.glb"), b = at("b.glb"), c = at("c.gltf");
    u32 failures = !exportGltf(model, GltfFormat::Binary, file) || platform::writeFile(a.cStr(), file.data(), file.size()) != platform::FileError::None;
    const auto expect = [&](int wanted, const char* const (&arguments)[4]) {
        int count = 0;
        const char* list[5] = {"NtModel"};
        while (count < 4 && arguments[count]) list[count + 1] = arguments[count], ++count;
        const int result = run(count + 1, list);
        if (result == wanted) return;
        ++failures;
        consolePrint(ConsoleStream::Error, "failed: %s gave %d\n", list[1], result);
    };
    expect(0, {a.cStr()});
    expect(0, {a.cStr(), b.cStr(), "--simplify=10", "--crease=40"});
    expect(0, {b.cStr(), c.cStr()});
    expect(1, {a.cStr(), b.cStr(), "--simplify=much"});
    expect(1, {a.cStr(), "a.obj"});
    expect(1, {at("missing.glb").cStr()});
    expect(2, {a.cStr(), "--sixplify=10"});
    // Fewer triangles, still a ball of the same size
    ModelData simple;
    if (!load(c, simple) || simple.meshes.size() != 1 || simple.materials.size() != 1) ++failures;
    else if (const Mesh& mesh = simple.meshes[0]; mesh.triangleCount() * 4 > model.meshes[0].triangleCount() || abs(mesh.volume() - 4.189f) > 0.25f || !mesh.validate()) ++failures;
    // A figure needs a rule for each of its parts
    const String good = at("good.rig"), bad = at("bad.rig"), d = at("d.glb");
    const StringView rules = "Ball piece head", others = "Hat piece head";
    failures += platform::writeFile(good.cStr(), rules.data(), rules.size()) != platform::FileError::None || platform::writeFile(bad.cStr(), others.data(), others.size()) != platform::FileError::None;
    model.nodes.emplace().name = "Ball", model.nodes[0].mesh = 0, model.roots.push(0);
    file.clear();
    failures += !exportGltf(model, GltfFormat::Binary, file) || platform::writeFile(a.cStr(), file.data(), file.size()) != platform::FileError::None;
    const String withGood = String::format("--rig=%s", good.cStr()), withBad = String::format("--rig=%s", bad.cStr());
    expect(0, {a.cStr(), d.cStr(), withGood.cStr()});
    expect(1, {a.cStr(), d.cStr(), withBad.cStr()});
    ModelData figure;
    if (!load(d, figure) || figure.skins.size() != 1 || figure.meshes.size() != 1 || figure.meshes[0].joints.size() != figure.meshes[0].positions.size()) ++failures;
    // Bodies from words, with their bones
    const String e = at("e.glb"), g = at("g.glb");
    expect(0, {e.cStr(), "--folk={\"hair\":\"long\",\"detail\":4}"});
    expect(0, {g.cStr(), "--creature={\"plan\":\"beast\",\"head\":\"horse\",\"detail\":4}"});
    expect(1, {e.cStr(), "--folk={nonsense"});
    ModelData grown;
    if (!load(e, grown) || grown.skins.size() != 1 || grown.skins[0].joints.size() != characters::kJointCount) ++failures;
    platform::deleteDirectory(folder.cStr(), true);
    consolePrint(ConsoleStream::Output, failures == 0 ? "The tool works.\n" : "The tool does not work.\n");
    return failures == 0 ? 0 : 1;
}

int run(int argc, const char* const* argv) {
    const CommandLine arguments(argc, argv);
    const u32 count = arguments.positional().size();
    bool good = count > 0;
    constexpr StringView kKnown[] = {"simplify", "crease", "rig", "info", "folk", "creature"};
    for (const CommandLine::Option& option : arguments.options()) {
        bool known = false;
        for (const StringView name : kKnown) known |= option.name == name;
        good &= known;
    }
    if (good && count == 1 && (arguments.has("folk") || arguments.has("creature"))) return grow(arguments) ? 0 : 1;
    if (good && count == 2 && !arguments.has("info")) return convert(arguments) ? 0 : 1;
    if (good && (count == 1 || arguments.has("info"))) {
        for (const StringView path : arguments.positional()) {
            ModelData model;
            if (!load(path, model)) return 1;
            describe(path, model);
        }
        return 0;
    }
    consolePrint(ConsoleStream::Output, "NtModel <file>, or --info <files>\n"
                  "Says what is in models (.glb .gltf .obj .3mf .model).\n\n"
                  "NtModel <from> <to.glb|to.gltf> [--simplify=<millimeters>] [--crease=<degrees, 34>] [--rig=<file>]\n"
                  "Converts. --simplify takes away triangles as long as the surface moves no farther than that, and makes new normals: smooth\n"
                  "ones, except at edges that are sharper than --crease.\n\n"
                  "--rig=<file> ties a figure of separate parts to the skeleton of the engine's people, see Characters/Figure.h. The file says what\n"
                  "moves each part, a line each: how its name begins, limb, skirt, piece, plain or head, the joints, and by how much coarser than\n"
                  "the others it may be simplified, as in\n"
                  "  sleeve_left limb chest,shoulder.l,elbow.l\n"
                  "  face head head 0.3\n\n"
                  "NtModel <to.glb> --folk=<words> or --creature=<words>\n"
                  "Writes a body that the engine grows from words (Characters/Folk.h, Creature.h), with its bones: {\"hair\":\"long\"}, or a file.\n");
    return 2;
}

} // namespace

int main(int argc, char** argv) {
    jobs::initialize();
    const bool test = argc == 2 && StringView(argv[1]) == "--self-test";
    const int result = test ? selfTest() : run(argc, argv);
    jobs::shutdown();
    return result;
}
