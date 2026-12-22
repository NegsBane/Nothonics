#include <Nothonics/AI/BehaviorTree.h>
#include <Nothonics/AI/Perception.h>
#include <Nothonics/AI/Planner.h>
#include <Nothonics/AI/StateMachine.h>
#include <Nothonics/AI/Utility.h>
#include <Nothonics/Core/Log.h>
#include <Nothonics/Test/Fuzz.h>
#include <Nothonics/Test/Test.h>

using namespace nt;
using namespace nt::ai;

namespace {

// Writes down what happens to it.
struct Actor {
    String diary;
    bool sees = false, alarmed = false;
    f32 pressure = 0.0f;
    void write(const char* text) {
        if (!diary.empty()) diary += " ";
        diary += text;
    }
    bool wrote(const char* text) {
        const bool same = diary == text;
        if (!same) NT_LOG_ERROR("AITests", "wrote: %s", diary.cStr());
        diary.clear();
        return same;
    }
};

BehaviorLibrary makeLibrary() {
    BehaviorLibrary library;
    library.condition<Actor>("Sees", [](Actor& a, const Call&) { return a.sees; });
    library.condition<Actor>("Alarmed", [](Actor& a, const Call&) { return a.alarmed; });
    // Takes "time" seconds, and then succeeds or not.
    library.action<Actor>(
        "Work",
        [](Actor& a, const Call& call) {
            if (call.first) a.write(call.text("name").cStr());
            if (call.time < call.number("time")) return Status::Running;
            return call.argument("fails").asBool() ? Status::Failure : Status::Success;
        },
        [](Actor& a) { a.write("stopped"); });
    return library;
}

} // namespace

NT_TEST(Blackboard, Values) {
    Blackboard memory;
    memory.set(Name("alive"), true);
    memory.set(Name("health"), 50.0f);
    memory.set(Name("home"), Vec3{1, 2, 3});
    memory.set(Name("enemy"), Value::fromId(77));
    memory.set(Name("mood"), Name("angry"));
    NT_EXPECT(memory.size() == 5 && memory.get(Name("alive")).asBool() && memory.get(Name("health")).asNumber() == 50.0f && memory.get(Name("home")).asVector() == Vec3(1, 2, 3));
    NT_EXPECT(memory.get(Name("enemy")).asId() == 77 && memory.get(Name("mood")).asName() == Name("angry") && memory.get(Name("health")).asBool(true) && !memory.has(Name("age")));
    memory.set(Name("health"), 0.0f);
    NT_EXPECT(memory.size() == 5 && !memory.get(Name("health")).isTrue() && memory.get(Name("home")).isTrue() && memory.get(Name("health")) == Value(0.0f));
    memory.remove(Name("enemy"));
    NT_EXPECT(!memory.has(Name("enemy")) && memory.size() == 4);
}

NT_TEST(StateMachine, StatesWithinStates) {
    StateGraph<Actor> graph;
    const u32 calm = graph.add("calm", {.enter = [](Actor& a) { a.write("+calm"); }, .exit = [](Actor& a) { a.write("-calm"); }});
    const u32 walk = graph.add("walk", {.enter = [](Actor& a) { a.write("+walk"); }, .update = [](Actor& a, f32) { a.write("walk"); }, .exit = [](Actor& a) { a.write("-walk"); }}, calm);
    const u32 rest = graph.add("rest", {.enter = [](Actor& a) { a.write("+rest"); }, .exit = [](Actor& a) { a.write("-rest"); }}, calm);
    const u32 fight = graph.add("fight", {.enter = [](Actor& a) { a.write("+fight"); }, .exit = [](Actor& a) { a.write("-fight"); }});
    graph.connect(walk, rest, [](Actor&, f32 time) { return time >= 2.0f; });
    graph.connect(calm, fight, [](Actor& a, f32) { return a.sees; });
    graph.connect(fight, calm, [](Actor& a, f32 time) { return !a.sees && time > 0.5f; });
    NT_EXPECT(graph.find("rest") == rest && graph.find("sleep") == graph.kNone && graph.isWithin(rest, calm) && !graph.isWithin(fight, calm));

    Actor actor;
    StateMachine<Actor> machine(graph);
    machine.update(actor, 1.0f);
    NT_EXPECT(machine.state() == walk && machine.isIn(calm) && actor.wrote("+calm +walk walk"));
    machine.update(actor, 1.0f);
    NT_EXPECT(machine.state() == rest && machine.time() == 0.0f && machine.previous() == walk && actor.wrote("-walk +rest"));
    actor.sees = true;
    machine.update(actor, 1.0f); // from any state within calm
    NT_EXPECT(machine.state() == fight && actor.wrote("-rest -calm +fight"));
    actor.sees = false;
    machine.update(actor, 1.0f);
    NT_EXPECT(machine.state() == walk && actor.wrote("-fight +calm +walk walk"));
    machine.go(actor, walk);
    NT_EXPECT(actor.wrote("-walk +walk"));
    machine.go(actor, calm); // entered again as a whole
    NT_EXPECT(actor.wrote("-walk -calm +calm +walk"));
    machine.stop(actor);
    NT_EXPECT(machine.state() == machine.kNone && actor.wrote("-walk -calm"));
}

