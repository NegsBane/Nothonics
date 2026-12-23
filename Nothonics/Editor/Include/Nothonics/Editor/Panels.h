#pragma once

// The windows around the scene. Each is drawn once per frame, between Engine::update and Engine::render.

#include <Nothonics/Editor/Workspace.h>
#include <Nothonics/UI/Context.h>

namespace nt::editor {

// What panels put into drags: ui::Context::dragSource
inline constexpr StringView kDragFile = "file"; // the path of an asset
inline constexpr StringView kDragNode = "node"; // its number

// Rotations as degrees about x, y and z, as in scene files, that stay as they were typed
class Angles {
public:
    // True when the user changes them
    bool edit(ui::Context& ui, StringView label, Quat& rotation);
    static Vec3 of(Quat rotation);
    static Quat toQuat(Vec3 degrees);

private:
    struct Known {
        ui::Id id;
        Quat rotation;
        Vec3 degrees;
    };
    Array<Known> m_known;
};

// "halfExtents" -> "Half extents"
String niceName(StringView member);

// All objects of the scene as a tree
class ObjectsPanel {
public:
    void draw(ui::Context& ui, Workspace& work);
    void startRenaming(NodeId node) { m_renaming = node, m_startRenaming = node != kNoNode; }
    void menu(ui::Context& ui, Workspace& work); // what one can do with the selection, for popups

private:
    struct Row {
        NodeId node;
        u32 depth;
        bool open;
    };
    void collect(const Document& document, NodeId parent, u32 depth);
    void rename(ui::Context& ui, Workspace& work);

    Array<Row> m_rows;
    HashMap<NodeId, bool> m_open;
    String m_filter, m_name;
    NodeId m_renaming = kNoNode, m_anchor = kNoNode;
    bool m_startRenaming = false, m_focusName = false;
    u32 m_seen = 0; // Workspace::selectionVersion
};

// The members of what is selected
class InspectorPanel {
public:
    void draw(ui::Context& ui, Workspace& work);

private:
    struct Fields;
    void place(ui::Context& ui, Workspace& work, const Node& node);
    void component(ui::Context& ui, Workspace& work, NodeId id, StringView type, bool ofPrefab);
    void unknown(ui::Context& ui, Workspace& work, NodeId id, const NodeComponent& component);
    void scriptProperties(ui::Context& ui, Workspace& work, ComponentValue& value, bool& changed);
    void addMenu(ui::Context& ui, Workspace& work, NodeId id);
    void textEditor(ui::Context& ui, Workspace& work);

    Angles m_angles;
    String m_name, m_filter, m_assetFilter;
    // A component as text
    NodeId m_textNode = kNoNode;
    String m_textType, m_text, m_textError;
    bool m_openText = false;
    String m_copied, m_copiedType;
    // The `prop`s of a script file, with what they are in it
    struct Property {
        String name;
        runtime::Data value;
    };
    String m_script;
    u32 m_scriptVersion = 0;
    Array<Property> m_properties;
};

// The files of the project
class AssetsPanel {
public:
    // The user wants to open this: a scene, or a file for another program
    Delegate<void(StringView path)> onOpen;
    void draw(ui::Context& ui, Workspace& work);
    const String& folder() const { return m_folder; } // that it shows

private:
    String m_folder, m_filter, m_selected;
};

} // namespace nt::editor
