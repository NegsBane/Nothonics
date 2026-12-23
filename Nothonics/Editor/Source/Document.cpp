#include <Nothonics/Core/Algorithm.h>
#include <Nothonics/Core/Number.h>
#include <Nothonics/Editor/Document.h>
#include <Nothonics/Math/Scalar.h>

namespace nt::editor {

using runtime::ComponentText;
using runtime::ComponentTypes;

namespace {

String textOf(const JsonValue& json) {
    String text;
    JsonWriter writer(text);
    writeJson(writer, json);
    return text;
}
void writeText(JsonWriter& json, StringView text) {
    JsonDocument document;
    if (document.parse(text)) writeJson(json, document.root());
    else json.beginObject().endObject();
}
String referenceText(const JsonValue& id) { return id.isNumber() ? String::format("%lld", static_cast<long long>(id.asInt())) : String(id.asString()); }
void writeReference(JsonWriter& json, StringView reference) {
    i64 number = 0;
    bool digits = !reference.empty() && reference.size() < 16 && (reference[0] != '0' || reference.size() == 1);
    for (usize i = 0; digits && i < reference.size(); ++i) digits = reference[i] >= '0' && reference[i] <= '9', number = number * 10 + (reference[i] - '0');
    if (digits) json.integer(number);
    else json.string(reference);
}

} // namespace

// --- Node -------------------------------------------------------------------------------------------------------------

const NodeComponent* Node::component(StringView type) const {
    for (const NodeComponent& c : components) {
        if (c.type == type) return &c;
    }
    return nullptr;
}
NodeComponent* Node::component(StringView type) { return const_cast<NodeComponent*>(static_cast<const Node*>(this)->component(type)); }
void Node::setComponent(StringView type, String json) {
    if (NodeComponent* c = component(type)) c->json = move(json);
    else components.push({String(type), move(json)});
}
bool Node::removeComponent(StringView type) {
    for (u32 i = 0; i < components.size(); ++i) {
        if (components[i].type != type) continue;
        components.removeAt(i);
        return true;
    }
    return false;
}

// --- Nodes ------------------------------------------------------------------------------------------------------------

Document::Entry* Document::entry(NodeId id) {
    UniquePtr<Entry>* found = m_nodes.find(id);
    return found ? found->get() : nullptr;
}
const Document::Entry* Document::entry(NodeId id) const {
    const UniquePtr<Entry>* found = m_nodes.find(id);
    return found ? found->get() : nullptr;
}
const Node* Document::find(NodeId id) const {
    const Entry* e = entry(id);
    return e ? &e->node : nullptr;
}
const Array<NodeId>& Document::children(NodeId parent) const {
    const Entry* e = entry(parent);
    return e ? e->children : m_roots;
}

bool Document::isBelow(NodeId node, NodeId above) const {
    for (u32 depth = 0; node != kNoNode && depth <= m_nodes.size(); ++depth) {
        if (node == above) return true;
        const Node* n = find(node);
        node = n ? n->parent : kNoNode;
    }
    return false;
}

Transform Document::worldPlace(NodeId node) const {
    const Node* n = find(node);
    if (!n) return {};
    return n->parent == kNoNode ? n->place : worldPlace(n->parent) * n->place;
}

NodeId Document::byReference(StringView reference) const {
    if (reference.empty()) return kNoNode;
    NodeId found = kNoNode;
    for (const auto& e : m_nodes) {
        if (e.value->node.reference == reference) found = e.key;
    }
    return found;
}

void Document::all(Array<NodeId>& out, NodeId below) const {
    for (const NodeId id : children(below)) {
        out.push(id);
        if (!entry(id)->children.empty()) all(out, id);
    }
}

void Document::topmost(Span<const NodeId> nodes, Array<NodeId>& out) const {
    // In the order of the scene, whatever order they were chosen in
    Array<NodeId> order;
    all(order);
    for (const NodeId id : order) {
        bool wanted = false, inside = false;
        for (const NodeId other : nodes) {
            wanted = wanted || other == id;
            inside = inside || (other != id && isBelow(id, other));
        }
        if (wanted && !inside) out.push(id);
    }
}

String Document::uniqueName(StringView wanted, NodeId parent) const {
    const auto taken = [&](StringView name) {
        for (const NodeId id : children(parent)) {
            if (find(id)->name == name) return true;
        }
        return false;
    };
    if (!taken(wanted)) return String(wanted);
    usize end = wanted.size();
    while (end > 0 && wanted[end - 1] >= '0' && wanted[end - 1] <= '9') --end;
    if (end == wanted.size() || end == 0 || wanted[end - 1] != ' ') end = wanted.size() + 1;
    const String stem(wanted.substr(0, end - 1));
    for (u32 number = 2;; ++number) {
        String name = String::format("%s %u", stem.cStr(), number);
        if (!taken(name)) return name;
    }
}

// --- Changes ----------------------------------------------------------------------------------------------------------

void Document::changed(NodeId id) {
    ++m_revision;
    for (const NodeId known : m_changed) {
        if (known == id) return;
    }
    m_changed.push(id);
}

void Document::takeChanged(Array<NodeId>& out) {
    out = nt::move(m_changed);
    m_changed.clear();
}

Document::Change& Document::touch(NodeId id) {
    for (Change& change : m_pending.changes) {
        if (change.id == id) return change;
    }
    Change& change = m_pending.changes.emplace();
    change.id = id;
    if (const Entry* e = entry(id)) change.before = makeUnique<Node>(e->node);
    return change;
}

Array<NodeId>* Document::listOf(NodeId parent) {
    if (parent == kNoNode) return &m_roots;
    Entry* e = entry(parent);
    return e ? &e->children : nullptr;
}

void Document::touchList(NodeId parent) {
    for (const ListChange& list : m_pending.lists) {
        if (list.parent == parent) return;
    }
    ListChange& list = m_pending.lists.emplace();
    list.parent = parent;
    list.before = *listOf(parent);
}

void Document::renumber(NodeId parent) {
    const Array<NodeId>& list = children(parent);
    for (u32 i = 0; i < list.size(); ++i) {
        Node& node = entry(list[i])->node;
        node.parent = parent;
        node.index = i;
    }
}

void Document::unlink(NodeId id) {
    Entry* e = entry(id);
    touchList(e->node.parent);
    Array<NodeId>& list = *listOf(e->node.parent);
    for (u32 i = 0; i < list.size(); ++i) {
        if (list[i] != id) continue;
        list.removeAt(i);
        break;
    }
    renumber(e->node.parent);
}

void Document::link(NodeId id, NodeId parent, u32 index) {
    if (!entry(parent)) parent = kNoNode;
    touchList(parent);
    Array<NodeId>& list = *listOf(parent);
    list.push(id);
    for (u32 i = list.size() - 1; i > min(index, list.size() - 1); --i) swap(list[i], list[i - 1]);
    renumber(parent);
}

NodeId Document::create(StringView name, NodeId parent, const Transform& place) {
    const NodeId id = m_next++;
    touch(id);
    UniquePtr<Entry> e = makeUnique<Entry>();
    e->node.name = String(name);
    e->node.place = place;
    m_nodes.insert(NodeId(id), nt::move(e));
    link(id, parent, kMaxU32);
    changed(id);
    return id;
}

void Document::removeOne(NodeId id) {
    touch(id);
    unlink(id);
    m_nodes.remove(id);
    changed(id);
}

void Document::remove(NodeId node) {
    if (!entry(node)) return;
    Array<NodeId> below;
    all(below, node);
    // From the ends, so that each one can come back below its parent
    for (u32 i = below.size(); i-- > 0;) removeOne(below[i]);
    removeOne(node);
}

Node& Document::edit(NodeId node) {
    NT_ASSERT(entry(node), "there is no such node");
    touch(node);
    changed(node);
    return entry(node)->node;
}

bool Document::move(NodeId node, NodeId parent, u32 index, bool keepsWorldPlace) {
    Entry* e = entry(node);
    if (!e || isBelow(parent, node)) return false;
    const NodeId before = e->node.parent;
    if (before == parent && index > e->node.index) --index; // it leaves its own place first
    if (before == parent && index == e->node.index) return true;
    const Transform world = worldPlace(node), above = worldPlace(parent);
    touch(node);
    unlink(node);
    link(node, parent, index);
    if (keepsWorldPlace && before != parent) {
        e->node.place = inverse(above) * world;
        e->node.placed = true;
    }
    changed(node);
    return true;
}

String Document::referenceOf(NodeId node) {
    const Node* n = find(node);
    if (!n) return {};
    if (!n->reference.empty()) return n->reference;
    i64 highest = 0;
    for (const auto& e : m_nodes) {
        i64 number = 0;
        if (parseI64(e.value->node.reference, number)) highest = max(highest, number);
    }
    String reference = String::format("%lld", static_cast<long long>(highest + 1));
    edit(node).reference = reference;
    return reference;
}

bool Document::commit(StringView label, u64 merge) {
    if (m_pending.changes.empty()) return false;
    // What was made and removed again never was
    for (u32 i = m_pending.changes.size(); i-- > 0;) {
        Change& change = m_pending.changes[i];
        if (const Entry* e = entry(change.id)) change.after = makeUnique<Node>(e->node);
        if (!change.before && !change.after) m_pending.changes.removeAt(i);
    }
    if (m_pending.changes.empty()) {
        m_pending = {};
        return false;
    }
    for (ListChange& list : m_pending.lists) {
        if (const Array<NodeId>* now = listOf(list.parent)) list.after = *now;
    }
    while (m_steps.size() > m_done) m_steps.pop();
    if (m_saved > m_done && m_saved != kMaxU32) m_saved = kMaxU32;
    if (merge != 0 && merge == m_open && m_done > 0 && m_saved != m_done) {
        Step& last = m_steps.back();
        for (Change& change : m_pending.changes) {
            Change* known = nullptr;
            for (Change& c : last.changes) {
                if (c.id == change.id) known = &c;
            }
            if (known) known->after = nt::move(change.after);
            else last.changes.push(nt::move(change));
        }
        for (ListChange& list : m_pending.lists) {
            ListChange* known = nullptr;
            for (ListChange& l : last.lists) {
                if (l.parent == list.parent) known = &l;
            }
            if (known) known->after = nt::move(list.after);
            else last.lists.push(nt::move(list));
        }
    } else {
        m_pending.label = String(label);
        m_steps.push(nt::move(m_pending));
        ++m_done;
        if (m_steps.size() > kMaxSteps) {
            m_steps.removeAt(0);
            --m_done;
            m_saved = m_saved == 0 || m_saved == kMaxU32 ? kMaxU32 : m_saved - 1;
        }
    }
    m_pending = {};
    m_open = merge;
    return true;
}

void Document::settle(NodeId node, const Transform& place) {
    if (Entry* e = entry(node); e && !e->node.placed) e->node.place = place;
}

void Document::cancel() {
    Step step = nt::move(m_pending);
    m_pending = {};
    apply(step, false);
}

void Document::apply(Step& step, bool forward) {
    for (const Change& change : step.changes) {
        const Node* node = (forward ? change.after : change.before).get();
        if (!node) {
            m_nodes.remove(change.id);
        } else if (Entry* e = entry(change.id)) {
            e->node = *node;
        } else {
            UniquePtr<Entry> fresh = makeUnique<Entry>();
            fresh->node = *node;
            m_nodes.insert(NodeId(change.id), nt::move(fresh));
        }
        changed(change.id);
    }
    for (const ListChange& list : step.lists) {
        if (Array<NodeId>* now = listOf(list.parent)) *now = forward ? list.after : list.before;
    }
    for (const ListChange& list : step.lists) {
        if (listOf(list.parent)) renumber(list.parent);
    }
    m_open = 0;
}

void Document::undo() {
    cancel();
    if (canUndo()) apply(m_steps[--m_done], false);
}
void Document::redo() {
    cancel();
    if (canRedo()) apply(m_steps[m_done++], true);
}
void Document::markSaved() {
    m_saved = m_done;
    m_open = 0;
}

void Document::clear() {
    for (const auto& e : m_nodes) changed(e.key);
    m_nodes.clear();
    m_roots.clear();
    m_steps.clear();
    m_pending = {};
    m_done = m_saved = 0;
    m_open = 0;
    ++m_revision;
}

// --- Files ------------------------------------------------------------------------------------------------------------

struct Document::Reader {
    Document& document;
    const ComponentTypes& types;
    const JsonValue& versions;
    String error;