NT_TEST(BehaviorTree, SequencesAndSelection) {
    const BehaviorLibrary library = makeLibrary();
    BehaviorTree tree;
    String error;
    NT_REQUIRE(loadBehaviorTree(R"({"select": [
        {"sequence": [{"if": "Sees"}, {"do": "Work", "name": "shout"}, {"do": "Work", "name": "chase", "time": 2}]},
        {"do": "Work", "name": "patrol", "time": 5}
    ], "reactive": true})", library, tree, &error));
    Actor actor;
    Blackboard memory;
    BehaviorRun run(tree);
    NT_EXPECT(run.update(actor, memory, 1.0f) == Status::Running && actor.wrote("patrol"));
    NT_EXPECT(run.update(actor, memory, 1.0f) == Status::Running && actor.wrote(""));
    actor.sees = true; // the first one takes over
    NT_EXPECT(run.update(actor, memory, 1.0f) == Status::Running && actor.wrote("shout chase stopped"));
    String text;
    describe(tree, &run, text);
    NT_EXPECT(text.view().find("> reactive select") == 0 && text.view().find("+     if Sees") != StringView::kNotFound && text.view().find(">     do Work") != StringView::kNotFound);
    actor.sees = false; // that sequence does not look again: it finishes
    NT_EXPECT(run.update(actor, memory, 1.0f) == Status::Running && run.update(actor, memory, 1.0f) == Status::Success && actor.wrote(""));
    NT_EXPECT(run.update(actor, memory, 1.0f) == Status::Running && actor.wrote("patrol"));
    run.stop(actor);
    NT_EXPECT(actor.wrote("stopped"));
    run.stop(actor);
    NT_EXPECT(actor.wrote(""));
}

NT_TEST(BehaviorTree, AllKindsOfNodes) {
    const BehaviorLibrary library = makeLibrary();
    Actor actor;
    Blackboard memory;
    // Updates once per second until it ends. Returns the seconds, negative if it failed.
    const auto play = [&](const char* text, u32 most = 50) {
        BehaviorTree tree;
        String error;
        if (!loadBehaviorTree(text, library, tree, &error)) {
            NT_LOG_ERROR("AITests", "%s", error.cStr());
            return 1000;
        }
        BehaviorRun run(tree, 5);
        for (u32 i = 0; i < most; ++i) {
            const Status status = run.update(actor, memory, 1.0f);
            if (status != Status::Running) return status == Status::Success ? static_cast<i32>(i) : -static_cast<i32>(i) - 1;
        }
        run.stop(actor);
        return 999;
    };
    NT_EXPECT(play(R"({"wait": 3})") == 3 && play(R"({"not": {"wait": 3}})") == -4 && play(R"({"always": {"do": "Work", "name": "a", "fails": true}})") == 0 && actor.wrote("a"));
    NT_EXPECT(play(R"({"parallel": [{"wait": 1}, {"wait": 4}]})") == 4 && play(R"({"parallel": [{"wait": 1}, {"do": "Work", "name": "b", "time": 9}], "any": true})") == 1 && actor.wrote("b stopped"));
    NT_EXPECT(play(R"({"parallel": [{"do": "Work", "name": "c", "time": 9}, {"not": {"wait": 2}}]})") == -3 && actor.wrote("c stopped"));
    NT_EXPECT(play(R"({"repeat": {"do": "Work", "name": "d"}, "times": 3})") == 2 && actor.wrote("d d d"));
    NT_EXPECT(play(R"({"repeat": {"do": "Work", "name": "e", "time": 3}})", 10) == 999 && actor.wrote("e e e stopped"));
    NT_EXPECT(play(R"({"within": 2, "try": {"do": "Work", "name": "f", "time": 5}})") == -3 && actor.wrote("f stopped"));
    NT_EXPECT(play(R"({"within": 5, "try": {"wait": 2}})") == 2);
    NT_EXPECT(play(R"({"repeat": {"always": {"cooldown": 3, "try": {"do": "Work", "name": "g"}}}, "times": 7})") == 6 && actor.wrote("g g g"));
    NT_EXPECT(play(R"({"sequence": [{"set": "door", "to": "open"}, {"if": "$door"}, {"if": "!Alarmed"}, {"set": "door"}, {"if": "!$door"}]})") == 0 && !memory.has(Name("door")));
    memory.set(Name("who"), Name("guest"));
    NT_EXPECT(play(R"({"do": "Work", "name": "$who"})") == 0 && actor.wrote("guest"));
    // The condition is looked at all the time.
    actor.alarmed = false;
    NT_EXPECT(play(R"({"while": "!Alarmed", "try": {"wait": 2}})") == 2 && play(R"({"while": "Alarmed", "try": {"wait": 2}})") == -1);

    // Every one is tried, in some order.
    NT_EXPECT(play(R"({"random": [{"do": "Work", "name": "x", "fails": true}, {"do": "Work", "name": "x", "fails": true}, {"do": "Work", "name": "x", "fails": true}]})") == -1 && actor.wrote("x x x"));
    BehaviorTree tree;
    NT_REQUIRE(loadBehaviorTree(R"({"random": [{"set": "side", "to": 1}, {"set": "side", "to": 0}], "weights": [3, 1]})", library, tree));
    BehaviorRun run(tree);
    f32 sum = 0.0f;
    for (u32 i = 0; i < 1000; ++i) run.update(actor, memory, 1.0f), sum += memory.get(Name("side")).asNumber();
    NT_EXPECT(sum > 700.0f && sum < 800.0f);
}

