#include <Nothonics/Core/Reflection.h>
#include <Nothonics/Core/String.h>

namespace nt {

namespace {

const Attribute* findIn(Span<const Attribute> attributes, StringView name) {
    for (const Attribute& attribute : attributes) {
        if (attribute.name == name) {
            return &attribute;
        }
    }
    return nullptr;
}

} // namespace

const Attribute* FieldInfo::findAttribute(StringView attributeName) const { return findIn(attributes, attributeName); }

const Attribute* TypeInfo::findAttribute(StringView attributeName) const { return findIn(attributes, attributeName); }

const FieldInfo* TypeInfo::findField(StringView fieldName) const {
    for (const FieldInfo& field : fields) {
        if (field.name == fieldName) {
            return &field;
        }
    }
    return nullptr;
}

StringView TypeInfo::enumName(i64 value) const {
    for (const EnumValue& entry : enumValues) {
        if (entry.value == value) {
            return entry.name;
        }
    }
    return {};
}

bool TypeInfo::enumValue(StringView valueName, i64& value) const {
    for (const EnumValue& entry : enumValues) {
        if (entry.name == valueName) {
            value = entry.value;
            return true;
        }
    }
    return false;
}

#define NT_REFLECT_DEFINE_BUILTIN(Type, Kind)                                                                      \
    const TypeInfo& Reflection<Type>::info() {                                                                     \
        static const TypeInfo type{typeName<Type>(), typeIdOf<Type>(), sizeof(Type), alignof(Type), TypeKind::Kind, \
                                   {}, {}, {}};                                                                    \
        return type;                                                                                               \
    }

NT_REFLECT_DEFINE_BUILTIN(bool, Bool)
NT_REFLECT_DEFINE_BUILTIN(i8, Int)
NT_REFLECT_DEFINE_BUILTIN(u8, UInt)
NT_REFLECT_DEFINE_BUILTIN(i16, Int)
NT_REFLECT_DEFINE_BUILTIN(u16, UInt)
NT_REFLECT_DEFINE_BUILTIN(i32, Int)
NT_REFLECT_DEFINE_BUILTIN(u32, UInt)
NT_REFLECT_DEFINE_BUILTIN(i64, Int)
NT_REFLECT_DEFINE_BUILTIN(u64, UInt)
NT_REFLECT_DEFINE_BUILTIN(f32, Float)
NT_REFLECT_DEFINE_BUILTIN(f64, Float)
NT_REFLECT_DEFINE_BUILTIN(String, String)

} // namespace nt
