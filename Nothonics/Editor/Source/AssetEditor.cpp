#include <Nothonics/Editor/AssetEditor.h>
#include <Nothonics/Editor/AnimationEditor.h>
#include <Nothonics/Editor/CutsceneEditor.h>
#include <Nothonics/Editor/EffectEditor.h>
#include <Nothonics/Editor/LayoutEditor.h>
#include <Nothonics/Editor/MaterialEditor.h>
#include <Nothonics/Editor/ModelEditor.h>
#include <Nothonics/Editor/NavigationEditor.h>
#include <Nothonics/Editor/TerrainEditor.h>
#include <Nothonics/Platform/FileSystem.h>
#include <Nothonics/Platform/Path.h>

namespace nt::editor {

bool AssetEditor::open(StringView path, String* error) {
    Array<u8> file;
    if (platform::readFile(platform::pathJoin(m_work.folder(), path).cStr(), file) != platform::FileError::None) {
        if (error) *error = "The file cannot be read";
        return false;
    }
    const String before = move(m_path);
    m_path = path; // which finds the files beside it
    if (read(file.span(), error)) return true;
    m_path = before;
    return false;
}

bool AssetEditor::save(String* error) {
    if (!modified()) return true;
    Array<u8> file;
    if (!writeOthers(error) || !write(file, error)) return false;
    if (platform::writeFileAtomic(platform::pathJoin(m_work.folder(), m_path).cStr(), file.data(), file.size()) != platform::FileError::None) {
        if (error) *error = String::format("%s cannot be written", m_path.cStr());
        return false;
    }
    saved();
    return true;
}

// True: it is another one now
bool AssetEditor::readFile() {
    if (modified()) return false;
    Array<u8> file, now;
    if (platform::readFile(platform::pathJoin(m_work.folder(), m_path).cStr(), file) != platform::FileError::None) return false;
    // Mostly it was us
    if (write(now, nullptr) && now.size() == file.size() && __builtin_memcmp(now.data(), file.data(), file.size()) == 0) return false;
    String error;
    if (read(file.span(), &error)) return true;
    m_work.say(String::format("%s: %s", m_path.cStr(), error.cStr()));
    return false;
}

void AssetEditor::readHidden() { readFile(); }

void AssetEditor::readAgain() {
    if (!readFile()) return;
    hide();
    m_stage.clear();
    show();
}

String AssetEditor::assetOf(StringView reference) const {
    if (reference.startsWith("@")) return String(reference.removePrefix(1));
    return platform::pathJoin(platform::pathParent(m_path), reference);
}

bool AssetEditor::pickFile(ui::Context& ui, StringView label, String& reference, StringView endings) {
    bool changed = false;
    const auto take = [&](StringView file) {
        reference = "@";
        reference += file;
        changed = true;
    };
    if (ui.beginCombo(label, reference.empty() ? StringView("None") : platform::pathFileName(reference))) {
        const String chosen = reference.empty() ? String() : assetOf(reference);
        if (ui.selectable("None", reference.empty())) reference.clear(), changed = true;
        Array<StringView> files;
        m_work.files.find(endings, {}, files);
        for (const StringView file : files) {
            if (platform::pathFileName(file).startsWith("_")) continue; // those that editors write
            if (ui.selectable(file, chosen == file)) take(file);
        }
        ui.endCombo();
    }
    String dropped;
    if (ui.dropTarget("file", dropped)) {
        Array<StringView> fitting;
        m_work.files.find(endings, dropped, fitting);
        if (!fitting.empty()) take(dropped);
    }
    return changed;
}

AssetEditor* makeAssetEditor(StringView path, Workspace& work, Stage& stage) {
    if (path.endsWith(".model")) return newObject<ModelEditor>(heapAllocator(), work, stage);
    if (path.endsWith(".clip") || path.endsWith(".glb") || path.endsWith(".gltf")) return newObject<AnimationEditor>(heapAllocator(), work, stage);
    if (path.endsWith(".material")) return newObject<MaterialEditor>(heapAllocator(), work, stage);
    if (path.endsWith(".effect")) return newObject<EffectEditor>(heapAllocator(), work, stage);
    if (path.endsWith(".cutscene")) return newObject<CutsceneEditor>(heapAllocator(), work, stage);
    if (path.endsWith(".ui")) return newObject<LayoutEditor>(heapAllocator(), work, stage);
    if (path.endsWith(".navmesh")) return newObject<NavigationEditor>(heapAllocator(), work, stage);
    if (path.endsWith(".terrain")) return newObject<TerrainEditor>(heapAllocator(), work, stage);
    return nullptr;
}

Span<const NewFile> newFiles() {
    static constexpr NewFile files[] = {
        {"Model", "Models/Model.model", &newModel},
        {"Material", "Materials/Material.material", &newMaterial},
        {"Animation clip", "Animations/Clip.clip", &newClip},
        {"Particle effect", "Effects/Fire.effect", &newEffect},
        {"Cutscene", "Cutscenes/Intro.cutscene", &newCutscene},
        {"User interface", "Interface/Menu.ui", &newLayout},
        {"Navigation mesh", "Levels/Ground.navmesh", &newNavigation},
        {"Terrain", "Terrain/Land.terrain", &newTerrain},
    };
    return files;
}

} // namespace nt::editor
