#pragma once

#include <Nothonics/Core/Function.h>
#include <Nothonics/Core/String.h>
#include <Nothonics/Core/Utility.h>

// Console variables: named, typed settings that can be changed at runtime (from the command
// line, a console or a config file). Define them as globals; they register themselves:
//
//   nt::CVar<f32> gMouseSensitivity("input.mouseSensitivity", 1.0f, "Mouse look speed");
//
// Registration happens during static initialization; the registry is not thread-safe, so
// change variables from one thread (normally the main thread).
namespace nt {

enum class CVarType : u8 { Bool, Int, Float, String };

enum class CVarFlags : u32 { // NOLINT(performance-enum-size): room for future flags
    None = 0,
    ReadOnly = 1u << 0, // cannot be set at runtime
    Archive = 1u << 1,  // saved to the user's config
    Cheat = 1u << 2,    // development / cheat setting
};
NT_ENUM_FLAGS(CVarFlags)

class CVarBase {
public:
    using ChangeCallback = void (*)(CVarBase& variable);

    StringView name() const { return m_name; }
    StringView description() const { return m_description; }
    CVarType type() const { return m_type; }
    CVarFlags flags() const { return m_flags; }

    // Parses and sets the value. Fails on syntax errors and for read-only variables.
    bool setFromString(StringView text);
    String toString() const;
    void resetToDefault();
    bool isDefault() const;

    void setOnChange(ChangeCallback callback) { m_onChange = callback; }

    CVarBase(const CVarBase&) = delete;
    CVarBase& operator=(const CVarBase&) = delete;

protected:
    union Value {
        bool boolean;
        i64 integer;
        f64 number;
    };

    CVarBase(const char* name, const char* description, CVarType type, CVarFlags flags);
    ~CVarBase();

    void notifyChanged();

    Value m_value{};
    Value m_default{};
    String m_string;
    String m_defaultString;

private:
    friend CVarBase* findCVar(StringView name);
    friend void forEachCVar(FunctionRef<void(CVarBase&)> visit);

    StringView m_name;
    StringView m_description;
    CVarType m_type;
    CVarFlags m_flags;
    friend void endCVarReplacement();
    void unlink();

    ChangeCallback m_onChange = nullptr;
    CVarBase* m_next = nullptr;
    CVarBase* m_before = nullptr; // whose place it takes
};

// T is bool, i32, i64, f32, f64 or String.
template <typename T>
class CVar : public CVarBase {
public:
    static constexpr CVarType kType = kIsSame<T, bool>    ? CVarType::Bool
                                      : kIsIntegral<T>    ? CVarType::Int
                                      : kIsFloatingPoint<T> ? CVarType::Float
                                                          : CVarType::String;

    CVar(const char* name, const T& defaultValue, const char* description = "", CVarFlags flags = CVarFlags::None)
        : CVarBase(name, description, kType, flags) {
        store(m_default, m_defaultString, defaultValue);
        resetToDefault();
    }

    auto get() const {
        if constexpr (kType == CVarType::Bool) {
            return m_value.boolean;
        } else if constexpr (kType == CVarType::Int) {
            return static_cast<T>(m_value.integer);
        } else if constexpr (kType == CVarType::Float) {
            return static_cast<T>(m_value.number);
        } else {
            return m_string.view();
        }
    }

    void set(const T& value) {
        store(m_value, m_string, value);
        notifyChanged();
    }

private:
    static void store(Value& value, String& text, const T& input) {
        if constexpr (kType == CVarType::Bool) {
            value.boolean = input;
        } else if constexpr (kType == CVarType::Int) {
            value.integer = static_cast<i64>(input);
        } else if constexpr (kType == CVarType::Float) {
            value.number = static_cast<f64>(input);
        } else {
            text = StringView(input);
        }
    }
};

CVarBase* findCVar(StringView name);

// For code that is loaded again while the program runs: variables that are made between the two take the place of those with
// the same names, and their values.
void beginCVarReplacement();
void endCVarReplacement();
void forEachCVar(FunctionRef<void(CVarBase&)> visit);

// Sets a variable by name from text; logs and returns false on unknown names or bad values.
bool setCVar(StringView name, StringView value);

} // namespace nt
