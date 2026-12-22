// Built twice, as if somebody had changed it: NEW is what they made of it.
#include <Nothonics/Core/CVar.h>
#include <Nothonics/Runtime/GameModule.h>

using namespace nt;
using namespace nt::runtime;

namespace {

CVar<i32> gSpeed("reload.speed", 1, "of the counter", CVarFlags::Archive);

struct Counter { // another layout
#if NEW
    String label = "new";
    i64 value = 0;
#else
    i32 value = 0;
#endif
    Entity friendly;
};
struct Spin { // the same size, but the members have changed places
#if NEW
    f32 angle = 0.0f, speed = 2.0f;
#else
    f32 speed = 1.0f, angle = 0.0f;
#endif
};
struct Mark { // unknown to scenes
    u32 number = 0;
};
#if !NEW
struct Gone {
    u32 value = 1;
};
#endif

void describeCounter(Fields& f, Counter& c) {
    i32 value = static_cast<i32>(c.value);
    f("value", value);
    c.value = value;
    f("friend", c.friendly);
}
void describeSpin(Fields& f, Spin& s) {
    f("speed", s.speed);
    f("angle", s.angle);
}

struct Reloaded final : Game {
    void onTypes(ComponentTypes& types) override {
        types.add<Counter>("Counter", &describeCounter);
        types.add<Spin>("Spin", &describeSpin);
#if !NEW
        types.add<Gone>("Gone", [](Fields& f, Gone& g) { f("value", g.value); });
#endif
    }
    bool onStart(Engine& engine) override {
        gSpeed.set(3);
        const Entity a = engine.world().create(LocalTransform{}, Counter{}, Mark{7});
        const Entity b = engine.world().create(LocalTransform{}, Spin{}, EntityName{Name("Spinner")});
        engine.world().getMut<Counter>(a)->friendly = b;
#if !NEW
        engine.world().add(b, Gone{});
#endif
        m_counter = a;
        ++m_starts;
        addSystems(engine);
        return true;
    }
    void addSystems(Engine& engine) {
        engine.fixedSystems.add(ecs::SystemDesc("count", [](ecs::SystemContext& c) {
            c.query.each<Counter>([](Counter& counter) { counter.value += NEW ? gSpeed.get() * 100 : gSpeed.get(); });
        }).query(ecs::QueryDesc().write<Counter>()));
    }
    // What the test looks at
    void onEvent(Engine& engine, const platform::Event&) override {
        const Counter* counter = engine.world().get<Counter>(m_counter);
        const Mark* mark = engine.world().get<Mark>(m_counter);
        const Spin* spin = counter ? engine.world().get<Spin>(counter->friendly) : nullptr;
        if (!counter || !mark || !spin) return requestQuit(-1);
        m_report = String::format("%s starts %d value %d mark %u spin %g %g", NEW ? "new" : "old", m_starts, static_cast<i32>(counter->value), mark->number, static_cast<f64>(spin->speed), static_cast<f64>(spin->angle));
        engine.world().add(m_counter, EntityName{Name(m_report.view())});
    }
    bool canReload() const override { return true; }
    void onReload(Engine& engine) override { addSystems(engine); }
    void describe(Fields& f) override {
        f("starts", m_starts);
        f("counter", m_counter);
    }

    i32 m_starts = 0;
    Entity m_counter;
    String m_report;
};

} // namespace

NT_GAME(Reloaded)
