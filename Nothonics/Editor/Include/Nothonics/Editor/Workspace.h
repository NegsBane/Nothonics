#pragma once

// What is being worked on: a scene of a folder with assets, what of it is selected, and all that can be done with that. The
// panels of the editor only call this; it needs no window.

#include <Nothonics/Editor/SceneView.h>

namespace nt::editor {

// The files of the asset folder
class AssetFiles {
public:
    struct File {
        String path; // from the asset folder: "Models/Tree.glb"
        bool folder = false;
        u64 size = 0;
    };
    void read(StringView folder);
    const Array<File>& all() const { return m_files; } // sorted by their paths, folders before their contents
    bool has(StringView path) const;
    // Those with one of these endings: ".glb .gltf"; empty: all
    void find(StringView endings, StringView part, Array<StringView>& paths) const;

private:
    Array<File> m_files;
};

// The endings of the files that an AssetHandle to this type takes (FieldRef::asset); empty: not known
StringView endingsOf(StringView assetType);

class Workspace {
public:
    // The engine with EngineDesc::editing. The folder is mounted there already.
    Workspace(runtime::Engine& engine, StringView assetFolder);
    Workspace(const Workspace&) = delete;
    Workspace& operator=(const Workspace&) = delete;

    runtime::Engine& engine() { return m_engine; }
    const runtime::ComponentTypes& types() { return m_engine.components(); }
    const String& folder() const { return m_folder; }
    Document document;
    SceneView view;
    AssetFiles files;

    // Once per frame, before Engine::update
    void update();
    // Files of the asset folder have changed.
    void fileChanged(StringView path);

    // --- Scenes -----------------------------------------------------------------------------------------------------
    void newScene(); // with a sun, ground and a camera
    // Paths are from the asset folder.
    bool open(StringView path, String* error = nullptr);
    bool save(StringView path, String* error = nullptr); // which is that of the scene from then on
    const String& path() const { return m_path; }        // empty: it has none yet

    // --- Selection ----------------------------------------------------------------------------------------------------
    const Array<NodeId>& selection() const { return m_selection; } // the last one counts most
    NodeId primary() const { return m_selection.empty() ? kNoNode : m_selection.back(); }
    bool selected(NodeId node) const;
    void select(NodeId node, bool add = false); // `add` takes a selected one out
    void select(Span<const NodeId> nodes);
    void selectAll();
    u32 selectionVersion() const { return m_selectionVersion; } // goes up when it changes
    // The middle of the selection; `turned`: with the axes of the last one
    Transform pivot(bool turned) const;

    // --- Changes. Each is one step to undo, and what is new is selected. ---------------------------------------------------
    NodeId create(StringView name, StringView components, const Transform& place, NodeId parent = kNoNode); // {"Light": {...}}
    // Something for a file: a model, a prefab, a picture, a sound. None: nothing is known for it
    NodeId place(StringView file, const Transform& place, NodeId parent = kNoNode);
    // The file for a node that is there: a material, a script. False: it is not for that
    bool attach(StringView file, NodeId node);
    void removeSelection();
    void duplicate();
    void group();
    void copy(String& text) const;
    bool paste(StringView text, NodeId parent = kNoNode);
    // Writes the node as a prefab file and puts the prefab in its place.
    bool makePrefab(NodeId node, StringView file, String* error = nullptr);
    // Makes of a prefab node the entities that it consists of.
    bool unpackPrefab(NodeId node, String* error = nullptr);
    void setComponent(Span<const NodeId> nodes, StringView type, StringView json, StringView label, u64 merge = 0);
    void removeComponent(Span<const NodeId> nodes, StringView type);
    // A Collider like the Primitive that one sees. For a model: the hull around it, in a file beside the model's.
    bool addFittingCollider(NodeId node);
    void setWorldPlace(NodeId node, const Transform& place); // to commit

    // For what the user does with a gizmo: the nodes that move, and how they are
    struct Moved {
        NodeId node;
        Transform start; // in the world
    };
    void movedBySelection(Array<Moved>& nodes) const;

    // --- A text for the status bar -----------------------------------------------------------------------------------------
    String message;
    void say(String text) { message = move(text); }

private:
    String fullPath(StringView path) const;
    void selectionChanged() { ++m_selectionVersion; }

    runtime::Engine& m_engine;
    String m_folder, m_path;
    Array<NodeId> m_selection;
    u32 m_selectionVersion = 0;
};

} // namespace nt::editor
