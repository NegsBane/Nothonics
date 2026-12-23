#pragma once

// A scene that is being edited: its entities as they are in the file (Runtime/SceneFile.h), with undo. It knows no world: what
// one sees of it is made by SceneView.
//
//   Document scene;
//   scene.read(text, types);
//   scene.edit(id).name = "Lamp";                 // any number of changes
//   scene.commit("Rename");                       // one step to undo
//   scene.undo();
//   write(scene.write(types));
//
// Prefabs stay what they are: a node has the path of its prefab and what is different from it. Components that the program does
// not know stay in the file as they were.

#include <Nothonics/Core/HashMap.h>
#include <Nothonics/Core/UniquePtr.h>
#include <Nothonics/Runtime/ComponentText.h>

namespace nt::editor {

using NodeId = u32; // 0: none
inline constexpr NodeId kNoNode = 0;

struct NodeComponent {
    String type;
    String json; // the members that are not as usual: {"intensity":500}
    bool operator==(const NodeComponent& o) const { return type == o.type && json == o.json; }
};

struct Node {
    NodeId parent = kNoNode;
    u32 index = 0; // among its siblings; set by the document
    String name;
    Transform place;       // relative to the parent
    String reference;      // the "id" in the file, for members that are entities
    String prefab;         // "Prefabs/Lamp.prefab"
    bool placed = false;   // with a prefab: `place` counts, not that of the prefab
    Array<NodeComponent> components; // with a prefab: those that differ from it, or are new
    Array<String> removed; // components of the prefab that it does not have
    String changes;        // for the entities below in the prefab, as in the file
    bool hidden = false;   // in the editor only
    bool locked = false;   // cannot be picked

    const NodeComponent* component(StringView type) const;
    NodeComponent* component(StringView type);
    void setComponent(StringView type, String json);
    bool removeComponent(StringView type);
};

class Document {
public:
    Document() = default;
    Document(const Document&) = delete;
    Document& operator=(const Document&) = delete;

    // --- Files ------------------------------------------------------------------------------------------------------
    void clear();
    // False: the text is damaged; nothing changes. `types`: components in older versions become current ones.
    bool read(StringView text, const runtime::ComponentTypes& types, String* error = nullptr);
    String write(const runtime::ComponentTypes& types) const;
    // Only these and what is below them, for the clipboard and for prefabs
    String write(const runtime::ComponentTypes& types, Span<const NodeId> nodes, bool withoutPlaces = false) const;
    // Adds what is in a text at the end of `parent`, as a change to commit. Returns those at the top.
    bool paste(StringView text, const runtime::ComponentTypes& types, NodeId parent, Array<NodeId>& added, String* error = nullptr);

    // --- Nodes ------------------------------------------------------------------------------------------------------
    const Node* find(NodeId id) const;
    const Array<NodeId>& children(NodeId parent = kNoNode) const;
    u32 count() const { return m_nodes.size(); }
    bool isBelow(NodeId node, NodeId above) const; // or the same
    Transform worldPlace(NodeId node) const;
    NodeId byReference(StringView reference) const;
    // All of them, parents first
    void all(Array<NodeId>& out, NodeId below = kNoNode) const;
    // Without those that are below others of the list
    void topmost(Span<const NodeId> nodes, Array<NodeId>& out) const;
    String uniqueName(StringView wanted, NodeId parent) const; // "Lamp 2"

    // --- Changes ----------------------------------------------------------------------------------------------------
    NodeId create(StringView name, NodeId parent = kNoNode, const Transform& place = {});
    void remove(NodeId node); // with those below
    Node& edit(NodeId node);  // valid until the next change; not for parent and index: see move
    // False if it would be below itself.
    bool move(NodeId node, NodeId parent, u32 index, bool keepsWorldPlace = true);
    // The text by which others refer to it; made if there is none.
    String referenceOf(NodeId node);
    // Ends a step. Those with the same `merge` (not 0) become one, until seal(): for sliders and dragging. False: there was no
    // change.
    bool commit(StringView label, u64 merge = 0);
    // The place that a prefab gives a node. No change.
    void settle(NodeId node, const Transform& place);
    void cancel(); // takes back what is not committed
    void seal() { m_open = 0; }

