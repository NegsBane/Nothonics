#include <Nothonics/Runtime/ComponentText.h>

#include <Nothonics/Core/CVar.h>
#include <Nothonics/Core/Log.h>
#include <Nothonics/Core/Calendar.h>
#include <Nothonics/Platform/FileSystem.h>
#include <Nothonics/Platform/Path.h>
#include <Nothonics/Runtime/GameModule.h>

namespace nt::runtime {

namespace {

constexpr const char* kLog = "Runtime";

// Component types while code is replaced
struct Replaced {
    ecs::ComponentInfo before;
    ecs::ComponentId now = ecs::kInvalidComponent;
};
Array<Replaced>* g_replaced = nullptr;
bool g_startsAgain = false; // nothing is taken over
Array<const void*>* g_oldModules = nullptr; // of all libraries that were replaced

bool isOld(const void* code) {
    const void* const module = platform::moduleOf(code);
    for (const void* old : *g_oldModules) {
        if (old == module) return true;
    }
    return false;
}

// A type that is known already is registered by new code.
ecs::ComponentId typeAgain(ecs::ComponentId known, const ecs::ComponentInfo& info) {
    const ecs::ComponentInfo before = ecs::componentInfo(known);
    if (!isOld(reinterpret_cast<const void*>(before.destruct))) return known; // the engine's, or by this library
    const ecs::ComponentId now = ecs::detail::replaceComponentType(known, info);
    if (g_replaced) g_replaced->push({before, now});
    else if (now != known && !g_startsAgain) NT_LOG_WARNING(kLog, "The component %s has changed: its values are lost. Add it in onTypes to keep them", String(info.name).cStr());
    return now;
}

bool same(const platform::FileInfo& a, const platform::FileInfo& b) { return a.modifiedTime == b.modifiedTime && a.size == b.size; }

struct Kept { // a component of an entity
    Entity entity;
    String type;
    ecs::ComponentId id;
    u32 version;
    String text;
};

} // namespace

GameModule::~GameModule() {
    if (m_game) m_code.destroy(m_game);
}

bool GameModule::open(Code& code) {
    // A copy, so that the file can be built again.
    String folder;
    platform::knownFolderPath(platform::KnownFolder::Temp, folder);
    folder = platform::pathJoin(folder, "NothonicsGameCode");
    platform::createDirectory(folder.cStr());
    static u32 number = 0;
    const String name(platform::pathStem(m_path));
    if (number == 0) { // those of earlier runs; the ones in use cannot be deleted
        platform::DirectoryIterator files;
        platform::DirectoryEntry entry;
        Array<String> old;
        if (files.open(folder.cStr()) == platform::FileError::None) {
            while (files.next(entry)) {
                if (!entry.isDirectory && StringView(entry.name).startsWith((name + "-").view())) old.push(platform::pathJoin(folder, entry.name));
            }
        }
        for (const String& file : old) platform::deleteFile(file.cStr());
    }
    const String copy = platform::pathJoin(folder, String::format("%s-%llx-%u.dll", name.cStr(), static_cast<unsigned long long>(Timestamp::now().nanoseconds), ++number));
    if (platform::copyFile(m_path.cStr(), copy.cStr()) != platform::FileError::None) return false; // it is being written
    beginCVarReplacement();
    const bool opened = platform::openLibrary(code.library, copy.cStr());
    endCVarReplacement();
    if (!opened) return false;
    code.create = reinterpret_cast<Game* (*)()>(platform::librarySymbol(code.library, "ntCreateGame"));
    code.destroy = reinterpret_cast<void (*)(Game*)>(platform::librarySymbol(code.library, "ntDestroyGame"));
    code.module = platform::moduleOf(reinterpret_cast<const void*>(code.create));
    if (!code.create || !code.destroy) NT_LOG_ERROR(kLog, "'%s' has no game: write NT_GAME(YourGame) in one of its files", m_path.cStr());
    return code.create && code.destroy;
}

bool GameModule::load() {
    platform::FileInfo info;
    if (platform::fileInfo(m_path.cStr(), info) != platform::FileError::None || !open(m_code)) {
        NT_LOG_FATAL(kLog, "The game's code '%s' cannot be loaded", m_path.cStr());
        return false;
    }
    m_loaded = m_seen = info;
    m_game = m_code.create();
    follow();
    return true;
}

void GameModule::follow() {
    if (m_game->quitRequested()) requestQuit(m_game->exitCode());
    if (m_game->takeRestart()) requestRestart();
    uiScale = m_game->uiScale;
}

void GameModule::check(Engine& engine) {
    platform::FileInfo info;
    if (platform::fileInfo(m_path.cStr(), info) != platform::FileError::None || same(info, m_loaded)) return;
    // The linker may still be writing: it has to be the same at two looks.
    const bool settled = same(info, m_seen);
    m_seen = info;
    if (!settled) return;
    Code next;
    if (!open(next)) return;
    m_loaded = m_seen;
    reload(engine, next);
}

void GameModule::reload(Engine& engine, const Code& next) {
    static Array<const void*> oldModules;
    g_oldModules = &oldModules;
    ++m_reloads;
    Game* const old = m_game;
    ecs::World& world = engine.world();
    ComponentTypes& types = engine.components();
    const auto warn = [](const String& message) { NT_LOG_WARNING(kLog, "New game code: %s", message.cStr()); };

    // What the old code knows
    String members;
    Array<Kept> kept;
    const bool goesOn = old->canReload();
    if (goesOn) {
        JsonWriter json(members);
        ComponentText::write(json, [&](Fields& f) { old->describe(f); }, [](Entity& e, String& id) { id = String::format("e%llu", static_cast<unsigned long long>(e.bits())); }, warn);
        for (const UniquePtr<ComponentTypes::Type>& type : types.all()) {
            if (platform::moduleOf(reinterpret_cast<const void*>(type->info().destruct)) != m_code.module) continue;
            ecs::Query all = world.query(ecs::QueryDesc().readId(type->id).includePrefabs());
            const auto keep = [&](Entity entity) {
                Kept& k = kept.emplace();
                k.entity = entity;
                k.type = type->name;
                k.id = type->id;
                k.version = type->version;
                JsonWriter writer(k.text);
                ComponentText::write(writer, *type, const_cast<void*>(world.getComponent(entity, type->id)),
                                     [](Entity& e, String& id) { id = String::format("e%llu", static_cast<unsigned long long>(e.bits())); }, warn, true);
            };
            all.eachChunk([&](ecs::ChunkView& chunk) {
                for (u32 i = 0; i < chunk.count(); ++i) keep(chunk.entity(i));
            });
        }
    }
    engine.states.clear();
    engine.states.applyChanges();
    engine.timers.clear();
    engine.realTimers.clear();
    engine.fixedSystems.clear();
    engine.physicsSystems.clear();
    engine.frameSystems.clear();
    engine.lateSystems.clear();

    oldModules.push(m_code.module);
    ecs::detail::setKnownTypeHook(&typeAgain);
    Array<Replaced> replaced;
    g_replaced = &replaced;
    Game* const game = next.create();
    if (!goesOn || !game->canReload()) {
        g_replaced = nullptr;
        g_startsAgain = true;
        old->onStop(engine);
        m_code.destroy(old);
        m_code = next;
        m_game = game;
        m_stopped = true;
        requestRestart();
        NT_LOG_INFO(kLog, "New game code: the game starts again");
        return;
    }
    g_startsAgain = false;
    game->onTypes(types);
    g_replaced = nullptr;

    const auto entityOf = [&](Entity& entity, String& id) {
        u64 bits = 0;
        for (u32 i = 1; i < id.size(); ++i) bits = bits * 10 + static_cast<u64>(id.view()[i] - '0');
        entity = Entity{static_cast<u32>(bits), static_cast<u32>(bits >> 32)};
        if (!world.alive(entity)) entity = {};
    };
    const auto infoBefore = [&](ecs::ComponentId id) -> const ecs::ComponentInfo& {
        for (const Replaced& r : replaced) {
            if (r.before.id == id) return r.before;
        }
        return ecs::componentInfo(id);
    };
    u32 moved = 0;
    for (const Kept& k : kept) {
        const ComponentTypes::Type* type = types.find(k.type.view());
        JsonDocument document;
        if (!world.alive(k.entity) || !document.parse(k.text)) continue;
        if (!type || platform::moduleOf(reinterpret_cast<const void*>(type->info().destruct)) != next.module) {
            world.removeComponent(k.entity, k.id); // there is no such type any more
            continue;
        }
        const ecs::ComponentInfo& info = type->info();
        const auto read = [&](void* component) { ComponentText::read(document.root(), *type, k.version, component, nullptr, &engine.assets(), entityOf, warn); };
        if (type->id == k.id) {
            if (info.size > 0) {
                void* const component = world.getComponentMut(k.entity, k.id);
                infoBefore(k.id).destruct(component);
                info.construct(component);
                read(component);
            }
        } else {
            world.removeComponent(k.entity, k.id);
            void* const component = ComponentText::allocate(info);
            info.construct(component);
            read(component);
            world.addComponent(k.entity, type->id, component);
            ComponentText::free(info, component);
        }
        ++moved;
    }
    JsonDocument document;
    if (document.parse(members)) ComponentText::read(document.root(), [&](Fields& f) { game->describe(f); }, &engine.assets(), entityOf, warn);
    game->uiScale = old->uiScale;
    m_code.destroy(old);
    m_code = next;
    m_game = game;
    game->onReload(engine);
    follow();
    NT_LOG_INFO(kLog, "New game code: %u components were taken over", moved);
}

void GameModule::onTypes(ComponentTypes& types) { m_game->onTypes(types); }

bool GameModule::onStart(Engine& engine) {
    m_stopped = false;
    const bool ok = m_game->onStart(engine);
    follow();
    return ok;
}
void GameModule::onEvent(Engine& engine, const platform::Event& event) {
    m_game->onEvent(engine, event);
    follow();
}
void GameModule::onUpdate(Engine& engine, f64 deltaSeconds) {
    m_nextLook -= engine.time().realDelta;
    if (m_nextLook <= 0.0) {
        m_nextLook = 0.5;
        check(engine);
        if (m_stopped) return;
    }
    m_game->onUpdate(engine, deltaSeconds);
    follow();
}
void GameModule::onUi(Engine& engine, ui::Context& ui) {
    if (m_stopped) return;
    m_game->onUi(engine, ui);
    follow();
}
void GameModule::onRender(Engine& engine, rhi::CommandList* commands, rhi::Texture* target) {
    if (!m_stopped) m_game->onRender(engine, commands, target);
}
void GameModule::onStop(Engine& engine) {
    if (!m_stopped) m_game->onStop(engine);
}

int runGameModule(StringView path, const GameDesc& desc) {
    String full(path);
    if (!platform::pathIsAbsolute(path)) {
        platform::knownFolderPath(platform::KnownFolder::Executable, full);
        full = platform::pathJoin(full, path);
    }
    GameModule game(full.view());
    return game.load() ? runGame(game, desc) : 1;
}

} // namespace nt::runtime