NT_TEST(BehaviorTree, DamagedFiles) {
    const BehaviorLibrary library = makeLibrary();
    BehaviorTree tree;
    String error;
    const char* const wrong[] = {R"([])", R"({})", R"({"sequence": []})", R"({"do": "Fly"})", R"({"do": "Sees"})", R"({"if": "Work"})", R"({"wait": "long"})", R"({"repeat": 3})", R"({"within": 5})",
                                 R"({"random": [{"wait": 1}], "weights": [0]})", R"({"random": [{"wait": 1}], "weights": [1, 2]})", R"({"do": "Work", "name": {}})", R"({"set": "", "to": 1})", R"({"select": 5})"};
    for (const char* text : wrong) {
        error.clear();
        NT_EXPECT(!loadBehaviorTree(text, library, tree, &error) && !error.empty() && tree.empty());
    }
    String deep;
    for (u32 i = 0; i < 100; ++i) deep += R"({"not": )";
    deep += R"({"wait": 1})";
    for (u32 i = 0; i < 100; ++i) deep += "}";
    NT_EXPECT(!loadBehaviorTree(deep.view(), library, tree, &error));
    const StringView good = R"({"select": [{"while": "Sees", "try": {"cooldown": 1, "try": {"do": "Work", "name": "a", "time": 2}}}, {"random": [{"wait": 1}, {"set": "x", "to": [1, 2, 3]}], "weights": [1, 2]}]})";
    Actor actor;
    Blackboard memory;
    test::fuzz({reinterpret_cast<const u8*>(good.data()), good.size()}, [&](Span<const u8> damaged) {
        BehaviorTree t;
        if (!loadBehaviorTree(damaged, library, t)) return;
        BehaviorRun run(t);
        for (u32 i = 0; i < 5; ++i) run.update(actor, memory, 1.0f);
        actor.diary.clear();
    });
}