    bool canUndo() const { return m_done > 0; }
    bool canRedo() const { return m_done < m_steps.size(); }
    StringView undoLabel() const { return canUndo() ? m_steps[m_done - 1].label.view() : StringView(); }
    StringView redoLabel() const { return canRedo() ? m_steps[m_done].label.view() : StringView(); }
    void undo();
    void redo();
    u32 stepCount() const { return m_steps.size(); }
    u32 stepsDone() const { return m_done; }
    StringView stepLabel(u32 step) const { return m_steps[step].label; }

    bool modified() const { return m_saved != m_done; }
    void markSaved();
    // Goes up with every change
    u64 revision() const { return m_revision; }
    // The nodes that have changed, are new or gone since the last call
    void takeChanged(Array<NodeId>& out);

    static constexpr u32 kMaxSteps = 500;

private:
    struct Entry {
        Node node;
        Array<NodeId> children;
    };
    struct Change {
        NodeId id = kNoNode;
        UniquePtr<Node> before, after; // null: it was not there
    };
    struct ListChange { // the children of a node
        NodeId parent = kNoNode;
        Array<NodeId> before, after;
    };
    struct Step {
        String label;
        Array<Change> changes;
        Array<ListChange> lists;
    };
    struct Reader;

    Entry* entry(NodeId id);
    const Entry* entry(NodeId id) const;
    Change& touch(NodeId id); // remembers how it was
    void link(NodeId id, NodeId parent, u32 index);
    void unlink(NodeId id);
    Array<NodeId>* listOf(NodeId parent); // null: there is no such node
    void touchList(NodeId parent);
    void renumber(NodeId parent);
    void changed(NodeId id);
    void removeOne(NodeId id);
    void apply(Step& step, bool forward);

    HashMap<NodeId, UniquePtr<Entry>> m_nodes;
    Array<NodeId> m_roots;
    NodeId m_next = 1;
    Array<Step> m_steps;
    u32 m_done = 0;
    u32 m_saved = 0; // steps done when it was saved; ~0: that state is gone
    u64 m_open = 0;  // what the last step can merge with
    Step m_pending;
    u64 m_revision = 0;
    Array<NodeId> m_changed;
};

// The members of one component as an object that can be changed. Entities in it stand for nodes.
class ComponentValue {
public:
    using Type = runtime::ComponentTypes::Type;
    // `usual`: the text of the same component in the prefab, if there is one
    ComponentValue(const Type& type, StringView json, Document& document, asset::AssetManager* assets, StringView usual = {});
    ~ComponentValue();
    ComponentValue(const ComponentValue&) = delete;
    ComponentValue& operator=(const ComponentValue&) = delete;

    void* data() { return m_data; }
    template <typename T>
    T& as() { return *static_cast<T*>(m_data); }
    void visit(runtime::FieldVisitor& visitor, bool changes = true);
    String text() const; // may give nodes a reference: before Document::commit
    const Array<String>& problems() const { return m_problems; }

    // What a member refers to that is no node: "7/Arm/Hand" in a prefab, or something that is missing
    StringView foreign(ecs::Entity entity) const { return entity.index >= kForeign && entity.index - kForeign < m_foreign.size() ? m_foreign[entity.index - kForeign].view() : StringView(); }

    static ecs::Entity entityOf(NodeId node) { return node == kNoNode ? ecs::Entity{} : ecs::Entity{node, 1}; }
    static NodeId nodeOf(ecs::Entity entity) { return entity.isNull() || entity.index >= kForeign ? kNoNode : entity.index; }

private:
    static constexpr u32 kForeign = 0x80000000u;
    const Type& m_type;
    Document& m_document;
    asset::AssetManager* m_assets;
    void* m_data = nullptr;
    void* m_usual = nullptr;
    Array<String> m_problems, m_foreign;
};

} // namespace nt::editor
