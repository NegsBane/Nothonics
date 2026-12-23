#include <Nothonics/Editor/AssetEditor.h>
#include <Nothonics/Editor/ModelEditor.h>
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

AssetEditor* makeAssetEditor(StringView path, Workspace& work, Stage& stage) {
    if (path.endsWith(".model")) return newObject<ModelEditor>(heapAllocator(), work, stage);
    if (path.endsWith(".terrain")) return newObject<TerrainEditor>(heapAllocator(), work, stage);
    return nullptr;
}

Span<const NewFile> newFiles() {
    static constexpr NewFile files[] = {
        {"Model", "Models/Model.model", &newModel},
        {"Terrain", "Terrain/Land.terrain", &newTerrain},
    };
    return files;
}

} // namespace nt::editor