NT_TEST(Perception, Sight) {
    Perception perception;
    const ObserverId guard = perception.addObserver({.reactionTime = 1.0f, .forgetTime = 2.0f, .detects = 1});
    const TargetId player = perception.addTarget({.group = 1}), friendly = perception.addTarget({.group = 2});
    perception.moveObserver(guard, {0, 1.7f, 0}, {0, 0, 1});
    perception.moveTarget(friendly, {0, 1, 3});
    bool wall = false;
    const auto isBlocked = [&](Vec3, Vec3) { return wall; };
    const auto wait = [&](f32 seconds) {
        u32 events = 0;
        for (f32 t = 0.0f; t < seconds - 0.05f; t += 0.1f) perception.update(0.1f, isBlocked), events += static_cast<u32>(perception.events().size());
        return events;
    };
    perception.moveTarget(player, {0, 1, 25}); // too far away
    NT_EXPECT(wait(2) == 0 && perception.percepts(guard).empty());
    perception.moveTarget(player, {0, 1, -5}); // behind
    NT_EXPECT(wait(2) == 0 && perception.percepts(guard).empty());
    perception.moveTarget(player, {3, 1, 15});
    NT_EXPECT(wait(0.3f) == 0 && perception.percepts(guard).size() == 1 && !perception.best(guard) && perception.percepts(guard)[0].visible);
    NT_EXPECT(wait(0.7f) == 1 && perception.best(guard) && perception.best(guard)->target == player); // sooner than at the end of its sight
    wall = true;
    perception.moveTarget(player, {8, 1, 15});
    NT_EXPECT(wait(0.1f) == 1 && !perception.best(guard)->visible && perception.best(guard)->position == Vec3(3, 1, 15)); // where it was seen
    NT_EXPECT(wait(1.5f) == 0 && perception.best(guard) && wait(1.0f) == 1 && !perception.best(guard));
    // Next to it, it is noticed from behind. In the dark it takes longer.
    wall = false;
    perception.moveTarget(player, {0, 1, -1.5f});
    wait(0.5f);
    NT_EXPECT(perception.best(guard));
    perception.target(player)->visibility = 0.4f;
    perception.moveTarget(player, {0, 1.7f, 10});
    wait(3);
    NT_EXPECT(!perception.best(guard)); // seen only up to 8 meters
    perception.removeTarget(player);
    NT_EXPECT(perception.percepts(guard).empty() && wait(0.2f) == 0);
}

NT_TEST(Perception, Hearing) {
    Perception perception;
    const ObserverId guard = perception.addObserver({}), deaf = perception.addObserver({.hearing = 0.0f});
    const TargetId player = perception.addTarget({});
    perception.moveObserver(guard, {}, {0, 0, 1});
    perception.moveObserver(deaf, {}, {0, 0, 1});
    perception.moveTarget(player, {0, 0, -8});
    bool wall = false;
    const auto isBlocked = [&](Vec3, Vec3) { return wall; };
    perception.makeNoise({0, 0, -8}, 10.0f, player);
    perception.update(0.1f, isBlocked);
    NT_REQUIRE(perception.percepts(guard).size() == 1 && perception.percepts(deaf).empty());
    const Percept heard = perception.percepts(guard)[0];
    NT_EXPECT(heard.sense == Sense::Hearing && heard.target == player && heard.position == Vec3(0, 0, -8) && !heard.noticed && !heard.visible);
    NT_EXPECT(perception.events().size() == 1 && perception.events()[0].kind == PerceptionEvent::Kind::Heard);
    perception.makeNoise({0, 0, -1}, 10.0f, player); // loud and near
    perception.update(0.1f, isBlocked);
    NT_EXPECT(perception.best(guard) && perception.best(guard)->position == Vec3(0, 0, -1));
    // Through a wall, half as far.
    wall = true;
    perception.makeNoise({0, 0, 8}, 10.0f);
    perception.update(0.1f, isBlocked);
    NT_EXPECT(perception.percepts(guard).size() == 1);
    perception.makeNoise({0, 0, 4}, 10.0f);
    perception.update(0.1f, isBlocked);
    NT_EXPECT(perception.percepts(guard).size() == 2 && !perception.percepts(guard)[1].target.valid());
    perception.tell(deaf, player, {5, 0, 5});
    perception.update(0.1f, isBlocked);
    NT_EXPECT(perception.best(deaf) && perception.best(deaf)->position == Vec3(5, 0, 5));
}

NT_TEST(Perception, ObserversTakeTurns) {
    Perception perception;
    Array<ObserverId> observers;
    for (u32 i = 0; i < 40; ++i) {
        observers.push(perception.addObserver({.reactionTime = 0.0f}));
        perception.moveObserver(observers.back(), {static_cast<f32>(i), 0, 0}, {0, 0, 1});
    }
    const TargetId target = perception.addTarget({});
    perception.moveTarget(target, {20, 0, 5});
    u32 rays = 0, most = 0;
    const auto isBlocked = [&](Vec3, Vec3) {
        ++rays;
        return false;
    };
    for (u32 i = 0; i < 12; ++i) {
        rays = 0;
        perception.update(0.02f, isBlocked, 4);
        most = max(most, rays);
    }
    u32 aware = 0;
    for (const ObserverId id : observers) aware += perception.best(id) != nullptr;
    NT_EXPECT(most == 4 && aware >= 15); // of those near enough to see it, each had a turn
}

