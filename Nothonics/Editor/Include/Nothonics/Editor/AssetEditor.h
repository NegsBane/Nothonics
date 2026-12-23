#pragma once

// An editor for one kind of file: a model, a material, particles. It is shown in the middle in place of the scene, and draws
// on a Stage; its settings are in the inspector's window.

#include <Nothonics/Editor/Gizmo.h>
#include <Nothonics/Editor/Stage.h>
#include <Nothonics/Editor/Workspace.h>
#include <Nothonics/UI/Context.h>

namespace nt::editor {

class AssetEditor {
public:
    AssetEditor(Workspace& work, Stage& stage) : m_work(work), m_stage(stage) {}
    virtual ~AssetEditor() = default;
    AssetEditor(const AssetEditor&) = delete;
    AssetEditor& operator=(const AssetEditor&) = delete;
    virtual void dispose() = 0; // instead of delete
    const EditTools* tools = nullptr;

    // --- The file ---
    bool open(StringView path, String* error = nullptr);
    bool save(String* error = nullptr);
    const String& path() const { return m_path; }
    virtual bool modified() const = 0;
    virtual void undo() = 0;
    virtual void redo() = 0;
    virtual StringView undoLabel() const = 0; // empty: there is nothing
    virtual StringView redoLabel() const = 0;
    // Another program has changed it, and nothing was changed here
    void readAgain();
    void readHidden(); // the same for one that is not on the stage

    // --- On the stage ---
    virtual void show() = 0; // puts everything there; before, it was empty
    virtual void hide() {}   // before all is taken away
    virtual void update(f64 deltaSeconds) { NT_UNUSED(deltaSeconds); }

    // --- What the user sees ---
    virtual void panel(ui::Context& ui) = 0;                                              // in the inspector's window
    virtual void overlay(ui::Context& ui, ui::DrawList& list) { NT_UNUSED(ui), NT_UNUSED(list); } // over the picture
    virtual void windows(ui::Context& ui) { NT_UNUSED(ui); }                              // more, if it needs them
    virtual bool key(platform::Key key, u8 modifiers) { NT_UNUSED(key), NT_UNUSED(modifiers); return false; }
    // The left button in the picture. False: it has no use for it
    virtual bool press(Vec2 mouse, u8 modifiers) { NT_UNUSED(mouse), NT_UNUSED(modifiers); return false; }
    virtual void drag(Vec2 mouse, u8 modifiers) { NT_UNUSED(mouse), NT_UNUSED(modifiers); }
    virtual void release(Vec2 mouse, u8 modifiers) { NT_UNUSED(mouse), NT_UNUSED(modifiers); }
    virtual void cancel() {} // Escape while the button is down
    virtual void hover(Vec2 mouse) { NT_UNUSED(mouse); }
    virtual Aabb bounds() const { return {{-1, 0, -1}, {1, 2, 1}}; } // to look at
    virtual render::Camera eye() const { return view.camera(); } // through which the stage is seen
    virtual ui::Rect pictureIn(const ui::Rect& area) const { return area; } // where the stage is seen
    virtual bool wantsGrid() const { return true; }
    virtual bool hasTimeline() const { return false; } // draws a window with this name
    virtual void seal() {}   // nothing is held anymore: the next change is a step of its own

    Viewport view;

private:
    bool readFile();

protected:
    virtual bool read(Span<const u8> file, String* error) = 0;
    virtual bool write(Array<u8>& file, String* error) = 0;
    virtual void saved() = 0;
    // Files that belong to this one, before it is written itself
    virtual bool writeOthers(String* error) { NT_UNUSED(error); return true; }
    // A field for a file of the project, written as "@Textures/Grass.png". Files can be dropped on it. True: it was changed
    bool pickFile(ui::Context& ui, StringView label, String& reference, StringView endings);
    String assetOf(StringView reference) const; // the path of that, or of one beside this file

    Workspace& m_work;
    Stage& m_stage;
    String m_path;
};

// For a file with this ending; null: there is none for it. To dispose() of
AssetEditor* makeAssetEditor(StringView path, Workspace& work, Stage& stage);
// What a new file of a kind begins with, for the menu "New"
struct NewFile {
    const char* label;
    const char* name;    // "Models/Model.model"
    String (*content)();
};
Span<const NewFile> newFiles();

} // namespace nt::editor
