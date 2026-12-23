#pragma once

#include <Nothonics/Core/Span.h>
#include <Nothonics/Core/StringView.h>
#include <Nothonics/Core/TypeId.h>

// Compile-time described runtime type information: types, fields, enum values and attributes,
// without RTTI. Describe a type once with the NT_REFLECT_* macros (at global namespace scope):
//
//   struct Settings { f32 volume; i32 quality; String name; };
//   NT_REFLECT_STRUCT_BEGIN(Settings)
//       NT_REFLECT_FIELD(volume, nt::attr::range(0, 1), nt::attr::tooltip("Master volume"))
//       NT_REFLECT_FIELD(quality)
//       NT_REFLECT_FIELD(name)
//   NT_REFLECT_STRUCT_END()
//
// then query it with nt::typeOf<Settings>().
//
// Or let NtReflect write the description, from `REFLECT <header>` of nt_add_game, or nt_reflect(<target> <header>...) in CMake:
//
//   struct NT_REFLECT Settings {
//       f32 volume = 1.0f; // [0, 1] Master volume
//       f32 reach = 2.0f;  // [0, 50 m]
//       i32 step = 0;      // [skip] stays unknown; [hidden] is known, but editors do not show it
//   };
//
// and include <the header's name>.reflect.h where it is used.
namespace nt {

class String;

enum class TypeKind : u8 { Bool, Int, UInt, Float, String, Enum, Struct };

// Metadata on a field or type: a name plus optional numbers and text.
struct Attribute {
    StringView name;
    f64 number0 = 0.0;
    f64 number1 = 0.0;
    StringView text;
};

namespace attr {
constexpr Attribute range(f64 minimum, f64 maximum) { return {"range", minimum, maximum, {}}; }
constexpr Attribute tooltip(StringView text) { return {"tooltip", 0.0, 0.0, text}; }
constexpr Attribute displayName(StringView text) { return {"displayName", 0.0, 0.0, text}; }
constexpr Attribute units(StringView text) { return {"units", 0.0, 0.0, text}; }
constexpr Attribute hidden() { return {"hidden", 0.0, 0.0, {}}; }
} // namespace attr

struct TypeInfo;

struct FieldInfo {
    StringView name;
    const TypeInfo* type;
    u32 offset;
    Span<const Attribute> attributes;

    const Attribute* findAttribute(StringView attributeName) const;
    void* pointer(void* object) const { return static_cast<u8*>(object) + offset; }
    const void* pointer(const void* object) const { return static_cast<const u8*>(object) + offset; }
};

struct EnumValue {
    StringView name;
    i64 value;
};

struct TypeInfo {
    StringView name;
    TypeId id;
    u32 size;
    u32 alignment;
    TypeKind kind;
    Span<const FieldInfo> fields;
    Span<const EnumValue> enumValues;
    Span<const Attribute> attributes;

    const FieldInfo* findField(StringView fieldName) const;
    const Attribute* findAttribute(StringView attributeName) const;
    // Name of an enum value; empty if the value has no name.
    StringView enumName(i64 value) const;
    bool enumValue(StringView valueName, i64& value) const;
};

// Specialized by the NT_REFLECT_* macros and for the built-in types below.
template <typename T>
struct Reflection;

template <typename T>
concept Reflected = requires { Reflection<RemoveCVRefT<T>>::info(); };

template <typename T>
const TypeInfo& typeOf() {
    return Reflection<RemoveCVRefT<T>>::info();
}

#define NT_REFLECT_DECLARE_BUILTIN(Type)    \
    template <>                             \
    struct Reflection<Type> {               \
        static const TypeInfo& info();      \
    };
NT_REFLECT_DECLARE_BUILTIN(bool)
NT_REFLECT_DECLARE_BUILTIN(i8)
NT_REFLECT_DECLARE_BUILTIN(u8)
NT_REFLECT_DECLARE_BUILTIN(i16)
NT_REFLECT_DECLARE_BUILTIN(u16)
NT_REFLECT_DECLARE_BUILTIN(i32)
NT_REFLECT_DECLARE_BUILTIN(u32)
NT_REFLECT_DECLARE_BUILTIN(i64)
NT_REFLECT_DECLARE_BUILTIN(u64)
NT_REFLECT_DECLARE_BUILTIN(f32)
NT_REFLECT_DECLARE_BUILTIN(f64)
NT_REFLECT_DECLARE_BUILTIN(String)
#undef NT_REFLECT_DECLARE_BUILTIN

} // namespace nt

#define NT_REFLECT_STRUCT_BEGIN(Type)              \
    template <>                                    \
    struct nt::Reflection<Type> {                  \
        using Self = Type;                         \
        static const ::nt::TypeInfo& info() {      \
            static const ::nt::FieldInfo fields[] = {

// NT_REFLECT_FIELD(member [, attributes...])
#define NT_REFLECT_FIELD(member, ...)                                                                          \
    ::nt::FieldInfo{#member, &::nt::typeOf<decltype(Self::member)>(),                                          \
                    static_cast<::nt::u32>(__builtin_offsetof(Self, member)),                                  \
                    ::nt::Span<const ::nt::Attribute>(__VA_OPT__([]() -> ::nt::Span<const ::nt::Attribute> {   \
                        static constexpr ::nt::Attribute attributes[] = {__VA_ARGS__};                         \
                        return attributes;                                                                     \
                    }()))},

#define NT_REFLECT_STRUCT_END()                                                                               \
            };                                                                                                \
            static const ::nt::TypeInfo type{::nt::typeName<Self>(), ::nt::typeIdOf<Self>(), sizeof(Self),     \
                                             alignof(Self),          ::nt::TypeKind::Struct, fields, {}, {}};  \
            return type;                                                                                      \
        }                                                                                                     \
    };

#define NT_REFLECT_ENUM_BEGIN(Type)                \
    template <>                                    \
    struct nt::Reflection<Type> {                  \
        using Self = Type;                         \
        static const ::nt::TypeInfo& info() {      \
            static const ::nt::EnumValue values[] = {

#define NT_REFLECT_ENUM_VALUE(enumerator) ::nt::EnumValue{#enumerator, static_cast<::nt::i64>(Self::enumerator)},

#define NT_REFLECT_ENUM_END()                                                                                 \
            };                                                                                                \
            static const ::nt::TypeInfo type{::nt::typeName<Self>(), ::nt::typeIdOf<Self>(), sizeof(Self),     \
                                             alignof(Self),          ::nt::TypeKind::Enum, {}, values, {}};    \
            return type;                                                                                      \
        }                                                                                                     \
    };