    bool fail(String message) {
        error = nt::move(message);
        return false;
    }

    // Older versions become the current one, and earlier names the present ones.
    void component(StringView name, const JsonValue& json, Array<NodeComponent>& out) {
        const ComponentTypes::Type* type = types.find(name);
        const u32 version = type ? static_cast<u32>(clamp<i64>(versions[name].asInt(type->version), 1, 0x7FFFFFFF)) : 1;
        if (!type || (version >= type->version && type->name == name)) {
            out.push({String(name), textOf(json)});
            return;
        }
        // Entities are only passed through, so their texts do for numbers
        Array<String> references;
        const auto in = [&](ecs::Entity& entity, String& id) {
            references.push(id);
            entity = {references.size(), 1};
        };
        const auto back = [&](ecs::Entity& entity, String& id) { id = references[entity.index - 1]; };
        const auto ignore = [](const String&) {};
        void* const data = ComponentText::allocate(type->info());
        type->info().construct(data);
        ComponentText::read(json, *type, version, data, nullptr, nullptr, in, ignore);
        String text;
        JsonWriter writer(text);
        ComponentText::write(writer, *type, data, back, ignore);
        ComponentText::free(type->info(), data);
        out.push({type->name, nt::move(text)});
    }

    bool entities(const JsonValue& list, NodeId parent, Array<NodeId>* added, u32 depth) {
        if (!list.isArray() && !list.isNull()) return fail("\"entities\" and \"children\" must be lists");
        if (depth > 200) return fail("entities are too deep below others");
        for (const JsonValue& json : list.items()) {
            if (!json.isObject()) return fail("an entity must be an object: {...}");
            const NodeId id = document.create(json["name"].asString(), parent);
            if (added) added->push(id);
            Node node = document.edit(id);
            const auto ignore = [](const String&) {};
            ComponentText::readPlace(json, node.place, ignore);
            node.placed = !json["position"].isNull() || !json["rotation"].isNull() || !json["scale"].isNull();
            if (!json["id"].isNull()) node.reference = referenceText(json["id"]);
            node.prefab = String(assetReference(json["prefab"]));
            for (const JsonMember& member : json["components"].members()) component(member.key, member.value, node.components);
            for (const JsonValue& name : json["remove"].items()) node.removed.push(String(name.asString()));
            if (json["changes"].isObject()) node.changes = textOf(json["changes"]);
            const JsonValue& settings = json["_editor"];
            node.hidden = settings["hidden"].asBool();
            node.locked = settings["locked"].asBool();
            document.edit(id) = nt::move(node);
            if (!entities(json["children"], id, nullptr, depth + 1)) return false;
        }
        return true;
    }
};

bool Document::read(StringView text, const ComponentTypes& types, String* error) {
    JsonDocument json;
    const auto fail = [&](String message) {
        if (error) *error = nt::move(message);
        return false;
    };
    if (!json.parse(text)) return fail(String::format("line %u: %s", json.error().line, json.error().message));
    if (!json.root().isObject()) return fail("this is no scene");
    Document fresh; // the old one stays if there is something wrong
    fresh.m_next = m_next;
    Reader reader{fresh, types, json.root()["versions"], {}};
    if (!reader.entities(json.root()["entities"], kNoNode, nullptr, 0)) return fail(nt::move(reader.error));
    clear();
    m_nodes = nt::move(fresh.m_nodes);
    m_roots = nt::move(fresh.m_roots);
    m_next = fresh.m_next;
    for (const auto& e : m_nodes) m_changed.push(e.key);
    return true;
}

bool Document::paste(StringView text, const ComponentTypes& types, NodeId parent, Array<NodeId>& added, String* error) {
    JsonDocument json;
    const auto fail = [&](String message) {
        if (error) *error = nt::move(message);
        return false;
    };
    if (!json.parse(text) || !json.root()["entities"].isArray()) return fail("this is no part of a scene");
    // On its own first, where its references are still its own
    Document part;
    Reader reader{part, types, json.root()["versions"], {}};
    if (!reader.entities(json.root()["entities"], kNoNode, nullptr, 0)) return fail(nt::move(reader.error));
    Array<NodeId> order;
    part.all(order);
    HashMap<NodeId, NodeId> made; // from the part to here
    for (const NodeId id : order) {
        const Node& from = *part.find(id);
        const NodeId above = from.parent == kNoNode ? parent : *made.find(from.parent);
        const NodeId node = create(from.parent == kNoNode ? uniqueName(from.name, parent) : from.name, above);
        made.insert(id, node);
        if (from.parent == kNoNode) added.push(node);
        String name = find(node)->name;
        const u32 index = find(node)->index;
        Node& to = edit(node);
        to = from;
        to.name = nt::move(name);
        to.parent = above;
        to.index = index;
        to.reference.clear();
    }
    for (const NodeId id : order) {
        const Node& from = *part.find(id);
        for (const NodeComponent& c : from.components) {
            const ComponentTypes::Type* type = types.find(c.type);
            JsonDocument members;
            if (!type || !members.parse(c.json)) continue;
            // Entities among the new ones, or those of this scene for what is not among them
            bool refers = false;
            Array<String> others;
            const auto in = [&](ecs::Entity& entity, String& reference) {
                refers = true;
                const usize slash = reference.view().find("/");
                const StringView head = reference.view().substr(0, slash == StringView::kNotFound ? reference.size() : slash);
                const NodeId target = part.byReference(head);
                const NodeId* here = target != kNoNode ? made.find(target) : nullptr;
                String now = here ? referenceOf(*here) : String(head);
                now.append(reference.view().substr(head.size()));
                others.push(nt::move(now));
                entity = {others.size(), 1};
            };
            const auto back = [&](ecs::Entity& entity, String& reference) { reference = others[entity.index - 1]; };
            const auto ignore = [](const String&) {};
            void* const data = ComponentText::allocate(type->info());
            type->info().construct(data);
            ComponentText::read(members.root(), *type, type->version, data, nullptr, nullptr, in, ignore);
            if (refers) {
                String now;
                JsonWriter writer(now);
                ComponentText::write(writer, *type, data, back, ignore);
                edit(*made.find(id)).setComponent(c.type, nt::move(now));
            }
            ComponentText::free(type->info(), data);
        }
    }
    return true;
}

String Document::write(const ComponentTypes& types) const { return write(types, m_roots.span()); }

String Document::write(const ComponentTypes& types, Span<const NodeId> nodes, bool withoutPlaces) const {
    String text;
    JsonWriter json(text, true);
    json.beginObject();
    json.key("versions").beginObject();
    Array<StringView> known;
    const auto addVersions = [&](auto&& self, NodeId id) -> void {
        for (const NodeComponent& c : find(id)->components) {
            const ComponentTypes::Type* type = types.find(c.type);
            bool there = !type;
            for (const StringView name : known) there = there || name == c.type;
            if (there) continue;
            known.push(c.type);
            json.key(c.type).integer(type->version);
        }
        for (const NodeId child : children(id)) self(self, child);
    };
    for (const NodeId id : nodes) addVersions(addVersions, id);
    json.endObject();
    const auto writeNode = [&](auto&& self, NodeId id, bool placeless) -> void {
        const Node& n = *find(id);
        json.beginObject();
        if (!n.reference.empty()) writeReference(json.key("id"), n.reference);
        if (!n.name.empty()) json.key("name").string(n.name);
        if (!n.prefab.empty()) json.key("prefab").string((String("@") + n.prefab.view()).view());
        if (!placeless && (n.prefab.empty() || n.placed)) {
            ComponentText::writePlace(json, n.place);
            // Where the prefab has another place, that of the origin has to be said
            if (!n.prefab.empty() && n.place.translation == Vec3{}) json.key("position").beginArray(true).number(0.0f).number(0.0f).number(0.0f).endArray();
        }
        if (!n.components.empty()) {
            json.key("components").beginObject();
            for (const NodeComponent& c : n.components) writeText(json.key(c.type), c.json);
            json.endObject();
        }
        if (!n.removed.empty()) {
            json.key("remove").beginArray(true);
            for (const String& name : n.removed) json.string(name);
            json.endArray();
        }
        if (!n.changes.empty()) writeText(json.key("changes"), n.changes);
        if (n.hidden || n.locked) {
            json.key("_editor").beginObject();
            if (n.hidden) json.key("hidden").boolean(true);
            if (n.locked) json.key("locked").boolean(true);
            json.endObject();
        }
        if (const Array<NodeId>& below = children(id); !below.empty()) {
            json.key("children").beginArray();
            for (const NodeId child : below) self(self, child, false);
            json.endArray();
        }
        json.endObject();
    };
    json.key("entities").beginArray();
    for (const NodeId id : nodes) writeNode(writeNode, id, withoutPlaces);
    json.endArray();
    json.endObject();
    text += "\n";
    return text;
}

// --- ComponentValue ---------------------------------------------------------------------------------------------------

ComponentValue::ComponentValue(const Type& type, StringView json, Document& document, asset::AssetManager* assets, StringView usual) : m_type(type), m_document(document), m_assets(assets) {
    const auto problem = [&](const String& message) { m_problems.push(message); };
    const auto resolve = [&](ecs::Entity& entity, String& id) {
        entity = entityOf(document.byReference(id));
        if (!entity.isNull()) return;
        entity = {kForeign + m_foreign.size(), 1};
        m_foreign.push(id);
    };
    const auto make = [&](StringView first, StringView second) {
        void* const data = ComponentText::allocate(type.info());
        type.info().construct(data);
        const StringView texts[] = {first, second};
        for (const StringView text : texts) {
            JsonDocument members;
            if (!text.empty() && members.parse(text)) ComponentText::read(members.root(), type, type.version, data, nullptr, assets, resolve, problem);
        }
        return data;
    };
    if (!usual.empty()) m_usual = make(usual, {});
    m_problems.clear();
    m_data = make(usual, json);
}

ComponentValue::~ComponentValue() {
    ComponentText::free(m_type.info(), m_data);
    if (m_usual) ComponentText::free(m_type.info(), m_usual);
}

void ComponentValue::visit(runtime::FieldVisitor& visitor, bool changes) {
    ComponentText::visit(m_type, m_data, visitor, changes, m_assets, [&](const String& message) { m_problems.push(message); });
}

String ComponentValue::text() const {
    String out;
    JsonWriter json(out);
    ComponentText::write(json, m_type, m_data, [&](ecs::Entity& entity, String& id) {
        const StringView other = foreign(entity);
        id = other.empty() ? m_document.referenceOf(nodeOf(entity)) : String(other);
    }, [](const String&) {}, false, m_usual);
    return out;
}

} // namespace nt::editor
