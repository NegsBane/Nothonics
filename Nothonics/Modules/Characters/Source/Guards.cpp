#include <Nothonics/Characters/Guards.h>

#include <Nothonics/Core/Log.h>
#include <Nothonics/Core/Random.h>
#include <Nothonics/Math/Scalar.h>

namespace nt::characters {

using namespace runtime;
using ai::Call;
using ai::Status;

namespace {
// What a guard does, best first. Read again in every frame, so that seeing somebody ends a patrol at once.
constexpr StringView kTree = R"({
  "select": [
    {"sequence": [{"if": "Sees"}, {"do": "Chase"}]},
    {"sequence": [{"if": "$last"}, {"do": "Look"}, {"do": "Search"}]},
    {"sequence": [{"do": "Patrol"}, {"wait": 1.5, "spread": 1}]}
  ],
  "reactive": true
})";
} // namespace

void Guards::Guard::go(Vec3 to, f32 speed) {
    NavAgent& agent = *all->m_engine->world().getMut<NavAgent>(person.entity);
    agent.agent.speed = speed;
    if (!agent.goal || length(*agent.goal - to) > 0.3f) agent.goal = to;
}
bool Guards::Guard::arrived() const {
    const NavAgent& agent = *all->m_engine->world().get<NavAgent>(person.entity);
    return agent.goal && length(Vec3{person.feet().x, 0, person.feet().z} - Vec3{agent.goal->x, 0, agent.goal->z}) < 0.7f;
}

bool Guards::start(Engine& engine) {
    clear();
    m_engine = &engine;
    m_senses.emplace();
    m_target = m_senses->addTarget({.group = 1});
    m_library = {};
    m_library.condition<Guard>("Sees", [](Guard& g, const Call& call) {
        const ai::Percept* const percept = g.all->m_senses->best(g.observer);
        if (percept) call.memory.set(Name("last"), percept->position);
        return percept && percept->visible;
    });
    m_library.action<Guard>("Chase", [](Guard& g, const Call& call) {
        g.says = "Stop right there!";
        const Vec3 last = call.memory.get(Name("last")).asVector();
        g.go(last, g.all->settings.chase);
        // Friends who are near come too.
        for (const UniquePtr<Guard>& other : g.all->m_guards) {
            if (other.get() != &g && length(other->person.feet() - g.person.feet()) < g.all->settings.call) g.all->m_senses->tell(other->observer, g.all->m_target, last);
        }
        return Status::Running;
    });
    m_library.action<Guard>("Look", [](Guard& g, const Call& call) {
        g.says = "What was that?";
        g.go(call.memory.get(Name("last")).asVector(), g.all->settings.look);
        return g.arrived() || call.time > 12.0f ? Status::Success : Status::Running;
    });
    m_library.action<Guard>("Search", [](Guard& g, const Call& call) {
        g.says = "Where did they go?";
        if (call.first || g.arrived()) g.go(call.memory.get(Name("last")).asVector() + Vec3{call.random.nextFloat() - 0.5f, 0, call.random.nextFloat() - 0.5f} * 9.0f, 2.0f);
        if (call.time < g.all->settings.search) return Status::Running;
        call.memory.remove(Name("last"));
        return Status::Success;
    });
    m_library.action<Guard>("Patrol", [](Guard& g, const Call& call) {
        g.says = "";
        if (g.way.empty()) return Status::Success;
        if (call.first) g.next = (g.next + 1) % g.way.size();
        g.go(g.way[g.next], g.all->settings.walk);
        return g.arrived() || call.time > 25.0f ? Status::Success : Status::Running;
    });
    String error;
    if (ai::loadBehaviorTree(kTree, m_library, m_tree, &error)) return true;
    NT_LOG_ERROR("Characters", "Guards: %s", error.cStr());
    return false;
}

