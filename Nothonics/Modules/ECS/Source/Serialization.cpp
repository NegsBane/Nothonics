// World serialization.
//
// Layout (integers are variable-length):
//   "NTW1"
//   types:     count, then per type: name, storage (0 reflected, 1 custom, 2 tag), schema if reflected
//   entities:  count N, then per entity (parents before children, siblings in order):
//              component count, then per component: type index, value blob (length + bytes)
//   resources: count, then per resource: type index, value blob
// A schema is: kind, size, and for structs the field count followed by (name, schema) per field.
// Entity references are written as 1 + the entity's position in the file (0 = null).

#include <Nothonics/Core/Allocator.h>
#include <Nothonics/Core/HashMap.h>
#include <Nothonics/Core/String.h>
#include <Nothonics/ECS/Hierarchy.h>
#include <Nothonics/ECS/Serialization.h>

namespace nt::ecs {

namespace {

constexpr u8 kMagic[4] = {'N', 'T', 'W', '1'};
constexpr u8 kKindEntity = 100;
enum Storage : u8 { kReflected = 0, kCustom = 1, kTag = 2 };

bool isEntityType(const TypeInfo& type) { return type.id == typeIdOf<Entity>(); }

// --- Writing ---------------------------------------------------------------------------------

void writeSchema(BinaryWriter& writer, const TypeInfo& type) {
    if (isEntityType(type)) {
        writer.write<u8>(kKindEntity);
        writer.write<u8>(8);
        return;
    }
    writer.write<u8>(static_cast<u8>(type.kind));
    writer.write<u8>(static_cast<u8>(type.size > 255 ? 255 : type.size));
    if (type.kind == TypeKind::Struct) {
        writer.writeVarU64(type.fields.size());
        for (const FieldInfo& field : type.fields) {
            writer.writeString(field.name);
            writeSchema(writer, *field.type);
        }
    }
}

i64 readSigned(const void* data, u32 size) {
    switch (size) {
    case 1: return *static_cast<const i8*>(data);
    case 2: return *static_cast<const i16*>(data);
    case 4: return *static_cast<const i32*>(data);
    default: return *static_cast<const i64*>(data);
    }
}

u64 readUnsigned(const void* data, u32 size) {
    switch (size) {
    case 1: return *static_cast<const u8*>(data);
    case 2: return *static_cast<const u16*>(data);
    case 4: return *static_cast<const u32*>(data);
    default: return *static_cast<const u64*>(data);
    }
}

void storeInteger(void* data, u32 size, u64 bits) {
    switch (size) {
    case 1: *static_cast<u8*>(data) = static_cast<u8>(bits); break;
    case 2: *static_cast<u16*>(data) = static_cast<u16>(bits); break;
    case 4: *static_cast<u32*>(data) = static_cast<u32>(bits); break;
    default: *static_cast<u64*>(data) = bits; break;
    }
}

struct SaveContext {
    HashMap<u64, u32> positions; // entity bits -> position in the file
};

void writeValue(BinaryWriter& writer, const TypeInfo& type, const void* data, const SaveContext& context) {
    if (isEntityType(type)) {
        const Entity entity = *static_cast<const Entity*>(data);
        const u32* position = context.positions.find(entity.bits());
        writer.writeVarU64(position ? *position + 1 : 0);
        return;
    }
    switch (type.kind) {
    case TypeKind::Bool: writer.write<u8>(*static_cast<const bool*>(data) ? 1 : 0); break;
    case TypeKind::Int: writer.writeVarI64(readSigned(data, type.size)); break;
    case TypeKind::UInt: writer.writeVarU64(readUnsigned(data, type.size)); break;
    case TypeKind::Float:
        if (type.size == 4) writer.write<f32>(*static_cast<const f32*>(data));
        else writer.write<f64>(*static_cast<const f64*>(data));
        break;
    case TypeKind::String: writer.writeString(static_cast<const String*>(data)->view()); break;
    case TypeKind::Enum: writer.writeString(type.enumName(readSigned(data, type.size))); break;
    case TypeKind::Struct:
        for (const FieldInfo& field : type.fields) {
            writeValue(writer, *field.type, field.pointer(data), context);
        }
        break;
    }
}

// --- Reading ---------------------------------------------------------------------------------

struct SchemaNode {
    u8 kind;
    u8 size;
    StringView name;
    Array<u32> children; // indices into the node list
};

struct LoadContext {
    Array<SchemaNode> nodes;
    Array<Entity> entities; // by position in the file
};

// Parses a schema into ctx.nodes; returns its root index.
u32 readSchema(BinaryReader& reader, LoadContext& context, StringView name, u32 depth = 0) {
    const u32 index = context.nodes.size();
    const u8 kind = reader.read<u8>();
    const u8 size = reader.read<u8>();
    context.nodes.push(SchemaNode{kind, size, name, Array<u32>()});
    if (context.nodes[index].kind == static_cast<u8>(TypeKind::Struct) && depth < 32) {
        const u64 count = reader.readVarU64();
        for (u64 i = 0; i < count && !reader.failed(); ++i) {
            const StringView fieldName = reader.readString();
            const u32 child = readSchema(reader, context, fieldName, depth + 1);
            context.nodes[index].children.push(child);
        }
    }
    return index;
}

void skipValue(BinaryReader& reader, const LoadContext& context, u32 nodeIndex) {
    const SchemaNode& node = context.nodes[nodeIndex];
    switch (node.kind) {
    case kKindEntity:
    case static_cast<u8>(TypeKind::Int):
    case static_cast<u8>(TypeKind::UInt): reader.readVarU64(); break;
    case static_cast<u8>(TypeKind::Bool): reader.read<u8>(); break;
    case static_cast<u8>(TypeKind::Float): node.size == 4 ? static_cast<void>(reader.read<f32>()) : static_cast<void>(reader.read<f64>()); break;
    case static_cast<u8>(TypeKind::String):
    case static_cast<u8>(TypeKind::Enum): reader.readString(); break;
    case static_cast<u8>(TypeKind::Struct):
        for (u32 child : node.children) skipValue(reader, context, child);
        break;
    default: break;
    }
}

// Reads a value written with schema `nodeIndex` into `data` of the current type (fields matched by
// name; anything that no longer fits is skipped).
void readValue(BinaryReader& reader, const LoadContext& context, u32 nodeIndex, const TypeInfo* type, void* data) {
    const SchemaNode& node = context.nodes[nodeIndex];
    if (!type) {
        skipValue(reader, context, nodeIndex);
        return;
    }
    if (node.kind == kKindEntity) {
        const u64 position = reader.readVarU64();
        if (isEntityType(*type)) {
            *static_cast<Entity*>(data) = position > 0 && position <= context.entities.size() ? context.entities[static_cast<u32>(position - 1)]
                                                                                              : Entity::null();
        }
        return;
    }
    const TypeKind kind = static_cast<TypeKind>(node.kind);
    const bool integer = kind == TypeKind::Int || kind == TypeKind::UInt;
    const bool targetInteger = type->kind == TypeKind::Int || type->kind == TypeKind::UInt;
    if (kind != type->kind && !(integer && targetInteger)) {
        skipValue(reader, context, nodeIndex); // the field changed kind: keep its default
        return;
    }
    switch (kind) {
    case TypeKind::Bool: *static_cast<bool*>(data) = reader.read<u8>() != 0; break;
    case TypeKind::Int: storeInteger(data, type->size, static_cast<u64>(reader.readVarI64())); break;
    case TypeKind::UInt: storeInteger(data, type->size, reader.readVarU64()); break;
    case TypeKind::Float: {
        const f64 value = node.size == 4 ? static_cast<f64>(reader.read<f32>()) : reader.read<f64>();
        if (type->size == 4) *static_cast<f32*>(data) = static_cast<f32>(value);
        else *static_cast<f64*>(data) = value;
        break;
    }
    case TypeKind::String: {
        const StringView text = reader.readString();
        String& target = *static_cast<String*>(data);
        target.clear();
        target.append(text);
        break;
    }
    case TypeKind::Enum: {
        i64 value = 0;
        if (type->enumValue(reader.readString(), value)) storeInteger(data, type->size, static_cast<u64>(value));
        break;
    }
    case TypeKind::Struct:
        for (u32 child : node.children) {
            const FieldInfo* field = type->findField(context.nodes[child].name);
            readValue(reader, context, child, field ? field->type : nullptr, field ? field->pointer(data) : nullptr);
        }
        break;
    }
}

// Entities in hierarchy order: each root followed by its descendants, siblings in order.
void collectInOrder(const World& world, Entity entity, Array<Entity>& out) {
    out.push(entity);
    for (Entity child : childrenOf(world, entity)) collectInOrder(world, child, out);
}

bool saveable(const ComponentInfo& info) {
    return info.serialized && (info.size == 0 || info.save || info.reflection);
}

void writeComponentValue(BinaryWriter& writer, const ComponentInfo& info, const void* value, const SaveContext& context) {
    BinaryWriter blob;
    if (info.size == 0) {
        // a tag: presence only
    } else if (info.save) {
        info.save(blob, value);
    } else {
        writeValue(blob, *info.reflection, value, context);
    }
    writer.writeVarU64(blob.size());
    writer.writeBytes(blob.bytes().data(), blob.size());
}

} // namespace

void saveWorld(const World& world, Array<u8>& out) {
    Array<Entity> all;
    world.allEntities(all);
    Array<Entity> ordered;
    for (Entity entity : all) {
        if (!world.has<Parent>(entity) || !world.alive(parentOf(world, entity))) collectInOrder(world, entity, ordered);
    }
    SaveContext context;
    for (u32 i = 0; i < ordered.size(); ++i) context.positions.insert(ordered[i].bits(), i);

    // The component types used (by entities or resources), in a table.
    Array<ComponentId> types;
    HashMap<ComponentId, u32> typeIndex;
    auto addType = [&](ComponentId id) {
        if (!typeIndex.contains(id) && saveable(componentInfo(id))) {
            typeIndex.insert(id, types.size());
            types.push(id);
        }
    };
    for (Entity entity : ordered) {
        for (ComponentId id : world.componentsOf(entity)) addType(id);
    }
    const Array<ComponentId> resources = world.resourceTypes();
    for (ComponentId id : resources) addType(id);

    BinaryWriter writer;
    writer.writeBytes(kMagic, sizeof(kMagic));
    writer.writeVarU64(types.size());
    for (ComponentId id : types) {
        const ComponentInfo& info = componentInfo(id);
        writer.writeString(info.name);
        const u8 storage = info.size == 0 ? kTag : info.save ? kCustom : kReflected;
        writer.write<u8>(storage);
        if (storage == kReflected) writeSchema(writer, *info.reflection);
    }
    writer.writeVarU64(ordered.size());
    for (Entity entity : ordered) {
        u32 count = 0;
        for (ComponentId id : world.componentsOf(entity)) count += typeIndex.contains(id) ? 1 : 0;
        writer.writeVarU64(count);
        for (ComponentId id : world.componentsOf(entity)) {
            const u32* index = typeIndex.find(id);
            if (!index) continue;
            writer.writeVarU64(*index);
            writeComponentValue(writer, componentInfo(id), world.getComponent(entity, id), context);
        }
    }
    u32 resourceCount = 0;
    for (ComponentId id : resources) resourceCount += typeIndex.contains(id) ? 1 : 0;
    writer.writeVarU64(resourceCount);
    for (ComponentId id : resources) {
        const u32* index = typeIndex.find(id);
        if (!index) continue;
        writer.writeVarU64(*index);
        writeComponentValue(writer, componentInfo(id), world.resourceRaw(id), context);
    }
    const Span<const u8> bytes = writer.bytes();
    const u32 start = out.size();
    out.resize(start + bytes.size());
    __builtin_memcpy(out.data() + start, bytes.data(), bytes.size());
}

bool loadWorld(World& world, Span<const u8> data) {
    BinaryReader reader(data);
    u8 magic[4] = {};
    reader.readBytes(magic, sizeof(magic));
    if (reader.failed() || __builtin_memcmp(magic, kMagic, sizeof(magic)) != 0) {
        return false;
    }
    struct SavedType {
        ComponentId id; // kInvalidComponent if no longer registered
        u8 storage;
        u32 schema;
    };
    LoadContext context;
    Array<SavedType> types;
    const u64 typeCount = reader.readVarU64();
    for (u64 i = 0; i < typeCount && !reader.failed(); ++i) {
        const StringView name = reader.readString();
        SavedType type{findComponent(name), reader.read<u8>(), kMaxU32};
        if (type.storage == kReflected) type.schema = readSchema(reader, context, name);
        types.push(type);
    }
    if (reader.failed()) return false;

    // Create every entity first, so references between them can be resolved.
    const u64 entityCount = reader.readVarU64();
    if (reader.failed() || entityCount > reader.remaining()) return false;
    for (u64 i = 0; i < entityCount; ++i) context.entities.push(world.create());

    auto readComponent = [&](u32 typeIndex, void* (*place)(void* user, ComponentId id, void* value), void* user) {
        const StringView blob = reader.readString();
        if (typeIndex >= types.size()) return;
        const SavedType& saved = types[typeIndex];
        if (saved.id == kInvalidComponent) return; // a type this build no longer has
        const ComponentInfo& info = componentInfo(saved.id);
        if (info.size == 0) {
            place(user, saved.id, nullptr);
            return;
        }
        if (!info.construct) return;
        alignas(16) u8 inlineBuffer[256];
        void* value = info.size <= sizeof(inlineBuffer) && info.alignment <= 16
                          ? inlineBuffer
                          : heapAllocator().allocate(info.size, info.alignment > 16 ? info.alignment : 16);
        info.construct(value);
        BinaryReader blobReader(Span<const u8>(reinterpret_cast<const u8*>(blob.data()), blob.size()));
        bool ok = true;
        if (saved.storage == kCustom && info.load) {
            ok = info.load(blobReader, value);
        } else if (saved.storage == kReflected && info.reflection) {
            readValue(blobReader, context, saved.schema, info.reflection, value);
        } else {
            ok = false;
        }
        if (ok && !blobReader.failed()) place(user, saved.id, value);
        info.destruct(value);
        if (value != inlineBuffer) heapAllocator().deallocate(value, info.size, info.alignment > 16 ? info.alignment : 16);
    };

    struct EntityTarget {
        World* world;
        Entity entity;
    };
    for (u64 i = 0; i < entityCount && !reader.failed(); ++i) {
        EntityTarget target{&world, context.entities[static_cast<u32>(i)]};
        const u64 componentCount = reader.readVarU64();
        for (u64 c = 0; c < componentCount && !reader.failed(); ++c) {
            const u32 typeIndex = static_cast<u32>(reader.readVarU64());
            readComponent(typeIndex, [](void* user, ComponentId id, void* value) -> void* {
                auto* t = static_cast<EntityTarget*>(user);
                return t->world->addComponent(t->entity, id, value);
            }, &target);
        }
    }
    const u64 resourceCount = reader.readVarU64();
    for (u64 i = 0; i < resourceCount && !reader.failed(); ++i) {
        const u32 typeIndex = static_cast<u32>(reader.readVarU64());
        readComponent(typeIndex, [](void* user, ComponentId id, void* value) -> void* {
            return value ? static_cast<World*>(user)->setResourceRaw(id, value) : nullptr;
        }, &world);
    }

    // Children lists from the Parent components, in file order (which is sibling order).
    for (Entity entity : context.entities) {
        const Parent* parent = world.get<Parent>(entity);
        if (!parent) continue;
        const Entity parentEntity = parent->entity;
        if (!world.alive(parentEntity)) {
            world.remove<Parent>(entity);
            continue;
        }
        Children* children = world.getMut<Children>(parentEntity);
        if (!children) children = &world.add(parentEntity, Children());
        children->entities.push(entity);
    }
    return !reader.failed();
}

} // namespace nt::ecs
