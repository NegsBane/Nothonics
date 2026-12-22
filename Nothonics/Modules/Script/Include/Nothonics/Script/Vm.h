#pragma once

// Runs scripts. (The language: Docs/Scripting.md)
//
//   script::Vm vm;
//   vm.define("shake", [](script::Call& call) { camera.shake(call.number(0)); return script::Value(); }, 1, 1);
//   script::Compiled compiled;
//   script::compile("fn hit(power) { shake(power * 2)\n wait(1)\n shake(0) }", "Hit.script", compiled);
//   script::Module* module = vm.make(vm.load(compiled));
//   vm.call(vm.function(module, "hit"), {&power, 1}, module);
//   each frame: vm.update(dt);                 // goes on with what waits
//
// Scripts cannot harm the program: they have no pointers, and loops without an end, endless recursion and too much memory are
// errors that end the call. All on one thread.
//
// Objects are freed when no script refers to them. Collections happen at loops and calls of scripts and in update(), never
// while a function of the program runs, unless that calls a script: keep() what must survive then, and what C++ stores.

#include <Nothonics/Core/HashMap.h>
#include <Nothonics/Core/Random.h>
#include <Nothonics/Core/Span.h>
#include <Nothonics/Core/String.h>
#include <Nothonics/Script/Compiled.h>
#include <Nothonics/Script/Value.h>

namespace nt::script {

class Vm;
struct Program; // a Compiled in a Vm

// A call of a function of the program around.
struct Call {
    Vm& vm;
    Value* args; // with methods, the first one is the object
    u32 count;
    void* user;
    const char* name;

    // Arguments; another type is an error of the script, and gives a harmless value.
    f64 number(u32 i);
    f64 number(u32 i, f64 otherwise) { return has(i) ? number(i) : otherwise; }
    i32 whole(u32 i); // rounded down
    bool flag(u32 i) { return i < count && args[i].isTrue(); }
    StringView text(u32 i);
    Vec3 vector(u32 i);
    List* list(u32 i); // null if it is none
    Map* map(u32 i);
    bool has(u32 i) const { return i < count && !args[i].isNull(); }
    const Value& arg(u32 i) const;

    // Ends the call of the script with a message.
    Value fail(const char* format, ...) NT_PRINTF_FORMAT(2, 3);
};
using NativeFunction = Value (*)(Call& call);
inline constexpr u32 kAnyCount = 255;

// The program around, as far as the Vm does not know it.
class Host {
public:
    virtual ~Host() = default;
    // Members of entities and Host values that are not defined with Vm::property or method. False: there is none.
    virtual bool get(Vm& vm, const Value& object, StringView name, Value& value) { return NT_UNUSED(vm), NT_UNUSED(object), NT_UNUSED(name), NT_UNUSED(value), false; }
    virtual bool set(Vm& vm, const Value& object, StringView name, const Value& value) { return NT_UNUSED(vm), NT_UNUSED(object), NT_UNUSED(name), NT_UNUSED(value), false; }
    // How entities and Host values are printed
    virtual void describe(const Value& value, String& out) { NT_UNUSED(value), out += "?"; }
    virtual void print(StringView text);
    // With where it happened. `owner` can be null. By default to the log.
    virtual void error(Module* owner, StringView message);
};

struct VmDesc {
    u64 maxMemory = 256ull << 20; // bytes
    u32 maxSteps = 20'000'000;    // rounds of loops and calls until a call from outside must end or wait
    u32 maxDepth = 200;           // of calls in calls
    u64 seed = 1;                 // of random()
};

enum class Outcome : u8 { Done, Waiting, Failed };

class Vm {
public:
    explicit Vm(Host* host = nullptr, const VmDesc& desc = {});
    ~Vm();
    Vm(const Vm&) = delete;
    Vm& operator=(const Vm&) = delete;

    // --- What scripts can use --------------------------------------------------------------------------------------
    // Before load().
    void define(const char* name, NativeFunction function, u32 least, u32 most, void* user = nullptr);
    void define(const char* name, const Value& value);
    void method(Type type, const char* name, NativeFunction function, u32 least, u32 most, void* user = nullptr); // without the object
    void property(Type type, const char* name, NativeFunction get, NativeFunction set = nullptr, void* user = nullptr);

    // --- Scripts ----------------------------------------------------------------------------------------------------
    // Null: it uses names that nobody knows.
    Program* load(const Compiled& compiled);
    struct ModuleDesc {
        Value self;
        Map* properties = nullptr; // values of `prop`s by name, instead of those in the script
        Module* (*import)(void* user, StringView path) = nullptr;
        void* user = nullptr;
    };
    // Runs what is outside of its functions. Null: that failed. Stays as long as it is kept.
    Module* make(Program* program, const ModuleDesc& desc);
    Module* make(Program* program) { return make(program, {}); }
    // Its tasks end.
    void stop(Module* module);

