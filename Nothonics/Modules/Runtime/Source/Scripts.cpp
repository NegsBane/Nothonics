#include "ScriptHost.h"

#include <Nothonics/Core/Log.h>
#include <Nothonics/ECS/Hierarchy.h>

namespace nt::runtime {

using script::Type;
using script::Value;

namespace {

constexpr const char* kFunctions[kCallbackCount] = {
    "start", "update", "fixedUpdate", "lateUpdate", "stop", "loaded", "reloaded",
    "onHit", "onPart", "onEnter", "onExit", "onArrive", "onUnreachable", "onAnimation", "onClick", "onChange", "onLevel",
};

// Can it change without anybody noticing?
bool isSimple(const Value& v) { return v.is(Type::Bool) || v.is(Type::Number) || v.is(Type::Vector) || v.isNull(); }
bool isFunction(const Value& v) { return v.is(Type::Function) || v.is(Type::Native) || v.is(Type::Module) || v.is(Type::Task); }

} // namespace

Scripts::Scripts(Engine& engine) : m(makeUnique<Impl>(*this, engine)) {}
Scripts::~Scripts() = default;

Scripts::Impl::Impl(Scripts& s, Engine& e) : scripts(s), engine(e), world(e.world()), vm(this) {
    query = world.query(ecs::QueryDesc().read<Script>());
    game = vm.map();
    vm.keep(Value(game));
    vm.define("game", Value(game));
    defineFunctions();
}
Scripts::Impl::~Impl() = default;

script::Vm& Scripts::vm() { return m->vm; }
script::Map& Scripts::game() { return *m->game; }
bool Scripts::quitRequested() const { return m->quit; }
void Scripts::setSaveGames(gameplay::SaveGames* saves) { m->saves = saves; }
void Scripts::onEvent(Delegate<void(StringView event, const Value& value)> listener) { m->listener = move(listener); }
bool Scripts::hasLate() const { return m->late > 0; }

Entity Scripts::entityOf(const Value& value) {
    return value.is(Type::Entity) ? Entity{static_cast<u32>(value.bits() & 0xFFFFFFFFu), static_cast<u32>(value.bits() >> 32)} : Entity{};
}

script::Module* Scripts::moduleOf(Entity entity) const {
    const Impl::Record* r = m->records.find(entity);
    return r ? r->module : nullptr;
}

// --- Values and data ------------------------------------------------------------------------------------------------------

Value Scripts::valueOf(const Data& d) {
    switch (d.kind) {
        case Data::Kind::Null: return {};
        case Data::Kind::Bool: return Value(d.flag);
        case Data::Kind::Number: return Value(d.number);
        case Data::Kind::Vector: return Value(d.vector);
        case Data::Kind::Text: return m->vm.text(d.text.view());
        case Data::Kind::Entity: return d.entity.isNull() ? Value() : valueOf(d.entity);
        case Data::Kind::List: {
            script::List* list = m->vm.list();
            for (const Data& item : d.items) list->values.push(valueOf(item));
            return Value(list);
        }
        case Data::Kind::Map: {
            script::Map* map = m->vm.map();
            for (u32 i = 0; i < d.keys.size(); ++i) map->set(valueOf(d.keys[i]), valueOf(d.items[i]));
            return Value(map);
        }
    }
    return {};
}

namespace {
Data toData(const Value& v, u32 depth) {
    switch (v.type()) {
        case Type::Bool: return Data::of(v.isTrue());
        case Type::Number: return Data::of(v.number());
        case Type::Vector: return Data::of(v.vector());
        case Type::Text: return Data::of(v.view());
        case Type::Entity: return Data::of(Scripts::entityOf(v));
        case Type::List: {
            Data d;
            if (depth > 30) return d;
            d.kind = Data::Kind::List;
            for (const Value& item : v.list()->values) d.items.push(toData(item, depth + 1));
            return d;
        }
        case Type::Map: {
            Data d;
            if (depth > 30) return d;
            d.kind = Data::Kind::Map;
            Value key, item;
            for (u32 at = 0; v.map()->next(at, key, item);) {
                if (isFunction(item)) continue;
                d.keys.push(toData(key, depth + 1));
                d.items.push(toData(item, depth + 1));
            }
            return d;
        }
        default: return {};
    }
}
} // namespace

Data Scripts::dataOf(const Value& value) { return toData(value, 0); }

// --- Files ------------------------------------------------------------------------------------------------------------------

Scripts::Impl::File& Scripts::Impl::fileOf(StringView path) {
    if (path.startsWith("@")) path = path.removePrefix(1);
    if (UniquePtr<File>* known = files.find(path)) return **known;
    UniquePtr<File> file = makeUnique<File>();
    file->path = path;
    file->handle = engine.assets().load<ScriptFile>(path);
    return **files.insert(String(path), move(file)).value;
}

Scripts::Impl::FileState Scripts::Impl::check(File& f) {
    if (f.checked == round) return f.state;
    f.checked = round;
    f.state = FileState::Ready; // for those that import each other
    if (f.handle.state() == asset::AssetState::Failed) return f.state = FileState::Failed;
    if (!f.handle.ready()) return f.state = FileState::Loading;
    if (f.version != f.handle.version()) {
        const bool first = f.version == 0;
        f.version = f.handle.version();
        const script::Compiled& code = f.handle.get()->code;
        if (f.program) vm.release(script::Vm::value(f.program));
        if (f.shared) vm.release(script::Vm::value(f.shared));
        f.shared = nullptr;
        f.program = vm.load(code);
        if (f.program) vm.keep(script::Vm::value(f.program));
        if (!first) NT_LOG_INFO("Script", "%s has changed", f.path.cStr());
        f.imports.clear();
        for (const script::Compiled::Global& g : code.globals) {
            if (g.kind == script::Compiled::GlobalKind::Import) f.imports.push(&fileOf(g.path.view()));
        }
    }
    f.stamp = f.version;
    if (!f.program) return f.state = FileState::Failed;
    for (File* i : f.imports) {
        const FileState state = check(*i);
        f.stamp = f.stamp * 31 + i->stamp;
        if (state == FileState::Failed || f.state == FileState::Failed) f.state = FileState::Failed;
        else if (state == FileState::Loading) f.state = FileState::Loading;
    }
    return f.state;
}

script::Module* Scripts::Impl::import(File& file) {
    if (file.shared || file.making || !file.program) return file.shared; // (null: they import each other)
    file.making = true;
    script::Vm::ModuleDesc desc;
    desc.user = this;
    desc.import = [](void* user, StringView path) {
        Impl& self = *static_cast<Impl*>(user);
        return self.import(self.fileOf(path));
    };
    file.shared = vm.make(file.program, desc);
    if (file.shared) vm.keep(script::Vm::value(file.shared));
    file.making = false;
    return file.shared;
}

// What properties name is there when it is needed.
void Scripts::Impl::preload(const Value& value) {
    if (value.is(Type::List)) {
        for (const Value& item : value.list()->values) {
            if (item.is(Type::Text)) preload(item);
        }
    }
    const StringView path = value.view();
    if (path.size() < 2 || path[0] != '@') return;
    if (path.endsWith(".prefab") || path.endsWith(".scene")) prefabReady(path);
    if (path.endsWith(".wav") || path.endsWith(".ogg") || path.endsWith(".mp3")) soundReady(path);
}

bool Scripts::Impl::prefabReady(StringView path) {
    if (path.startsWith("@")) path = path.removePrefix(1);
    asset::AssetHandle<SceneData>* known = prefabs.find(path);
    if (!known) known = prefabs.insert(String(path), engine.assets().load<SceneData>(path)).value;
    return known->ready() || known->state() == asset::AssetState::Failed;
}

bool Scripts::Impl::soundReady(StringView path) {
    if (path.startsWith("@")) path = path.removePrefix(1);
    asset::AssetHandle<audio::Sound>* known = sounds.find(path);
    if (!known) known = sounds.insert(String(path), engine.assets().load<audio::Sound>(path)).value;
    return known->ready() || known->state() == asset::AssetState::Failed;
}

// --- Entities ---------------------------------------------------------------------------------------------------------------

void Scripts::Impl::release(Record& r) {
    if (r.module) {
        vm.stop(r.module);
        vm.release(script::Vm::value(r.module));
        late -= !r.functions[static_cast<u32>(Callback::LateUpdate)].isNull();
    }
    for (Value& task : r.tasks) {
        vm.release(task);
        task = {};
    }
    for (Value& f : r.functions) f = {};
    r.module = nullptr;
}

void Scripts::Impl::attach(Entity entity, const Script& component) {
    File& file = *records.at(entity).file;
    script::Vm::ModuleDesc desc;
    desc.self = valueOf(entity);
    desc.user = this;
    desc.import = [](void* user, StringView path) {
        Impl& self = *static_cast<Impl*>(user);
        return self.import(self.fileOf(path));
    };
    if (file.state == FileState::Ready) {
        for (File* i : file.imports) import(*i); // first: they run, and that can collect
    }
    if (const Value given = scripts.valueOf(component.properties); given.is(Type::Map)) desc.properties = given.map();
    script::Module* const made = file.state == FileState::Ready ? vm.make(file.program, desc) : nullptr;
    if (made) vm.keep(script::Vm::value(made));

    Record& r = records.at(entity); // the script can have made others
    script::Module* const before = r.module;
    r.stamp = file.stamp;
    Array<Value> initial;
    bool reloaded = false;
    if (made) {
        using Kind = script::Compiled::GlobalKind;
        const auto& globals = script::Vm::globals(made);
        initial.resize(globals.size());
        for (u32 i = 0; i < globals.size(); ++i) {
            Value& now = script::Vm::global(made, i);
            if (globals[i].kind == Kind::Property) preload(now);
            if (isSimple(now)) initial[i] = now;
            // What has happened since the start stays, when only the file has changed.
            if (!before || !r.started || (globals[i].kind != Kind::Variable && globals[i].kind != Kind::Property)) continue;
            reloaded = true;
            const auto& old = script::Vm::globals(before);
            for (u32 k = 0; k < old.size(); ++k) {
                const Value& was = script::Vm::global(before, k);
                if (old[k].name != globals[i].name || (old[k].kind != Kind::Variable && old[k].kind != Kind::Property) || isFunction(was)) continue;
                if (!isSimple(was) || !(was == r.initial[k])) now = was;
            }
        }
        reloaded = before && r.started;
    }
    release(r);
    r.module = made;
    r.initial = move(initial);
    if (!made) return;
    for (u32 i = 0; i < kCallbackCount; ++i) r.functions[i] = vm.function(made, kFunctions[i]);
    late += !r.functions[static_cast<u32>(Callback::LateUpdate)].isNull();
    if (reloaded) call(entity, Callback::Reloaded, {});
}

void Scripts::Impl::applyState(Record& r, const Data& state) {
    if (!r.module) return;
    using Kind = script::Compiled::GlobalKind;
    const auto& globals = script::Vm::globals(r.module);
    for (u32 i = 0; i < globals.size(); ++i) {
        if (globals[i].kind != Kind::Variable && globals[i].kind != Kind::Property) continue;
        if (const Data* saved = state.find(globals[i].name.view())) script::Vm::global(r.module, i) = scripts.valueOf(*saved);
    }
}

void Scripts::stateOf(Entity entity, Data& state) {
    state = {};
    const Impl::Record* r = m->records.find(entity);
    if (!r || !r->module || !r->started) return;
    using Kind = script::Compiled::GlobalKind;
    state.kind = Data::Kind::Map;
    const auto& globals = script::Vm::globals(r->module);
    for (u32 i = 0; i < globals.size(); ++i) {
        const Value& value = script::Vm::global(r->module, i);
        if ((globals[i].kind == Kind::Variable || globals[i].kind == Kind::Property) && !isFunction(value)) state.set(globals[i].name.view(), dataOf(value));
    }
}

void Scripts::describe(Fields& f) {
    Data game = dataOf(Value(m->game));
    f("game", game);
    if (!f.reading()) return;
    m->game->clear();
    for (u32 i = 0; i < game.keys.size(); ++i) m->game->set(valueOf(game.keys[i]), valueOf(game.items[i]));
}

void Scripts::begin() {
    Impl& s = *m;
    ++s.round;
    struct Work {
        Entity entity;
        Script component;
    };
    Array<Work> work;
    s.query.each<const Script>([&](Entity entity, const Script& c) {
        Impl::Record& r = s.records.at(entity);
        r.active = c.active, r.always = c.always;
        if (c.script.state() == asset::AssetState::Empty) {
            r.file = nullptr;
            if (r.module) s.release(r);
            return;
        }
        if (!r.file || r.file->path != c.script.path()) r.file = &s.fileOf(c.script.path()), r.stamp = 0;
        const Impl::FileState state = s.check(*r.file);
        if (state == Impl::FileState::Loading || (r.stamp == r.file->stamp && c.state.isNull())) return;
        work.push({entity, c});
    });
    s.records.sweep<Script>(s.world, s.query, [&](Impl::Record& r) {
        if (s.canRun(r) && r.started) s.vm.call(r.functions[static_cast<u32>(Callback::Stop)], {}, r.module);
        s.release(r);
    });
    for (Work& w : work) {
        if (!s.world.alive(w.entity)) continue;
        const bool saved = !w.component.state.isNull();
        if (saved) s.records.at(w.entity).started = false; // it is another life
        s.attach(w.entity, w.component);
        if (!saved) continue;
        Impl::Record& r = s.records.at(w.entity);
        s.applyState(r, w.component.state);
        r.started = true;
        if (Script* c = s.world.getMut<Script>(w.entity)) c->state = {};
        s.call(w.entity, Callback::Loaded, {});
    }
    for (u32 i = 0; i < s.records.records().size(); ++i) {
        Impl::Record& r = s.records.records()[i];
        if (r.started || !s.canRun(r)) continue;
        r.started = true;
        s.call(r.entity, Callback::Start, {});
    }
    s.destroyNow();
}

// --- Calls --------------------------------------------------------------------------------------------------------------------

void Scripts::Impl::call(Entity entity, Callback which, Span<const Value> args) {
    Record* r = records.find(entity);
    if (!r || !canRun(*r)) return;
    const Value f = r->functions[static_cast<u32>(which)];
    if (f.isNull()) return;
    if (vm.call(f, args, r->module) != script::Outcome::Failed) return;
    // Once is enough: what fails now would fail each time.
    if (Record* failed = records.find(entity)) failed->functions[static_cast<u32>(which)] = {}, late -= which == Callback::LateUpdate;
}

void Scripts::Impl::callUpdates(Callback which, u32 task, f64 delta, bool onlyAlways) {
    const Value dt(delta);
    const u32 count = records.records().size(); // others come with the next frame
    for (u32 i = 0; i < count; ++i) {
        Record& r = records.records()[i];
        const Value f = r.functions[static_cast<u32>(which)];
        if (f.isNull() || !r.started || !canRun(r) || (onlyAlways && !r.always)) continue;
        if (!r.tasks[task].isNull()) {
            if (!script::Vm::over(r.tasks[task])) continue;
            vm.release(r.tasks[task]);
            r.tasks[task] = {};
        }
        Value result;
        const script::Outcome outcome = vm.call(f, {&dt, 1}, r.module, &result);
        if (outcome == script::Outcome::Done) continue;
        Record& after = records.records()[i]; // there can be more of them now
        if (outcome == script::Outcome::Waiting) {
            vm.keep(result);
            after.tasks[task] = result;
        } else {
            after.functions[static_cast<u32>(which)] = {};
            late -= which == Callback::LateUpdate;
        }
    }
}

bool Scripts::Impl::isGone(Entity entity) const {
    if (!world.alive(entity)) return true;
    for (const Entity e : gone) {
        if (e == entity || (world.alive(e) && ecs::isDescendant(world, entity, e))) return true;
    }
    return false;
}

void Scripts::Impl::destroyNow() {
    for (u32 i = 0; i < gone.size(); ++i) { // stop() can add more
        const Entity top = gone[i];
        if (!world.alive(top)) continue;
        Array<Entity> all;
        all.push(top);
        for (u32 k = 0; k < all.size(); ++k) {
            for (const Entity child : ecs::childrenOf(world, all[k])) all.push(child);
        }
        for (const Entity e : all) {
            Record* r = records.find(e);
            if (!r || !r->module) continue;
            if (r->started) call(e, Callback::Stop, {});
            if (Record* still = records.find(e)) release(*still);
        }
        if (world.alive(top)) world.destroyRecursive(top);
    }
    gone.clear();
}

void Scripts::fixedStep(f64 step) {
    m->callUpdates(Callback::FixedUpdate, 1, step, false);
    m->destroyNow();
}

void Scripts::afterStep() {
    Impl& s = *m;
    Array<CollisionEvent> all; // not while they are read: scripts can make new ones
    s.world.read(s.hits, [&](const CollisionEvent& e) { all.push(e); });
    s.world.read(s.hits2D, [&](const CollisionEvent2D& e) { all.push({e.a, e.b, e.begin, e.trigger}); });
    for (const CollisionEvent& e : all) {
        const Callback which = e.trigger ? (e.begin ? Callback::OnEnter : Callback::OnExit) : e.begin ? Callback::OnHit : Callback::OnPart;
        for (u32 side = 0; side < 2; ++side) {
            const Entity one = side ? e.b : e.a, other = side ? e.a : e.b;
            const Impl::Record* r = s.records.find(one);
            if (!r || !r->started || r->functions[static_cast<u32>(which)].isNull()) continue;
            Value args[2] = {valueOf(other), Value()};
            if (which == Callback::OnHit && script::Vm::parameters(r->functions[static_cast<u32>(which)]) > 1) {
                script::Map* hit = s.vm.map();
                hit->set(s.vm.text("position"), Value(e.position));
                hit->set(s.vm.text("normal"), Value(side ? -e.normal : e.normal)); // toward the other
                hit->set(s.vm.text("impulse"), Value(e.impulse));
                args[1] = Value(hit);
            }
            s.call(one, which, args);
        }
    }
    s.destroyNow();
}

void Scripts::update(f64 delta, f64 realDelta) {
    Impl& s = *m;
    // What has happened
    Array<NavEvent> arrivals;
    s.world.read(s.arrivals, [&](const NavEvent& e) { arrivals.push(e); });
    for (const NavEvent& e : arrivals) {
        if (e.state == navigation::AgentState::Arrived) s.call(e.entity, Callback::OnArrive, {});
        if (e.state == navigation::AgentState::Unreachable) s.call(e.entity, Callback::OnUnreachable, {});
    }
    Array<AnimationEvent> animations;
    s.world.read(s.animations, [&](const AnimationEvent& e) { animations.push(e); });
    for (const AnimationEvent& e : animations) {
        const Value args[2] = {s.vm.text(e.name.view()), Value(e.value)};
        s.call(e.entity, Callback::OnAnimation, args);
    }
    Array<LevelEvent> levels;
    s.world.read(s.levels, [&](const LevelEvent& e) { levels.push(e); });
    for (const LevelEvent& e : levels) {
        if (e.kind != LevelEvent::Kind::Shown) continue;
        for (u32 i = 0; i < s.records.records().size(); ++i) {
            const Value path = s.vm.text(e.path.view());
            s.call(s.records.records()[i].entity, Callback::OnLevel, {&path, 1});
        }
    }
    for (u32 i = 0; i < s.records.records().size(); ++i) {
        const Impl::Record& r = s.records.records()[i];
        const Entity entity = r.entity;
        if (r.functions[static_cast<u32>(Callback::OnClick)].isNull() && r.functions[static_cast<u32>(Callback::OnChange)].isNull()) continue;
        const ui::View* view = s.engine.layoutOf(entity);
        if (!view) continue;
        Array<ui::ViewEvent> events;
        for (const ui::ViewEvent& e : view->events()) events.push(e);
        for (const ui::ViewEvent& e : events) {
            view = s.engine.layoutOf(entity);
            if (!view || (e.kind != ui::ViewEvent::Kind::Clicked && e.kind != ui::ViewEvent::Kind::Changed)) continue;
            const Value args[2] = {s.vm.text(view->name(e.element)), Value(view->value(e.element))};
            s.call(entity, e.kind == ui::ViewEvent::Kind::Clicked ? Callback::OnClick : Callback::OnChange, args);
        }
    }
    if (delta > 0.0) s.vm.update(delta);
    if (delta > 0.0 || realDelta > 0.0) s.callUpdates(Callback::Update, 0, delta > 0.0 ? delta : realDelta, delta <= 0.0);
    s.destroyNow();
}

void Scripts::lateUpdate(f64 delta) {
    if (delta <= 0.0) return;
    m->callUpdates(Callback::LateUpdate, 2, delta, false);
    m->destroyNow();
}

bool Scripts::call(Entity entity, StringView function, Span<const Value> args, Value* result) {
    const Impl::Record* r = m->records.find(entity);
    if (!r || !m->canRun(*r)) return false;
    const Value f = m->vm.function(r->module, function);
    return !f.isNull() && m->vm.call(f, args, r->module, result) != script::Outcome::Failed;
}

String Scripts::Impl::functionOf(StringView event) {
    String name("on");
    name += event;
    if (name.size() > 2 && name[2] >= 'a' && name[2] <= 'z') name[2] = static_cast<char>(name[2] - 32);
    return name;
}

void Scripts::Impl::sendTo(Entity entity, StringView function, const Value& value) {
    const Record* r = records.find(entity);
    if (!r || !canRun(*r)) return;
    if (const Value f = vm.function(r->module, function); !f.isNull()) vm.call(f, {&value, 1}, r->module);
}

void Scripts::sendTo(Entity entity, StringView event, const Value& value) { m->sendTo(entity, Impl::functionOf(event).view(), value); }

void Scripts::send(StringView event, const Value& value) {
    m->vm.keep(value);
    const String function = Impl::functionOf(event);
    const u32 count = m->records.records().size();
    for (u32 i = 0; i < count; ++i) m->sendTo(m->records.records()[i].entity, function.view(), value);
    if (m->listener) m->listener(event, value);
    m->vm.release(value);
}

// --- Messages -------------------------------------------------------------------------------------------------------------------

void Scripts::Impl::describe(const Value& value, String& out) {
    const Entity entity = entityOf(value);
    if (value.is(Type::Host)) {
        out += value.kind() < parts.size() ? parts[value.kind()].type->name.view() : StringView("?");
        return;
    }
    const EntityName* name = world.get<EntityName>(entity);
    if (name && !name->name.isEmpty()) out += name->name.view();
    else out.appendFormat("entity %u", entity.index);
}

void Scripts::Impl::print(StringView text) { NT_LOG_INFO("Script", "%.*s", static_cast<int>(text.size()), text.data()); }

void Scripts::Impl::error(script::Module* owner, StringView message) {
    const Entity entity = owner ? entityOf(script::Vm::self(owner)) : Entity{};
    String who;
    if (world.alive(entity)) describe(valueOf(entity), who);
    NT_LOG_ERROR("Script", "%s%s%.*s", who.cStr(), who.empty() ? "" : ": ", static_cast<int>(message.size()), message.data());
    if (scripts.onError) scripts.onError(entity, message);
}

} // namespace nt::runtime
