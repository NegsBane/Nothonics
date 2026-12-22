#include "Objects.h"

#include <Nothonics/Core/Hash.h>
#include <Nothonics/Core/Log.h>
#include <Nothonics/Core/Memory.h>
#include <Nothonics/Core/Number.h>
#include <Nothonics/Math/Scalar.h>

namespace nt::script {

namespace {
constexpr u32 kMaxNesting = 24; // of scripts that call the program, which calls scripts
constexpr u32 kMaxIdle = 32;
} // namespace

Module* Value::module() const { return static_cast<Module*>(m_object); }
Task* Value::task() const { return static_cast<Task*>(m_object); }

// --- Calls of the program ------------------------------------------------------------------------------------------------

const Value& Call::arg(u32 i) const {
    static constexpr Value kNull{};
    return i < count ? args[i] : kNull;
}

namespace {
bool check(Call& call, u32 i, Type type) {
    if (call.arg(i).is(type)) return true;
    call.vm.fail("value %u of %s must be %s, not %s", i + 1, call.name, nameOf(type), nameOf(call.arg(i).type()));
    return false;
}
} // namespace

f64 Call::number(u32 i) { return check(*this, i, Type::Number) ? args[i].number() : 0.0; }
i32 Call::whole(u32 i) { return static_cast<i32>(clamp(floor(number(i)), -2147483648.0, 2147483647.0)); }
StringView Call::text(u32 i) { return check(*this, i, Type::Text) ? args[i].view() : StringView(); }
Vec3 Call::vector(u32 i) { return check(*this, i, Type::Vector) ? args[i].vector() : Vec3{}; }
List* Call::list(u32 i) { return check(*this, i, Type::List) ? args[i].list() : nullptr; }
Map* Call::map(u32 i) { return check(*this, i, Type::Map) ? args[i].map() : nullptr; }

Value Call::fail(const char* format, ...) {
    VaList arguments;
    NT_VA_START(arguments, format);
    String message;
    message.appendFormatV(format, arguments);
    NT_VA_END(arguments);
    vm.fail("%s", message.cStr());
    return {};
}

void Host::print(StringView text) { NT_LOG_INFO("Script", "%.*s", static_cast<int>(text.size()), text.data()); }
void Host::error(Module*, StringView message) { NT_LOG_ERROR("Script", "%.*s", static_cast<int>(message.size()), message.data()); }

// --- Start and end -------------------------------------------------------------------------------------------------------

Vm::Vm(Host* host, const VmDesc& desc) : random(desc.seed), m_host(host ? host : &m_defaultHost), m_desc(desc) { defineLibrary(); }

Vm::~Vm() {
    while (m_objects) {
        Object* object = m_objects;
        m_objects = object->next;
        destroy(object);
    }
}

void* Vm::Memory::allocate(usize size, usize alignment) {
    used += size;
    return heapAllocator().allocate(size, alignment);
}
void Vm::Memory::deallocate(void* pointer, usize size, usize alignment) {
    used -= size;
    heapAllocator().deallocate(pointer, size, alignment);
}

template <typename T>
T* Vm::add(T* object) {
    object->color = m_color;
    static_cast<Object*>(object)->next = m_objects;
    m_objects = object;
    return object;
}

void Vm::destroy(Object* object) {
    switch (object->type) {
        case Type::Text: m_memory.deallocate(object, sizeof(Text) + static_cast<Text*>(object)->size + 1, kDefaultAlignment); break;
        case Type::List: deleteObject(m_memory, static_cast<List*>(object)); break;
        case Type::Map: deleteObject(m_memory, static_cast<Map*>(object)); break;
        case Type::Function: deleteObject(m_memory, static_cast<Closure*>(object)); break;
        case Type::Native: deleteObject(m_memory, static_cast<Native*>(object)); break;
        case Type::Module: deleteObject(m_memory, static_cast<Module*>(object)); break;
        case Type::Task: deleteObject(m_memory, static_cast<Task*>(object)); break;
        case Type::Cell: deleteObject(m_memory, static_cast<Cell*>(object)); break;
        case Type::Program: deleteObject(m_memory, static_cast<Program*>(object)); break;
        default: break;
    }
}

Value Vm::text(StringView text) {
    void* memory = m_memory.allocate(sizeof(Text) + text.size() + 1, kDefaultAlignment);
    Text* t = NT_PLACEMENT_NEW(memory) Text();
    t->size = static_cast<u32>(text.size());
    char* characters = reinterpret_cast<char*>(t + 1);
    copyMemory(characters, text.data(), text.size());
    characters[text.size()] = '\0';
    t->hash = hash64(text.data(), text.size());
    return Value(add(t));
}
List* Vm::list() { return add(newObject<List>(m_memory, m_memory)); }
Map* Vm::map() { return add(newObject<Map>(m_memory, m_memory)); }

const Text* Vm::name(StringView text) {
    if (Text* const* known = m_names.find(text)) return *known;
    Text* t = this->text(text).text();
    m_names.insert(t->view(), t);
    return t;
}

void Vm::keep(const Value& value) {
    if (value.isObject()) ++m_kept[value.object()];
}
void Vm::release(const Value& value) {
    if (!value.isObject()) return;
    u32* times = m_kept.find(value.object());
    if (times && --*times == 0) m_kept.remove(value.object());
}

// --- What scripts can use --------------------------------------------------------------------------------------------------

void Vm::define(const char* name, const Value& value) { m_defined.set(this->name(name)->view(), value); }

void Vm::define(const char* name, NativeFunction function, u32 least, u32 most, void* user) {
    Native* native = add(newObject<Native>(m_memory));
    native->name = name;
    native->function = function;
    native->least = static_cast<u8>(least), native->most = static_cast<u8>(most);
    native->user = user;
    define(name, Value(native));
}

namespace {
u64 memberKey(Type type, const Text* name) { return (static_cast<u64>(type) << 56) ^ reinterpret_cast<uptr>(name); }
} // namespace

Vm::Member* Vm::member(Type type, const Text* name) {
    // Constants of programs are always the one object for their name.
    const u32* i = m_memberIndex.find(memberKey(type, name));
    return i ? &m_members[*i] : nullptr;
}

Vm::Member& Vm::addMember(Type type, const char* name) {
    const Text* text = this->name(name);
    if (Member* known = member(type, text)) return *known = {type, text, nullptr, nullptr, nullptr, {}};
    m_memberIndex.insert(memberKey(type, text), m_members.size());
    return m_members.push({type, text, nullptr, nullptr, nullptr, {}});
}

void Vm::method(Type type, const char* name, NativeFunction function, u32 least, u32 most, void* user) {
    Native* native = add(newObject<Native>(m_memory));
    native->name = name;
    native->function = function;
    native->least = static_cast<u8>(least), native->most = static_cast<u8>(most);
    native->user = user;
    addMember(type, name).method = Value(native);
}

void Vm::property(Type type, const char* name, NativeFunction get, NativeFunction set, void* user) {
    Member& m = addMember(type, name);
    m.get = get, m.set = set, m.user = user;
}

// --- Scripts --------------------------------------------------------------------------------------------------------------

Program* Vm::load(const Compiled& compiled) {
    Program* p = add(newObject<Program>(m_memory, m_memory));
    p->compiled = compiled;
    String unknown;
    for (const Compiled::Link& l : compiled.links) {
        const Value* known = m_defined.find(l.name.view());
        p->outside.push(known ? *known : Value());
        if (!known) unknown.appendFormat("%s%s:%u: there is no \"%s\"", unknown.empty() ? "" : "\n", compiled.name.cStr(), l.line, l.name.cStr());
    }
    if (!unknown.empty()) return m_host->error(nullptr, unknown.view()), nullptr;
    for (const Compiled::Global& g : p->compiled.globals) p->names.push(name(g.name.view()));
    for (const Compiled::Function& f : p->compiled.functions) {
        Program::Function& loaded = p->functions.emplace(Program::Function{&f, Array<Instruction>(m_memory), Array<Value>(m_memory)});
        for (const Instruction& i : f.code) loaded.code.push(i);
        for (const Compiled::Constant& c : f.constants) loaded.constants.push(c.isText ? Value(const_cast<Text*>(name(c.text.view()))) : Value(c.number));
    }
    return p;
}

Module* Vm::make(Program* program, const ModuleDesc& desc) {
    if (!program) return nullptr;
    Module* m = add(newObject<Module>(m_memory, m_memory));
    const Value kept(m);
    keep(kept);
    m->program = program;
    m->properties = desc.properties;
    const Array<Compiled::Global>& globals = program->compiled.globals;
    m->values.resize(globals.size());
    m->defaults.resize(globals.size());
    m->values[0] = desc.self;
    bool ok = true;
    for (u32 i = 1; i < globals.size() && ok; ++i) {
        if (globals[i].kind != Compiled::GlobalKind::Import) continue;
        Module* imported = desc.import ? desc.import(desc.user, globals[i].path.view()) : nullptr;
        if (!imported) {
            m_host->error(m, String::format("%s:%u: there is no \"%s\" to import", program->compiled.name.cStr(), globals[i].line, globals[i].path.cStr()).view());
            ok = false;
        }
        m->values[i] = Value(imported);
    }
    if (ok) {
        Closure* script = add(newObject<Closure>(m_memory, m_memory));
        script->function = &program->functions[0];
        script->module = m;
        const Outcome outcome = call(Value(script), {}, m);
        ok = outcome == Outcome::Done;
        if (outcome == Outcome::Waiting) {
            stop(m);
            m_host->error(m, String::format("%s: only functions can wait", program->compiled.name.cStr()).view());
        }
    }
    m->properties = nullptr;
    release(kept);
    return ok ? m : nullptr;
}

void Vm::stop(Module* module) {
    for (u32 i = 0; i < m_waiting.size();) {
        if (m_waiting[i]->owner != module) {
            ++i;
            continue;
        }
        Task* task = m_waiting[i];
        m_waiting.removeAt(i);
        end(task, true);
    }
    for (Task* task : m_due) {
        if (task && task->owner == module) task->state = Task::State::Stopped;
    }
    for (Task* task = m_running; task; task = task->caller) {
        if (task->owner == module) task->state = Task::State::Stopped;
    }
}

namespace {
u32 globalOf(const Module* module, StringView name) {
    const Array<Compiled::Global>& globals = module->program->compiled.globals;
    for (u32 i = 0; i < globals.size(); ++i) {
        if (globals[i].name == name) return i;
    }
    return kMaxU32;
}
} // namespace

Value Vm::function(const Module* module, StringView name) const {
    const u32 i = globalOf(module, name);
    return i != kMaxU32 && module->program->compiled.globals[i].kind == Compiled::GlobalKind::Function ? module->values[i] : Value();
}
bool Vm::get(const Module* module, StringView name, Value& value) const {
    const u32 i = globalOf(module, name);
    if (i == kMaxU32) return false;
    value = module->values[i];
    return true;
}
bool Vm::set(Module* module, StringView name, const Value& value) {
    const u32 i = globalOf(module, name);
    if (i == kMaxU32) return false;
    module->values[i] = value;
    return true;
}
const Array<Compiled::Global>& Vm::globals(const Module* module) { return module->program->compiled.globals; }
Value& Vm::global(Module* module, u32 index) { return module->values[index]; }
const Value& Vm::self(const Module* module) { return module->values[0]; }
Value Vm::value(Module* module) { return Value(module); }
Value Vm::value(Program* program) { return Value(program); }
Value Vm::defaultOf(const Module* module, u32 global) { return module->defaults[global]; }

// --- Running --------------------------------------------------------------------------------------------------------------

Task* Vm::takeTask() {
    Task* task;
    if (m_idle.empty()) {
        task = add(newObject<Task>(m_memory, m_memory));
    } else {
        task = m_idle.back();
        m_idle.pop();
    }
    task->state = Task::State::Running;
    task->result = {};
    task->shared = false;
    return task;
}

void Vm::begin(Task* task, const Value& function, Span<const Value> args, Module* owner) {
    task->owner = owner;
    task->stack.resize(max(task->stack.size(), static_cast<u32>(args.size()) + 1));
    task->stack[0] = function;
    task->count = static_cast<u32>(args.size());
    for (u32 i = 0; i < args.size(); ++i) task->stack[i + 1] = args[i];
}

Outcome Vm::call(const Value& function, Span<const Value> args, Module* owner, Value* result) {
    if (!function.is(Type::Function)) return Outcome::Done;
    if (!owner) owner = static_cast<Closure*>(function.object())->module;
    Task* task = takeTask();
    begin(task, function, args, owner);
    const Outcome outcome = run(task);
    if (!result) return outcome;
    if (outcome == Outcome::Waiting) task->shared = true;
    *result = outcome == Outcome::Done ? task->result : outcome == Outcome::Waiting ? Value(task) : Value();
    return outcome;
}

bool Vm::over(const Value& task) { return !task.is(Type::Task) || task.task()->state >= Task::State::Done; }
u32 Vm::parameters(const Value& function) { return function.is(Type::Function) ? static_cast<const Closure*>(function.object())->function->source->parameters : 0; }

Outcome Vm::run(Task* task) {
    task->caller = m_running;
    m_running = task;
    task->state = Task::State::Running;
    const u32 steps = m_steps;
    const bool failed = m_failed; // of the caller
    String message = move(m_message);
    m_failed = false;
    m_message.clear();
    m_steps = m_nesting ? m_steps : m_desc.maxSteps; // calls from inside share those of the first one
    ++m_nesting;

    Outcome outcome = Outcome::Failed;
    if (m_nesting > kMaxNesting) fail("too many calls inside each other");
    else if (!task->frames.empty() || enter(task, task->stack[0], 1, 0, task->count, false)) outcome = execute(task);
    if (m_failed) report(task);

    if (--m_nesting == 0) m_steps = steps;
    m_failed = failed;
    m_message = move(message);
    m_running = task->caller;
    task->caller = nullptr;
    if (outcome == Outcome::Waiting && task->state == Task::State::Running) {
        task->state = Task::State::Waiting;
        task->wake = m_wake;
        m_waiting.push(task);
    } else {
        end(task, outcome == Outcome::Failed || task->state == Task::State::Stopped);
        if (outcome == Outcome::Waiting) outcome = Outcome::Done;
    }
    return outcome;
}

void Vm::end(Task* task, bool stopped) {
    task->state = stopped ? Task::State::Stopped : Task::State::Done;
    task->frames.clear();
    task->owner = nullptr;
    if (task->shared) {
        task->stack = Array<Value>(m_memory);
    } else if (m_idle.size() < kMaxIdle && task->stack.size() < 4096) {
        task->state = Task::State::Idle;
        m_idle.push(task);
    }
}

void Vm::wait(f64 seconds) {
    m_wantsWait = true;
    m_wake = m_now + max(seconds, 0.0);
}
Module* Vm::caller() const { return m_running ? m_running->owner : nullptr; }

void Vm::update(f64 deltaSeconds) {
    m_now += deltaSeconds;
    u32 left = 0;
    for (Task* task : m_waiting) {
        if (task->wake <= m_now) m_due.push(task);
        else m_waiting[left++] = task;
    }
    m_waiting.resize(left);
    for (u32 i = 0; i < m_due.size(); ++i) {
        Task* task = m_due[i];
        m_due[i] = nullptr;
        if (task->state == Task::State::Waiting) run(task);
        else end(task, true);
    }
    m_due.clear();
    if (m_sweeping) sweep(4000);
    else if (m_memory.used > m_threshold / 4 * 3) collect(); // better here than in the middle of a script
}

void Vm::fail(const char* format, ...) {
    if (m_failed) return;
    m_failed = true;
    VaList arguments;
    NT_VA_START(arguments, format);
    m_message.clear();
    m_message.appendFormatV(format, arguments);
    NT_VA_END(arguments);
}

bool Vm::room(u64 bytes) {
    if (m_memory.used + bytes <= m_desc.maxMemory) return true;
    fail("too much memory");
    return false;
}

void Vm::report(Task* task) {
    String text;
    for (u32 i = task->frames.size(); i-- > 0;) {
        const Frame& f = task->frames[i];
        const Program::Function& function = *f.closure->function;
        const usize at = static_cast<usize>(f.next - function.code.data());
        const u32 line = function.source->lines[static_cast<u32>(at > 0 ? at - 1 : 0)];
        const char* file = f.closure->module->program->compiled.name.cStr();
        if (i + 1 == task->frames.size()) text = String::format("%s:%u: %s", file, line, m_message.cStr());
        const u32 above = task->frames.size() - 1 - i;
        if (task->frames.size() == 1 && function.source->name.empty()) break;
        if (above < 8 || i < 4) text.appendFormat("\n    in %s, %s:%u", function.source->name.empty() ? "the script" : function.source->name.cStr(), file, line);
        else if (above == 8) text += "\n    ...";
    }
    if (task->frames.empty()) text = m_message;
    m_host->error(task->owner, text.view());
}

bool Vm::pause() {
    if (m_steps == 0) {
        m_steps = 1; // also for those who called this
        fail("this takes too long: a loop without an end, or without a wait()?");
        return false;
    }
    if (m_memory.used > m_threshold) {
        collect();
        if (m_memory.used > m_desc.maxMemory) {
            fail("too much memory");
            return false;
        }
    }
    return true;
}

// Begins a function of a script whose arguments are at `base`.
bool Vm::enter(Task* task, const Value& function, u32 base, u32 result, u32 count, bool exact) {
    Closure* closure = static_cast<Closure*>(function.object());
    const Compiled::Function& f = *closure->function->source;
    if (exact && (count > f.parameters || count < f.required)) {
        const char* name = f.name.cStr();
        const u32 object = base == result ? 1 : 0; // of methods: nobody wrote it as a value
        const u32 least = f.required - object, most = f.parameters - object;
        if (least == most) fail("%s needs %u value%s, not %u", name, most, most == 1 ? "" : "s", count - object);
        else fail("%s needs %u to %u values, not %u", name, least, most, count - object);
        return false;
    }
    if (task->frames.size() >= m_desc.maxDepth) return fail("too many calls inside each other: a function that calls itself without an end?"), false;
    const u32 needed = base + f.registers + 1u;
    if (task->stack.size() < needed) task->stack.resize(needed);
    // Nothing of earlier calls may be left: it could be gone.
    for (u32 i = min<u32>(count, f.parameters); i <= f.registers; ++i) task->stack[base + i] = {};
    task->frames.push({closure, closure->function->code.data(), base, result});
    return true;
}

// --- Operations -------------------------------------------------------------------------------------------------------------

bool Vm::arithmetic(u8 op, const Value& a, const Value& b, Value& out) {
    const Op o = static_cast<Op>(op);
    if (a.isNumber() && b.isNumber()) { // only Modulo comes here
        const f64 x = a.number(), y = b.number();
        constexpr f64 kWhole = 9007199254740992.0;
        if (abs(x) < kWhole && abs(y) < kWhole && y != 0.0 && x == floor(x) && y == floor(y)) {
            const i64 n = static_cast<i64>(y);
            i64 rest = static_cast<i64>(x) % n;
            if (rest != 0 && (rest < 0) != (n < 0)) rest += n;
            out = Value(static_cast<f64>(rest));
        } else {
            out = Value(x - floor(x / y) * y);
        }
        return true;
    }
    if (o == Op::Add && (a.is(Type::Text) || b.is(Type::Text))) {
        if (!room((a.is(Type::Text) ? a.text()->size : 0ull) + (b.is(Type::Text) ? b.text()->size : 0ull))) return false;
        m_scratch.clear();
        print(a, m_scratch);
        print(b, m_scratch);
        out = text(m_scratch.view());
        return true;
    }
    if (a.is(Type::Vector) && b.is(Type::Vector)) {
        const Vec3 x = a.vector(), y = b.vector();
        switch (o) {
            case Op::Add: return out = Value(x + y), true;
            case Op::Subtract: return out = Value(x - y), true;
            case Op::Multiply: return out = Value(x * y), true;
            case Op::Divide: return out = Value(Vec3{x.x / y.x, x.y / y.y, x.z / y.z}), true;
            default: break;
        }
    }
    if (a.is(Type::Vector) && b.isNumber()) {
        if (o == Op::Multiply) return out = Value(a.vector() * static_cast<f32>(b.number())), true;
        if (o == Op::Divide) return out = Value(a.vector() / static_cast<f32>(b.number())), true;
    }
    if (a.isNumber() && b.is(Type::Vector) && o == Op::Multiply) return out = Value(b.vector() * static_cast<f32>(a.number())), true;
    const char* sign = o == Op::Add ? "+" : o == Op::Subtract ? "-" : o == Op::Multiply ? "*" : o == Op::Divide ? "/" : "%";
    fail("there is no %s %s %s", nameOf(a.type()), sign, nameOf(b.type()));
    return false;
}

bool Vm::less(const Value& a, const Value& b, bool orEqual, bool& out) {
    if (a.is(Type::Text) && b.is(Type::Text)) {
        const int order = a.view().compare(b.view());
        out = orEqual ? order <= 0 : order < 0;
        return true;
    }
    fail("%s and %s have no order", nameOf(a.type()), nameOf(b.type()));
    return false;
}

bool Vm::getField(const Value& object, const Text* name, u16& hint, Value& out) {
    const char* const text = reinterpret_cast<const char*>(name + 1);
    switch (object.type()) {
        case Type::Map:
            if (const Value* v = object.map()->findAt(hint, name)) return out = *v, true;
            break;
        case Type::Vector:
            if (name->size == 1 && text[0] >= 'x' && text[0] <= 'z') return out = Value(object.vector()[static_cast<u32>(text[0] - 'x')]), true;
            break;
        case Type::Module: {
            const u32 i = object.module()->find(name, hint);
            if (i != kMaxU32) return out = object.module()->values[i], true;
            fail("%s has no \"%s\"", object.module()->program->compiled.name.cStr(), text);
            return false;
        }
        case Type::Null: return fail("this is null: it has no \"%s\"", text), false;
        default: break;
    }
    const Member* m = hint < m_members.size() && m_members[hint].name == name && m_members[hint].type == object.type() ? &m_members[hint] : member(object.type(), name);
    if (m && m->get) {
        if (object.type() != Type::Map) hint = static_cast<u16>(m - m_members.data());
        Value self = object;
        Call call{*this, &self, 1, m->user, text};
        out = m->get(call);
        return !m_failed;
    }
    if (object.is(Type::Map)) return out = {}, true;
    if (object.is(Type::Entity) || object.is(Type::Host)) {
        Value found; // (`out` can be the object)
        if (m_host->get(*this, object, name->view(), found)) return out = found, !m_failed;
    }
    fail("%s has no \"%s\"", nameOf(object.type()), text);
    return false;
}

bool Vm::setField(Value& object, const Text* name, u16& hint, const Value& value) {
    const char* const text = reinterpret_cast<const char*>(name + 1);
    switch (object.type()) {
        case Type::Map:
            if (Value* v = object.map()->findAt(hint, name)) *v = value;
            else object.map()->set(Value(const_cast<Text*>(name)), value);
            return true;
        case Type::Vector:
            if (name->size == 1 && text[0] >= 'x' && text[0] <= 'z') {
                if (!value.isNumber()) return fail("\"%s\" must be a number, not %s", text, nameOf(value.type())), false;
                Vec3 v = object.vector();
                v[static_cast<u32>(text[0] - 'x')] = static_cast<f32>(value.number());
                object = Value(v);
                return true;
            }
            break;
        case Type::Module: {
            const u32 i = object.module()->find(name, hint);
            using Kind = Compiled::GlobalKind;
            if (i != kMaxU32) {
                const Kind kind = object.module()->program->compiled.globals[i].kind;
                if (kind != Kind::Variable && kind != Kind::Property) return fail("\"%s\" cannot be changed", text), false;
                object.module()->values[i] = value;
                return true;
            }
            break;
        }
        case Type::Null: return fail("this is null: it has no \"%s\"", text), false;
        default: break;
    }
    const Member* m = hint < m_members.size() && m_members[hint].name == name && m_members[hint].type == object.type() ? &m_members[hint] : member(object.type(), name);
    if (m && m->get) {
        if (!m->set) return fail("\"%s\" cannot be changed", text), false;
        hint = static_cast<u16>(m - m_members.data());
        Value both[2] = {object, value};
        Call call{*this, both, 2, m->user, text};
        m->set(call);
        return !m_failed;
    }
    if ((object.is(Type::Entity) || object.is(Type::Host)) && m_host->set(*this, object, name->view(), value)) return !m_failed;
    fail("%s has no \"%s\"", nameOf(object.type()), text);
    return false;
}

namespace {
// From the end, if it is negative
bool position(const Value& index, u32 size, u32& out) {
    if (!index.isNumber()) return false;
    const f64 i = index.number() < 0.0 ? index.number() + static_cast<f64>(size) : index.number();
    if (!(i >= 0.0 && i < static_cast<f64>(size)) || i != floor(i)) return false;
    out = static_cast<u32>(i);
    return true;
}
} // namespace

bool Vm::getItem(const Value& object, const Value& index, Value& out) {
    u32 i = 0;
    if (object.is(Type::List)) {
        const Array<Value>& values = object.list()->values;
        if (position(index, values.size(), i)) return out = values[i], true;
        m_scratch.clear();
        print(index, m_scratch);
        fail("the list has no item %s: it has %u", m_scratch.cStr(), values.size());
        return false;
    }
    if (object.is(Type::Map)) {
        const Value* v = object.map()->find(index);
        out = v ? *v : Value();
        return true;
    }
    if (index.is(Type::Text)) {
        u16 hint = 0xFFFF;
        Text* const* known = m_names.find(index.view());
        return getField(object, known ? *known : index.text(), hint, out);
    }
    fail("%s has no items", object.isNull() ? "null" : nameOf(object.type()));
    return false;
}

bool Vm::setItem(Value& object, const Value& index, const Value& value) {
    u32 i = 0;
    if (object.is(Type::List)) {
        Array<Value>& values = object.list()->values;
        if (position(index, values.size(), i)) return values[i] = value, true;
        m_scratch.clear();
        print(index, m_scratch);
        fail("the list has no item %s: it has %u", m_scratch.cStr(), values.size());
        return false;
    }
    if (object.is(Type::Map)) {
        if (index.isNull()) return fail("null is no key"), false;
        object.map()->set(index, value);
        return true;
    }
    if (index.is(Type::Text)) {
        u16 hint = 0xFFFF;
        Text* const* known = m_names.find(index.view());
        return setField(object, known ? *known : index.text(), hint, value);
    }
    fail("%s has no items", object.isNull() ? "null" : nameOf(object.type()));
    return false;
}

// state: what, where, key, value. False: the end, or it failed.
bool Vm::forEach(Value* state) {
    const u32 at = static_cast<u32>(state[1].number());
    switch (state[0].type()) {
        case Type::List: {
            const Array<Value>& values = state[0].list()->values;
            if (at >= values.size()) return false;
            state[2] = Value(at);
            state[3] = values[at];
            break;
        }
        case Type::Map: {
            u32 position = at;
            if (!state[0].map()->next(position, state[2], state[3])) return false;
            state[1].setNumber(position);
            return true;
        }
        case Type::Range: {
            const i64 value = static_cast<i64>(state[0].from()) + at;
            if (value >= state[0].to()) return false;
            state[2] = Value(at);
            state[3] = Value(static_cast<f64>(value));
            break;
        }
        case Type::Text: { // its characters
            const StringView all = state[0].view();
            if (at >= all.size()) return false;
            u32 end = at + 1;
            while (end < all.size() && (static_cast<u8>(all[end]) & 0xC0) == 0x80) ++end;
            state[2] = Value(at);
            state[3] = Value(const_cast<Text*>(end == at + 1 ? name(all.substr(at, 1)) : text(all.substr(at, end - at)).text()));
            state[1].setNumber(end);
            return true;
        }
        default: return fail("a loop cannot go through %s", nameOf(state[0].type())), false;
    }
    state[1].setNumber(at + 1.0);
    return true;
}

// --- The loop ---------------------------------------------------------------------------------------------------------------

Outcome Vm::execute(Task* task) {
    const Instruction* next;
    Value* r;        // registers
    const Value* k;  // constants
    Module* module;
    Closure* closure;
    Program::Function* function;
    const auto resume = [&] {
        const Frame& f = task->frames.back();
        next = f.next;
        closure = f.closure;
        function = closure->function;
        module = closure->module;
        r = task->stack.data() + f.base;
        k = function->constants.data();
    };
    resume();

#define NT_VALUE(x) ((x) & kConstant ? k[(x) & ~kConstant] : r[x])
#define NT_JUMP() next += static_cast<i32>(static_cast<u32>(i.c) | static_cast<u32>(i.d) << 16)
#define NT_HINT() (function->code.data()[next - 1 - function->code.data()].d)
#define NT_TRY(what) \
    if (what) break; \
    goto failed
#define NT_PAUSE() \
    if (--m_steps == 0 || m_memory.used > m_threshold) { \
        task->frames.back().next = next; \
        if (!pause()) goto failed; \
    }
#define NT_ARITHMETIC(sign) \
    { \
        const Value &x = NT_VALUE(i.b), &y = NT_VALUE(i.c); \
        if (x.isNumber() && y.isNumber()) { \
            r[i.a] = Value(x.number() sign y.number()); \
            break; \
        } \
        NT_TRY(arithmetic(i.op, x, y, r[i.a])); \
    }
#define NT_COMPARE(sign, orEqual, result) \
    bool result; \
    { \
        const Value &x = NT_VALUE(i.b), &y = NT_VALUE(i.c); \
        if (x.isNumber() && y.isNumber()) result = x.number() sign y.number(); \
        else if (!less(x, y, orEqual, result)) goto failed; \
    }

    for (;;) {
        const Instruction i = *next++;
        switch (static_cast<Op>(i.op)) {
            case Op::Move: r[i.a] = r[i.b]; break;
            case Op::Load: r[i.a] = k[i.b]; break;
            case Op::LoadNull: r[i.a] = {}; break;
            case Op::LoadBool: r[i.a] = Value(i.b != 0); break;
            case Op::GetGlobal: r[i.a] = module->values[i.b]; break;
            case Op::SetGlobal: module->values[i.b] = NT_VALUE(i.c); break;
            case Op::Property: {
                const Value& usual = NT_VALUE(i.c);
                module->defaults[i.b] = usual;
                const Value* given = module->properties ? module->properties->find(Value(const_cast<Text*>(module->program->names[i.b]))) : nullptr;
                module->values[i.b] = given ? *given : usual;
                break;
            }
            case Op::GetOutside: r[i.a] = module->program->outside[i.b]; break;
            case Op::NewCell: r[i.a] = Value(add(newObject<Cell>(m_memory, Value(NT_VALUE(i.b))))); break;
            case Op::GetCell: r[i.a] = static_cast<Cell*>(r[i.b].object())->value; break;
            case Op::SetCell: static_cast<Cell*>(r[i.a].object())->value = NT_VALUE(i.b); break;
            case Op::GetCaptured: r[i.a] = closure->captures[i.b]->value; break;
            case Op::SetCaptured: closure->captures[i.b]->value = NT_VALUE(i.c); break;
            case Op::GetField: {
                const Value& object = r[i.b];
                const Text* name = k[i.c].text();
                if (object.is(Type::Map)) {
                    if (const Value* v = object.map()->findAt(NT_HINT(), name)) {
                        r[i.a] = *v;
                        break;
                    }
                }
                NT_TRY(getField(object, name, NT_HINT(), r[i.a]));
            }
            case Op::SetField: NT_TRY(setField(r[i.a], k[i.b].text(), NT_HINT(), NT_VALUE(i.c)));
            case Op::GetItem: {
                const Value &object = r[i.b], &index = NT_VALUE(i.c);
                if (object.is(Type::List) && index.isNumber()) {
                    const Array<Value>& values = object.list()->values;
                    const f64 at = index.number();
                    if (at >= 0.0 && at < static_cast<f64>(values.size()) && static_cast<f64>(static_cast<u32>(at)) == at) {
                        r[i.a] = values.data()[static_cast<u32>(at)];
                        break;
                    }
                }
                NT_TRY(getItem(object, index, r[i.a]));
            }
            case Op::SetItem: NT_TRY(setItem(r[i.a], NT_VALUE(i.b), NT_VALUE(i.c)));
            case Op::Add: NT_ARITHMETIC(+)
            case Op::Subtract: NT_ARITHMETIC(-)
            case Op::Multiply: NT_ARITHMETIC(*)
            case Op::Divide: NT_ARITHMETIC(/)
            case Op::Modulo: NT_TRY(arithmetic(i.op, NT_VALUE(i.b), NT_VALUE(i.c), r[i.a]));
            case Op::Negate: {
                const Value& x = NT_VALUE(i.b);
                if (x.isNumber()) r[i.a] = Value(-x.number());
                else if (x.is(Type::Vector)) r[i.a] = Value(-x.vector());
                else {
                    fail("there is no -%s", nameOf(x.type()));
                    goto failed;
                }
                break;
            }
            case Op::Not: r[i.a] = Value(!NT_VALUE(i.b).isTrue()); break;
            case Op::Equal: r[i.a] = Value((NT_VALUE(i.b) == NT_VALUE(i.c)) == (i.d != 0)); break;
            case Op::Less: {
                NT_COMPARE(<, false, is)
                r[i.a] = Value(is);
                break;
            }
            case Op::LessEqual: {
                NT_COMPARE(<=, true, is)
                r[i.a] = Value(is);
                break;
            }
            case Op::MakeRange: {
                const Value &from = NT_VALUE(i.b), &to = NT_VALUE(i.c);
                const auto whole = [](const Value& v) { return v.isNumber() && v.number() == floor(v.number()) && abs(v.number()) < 2147483647.0; };
                if (!whole(from) || !whole(to)) {
                    fail("a range is from one whole number to another");
                    goto failed;
                }
                r[i.a] = Value::range(static_cast<i32>(from.number()), static_cast<i32>(to.number()));
                break;
            }
            case Op::MakeVector: {
                const Value* v = r + i.b;
                if (!v[0].isNumber() || !v[1].isNumber() || !v[2].isNumber()) {
                    fail("a vector has three numbers");
                    goto failed;
                }
                r[i.a] = Value(Vec3{static_cast<f32>(v[0].number()), static_cast<f32>(v[1].number()), static_cast<f32>(v[2].number())});
                break;
            }
            case Op::MakeText: {
                u64 size = 0;
                for (u32 n = 0; n < i.c; ++n) size += r[i.b + n].view().size();
                if (!room(size)) goto failed;
                m_scratch.clear();
                for (u32 n = 0; n < i.c; ++n) print(r[i.b + n], m_scratch);
                r[i.a] = text(m_scratch.view());
                break;
            }
            case Op::MakeList: {
                List* l = list();
                l->values.reserve(i.c);
                for (u32 n = 0; n < i.c; ++n) l->values.push(r[i.b + n]);
                r[i.a] = Value(l);
                break;
            }
            case Op::AddItems:
                for (u32 n = 0; n < i.c; ++n) r[i.a].list()->values.push(r[i.b + n]);
                break;
            case Op::MakeMap: r[i.a] = Value(map()); break;
            case Op::MakeFunction: {
                Closure* made = add(newObject<Closure>(m_memory, m_memory));
                made->function = &module->program->functions[i.b];
                made->module = module;
                for (const Compiled::Capture& c : made->function->source->captures) {
                    made->captures.push(c.local ? static_cast<Cell*>(r[c.index].object()) : closure->captures[c.index]);
                }
                r[i.a] = Value(made);
                break;
            }
            case Op::Call:
            case Op::CallMember: {
                NT_PAUSE()
                task->frames.back().next = next;
                Value callee = r[i.a];
                u32 first = i.a + 1u, count = i.b; // arguments
                if (static_cast<Op>(i.op) == Op::CallMember) {
                    const Text* name = k[i.c].text();
                    const Value object = callee;
                    u16& hint = NT_HINT();
                    const Value* own = object.is(Type::Map) ? object.map()->findAt(hint, name) : nullptr;
                    const Member* m = own || object.is(Type::Module) ? nullptr
                                      : hint < m_members.size() && m_members[hint].name == name && m_members[hint].type == object.type() ? &m_members[hint]
                                                                                                                                        : member(object.type(), name);
                    if (own) {
                        callee = *own;
                    } else if (m && !m->method.isNull()) {
                        if (!object.is(Type::Map)) hint = static_cast<u16>(m - m_members.data());
                        callee = m->method;
                        --first, ++count; // with the object
                    } else if (!getField(object, name, hint, callee)) {
                        goto failed;
                    }
                    if (callee.isNull()) {
                        fail("%s has no \"%s\" to call", nameOf(object.type()), reinterpret_cast<const char*>(name + 1));
                        goto failed;
                    }
                }
                const u32 base = task->frames.back().base;
                if (callee.is(Type::Function)) {
                    if (!enter(task, callee, base + first, base + i.a, count, true)) goto failed;
                    resume();
                    break;
                }
                if (!callee.is(Type::Native)) {
                    fail("%s cannot be called", nameOf(callee.type()));
                    goto failed;
                }
                const Native& native = *static_cast<const Native*>(callee.object());
                const u32 given = count - (i.a + 1u - first);
                if (given < native.least || (given > native.most && native.most != kAnyCount)) {
                    if (native.least == native.most) fail("%s needs %u value%s, not %u", native.name, native.least, native.least == 1 ? "" : "s", given);
                    else if (native.most == kAnyCount) fail("%s needs %u or more values, not %u", native.name, native.least, given);
                    else fail("%s needs %u to %u values, not %u", native.name, native.least, native.most, given);
                    goto failed;
                }
                Call call{*this, r + first, count, native.user, native.name};
                const Value result = native.function(call);
                if (m_failed) goto failed;
                r[i.a] = result;
                if (task->state == Task::State::Stopped) return Outcome::Done;
                if (m_wantsWait) {
                    m_wantsWait = false;
                    return Outcome::Waiting;
                }
                break;
            }
            case Op::Return: {
                const Value result = NT_VALUE(i.b);
                const u32 to = task->frames.back().result;
                task->frames.pop();
                if (task->frames.empty()) {
                    task->result = result;
                    return Outcome::Done;
                }
                task->stack[to] = result;
                resume();
                break;
            }
            case Op::Jump: NT_JUMP(); break;
            case Op::Repeat:
                NT_PAUSE()
                NT_JUMP();
                break;
            case Op::JumpIf:
                if (NT_VALUE(i.b).isTrue() == (i.a != 0)) NT_JUMP();
                break;
            case Op::JumpIfNull:
                if (r[i.b].isNull() == (i.a != 0)) NT_JUMP();
                break;
            case Op::JumpIfNoVector:
                if (!r[i.b].is(Type::Vector)) NT_JUMP();
                break;
            case Op::BeginRange: {
                Value* v = r + i.a;
                if (!v[0].isNumber() || !v[1].isNumber() || !v[2].isNumber()) {
                    fail("a loop like this needs numbers");
                    goto failed;
                }
                if (v[2].number() == 0.0) {
                    fail("the step is 0: this loop would have no end");
                    goto failed;
                }
                if (v[2].number() > 0.0 ? v[0].number() < v[1].number() : v[0].number() > v[1].number()) v[3] = v[0];
                else NT_JUMP();
                break;
            }
            case Op::NextRange: {
                NT_PAUSE()
                Value* v = r + i.a;
                const f64 at = v[0].number() + v[2].number();
                if (v[2].number() > 0.0 ? at < v[1].number() : at > v[1].number()) {
                    v[0].setNumber(at);
                    v[3] = Value(at);
                    NT_JUMP();
                }
                break;
            }
            case Op::NextItem:
                NT_PAUSE()
                if (forEach(r + i.a)) break;
                if (m_failed) goto failed;
                NT_JUMP();
                break;
            case Op::JumpIfEqual:
                if ((NT_VALUE(i.b) == NT_VALUE(i.c)) == (i.a != 0)) next += static_cast<i16>(i.d);
                break;
            case Op::JumpIfLess: {
                NT_COMPARE(<, false, is)
                if (is == (i.a != 0)) next += static_cast<i16>(i.d);
                break;
            }
            case Op::JumpIfLessEqual: {
                NT_COMPARE(<=, true, is)
                if (is == (i.a != 0)) next += static_cast<i16>(i.d);
                break;
            }
        }
    }
failed:
    task->frames.back().next = next;
    m_wantsWait = false;
    return Outcome::Failed;

#undef NT_VALUE
#undef NT_JUMP
#undef NT_HINT
#undef NT_TRY
#undef NT_PAUSE
#undef NT_ARITHMETIC
#undef NT_COMPARE
}

// --- Memory -----------------------------------------------------------------------------------------------------------------

void Vm::mark(Object* object) {
    if (!object || object->color == m_color) return;
    object->color = m_color;
    if (object->type != Type::Text && object->type != Type::Native) m_gray.push(object);
}

void Vm::markChildren(Object* object) {
    switch (object->type) {
        case Type::List:
            for (const Value& v : static_cast<List*>(object)->values) mark(v);
            break;
        case Type::Map: {
            Value key, value;
            for (u32 at = 0; static_cast<Map*>(object)->next(at, key, value);) mark(key), mark(value);
            break;
        }
        case Type::Function: {
            const Closure* f = static_cast<Closure*>(object);
            mark(f->module);
            for (Cell* c : f->captures) mark(c);
            break;
        }
        case Type::Module: {
            const Module* m = static_cast<Module*>(object);
            mark(m->program);
            mark(m->properties);
            for (const Value& v : m->values) mark(v);
            for (const Value& v : m->defaults) mark(v);
            break;
        }
        case Type::Task: {
            const Task* t = static_cast<Task*>(object);
            mark(t->result);
            mark(t->owner);
            mark(t->caller);
            // Up to the last register of any function that runs. Behind them there may be things that are gone.
            u32 end = t->frames.empty() ? 0 : 1;
            for (const Frame& f : t->frames) {
                mark(f.closure);
                end = max(end, f.base + f.closure->function->source->registers + 1u);
            }
            for (u32 i = 0; i < end; ++i) mark(t->stack[i]);
            break;
        }
        case Type::Cell: mark(static_cast<Cell*>(object)->value); break;
        case Type::Program:
            for (const Value& v : static_cast<Program*>(object)->outside) mark(v);
            break; // names and constants are in m_names
        default: break;
    }
}

void Vm::collect() {
    if (m_sweeping) sweep(kMaxU32); // of the last time
    ++m_collections;
    m_color = m_color == 1 ? 2 : 1;
    for (const auto& e : m_names) mark(e.value);
    for (const auto& e : m_defined) mark(e.value);
    for (const Member& m : m_members) mark(m.method);
    for (const auto& e : m_kept) mark(e.key);
    for (Task* t : m_idle) mark(t);
    for (Task* t : m_waiting) mark(t);
    for (Task* t : m_due) mark(t);
    mark(m_running);
    while (!m_gray.empty()) {
        Object* object = m_gray.back();
        m_gray.pop();
        markChildren(object);
    }
    m_sweeping = &m_objects;
    // In the middle of a script it is because of too much memory: then all at once.
    if (m_running) sweep(kMaxU32);
    else sweep(4000);
}

bool Vm::sweep(u32 count) {
    while (*m_sweeping && count-- > 0) {
        Object* object = *m_sweeping;
        if (object->color == m_color) {
            m_sweeping = &object->next;
        } else {
            *m_sweeping = object->next;
            destroy(object);
        }
    }
    if (*m_sweeping) return false;
    m_sweeping = nullptr;
    m_threshold = clamp<u64>(m_memory.used * 2, 1u << 20, m_desc.maxMemory);
    return true;
}

// --- As text ------------------------------------------------------------------------------------------------------------------

namespace {
void printNumber(f64 value, String& out) {
    char buffer[40];
    // 0.1 + 0.2 is 0.3 here, and so are 32-bit numbers of the program.
    if (abs(value) < 1e15 && value == floor(value)) formatString(buffer, sizeof(buffer), "%lld", static_cast<long long>(value));
    else if (static_cast<f64>(static_cast<f32>(value)) == value) printShortest(static_cast<f32>(value), buffer, sizeof(buffer));
    else if (abs(value) >= 1e-4 && abs(value) < 1e12) formatString(buffer, sizeof(buffer), "%.12g", value);
    else printShortest(value, buffer, sizeof(buffer));
    out += buffer;
}
} // namespace

void Vm::print(const Value& value, String& out) const { print(value, out, 0); }

void Vm::print(const Value& value, String& out, u32 depth) const {
    const auto inside = [&](const Value& v) {
        if (v.is(Type::Text)) out += '"', out += v.view(), out += '"';
        else print(v, out, depth + 1);
    };
    constexpr u32 kEnough = 4000; // characters of lists and maps
    switch (value.type()) {
        case Type::Null: out += "null"; break;
        case Type::Bool: out += value.isTrue() ? "true" : "false"; break;
        case Type::Number: printNumber(value.number(), out); break;
        case Type::Vector: {
            const Vec3 v = value.vector();
            char buffer[40];
            out += '(';
            for (u32 i = 0; i < 3; ++i) {
                printShortest(v[i], buffer, sizeof(buffer));
                if (i) out += ", ";
                out += buffer;
            }
            out += ')';
            break;
        }
        case Type::Range: out.appendFormat("%d..%d", value.from(), value.to()); break;
        case Type::Entity:
        case Type::Host: m_host->describe(value, out); break;
        case Type::Text: out += value.view(); break;
        case Type::List: {
            if (depth > 3) return void(out += "[...]");
            out += '[';
            bool first = true;
            const u32 before = out.size();
            for (const Value& v : value.list()->values) {
                if (!first) out += ", ";
                first = false;
                if (out.size() - before > kEnough) {
                    out += "...";
                    break;
                }
                inside(v);
            }
            out += ']';
            break;
        }
        case Type::Map: {
            if (depth > 3) return void(out += "{...}");
            out += '{';
            Value key, item;
            const u32 before = out.size();
            for (u32 at = 0; value.map()->next(at, key, item);) {
                if (out.size() > before) out += ", ";
                if (out.size() - before > kEnough) {
                    out += "...";
                    break;
                }
                print(key, out, depth + 1);
                out += ": ";
                inside(item);
            }
            out += '}';
            break;
        }
        case Type::Function: {
            const String& name = static_cast<const Closure*>(value.object())->function->source->name;
            out += "fn ";
            out += name.view();
            break;
        }
        case Type::Native: out += "fn ", out += static_cast<const Native*>(value.object())->name; break;
        case Type::Module: out += value.module()->program->compiled.name.view(); break;
        case Type::Task: out += "task"; break;
        case Type::Cell:
        case Type::Program: out += "?"; break;
    }
}

} // namespace nt::script
