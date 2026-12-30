#include <Nothonics/Runtime/Engine.h>

#include <Nothonics/Math/Scalar.h>
#include <Nothonics/UI/Label.h>

namespace nt::runtime {

void Overlay::note(Vec3 at, StringView text, const NoteStyle& style) {
    Note& n = m_notes.emplace();
    n.at = at, n.text = String(text), n.style = style;
}

void Overlay::shiftOrigin(Vec3 offset) {
    for (Note& n : m_notes) n.at -= offset;
}

void Overlay::update(ecs::World& world, f32 dt) {
    m_notes.removeIf([dt](Note& n) { return (n.age += dt) > n.style.seconds; });
    ecs::Query all = world.query(ecs::QueryDesc().read<Health>().write<HealthBar>());
    all.each<const Health, HealthBar>([dt](Entity, const Health& health, HealthBar& bar) {
        const f32 now = health.part();
        if (bar.shown < 0.0f) bar.shown = bar.before = now;
        if (now != bar.before) bar.since = 0.0f, bar.before = now;
        else bar.since += dt;
        // What is lost stays for a moment, then follows. What is won is there at once
        if (now > bar.shown) bar.shown = now;
        else if (bar.since > 0.25f) bar.shown += (now - bar.shown) * (1.0f - exp(-7.0f * dt));
        if (bar.shown - now < 0.002f) bar.shown = now;
    });
}

bool Overlay::edgeOf(const Engine& engine, Vec3 at, Vec2 screen, const ui::Rect& free, Vec2& pixel, Vec2& toward) {
    const Vec2 middle = screen * 0.5f;
    if (engine.pixelOf(at, pixel)) {
        const Vec2 off = pixel - middle;
        toward = length(off) > 1e-3f ? off / length(off) : Vec2{0, -1};
        if (abs(off.x) <= 0.96f * middle.x && abs(off.y) <= 0.96f * middle.y) return true;
    }
    // To the right and up as the camera has them: that is right for what is behind it, too
    const Vec2 low = free.min * screen, high = free.max * screen, from{clamp(middle.x, low.x, high.x), 0.5f * (low.y + high.y)};
    Ray eye;
    if (!engine.rayThrough(middle, eye)) return pixel = from, toward = {0, -1}, false;
    const Vec3 to = at - eye.origin, right = engine.screenRight(), up = cross(right, eye.direction);
    Vec2 way{dot(to, right), -dot(to, up)};
    if (dot(to, eye.direction) < 0.0f && abs(way.x) < 1e-3f * length(to)) way.x = 1e-3f * length(to); // right behind: one way or the other
    const f32 size = length(way);
    toward = size > 1e-5f ? way / size : Vec2{0, 1};
    const f32 aside = toward.x > 0.0f ? high.x : low.x;
    const f32 across = (aside - from.x) / (abs(toward.x) > 1e-4f ? toward.x : 1e-4f), down = ((toward.y > 0.0f ? high.y : low.y) - from.y) / (abs(toward.y) > 1e-4f ? toward.y : 1e-4f);
    pixel = from + toward * min(abs(across), abs(down));
    if (toward.y > 0.0f && abs(down) < abs(across)) pixel.x = aside;
    return false;
}

void Overlay::drawEdgeMark(const Engine& engine, ui::DrawList& list, const ui::FontFamily& family, Vec3 at, StringView text, Vec2 screen, const EdgeMarkStyle& style) {
    Vec2 pixel, toward;
    const bool within = edgeOf(engine, at, screen, style.free, pixel, toward);
    if (within && !style.always) return;
    const f32 unit = screen.y / 1080.0f, size = max(style.size * unit, 13.0f); // (to be read in a small window, too)
    const ui::Color color = style.color.faded(style.alpha), dark = ui::Color::hex(0x14100A, 190).faded(style.alpha);
    if (within) { // over it: the arrow points down at it
        toward = {0, 1}, pixel.y -= 30.0f * unit;
        pixel = clamp(pixel, style.free.min * screen, style.free.max * screen);
    }
    // An open arrow, with a dark edge for bright skies and snow
    const Vec2 side{-toward.y, toward.x}, tip = pixel + toward * (9.0f * unit), a = pixel - toward * (3.0f * unit) + side * (11.0f * unit), b = pixel - toward * (3.0f * unit) - side * (11.0f * unit);
    const Vec2 corners[] = {a, tip, b};
    list.lines(corners, dark, 7.0f * unit), list.lines(corners, color, 3.2f * unit);
    if (text.empty()) return;
    // The words are on the side of the middle of the picture
    const Vec2 from = pixel - toward * (24.0f * unit);
    const bool aside = pixel.x < 0.35f * screen.x || pixel.x > 0.65f * screen.x, flat = aside || abs(toward.x) > 0.5f, toRight = aside ? pixel.x > 0.5f * screen.x : toward.x > 0.0f;
    ui::drawLabel(list, family, flat ? from : from - Vec2{0, toward.y * 6.0f * unit}, size, text, color, !flat ? ui::TextAlign::Center : toRight ? ui::TextAlign::Right : ui::TextAlign::Left);
}

void Overlay::draw(Engine& engine, ui::DrawList& list, const ui::FontFamily& family, Vec2 screen) {
    const f32 unit = screen.y / 1080.0f;
    Ray eye;
    if (bars && engine.rayThrough(screen * 0.5f, eye)) {
        ecs::Query all = engine.world().query(ecs::QueryDesc().read<Health>().read<HealthBar>().read<WorldTransform>());
        struct Seen {
            const Health* health;
            const HealthBar* bar;
            Vec2 at;
            f32 scale, alpha, away;
        };
        Array<Seen> seen;
        all.each<const Health, const HealthBar, const WorldTransform>([&](Entity entity, const Health& health, const HealthBar& bar, const WorldTransform& where) {
            if (!bar.visible || (bar.whenHurt && bar.shown >= 0.999f)) return;
            const f32 fresh = bar.seconds > 0.0f ? saturate((bar.seconds - bar.since) * 2.0f) : 1.0f;
            const Vec3 at = where.matrix.translation() + bar.offset;
            const f32 away = distance(at, eye.origin), near = saturate((bar.farthest - away) / max(bar.farthest * 0.15f, 0.01f));
            Vec2 pixel, side;
            if (fresh * near <= 0.0f || !engine.pixelOf(at, pixel)) return;
            if (!bar.behindWalls && away > 0.1f) {
                physics::QueryFilter filter;
                filter.dynamics = false;
                filter.ignore = engine.bodyOf(entity);
                physics::RayHit hit;
                if (engine.physics().raycast(eye.origin, (at - eye.origin) / away, away, hit, filter) && engine.characterOf(engine.entityOf(hit.body)) == nullptr) return;
            }
            // As wide as at its distance, within limits
            f32 wide = 90.0f * unit;
            if (engine.pixelOf(at + engine.screenRight() * bar.width, side)) wide = length(side - pixel);
            seen.push({&health, &bar, pixel, clamp(wide, 46.0f * unit, 260.0f * unit), fresh * near, away});
        });
        // The nearest one on top
        for (u32 i = 1; i < seen.size(); ++i) {
            for (u32 k = i; k > 0 && seen[k].away > seen[k - 1].away; --k) swap(seen[k], seen[k - 1]);
        }
        for (const Seen& s : seen) {
            const HealthBar& bar = *s.bar;
            const f32 wide = s.scale, high = clamp(wide * 0.09f, 4.0f * unit, 16.0f * unit), edge = max(1.5f * unit, 1.0f), left = s.at.x - wide * 0.5f, top = s.at.y - high * 0.5f;
            const f32 thin = bar.second >= 0.0f ? high * 0.4f + edge : 0.0f, now = s.health->part();
            const auto part = [&](f32 from, f32 to, f32 y, f32 height, ui::Color color) {
                if ((to - from) * wide > 0.5f) list.fill({{left + wide * from, y}, {left + wide * to, y + height}}, color.faded(s.alpha), height * 0.25f);
            };
            list.fill({{left - edge, top - edge}, {left + wide + edge, top + high + thin + edge}}, bar.back.faded(s.alpha), high * 0.35f);
            part(0.0f, max(bar.shown, now), top, high, bar.lost);
            part(0.0f, now, top, high, ui::mix(bar.low, bar.full, smoothstep(0.15f, 0.65f, now)));
            if (thin > 0.0f) part(0.0f, saturate(bar.second), top + high + edge, high * 0.4f, bar.secondColor);
            if (!bar.name.empty()) ui::drawLabel(list, family, {s.at.x, top - 14.0f * unit}, clamp(wide * 0.2f, 14.0f * unit, 26.0f * unit), bar.name.view(), ui::Color{}.faded(s.alpha));
        }
    }
    for (const Note& n : m_notes) {
        Vec2 pixel;
        if (engine.pixelOf(n.at + Vec3{0, n.age * n.style.rise, 0}, pixel)) ui::drawLabel(list, family, pixel, n.style.size * unit, n.text.view(), n.style.color.faded(saturate((n.style.seconds - n.age) / (0.45f * n.style.seconds))));
    }
}

} // namespace nt::runtime