NT_TEST(Utility, ChoosesWhatMattersMost) {
    NT_EXPECT(Curve::power(2)(0.5f) == 0.25f && Curve::falling()(0.2f) == 0.8f && Curve::step(0.5f)(0.9f) > 0.99f && Curve::step(0.5f)(0.1f) < 0.01f && Curve::bell(0.3f, 0.1f)(0.3f) == 1.0f && Curve::power()(7.0f) == 1.0f);
    UtilityChooser chooser;
    const u32 eat = chooser.add("eat"), rest = chooser.add("rest", 1.0f, 5.0f), flee = chooser.add("flee", 2.0f);
    chooser.consider(eat, "hunger", 0, 100);
    chooser.consider(rest, "energy", 0, 100, Curve::falling());
    chooser.consider(rest, "safe", 0, 1);
    chooser.consider(flee, "distance", 0, 15, Curve::falling());
    Blackboard memory;
    UtilityState state;
    memory.set(Name("energy"), 100.0f);
    memory.set(Name("distance"), 50.0f);
    NT_EXPECT(chooser.choose(memory, state, 1.0f) == chooser.kNone);
    memory.set(Name("safe"), true);
    memory.set(Name("hunger"), 50.0f);
    memory.set(Name("energy"), 30.0f);
    NT_EXPECT(chooser.choose(memory, state, 1.0f) == rest && chooser.name(rest) == Name("rest"));
    memory.set(Name("hunger"), 87.0f); // a little more is not enough to change its mind
    NT_EXPECT(chooser.score(eat, memory) > chooser.score(rest, memory) && chooser.choose(memory, state, 1.0f) == rest);
    memory.set(Name("distance"), 3.0f);
    NT_EXPECT(chooser.choose(memory, state, 1.0f) == flee && state.time == 0.0f);
    memory.set(Name("distance"), 30.0f);
    memory.set(Name("hunger"), 10.0f);
    NT_EXPECT(chooser.choose(memory, state, 1.0f) == eat); // it rested only just now
    NT_EXPECT(chooser.choose(memory, state, 5.0f) == rest);

    // With variety, options that are about as good all have their turn.
    Pcg32 random(2);
    u32 counts[3]{};
    memory.set(Name("hunger"), 75.0f);
    memory.set(Name("energy"), 30.0f);
    for (u32 i = 0; i < 200; ++i) {
        UtilityState fresh;
        ++counts[chooser.choose(memory, fresh, 0.0f, random, 0.3f)];
    }
    NT_EXPECT(counts[eat] > 60 && counts[rest] > 60 && counts[flee] == 0);
}

NT_TEST(Planner, FindsTheCheapestPlan) {
    Planner planner;
    const u32 getAxe = planner.add("getAxe", 2).needs("axeInShed").makes("hasAxe").makes("axeInShed", false);
    const u32 chop = planner.add("chopTree", 4).needs("hasAxe").makes("hasWood");
    const u32 gather = planner.add("gatherSticks", 8).makes("hasWood");
    const u32 light = planner.add("lightFire", 1).needs("hasWood").makes("warm").makes("hasWood", false);
    FactSet now, goal;
    planner.set(now, "axeInShed");
    planner.set(goal, "warm");
    Array<u32> plan;
    NT_REQUIRE(planner.plan(now, goal, plan) && plan.size() == 3);
    NT_EXPECT(plan[0] == getAxe && plan[1] == chop && plan[2] == light);
    planner.action(getAxe).cost = 5; // the shed is far away
    NT_EXPECT(planner.plan(now, goal, plan) && plan.size() == 2 && plan[0] == gather && plan[1] == light);
    planner.action(gather).enabled = false;
    planner.set(now, "axeInShed", false);
    NT_EXPECT(!planner.plan(now, goal, plan) && plan.empty() && !planner.get(now, "axeInShed"));
    // Both warm and with wood left: twice for wood, and in the right order.
    planner.set(now, "hasAxe");
    planner.set(goal, "hasWood");
    NT_EXPECT(planner.plan(now, goal, plan) && plan.size() == 3 && plan[0] == chop && plan[1] == light && plan[2] == chop);
    NT_EXPECT(planner.plan(goal, goal, plan) && plan.empty());
}
