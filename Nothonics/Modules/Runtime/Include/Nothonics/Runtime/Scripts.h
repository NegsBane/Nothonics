#pragma once

// Scripts on entities. Docs/Scripting.md is for those who write them; this is for the C++ of a game.
//
//   Assets/Door.script:                                      In a scene:
//     prop speed = 90                                          {"name": "Door", "components": {"Script": {
//     prop key = ""                                               "script": "@Door.script", "properties": {"speed": 45, "key": "gold"}}}}
//     let open = false
//     fn onEnter(other) { if not open and game[key] { open = true } }
//     fn update(dt) { if open { self.rotation.y = approach(self.rotation.y, 90, speed * dt) } }
//
//   engine.scripts().vm().define("shake", &shake, 1, 1);     // before the first script runs: for all scripts
//   engine.scripts().send("doorOpened", value);              // calls onDoorOpened(value) of every script that has it
//   engine.scripts().call(door, "unlock");
//
// Scripts run on the main thread: in the fixed step before fixedSystems, and in the frame before frameSystems. Files that
// change while the game runs are taken over, and the variables of the scripts keep their values.

#include <Nothonics/Core/Function.h>
#include <Nothonics/Core/UniquePtr.h>
#include <Nothonics/Runtime/Components.h>
#include <Nothonics/Script/Vm.h>

namespace nt::gameplay {
class SaveGames;
}

namespace nt::runtime {

class Engine;

class Scripts {
public:
    explicit Scripts(Engine& engine);
    ~Scripts();
    Scripts(const Scripts&) = delete;
    Scripts& operator=(const Scripts&) = delete;

    script::Vm& vm();

    // Null as long as the entity's Script has not started, or if it failed
    script::Module* moduleOf(Entity entity) const;
    // False: it has no such function, or it failed.
    bool call(Entity entity, StringView function, Span<const script::Value> args = {}, script::Value* result = nullptr);
    void send(StringView event, const script::Value& value = {});
    void sendTo(Entity entity, StringView event, const script::Value& value = {});
    // For events between scripts and C++
    void onEvent(Delegate<void(StringView event, const script::Value& value)> listener);

    // `game` in scripts: a map that all share. It is in saved games.
    script::Map& game();

    static script::Value valueOf(Entity entity) { return script::Value::entity(entity.bits()); }
    static Entity entityOf(const script::Value& value);
    script::Value valueOf(const Data& data);
    Data dataOf(const script::Value& value); // functions and what else only lives in the machine becomes null

    // Scripts wanted the game to end: runGame and runHeadless do it.
    bool quitRequested() const;
    // For saveGame and loadGame in scripts, if the game has some already; otherwise they make their own
    void setSaveGames(gameplay::SaveGames* saves);
    // Besides the log
    Delegate<void(Entity entity, StringView message)> onError;

    struct Impl;

private:
    friend class Engine;
    void begin(); // new scripts, changed files, those that are gone
    void fixedStep(f64 step);
    void afterStep(); // what bodies have touched
    void update(f64 delta, f64 realDelta);
    void lateUpdate(f64 delta);
    bool hasLate() const;
    // For saved games
    void stateOf(Entity entity, Data& state);
    void describe(Fields& fields);

    UniquePtr<Impl> m;
};

} // namespace nt::runtime