Guards::Guard& Guards::add(const PersonKit& kit, Span<const Vec3> way) {
    m_guards.push(makeUnique<Guard>());
    Guard& guard = *m_guards.back();
    guard.all = this;
    for (const Vec3 at : way) guard.way.push(at);
    guard.person.create(*m_engine, kit, way.empty() ? Vec3{} : way[0], 0.0f);
    guard.person.led = true;
    NavAgent agent;
    agent.agent.radius = 0.36f, agent.agent.priority = 0.7f;
    agent.lift = kHumanHeight * 0.5f;
    m_engine->world().add(guard.person.entity, move(agent));
    guard.run = makeUnique<ai::BehaviorRun>(m_tree, m_guards.size());
    guard.observer = m_senses->addObserver({.sight = settings.sight, .viewAngle = settings.viewAngle, .nearby = settings.nearby, .reactionTime = settings.reaction, .forgetTime = settings.forget});
    return guard;
}

void Guards::clear() {
    for (UniquePtr<Guard>& guard : m_guards) guard->person.destroy();
    m_guards.clear();
    m_senses.reset();
    m_engine = nullptr;
}

void Guards::forget() {
    m_senses->removeTarget(m_target);
    m_target = m_senses->addTarget({.group = 1});
    for (UniquePtr<Guard>& guard : m_guards) guard->memory.remove(Name("last"));
}

void Guards::reset() {
    forget();
    for (u32 i = 0; i < m_guards.size(); ++i) {
        Guard& guard = *m_guards[i];
        if (!guard.way.empty()) guard.person.teleport(guard.way[0], 0.0f);
        m_engine->world().getMut<NavAgent>(guard.person.entity)->goal.reset();
        guard.next = 0;
        guard.memory.clear();
        guard.run = makeUnique<ai::BehaviorRun>(m_tree, i + 1);
    }
}

void Guards::sought(Vec3 feet, physics::BodyId ignore) {
    m_sought = feet;
    m_ignore = ignore;
    m_senses->moveTarget(m_target, feet + Vec3{0, 1.3f, 0});
}

void Guards::hear(Vec3 at, f32 loudness) { m_senses->makeNoise(at, loudness, m_target); }

bool Guards::step(f32 dt) {
    for (UniquePtr<Guard>& guard : m_guards) m_senses->moveObserver(guard->observer, guard->person.feet() + Vec3{0, 1.65f, 0}, guard->person.facing());
    m_senses->update(dt, [&](Vec3 from, Vec3 to) {
        if (blind) return true;
        physics::RayHit hit;
        physics::QueryFilter filter;
        filter.dynamics = false;
        filter.ignore = m_ignore;
        // Guards see over each other, and a crowd hides nobody.
        return m_engine->physics().raycast(from, normalize(to - from), length(to - from), hit, filter) && !m_engine->world().has<Character>(m_engine->entityOf(hit.body));
    });
    for (UniquePtr<Guard>& guard : m_guards) {
        guard->run->update(*guard, guard->memory, dt);
        const ai::Percept* const percept = m_senses->best(guard->observer);
        guard->suspects = percept != nullptr;
        guard->sees = percept && percept->visible;
        if (!blind && length(guard->person.feet() - m_sought) < settings.reach) return true;
    }
    return false;
}

void Guards::drawSight(render::DebugDraw& draw) const {
    const f32 half = settings.viewAngle * kDegreesToRadians * 0.5f;
    for (const UniquePtr<Guard>& guard : m_guards) {
        const Vec3 eyes = guard->person.shownFeet() + Vec3{0, 0.05f, 0};
        const LinearColor color = guard->sees ? LinearColor{1, 0.15f, 0.1f, 1} : guard->suspects ? LinearColor{1, 0.7f, 0.1f, 1} : LinearColor{0.2f, 0.8f, 0.4f, 1};
        Vec3 before = eyes;
        for (u32 i = 0; i <= 20; ++i) {
            const Vec3 way = Quat::fromAxisAngle({0, 1, 0}, (static_cast<f32>(i) / 10.0f - 1.0f) * half).rotate(guard->person.facing());
            physics::RayHit hit;
            physics::QueryFilter filter;
            filter.dynamics = filter.kinematics = false;
            const f32 far = m_engine->physics().raycast(eyes + Vec3{0, 1.5f, 0}, way, settings.sight, hit, filter) ? hit.distance : settings.sight;
            const Vec3 end = eyes + way * far;
            draw.line(before, end, color);
            before = end;
        }
        draw.line(before, eyes, color);
    }
}

} // namespace nt::characters