    // Null if it has none
    Value function(const Module* module, StringView name) const;
    // Of all but imports; false: there is none
    bool get(const Module* module, StringView name, Value& value) const;
    bool set(Module* module, StringView name, const Value& value);
    static const Array<Compiled::Global>& globals(const Module* module);
    static Value& global(Module* module, u32 index);
    static const Value& self(const Module* module);
    // Of a property, as the script has it
    static Value defaultOf(const Module* module, u32 global);
    // For keep()
    static Value value(Module* module);
    static Value value(Program* program);

    // --- Running ----------------------------------------------------------------------------------------------------
    // Arguments that the function does not want are left out, others are null. Errors go to the host. `result`: what it returns,
    // or its task if it waits; see over().
    Outcome call(const Value& function, Span<const Value> args = {}, Module* owner = nullptr, Value* result = nullptr);
    static bool over(const Value& task);
    static u32 parameters(const Value& function);
    // Time for what waits. Also collects.
    void update(f64 deltaSeconds);
    f64 time() const { return m_now; }
    u32 waiting() const { return m_waiting.size(); }
    // For functions of the program: the script goes on after so many seconds, or with the next update().
    void wait(f64 seconds);
    // For functions of the program: whose call this is; can be null
    Module* caller() const;

    // --- Values -----------------------------------------------------------------------------------------------------
    Value text(StringView text);
    List* list();
    Map* map();
    // As scripts print it
    void print(const Value& value, String& out) const;
    // Until release(), as often as it was kept
    void keep(const Value& value);
    void release(const Value& value);
    // False: there is no room for so many bytes more, and the call fails.
    bool room(u64 bytes);
    void fail(const char* format, ...) NT_PRINTF_FORMAT(2, 3);
    bool failed() const { return m_failed; }

    void collect(); // now
    u64 memory() const { return m_memory.used; }
    u32 collections() const { return m_collections; }
    Random random;

private:
    struct Memory final : Allocator {
        u64 used = 0;
        void* allocate(usize size, usize alignment) override;
        void deallocate(void* pointer, usize size, usize alignment) override;
    };
    struct Member {
        Type type = Type::Null;
        const Text* name = nullptr;
        NativeFunction get = nullptr, set = nullptr;
        void* user = nullptr;
        Value method;
    };
    struct Cell;
    struct Closure;
    struct Native;
    struct Frame;
    friend struct Library;
    friend struct Module;
    friend struct Task;
    friend struct Program;

    template <typename T>
    T* add(T* object);
    const Text* name(StringView text); // the one object for this name
    Member* member(Type type, const Text* name);
    Member& addMember(Type type, const char* name);
    void defineLibrary();

    Task* takeTask();
    void begin(Task* task, const Value& function, Span<const Value> args, Module* owner);
    Outcome run(Task* task);
    Outcome execute(Task* task);
    bool enter(Task* task, const Value& function, u32 base, u32 result, u32 count, bool exact);
    bool pause(); // at loops and calls: enough time and memory?
    void end(Task* task, bool stopped);
    void report(Task* task);

    bool arithmetic(u8 op, const Value& a, const Value& b, Value& out);
    bool less(const Value& a, const Value& b, bool orEqual, bool& out);
    bool getField(const Value& object, const Text* name, u16& hint, Value& out);
    bool setField(Value& object, const Text* name, u16& hint, const Value& value);
    bool getItem(const Value& object, const Value& index, Value& out);
    bool setItem(Value& object, const Value& index, const Value& value);
    bool forEach(Value* state);
    void print(const Value& value, String& out, u32 depth) const;

    void mark(const Value& value) { if (value.isObject()) mark(value.object()); }
    void mark(Object* object);
    void markChildren(Object* object);
    bool sweep(u32 count); // true: done
    void destroy(Object* object);

    Host m_defaultHost;
    Host* m_host;
    VmDesc m_desc;
    Memory m_memory;
    Object* m_objects = nullptr;
    HashMap<StringView, Text*> m_names;
    HashMap<StringView, Value> m_defined;
    Array<Member> m_members;
    HashMap<u64, u32> m_memberIndex;
    HashMap<Object*, u32> m_kept;
    Array<Task*> m_idle, m_waiting, m_due;
    Task* m_running = nullptr;
    u32 m_nesting = 0;
    u32 m_steps = 0;
    f64 m_now = 0.0;
    f64 m_wake = 0.0;
    bool m_wantsWait = false;
    bool m_failed = false;
    String m_message;
    mutable String m_scratch;
    // Collecting: marks all at once, and then frees bit by bit
    u8 m_color = 1;
    Object** m_sweeping = nullptr;
    Array<Object*> m_gray;
    u64 m_threshold = 1u << 20;
    u32 m_collections = 0;
};

} // namespace nt::script
