#include "HairWeaver.h"

namespace nt::packs::models::hair {

namespace {
constexpr f32 kDegrees = kDegreesToRadians;
constexpr Vec3 kDown{0, -1, 0};
constexpr Vec3 kTiny{1e-6f}; // so that nothing has no direction

Vec3 toward(Vec3 from, Vec3 to, f32 t) { // along the shortest arc; both of length 1
    const f32 cosine = clamp(dot(from, to), -1.0f, 1.0f), angle = acos(cosine);
    if (angle < 1e-3f) return to;
    const f32 s = sin(angle);
    return from * (sin((1.0f - t) * angle) / s) + to * (sin(t * angle) / s);
}
Vec3 across(Vec3 v, Vec3 normal) { return v - normal * dot(v, normal); }
f32 smooth(f32 low, f32 high, f32 x) { return smoothstep(low, high, x); }

void pair(const JsonValue& json, f32 (&out)[2]) {
    if (json.isNumber()) out[0] = out[1] = static_cast<f32>(json.asNumber());
    else if (json.size() == 2) out[0] = static_cast<f32>(json[0u].asNumber()), out[1] = static_cast<f32>(json[1u].asNumber());
}
void pair(const JsonValue& json, Vec2& out) {
    if (json.size() == 2) out = {static_cast<f32>(json[0u].asNumber()), static_cast<f32>(json[1u].asNumber())};
}
} // namespace

bool Piece::read(const JsonValue& json) {
    struct Kind {
        const char* name;
        What what;
    };
    constexpr Kind kKinds[] = {{"locks", What::Locks}, {"part", What::Part}, {"tail", What::Tail}, {"braid", What::Braid}, {"bun", What::Bun}, {"ring", What::Ring}, {"rows", What::Rows}, {"shell", What::Shell}, {"beard", What::Beard}, {"mustache", What::Mustache}, {"patch", What::Patch}};
    bool known = false;
    for (const Kind& kind : kKinds) {
        if (json["what"].asString() == kind.name) what = kind.what, known = true;
    }
    const auto number = [&](const char* key, f32& value) { value = static_cast<f32>(json[key].asNumber(value)); };
    const auto toggle = [&](const char* key, bool& value) { value = json[key].asBool(value); };
    number("from", from), number("to", to);
    if (const Span<const JsonValue> written = json["rows"].items(); !written.empty()) {
        rowCount = min(static_cast<u32>(written.size()), 6u);
        for (u32 i = 0; i < rowCount; ++i) rows[i] = static_cast<f32>(written[i].asNumber());
    }
    count = static_cast<u32>(json["count"].asInt(count)), deep = static_cast<u32>(json["deep"].asInt(deep)), only = static_cast<i32>(json["only"].asInt(only));
    pair(json["length"], length), pair(json["width"], width), pair(json["lift"], lift), pair(json["at"], at), pair(json["away"], away);
    gathered = json["gather"].size() == 2, pair(json["gather"], to_);
    number("root", root), number("tip", tip), number("puff", puff), number("part", part), number("back", back), number("down", down), number("up", up), number("out", out), number("side", side), number("swirl", swirl);
    number("fall", fall), number("mess", mess), number("uneven", uneven), number("wave", wave), number("waves", waves), number("curl", curl), number("turns", turns), number("bottom", bottom), number("reach", reach), slides = static_cast<i32>(json["slides"].asInt(slides)), number("off", off), number("radius", radius), number("taper", taper);
    number("guard", guard), number("spike", spike), toggle("loose", loose), toggle("twin", twin), toggle("tight", tight), toggle("over", over), number("narrow", narrow), number("fork", fork), number("rise", rise), toggle("chin", chin), toggle("shorn", shorn), toggle("rope", rope), toggle("sways", sways), toggle("rings", rings);
    return known;
}

void Style::read(const JsonValue& json) {
    if (!json.isObject()) return;
    if (const JsonValue* const x = json.find("parting")) parted = x->isNumber(), parting = static_cast<f32>(x->asNumber());
    scalp = static_cast<f32>(json["scalp"].asNumber(scalp)), cover = static_cast<f32>(json["cover"].asNumber(cover)), wisps = static_cast<f32>(json["wisps"].asNumber(wisps)), shorn = static_cast<f32>(json["shorn"].asNumber(shorn)), bare = static_cast<f32>(json["bare"].asNumber(bare));
    open = json["open"].asBool(open), covers = json["covers"].asBool(covers || open), clears = static_cast<f32>(json["clears"].asNumber(clears)), dark = static_cast<u32>(json["dark"].asInt(dark));
    for (const JsonValue& one : json["pieces"].items()) {
        Piece piece;
        if (piece.read(one)) pieces.push(piece);
    }
}

// --- Where hair grows -------------------------------------------------------------------------------------------------------

void Hairline::make(const Skull& skull, const custom::Traits* traits) {
    // Meters above the ground by degrees from the front: the forehead, the temple, before the ear, over it, behind it, the nape
    static constexpr Vec2 kUsual[] = {{0, 1.7660f}, {18, 1.7685f}, {34, 1.7665f}, {48, 1.7500f}, {58, 1.7270f}, {68, 1.6950f}, {78, 1.672f}, {84, 1.692f}, {96, 1.708f}, {108, 1.698f}, {120, 1.660f}, {135, 1.616f}, {155, 1.596f}, {180, 1.590f}};
    const f32 place = traits ? traits->number("hair.hairlinePlace") : 0.0f;
    const StringView shape = traits ? traits->choice("hair.hairline") : StringView("usual"), burns = traits ? traits->choice("hair.sideburns") : StringView("usual");
    for (u32 i = 0; i < 73; ++i) {
        const f32 around = static_cast<f32>(i) * 5.0f - 180.0f, a = abs(around);
        f32 y = kUsual[0].y;
        for (u32 k = 0; k + 1 < 14; ++k) {
            if (a >= kUsual[k].x) y = lerp(kUsual[k].y, kUsual[k + 1].y, saturate((a - kUsual[k].x) / (kUsual[k + 1].x - kUsual[k].x)));
        }
        const f32 front = 1.0f - smooth(52.0f, 72.0f, a);
        if (shape == "round") y += 0.016f * smooth(8.0f, 30.0f, a) * front - 0.004f * front;
        else if (shape == "straight") y = lerp(y, 1.756f, front * (1.0f - smooth(48.0f, 56.0f, a)));
        else if (shape == "widowsPeak") y += 0.012f * smooth(6.0f, 26.0f, a) * front - 0.020f * (1.0f - smooth(0.0f, 14.0f, a));
        else if (shape == "mShaped") y += 0.034f * smooth(12.0f, 30.0f, a) * (1.0f - smooth(46.0f, 64.0f, a));
        else if (shape == "uneven") y += (0.010f * sin(around * 0.23f) + 0.007f * sin(around * 0.61f + 1.0f) + 0.006f * (around > 0.0f ? 1.0f : -1.0f) * smooth(10.0f, 40.0f, a)) * front;
        y += place * (place > 0.0f ? lerp(0.030f, 0.052f, smooth(14.0f, 34.0f, a)) : 0.018f) * front;
        // Before the ear
        const f32 burn = (1.0f - smooth(6.0f, 13.0f, abs(a - 77.0f)));
        if (burns == "none") y += 0.034f * burn;
        else if (burns == "long") y -= 0.036f * burn;
        else if (burns == "short") y += 0.014f * burn;
        else if (burns == "pointed") y -= 0.034f * (1.0f - smooth(1.0f, 11.0f, abs(a - 74.0f)));
        // The direction in which the skin is that high
        f32 low = -1.3f, high = 1.5f;
        for (u32 k = 0; k < 18; ++k) {
            const f32 mid = 0.5f * (low + high);
            const Vec3 d = hair::toward(around * kDegrees, mid);
            const f32 r = skull.radius(d);
            (r < 0.02f || Skull::kMiddle.y + d.y * r < y ? low : high) = mid;
        }
        up[i] = 0.5f * (low + high);
    }
}
f32 Hairline::at(f32 around) const {
    const f32 i = clamp((around / kDegrees + 180.0f) / 5.0f, 0.0f, 71.999f), f = i - floor(i);
    const u32 k = static_cast<u32>(i);
    return lerp(up[k], up[k + 1], f);
}

Vec3 Weaver::hairDirection(f32 around, f32 up) const {
    const Vec3 crown = normalize(Vec3{0.0f, 1.0f, 0.4f});
    const f32 edge = m_line.at(around);
    return up >= 0.0f ? normalize(toward(hair::toward(around, edge), crown, min(up, 1.0f))) : hair::toward(around, edge + up);
}

// The parting runs from the middle of the forehead to the crown. `along` 0 to 1, a little to one side of it
Vec3 Weaver::frontal(const Style& style, f32 along, f32 side) const {
    f32 x = style.parting;
    if (m_wish.zigzag) x += 0.007f * (abs(modulo(along * 5.0f, 2.0f) - 1.0f) * 2.0f - 1.0f);
    const Vec3 crown = normalize(Vec3{x * 0.4f, 1.0f, 0.55f}), start = hairDirection(x / 0.115f, 0.02f);
    // Beyond the crown it goes on to the nape
    Vec3 d = along <= 1.0f ? normalize(toward(start, crown, along)) : normalize(toward(crown, hairDirection(kPi, 0.02f), along - 1.0f));
    d.x += side * 0.035f;
    return normalize(d);
}

// --- Rooms ------------------------------------------------------------------------------------------------------------------

bool Weaver::inRoom(Vec3 p) const {
    for (const Room& room : m_rooms) {
        if (room.out == 0.0f && !room.above && distanceSquared(p, room.at) < room.radius * room.radius) return true;
    }
    return false;
}
bool Weaver::inEar(Vec3 p) const {
    for (const Room& room : m_rooms) {
        if (room.cuts && square(p.y - room.at.y) + square(p.z - room.at.z) < room.radius * room.radius && p.x * room.at.x > 0.0f) return true;
    }
    return false;
}
void Weaver::keepOut(Vec3& p, Vec3 normal, bool covers) const {
    if (covers && m_wish.ears > 0.0f) { // over the ears
        const Vec3 ear{sign(p.x) * m_wish.ear.x, m_wish.ear.y, m_wish.ear.z}, from = p - ear;
        // (Behind the ear it comes down to the head slowly, or there is a hole between the locks that do and those that do not)
        const f32 aside = sqrt(square(from.y / 1.25f) + square(from.z / (from.z > 0.0f ? 1.35f : 1.0f))), least = m_wish.ears * (1.0f - smooth(0.040f, 0.092f, aside));
        if (least > 0.0f) p.x = sign(p.x) * max(abs(p.x), lerp(abs(p.x), m_wish.ear.x + m_wish.ears, least / m_wish.ears * smooth(0.005f, 0.080f, abs(p.x))));
    }
    for (const Room& room : m_rooms) {
        if (room.leaf && p.x * room.at.x > 0.0f && abs(p.x) > 0.03f) { // before the ear or behind it, seen from the side
            const Vec2 way{room.tip.y - room.at.y, room.tip.z - room.at.z}, off{p.y - room.at.y, p.z - room.at.z};
            const f32 far = way.x * way.x + way.y * way.y, t = (off.x * way.x + off.y * way.y) / max(far, 1e-6f), wide = lerp(room.radius + 0.014f, 0.012f, saturate(t));
            if (t > 0.0f && t < 1.06f) {
                const f32 size = sqrt(far), beside = (off.x * way.y - off.y * way.x) / size; // above it: over 0
                if (abs(beside) < wide) {
                    const f32 go = (beside < 0.0f ? -wide : wide) - beside;
                    p.y += go * way.y / size, p.z -= go * way.x / size;
                }
                // Around it hair lies close, so that the ear stands out of it
                const f32 is = m_skull.near(p).away, most = 0.005f + 0.5f * max(abs(beside) - wide, 0.0f);
                if (is > most && abs(beside) < wide + 0.03f) p -= normal * (is - most);
                continue;
            }
        }
        if (room.above) {
            const f32 beside = length(across(p - room.at, normal));
            if (beside < room.radius && distance(p, room.at) < room.radius * 3.0f) {
                const f32 most = max(m_skull.near(room.at).away - room.radius * 1.05f - 0.004f, 0.0025f), is = m_skull.near(p).away;
                if (is > most) p -= normal * (is - most);
            }
            continue;
        }
        Vec3 nearest = room.at;
        if (room.out > 0.0f) {
            const f32 side = sign(room.at.x);
            nearest.x = side * clamp(side * p.x, side * room.at.x, side * room.at.x + room.out);
        }
        const Vec3 from = p - nearest;
        const f32 d = length(from);
        if (d >= room.radius) continue;
        Vec3 aside = across(from, room.out > 0.0f ? Vec3{1, 0, 0} : normal);
        if (lengthSquared(aside) < 1e-8f) aside = {0, 0, 1};
        p = nearest + (from - aside) + normalize(aside) * sqrt(max(room.radius * room.radius - lengthSquared(from - aside), 0.0f));
    }
}

void makeRoom(geometry::Mesh& mesh, Span<const Room> rooms) {
    if (rooms.empty()) return;
    for (Vec3& p : mesh.positions) {
        for (const Room& room : rooms) {
            Vec3 nearest = room.at;
            if (room.out > 0.0f) {
                const f32 side = sign(room.at.x);
                nearest.x = side * clamp(side * p.x, side * room.at.x, side * room.at.x + room.out);
            }
            const Vec3 from = p - nearest, out = room.out > 0.0f ? Vec3{1, 0, 0} : normalize(room.at - Skull::kMiddle);
            Vec3 aside = across(from, out);
            const f32 d = length(aside), deep = length(from - aside);
            // What is far above the foot of a horn is not on the skin anymore: the horn has grown thinner there
            if (d >= room.radius || deep > room.radius * 2.0f) continue;
            if (d < 1e-5f) aside = across(Vec3{0, 0, 1}, out);
            // Pushed out and drawn together there, so that nothing lies in two layers on one line
            p += normalize(aside) * (room.radius * (0.86f + 0.14f * d / room.radius) - d);
        }
    }
}

// --- Meshes -----------------------------------------------------------------------------------------------------------------

u32 Weaver::vertex(geometry::Mesh& mesh, Vec3 p, Vec3 n, Vec3 along, Vec2 uv, Vec3 color, const Lock& lock) {
    mesh.positions.push(p), mesh.normals.push(n), mesh.tangents.push(Vec4{along, 1.0f}), mesh.uvs.push(uv), mesh.colors.push(Vec4{min(color, Vec3{1.0f}), 1.0f});
    geometry::JointIndices joints;
    Vec4 weights{1, 0, 0, 0};
    joints.index[0] = characters::kHead;
    // On a chain: between the two joints beside it. Open hair hangs on the two chains that are nearest
    const auto hangOn = [&](const Swing& swing, f32 share, u32 slot) {
        f32 at = 0.0f;
        if (swing.open) {
            // By height alone: the locks lie beside the chain
            while (static_cast<u32>(at) + 1 < swing.count && p.y < swing.at[static_cast<u32>(at) + 1].y) at += 1.0f;
            const u32 k = static_cast<u32>(at);
            const f32 top = k == 0 && p.y > swing.at[0].y ? swing.at[0].y + 0.11f : swing.at[k].y, bottom = p.y > swing.at[0].y ? swing.at[0].y : k + 1 < swing.count ? swing.at[k + 1].y : swing.at[k].y - 0.12f;
            at = (p.y > swing.at[0].y ? 0.0f : static_cast<f32>(k) + 1.0f) + saturate((top - p.y) / max(top - bottom, 1e-3f));
        } else {
            f32 best = 1e9f;
            for (u32 k = 0; k + 1 < swing.count + 1; ++k) {
                const Vec3 a = swing.at[k], b = k + 1 < swing.count ? swing.at[k + 1] : swing.at[k] + (k ? swing.at[k] - swing.at[k - 1] : Vec3{0, -0.08f, 0});
                const f32 t = clamp(dot(p - a, b - a) / max(lengthSquared(b - a), 1e-8f), k ? 0.0f : -0.4f, 1.0f), d = distanceSquared(p, lerp(a, b, t));
                if (d < best) best = d, at = static_cast<f32>(k) + 1.0f + t;
            }
        }
        // 1: at the first joint, 2: at the second … Below 1 it goes with the head
        const f32 place = clamp(at, 0.0f, static_cast<f32>(swing.count) + 0.999f), f = smooth(0.0f, 1.0f, place - floor(place));
        const u32 k = static_cast<u32>(place);
        const auto put = [&](u32 joint, f32 much) {
            joints.index[slot] = static_cast<u16>(joint);
            (&weights.x)[slot++] = much * share;
        };
        // Joint k carries what lies between itself and the next: a vertex goes over from the one before while it leaves it behind
        const auto jointOf = [&](u32 number) { return number == 0 ? static_cast<u32>(characters::kHead) : swing.first + min(number, swing.count) - 1; };
        put(jointOf(k > 0 ? k - 1 : 0), 1.0f - f), put(jointOf(k), f);
    };
    if (lock.swing >= 0 && static_cast<u32>(lock.swing) < m_swings.size()) weights = {}, hangOn(m_swings[static_cast<u32>(lock.swing)], 1.0f, 0);
    else {
        i32 first = -1, second = -1;
        f32 nearest = 1e9f, next = 1e9f;
        for (u32 i = 0; i < m_swings.size() && p.y < 1.60f; ++i) {
            if (!m_swings[i].open) continue;
            const f32 d = abs(modulo(aroundOf(p - Skull::kMiddle) - m_swings[i].around + kPi, kTwoPi) - kPi);
            if (d < nearest) second = first, next = nearest, first = static_cast<i32>(i), nearest = d;
            else if (d < next) second = static_cast<i32>(i), next = d;
        }
        if (first >= 0) {
            weights = {};
            const f32 share = second < 0 ? 1.0f : smooth(-0.15f, 0.65f, next / max(nearest + next, 1e-4f) - 0.25f);
            hangOn(m_swings[static_cast<u32>(first)], second < 0 ? 1.0f : max(share, 0.5f), 0);
            if (second >= 0) hangOn(m_swings[static_cast<u32>(second)], 1.0f - max(share, 0.5f), 2);
        } else if (p.y < 1.53f) { // nothing swings: what hangs below the neck stays more with the chest
            const f32 much = smooth(1.53f, 1.38f, p.y) * 0.82f;
            joints.index[1] = characters::kChest, joints.index[2] = characters::kNeck;
            weights = {1.0f - much, much * 0.7f, much * 0.3f, 0.0f};
        }
    }
    mesh.joints.push(joints), mesh.weights.push(weights);
    return mesh.positions.size() - 1;
}

// A helmet leaves out what hangs behind the neck. In front only loose ends would lie on the chest, since the rest of the lock is hidden
bool Weaver::tucked(Vec3 begins) const { return !m_wish.front && begins.z < 0.02f; }

void Weaver::ribbon(Lock& lock) {
    // Under a hat only what comes out below it is there
    u32 first = 0;
    while (first < lock.count && lock.p[first].y > m_wish.under) ++first;
    if (first && first < lock.count && tucked(lock.p[first])) return;
    if (m_wish.front) { // and below a hood what lies in its opening, and falls out of it
        for (u32 i = first; i < lock.count; ++i) {
            if (lock.p[i].y > 1.63f || abs(aroundOf(lock.p[i] - Skull::kMiddle)) < 1.1f) continue;
            lock.count = i;
            break;
        }
    }
    if (first + 3 > lock.count) return;
    const f32 wide = lock.width * m_wish.width;
    const bool round = m_wish.detail > 0.74f && !lock.loose && lock.deep < 3; // what lies deep may be flat
    const f32 swell = lerp(lerp(0.24f, 0.62f, smooth(0.06f, 0.2f, distance(lock.p[0], lock.p[lock.count - 1]))), 0.85f, lock.spike); // short hair lies flat
    // Long single hairs have a second card across the first, with the same number: the shader shows the one that looks at the camera
    const bool crossed = lock.loose && m_wish.detail > 0.74f && distance(lock.p[0], lock.p[lock.count - 1]) > 0.09f;
    if (!lock.turned) ++m_number;
    const u32 number = m_number % 64 + (crossed ? 2 : min(lock.deep, 7u)) * 64;
    const f32 last = static_cast<f32>(lock.count - 1);
    const f32 full = lerp(lerp(0.7f, 0.84f, smooth(0.1f, 0.2f, distance(lock.p[0], lock.p[lock.count - 1]))), 0.42f, lock.spike); // long locks are thin only at their ends
    const f32 roll = (lock.chance - 0.5f) * swell + (lock.turned ? kHalfPi : 0.0f), rolled = sin(roll), level = cos(roll); // none lies quite flat: seen from the side they would be nothing
    const bool rounder = round && m_wish.detail > 1.4f && lock.deep == 0 && distance(lock.p[0], lock.p[lock.count - 1]) > 0.1f; // an edge more along it
    u32 before = 0;
    for (u32 i = first; i < lock.count; ++i) {
        const f32 t = static_cast<f32>(i) / last;
        const Vec3 along = normalize(lock.p[min(i + 1, lock.count - 1)] - lock.p[i ? i - 1 : 0]);
        // What stands up shows its flat side to the left and right, or anywhere, and gets the light of the skin it stands on
        const Vec3 lies = across(lock.n[i], along);
        const f32 flat = min(length(lies) * 1.6f, 1.0f);
        const Vec3 up = normalize(lies + across(lock.stands, along) * (0.6f * (1.0f - flat)) + kTiny), beside = cross(along, up), n = up * level + beside * rolled, aside = beside * level - up * rolled;
        const Vec3 lit = lock.loose ? n : normalize(lerp(lock.n[i], n, flat));
        const f32 w = wide * (t < 0.3f ? lerp(lock.root, 1.0f, t / 0.3f) : t < full ? 1.0f - 0.06f * (t - 0.3f) / (full - 0.3f) : lerp(0.94f, lock.tip, smooth(full, 1.0f, t) * 0.35f + 0.65f * (t - full) / (1.0f - full))) * 0.5f;
        const Vec3 middle = m_color({t, lock.chance, lock.around, lock.up, false}), edge = round ? m_color({t, lock.chance, lock.around, lock.up, false, 1.0f}) : middle;
        const f32 v = (lock.loose ? 5.0f : 0.0f) + clamp(t, 0.002f, 0.998f);
        const auto put = [&](f32 x, f32 high) {
            Vec3 p = lock.p[i] + aside * (w * x) + n * (w * high);
            if ((rounder || lock.turned) && abs(x) > 0.9f) { // a broad lock on a round head, or a card that stands on it: the edges would go into the skin
                if (const Near near = m_skull.near(p); near.away < 0.0f) p -= near.normal * near.away;
            }
            return vertex(hair, p, normalize(lit + aside * (lock.loose ? 0.0f : x * 0.5f)), along, {static_cast<f32>(number) + 0.5f + x * 0.497f, v}, abs(x) < 0.9f ? middle : edge, lock);
        };
        const u32 at = put(-1.0f, 0.0f);
        if (rounder) put(-0.42f, swell * 0.86f), put(0.42f, swell * 0.86f);
        else if (round) put(0.0f, swell);
        put(1.0f, 0.0f);
        if (i > first) {
            const u32 across = rounder ? 3 : round ? 2 : 1;
            for (u32 k = 0; k < across; ++k) hair.indices.pushAll(before + k, before + k + 1, at + k), hair.indices.pushAll(before + k + 1, at + k + 1, at + k);
        }
        before = at;
    }
    if (crossed && !lock.turned) {
        lock.turned = true;
        ribbon(lock);
    }
}

void Weaver::rope(const Lock& way, Span<const f32> radii, u32 sides, f32 dark) {
    const u32 number = m_number++ % 64;
    Vec3 aside = normalize(across(abs(way.p[1].y - way.p[0].y) > 0.7f * distance(way.p[0], way.p[1]) ? Vec3{0, 0, 1} : Vec3{0, 1, 0}, normalize(way.p[1] - way.p[0])));
    u32 before = 0;
    bool begun = false;
    for (u32 i = 0; i < way.count; ++i) {
        if (way.p[i].y > m_wish.under) continue;
        if (i && !begun && tucked(way.p[i])) return;
        const Vec3 along = normalize(way.p[min(i + 1, way.count - 1)] - way.p[i ? i - 1 : 0]);
        aside = normalize(across(aside, along) + kTiny);
        const Vec3 beside = cross(along, aside);
        const f32 t = clamp(static_cast<f32>(i) / static_cast<f32>(way.count - 1), 0.002f, 0.998f), r = radii[min(i, static_cast<u32>(radii.size()) - 1)];
        const Vec3 color = m_color({t, way.chance, way.around, way.up, false}) * dark;
        u32 at = 0;
        for (u32 k = 0; k <= sides; ++k) {
            const f32 angle = static_cast<f32>(k) / static_cast<f32>(sides) * kTwoPi;
            const Vec3 n = aside * cos(angle) + beside * sin(angle);
            const u32 one = vertex(hair, way.p[i] + n * r, n, along, {static_cast<f32>(number) + clamp(static_cast<f32>(k) / static_cast<f32>(sides), 0.003f, 0.997f), 2.0f + t}, color, way);
            if (k == 0) at = one;
        }
        if (begun) {
            for (u32 k = 0; k < sides; ++k) hair.indices.pushAll(before + k, before + k + 1, at + k), hair.indices.pushAll(before + k + 1, at + k + 1, at + k);
        }
        before = at, begun = true;
    }
}

// What is worn in a braid or a tail: rings around it, beads, a clasp at its end, or a bone through it
void Weaver::jewel(const Lock& way, f32 radius, f32 taper) {
    const auto at = [&](f32 t, Vec3& p, Vec3& along) {
        const f32 k = t * static_cast<f32>(way.count - 1);
        const u32 a = min(static_cast<u32>(k), way.count - 2);
        p = lerp(way.p[a], way.p[a + 1], k - static_cast<f32>(a)), along = normalize(way.p[a + 1] - way.p[a]);
        return radius * (1.0f - taper * t);
    };
    Vec3 p, along;
    if (jewelry == 1) {
        for (u32 i = 0; i < 3; ++i) {
            const f32 r = at(0.22f + 0.28f * static_cast<f32>(i), p, along);
            ring(p, along, r * 1.12f, max(0.009f, r * 0.55f), false, metal);
        }
    } else if (jewelry == 2) {
        for (u32 i = 0; i < 5; ++i) {
            const f32 r = at(0.12f + 0.2f * static_cast<f32>(i), p, along);
            ring(p, along, r * 1.18f, r * 1.3f, true, metal);
        }
    } else if (jewelry == 3) {
        const f32 r = at(0.88f, p, along);
        ring(p, along, r * 1.35f, 0.030f, false, metal), ring(p - along * 0.017f, along, r * 1.6f, 0.006f, true, metal), ring(p + along * 0.017f, along, r * 1.6f, 0.006f, true, metal);
    } else if (jewelry == 4) {
        for (u32 i = 0; i < 2; ++i) {
            const f32 r = at(0.3f + 0.4f * static_cast<f32>(i), p, along);
            const Vec3 aside = normalize(across(Vec3{1, 0, 0}, along));
            ring(p, aside, max(r * 0.28f, 0.0032f), r * 4.0f, false, metal), ring(p - aside * (r * 2.0f), aside, r * 0.42f, r * 0.7f, true, metal), ring(p + aside * (r * 2.0f), aside, r * 0.42f, r * 0.7f, true, metal);
        }
    }
}

// Three strands around each other. `way` is their middle, its normals point away from the head
void Weaver::plait(const Lock& way, f32 radius, f32 taper, f32 turns) {
    const bool near = m_wish.detail > 0.74f, fine = radius < 0.0125f;
    const u32 sides = near && !fine ? 5 : 3;
    const u32 points = min(static_cast<u32>(turns * (near ? fine ? 4.2f : 6.5f : 4.0f)) + 3u, Lock::kMost);
    f32 radii[Lock::kMost];
    if (near && !fine) { // fine hairs come out of it
        for (u32 i = 0; i < 16; ++i) {
            const f32 at = chance(0.03f, 0.93f) * static_cast<f32>(way.count - 1);
            const u32 a = min(static_cast<u32>(at), way.count - 2);
            const Vec3 along = normalize(way.p[a + 1] - way.p[a]), n = normalize(across(way.n[a], along) + kTiny), aside = cross(along, n);
            const f32 turn = chance(0.0f, kTwoPi), far = chance(0.025f, 0.055f), r = radius * (1.0f - taper * at / static_cast<f32>(way.count - 1));
            const Vec3 out = aside * cos(turn) + n * sin(turn);
            Lock hairs;
            hairs.count = 6, hairs.width = chance(0.007f, 0.013f), hairs.root = 1.0f, hairs.tip = 0.9f, hairs.loose = true, hairs.chance = chance(), hairs.around = way.around, hairs.up = way.up, hairs.swing = way.swing;
            for (u32 k = 0; k < 6; ++k) {
                const f32 t = static_cast<f32>(k) / 5.0f;
                hairs.p[k] = lerp(way.p[a], way.p[a + 1], at - static_cast<f32>(a)) + along * (far * t) + out * (r * 0.8f + 0.013f * sin(t * 2.4f)) + kDown * (0.012f * t * t), hairs.n[k] = out;
            }
            ribbon(hairs);
        }
    }
    if (!near && fine) { // from afar a thin one is a string with knots
        Lock one = way;
        for (u32 i = 0; i < way.count; ++i) radii[i] = radius * (1.0f - taper * static_cast<f32>(i) / static_cast<f32>(way.count - 1)) * (i % 2 ? 1.05f : 0.75f);
        return rope(one, {radii, way.count}, 3);
    }
    for (u32 strand = 0; strand < 3; ++strand) {
        Lock one;
        one.count = points, one.chance = saturate(way.chance + (static_cast<f32>(strand) - 1.0f) * 0.12f), one.around = way.around, one.up = way.up, one.swing = way.swing;
        for (u32 i = 0; i < points; ++i) {
            const f32 t = static_cast<f32>(i) / static_cast<f32>(points - 1), k = t * static_cast<f32>(way.count - 1);
            const u32 a = min(static_cast<u32>(k), way.count - 2);
            const Vec3 middle = lerp(way.p[a], way.p[a + 1], k - static_cast<f32>(a)), along = normalize(way.p[a + 1] - way.p[a]);
            const Vec3 n = normalize(across(lerp(way.n[a], way.n[a + 1], k - static_cast<f32>(a)), along) + kTiny), aside = cross(along, n);
            const f32 turn = t * turns * kTwoPi + static_cast<f32>(strand) * kTwoPi / 3.0f, r = radius * (1.0f - taper * t) * (fine ? 1.0f : 1.0f + 0.10f * sin(t * turns * 4.1f + way.chance * 9.0f)); // no two turns are as tight
            one.p[i] = middle + aside * (sin(turn) * r * 0.62f) + n * (sin(2.0f * turn) * r * 0.30f);
            radii[i] = r * 0.56f;
        }
        rope(one, {radii, points}, sides);
    }
}

void Weaver::ring(Vec3 at, Vec3 axis, f32 radius, f32 height, bool bead, geometry::Mesh& into) {
    if (at.y > m_wish.under) return;
    Vec3 aside, beside;
    axis = normalize(axis);
    orthonormalBasis(axis, aside, beside);
    constexpr u32 kSides = 10, kRows = 5;
    const u32 first = into.positions.size();
    Lock none;
    // They go with what they sit on: the weights are asked for its middle
    for (const Swing& swing : m_swings) {
        if (!swing.open && distance(at, swing.at[0]) < 0.6f && none.swing < 0) none.swing = static_cast<i32>(&swing - m_swings.data());
    }
    f32 nearest = 1e9f;
    for (u32 i = 0; i < m_swings.size(); ++i) {
        for (u32 k = 0; k < m_swings[i].count; ++k) {
            if (const f32 d = distanceSquared(at, m_swings[i].at[k]); d < nearest) nearest = d, none.swing = m_swings[i].open ? -1 : static_cast<i32>(i);
        }
    }
    for (u32 j = 0; j < kRows; ++j) {
        const f32 v = static_cast<f32>(j) / (kRows - 1) * 2.0f - 1.0f, swell = bead ? sqrt(max(1.0f - v * v * 0.8f, 0.0f)) : (j == 0 || j == kRows - 1) ? 0.9f : 1.0f;
        for (u32 k = 0; k <= kSides; ++k) {
            const f32 angle = static_cast<f32>(k) / kSides * kTwoPi;
            const Vec3 n = aside * cos(angle) + beside * sin(angle);
            const u32 one = vertex(into, at, normalize(n + axis * (bead ? v * 0.9f : (j == 0 ? -0.7f : j == kRows - 1 ? 0.7f : 0.0f))), axis, {static_cast<f32>(k) / kSides, v * 0.5f + 0.5f}, Vec3{1.0f}, none);
            into.positions[one] = at + n * (radius * swell) + axis * (v * height * 0.5f);
            if (j && k) into.indices.pushAll(one, one - 1, one - kSides - 2), into.indices.pushAll(one, one - kSides - 2, one - kSides - 1);
        }
    }
    // Which side is out depends on the axis: it is looked up
    const u32 half = into.indices.size() - (kRows - 1) * kSides * 6;
    const Vec3 a = into.positions[into.indices[half]], b = into.positions[into.indices[half + 1]], c = into.positions[into.indices[half + 2]];
    if (dot(cross(b - a, c - a), a - at) < 0.0f) {
        for (u32 i = half; i < into.indices.size(); i += 3) swap(into.indices[i], into.indices[i + 1]);
    }
    (void)first;
}

// --- Locks ------------------------------------------------------------------------------------------------------------------

u32 Weaver::pointsFor(const Piece& piece, f32 meters) const {
    const f32 waves = (piece.wave * (1.0f - m_wish.straight) > 0.002f || m_wish.wave > 0.05f) ? piece.waves * meters * 7.0f : 0.0f;
    const f32 curls = (piece.curl * (1.0f - m_wish.straight) > 0.001f || m_wish.curl > 0.05f) ? piece.turns * meters * (piece.loose ? 12.0f : 5.5f) : 0.0f;
    const f32 points = max((piece.loose || piece.deep > 2 ? 5.0f : 6.5f) + meters * (piece.loose || piece.deep > 2 ? 17.0f : 26.0f), max(waves, curls));
    // (Somebody whose face is looked at from near: no corners at the edge of a lock)
    const f32 finer = m_wish.detail > 1.4f && curls <= 0.0f && piece.deep < 3 ? piece.loose ? 2.0f : 1.5f : 1.0f;
    return static_cast<u32>(clamp(points * (m_wish.detail > 0.74f ? finer : 0.75f), 4.0f, curls > 0.0f ? 60.0f : 30.0f * finer));
}

// Waves and curls. Neighbors swing together, or hair looks like a heap of worms
void Weaver::wind(const Piece& piece, Lock& lock, f32 meters) {
    const f32 loose = 1.0f - m_wish.straight, wave = piece.wave * loose + m_wish.wave * 0.013f, curl = piece.curl * loose + m_wish.curl * 0.010f;
    if (wave < 5e-4f && curl < 5e-4f) return;
    const f32 beside = lock.around * 1.7f, phase = 2.2f * sin(beside) + 1.4f * sin(beside * 2.3f + lock.up * 4.0f) + lock.chance * 0.9f, turn = lock.chance * kTwoPi, hand = lock.chance > 0.5f ? 1.0f : -1.0f;
    Vec3 along[Lock::kMost];
    for (u32 i = 0; i < lock.count; ++i) along[i] = normalize(lock.p[min(i + 1, lock.count - 1)] - lock.p[i ? i - 1 : 0]);
    for (u32 i = 0; i < lock.count; ++i) {
        const f32 t = static_cast<f32>(i) / static_cast<f32>(lock.count - 1), s = t * meters;
        const Vec3 n = normalize(across(lock.n[i], along[i]) + kTiny), aside = cross(along[i], n);
        const f32 grows = smooth(0.0f, 0.35f, t);
        lock.p[i] += aside * (wave * grows * sin(phase + s * piece.waves * kTwoPi)) + n * (wave * 0.35f * grows * (1.0f + cos(phase + s * piece.waves * kTwoPi)));
        if (curl > 5e-4f) {
            const f32 angle = turn + hand * s * piece.turns * (piece.curl * loose > 0.004f ? 1.0f : lerp(0.5f, 1.0f, m_wish.curl)) * kTwoPi, r = curl * lerp(0.35f, 1.0f, smooth(0.0f, 0.25f, t));
            const Vec3 round = aside * cos(angle) + n * sin(angle);
            lock.p[i] += round * r + n * (r * 0.9f);
            lock.n[i] = normalize(round * saturate(curl * 160.0f) + n * 0.7f);
        }
    }
}

// Smooth, outside of the head, with the skin's normal
void Weaver::finish(Lock& lock, u32 points, f32 lift, bool covers) {
    // Smooth while it still has many points: later every corner would be seen
    // Where it comes to a shoulder it goes over it in a wide curve. (On the head that would press all locks to one height)
    const u32 rounds = lock.p[lock.count - 1].y < 1.60f ? 34 : 7;
    for (u32 round = 0; round < rounds; ++round) {
        if (rounds > 7 && round % 9 == 8) {
            for (u32 i = 1; i < lock.count; ++i) {
                if (const Near near = m_skull.near(lock.p[i]); near.away < lift * 0.8f) lock.p[i] += near.normal * (lift * 0.8f - near.away);
            }
        }
        Vec3 last = lock.p[0];
        for (u32 i = 1; i + 1 < lock.count; ++i) {
            const Vec3 now = lock.p[i];
            if (round < 7 || now.y < 1.63f) lock.p[i] = (last + lock.p[i + 1] + now * 2.0f) * 0.25f;
            last = now;
        }
    }
    // Closer points at the root, where hair bends most
    Lock made = lock;
    made.count = points;
    for (u32 i = 0; i < points; ++i) {
        const f32 k = pow(static_cast<f32>(i) / static_cast<f32>(points - 1), 1.2f) * static_cast<f32>(lock.count - 1);
        const u32 a = min(static_cast<u32>(k), lock.count - 2);
        made.p[i] = lerp(lock.p[a], lock.p[a + 1], k - static_cast<f32>(a));
    }
    for (u32 round = 0; round < 1; ++round) {
        Vec3 last = made.p[0];
        for (u32 i = 1; i + 1 < points; ++i) {
            const Vec3 now = made.p[i];
            made.p[i] = (last + made.p[i + 1] + now * 2.0f) * 0.25f, last = now;
        }
    }
    for (u32 i = 0; i < points; ++i) {
        const Near near = m_skull.near(made.p[i]);
        const f32 least = lift * (i ? 0.8f : 0.45f);
        if (near.away < least) made.p[i] += near.normal * (least - near.away);
        keepOut(made.p[i], near.normal, covers);
        made.n[i] = near.normal;
    }
    // What was pushed out has no corner there
    for (u32 round = 0; round < (m_wish.detail > 0.74f && points > 9 ? 2u : 0u); ++round) {
        Vec3 last = made.p[0];
        for (u32 i = 1; i + 1 < points; ++i) {
            const Vec3 now = made.p[i];
            made.p[i] = (last + made.p[i + 1] + now * 2.0f) * 0.25f, last = now;
        }
    }
    for (u32 i = 1; i < points; ++i) {
        if (const Near near = m_skull.near(made.p[i]); near.away < 0.0015f) made.p[i] += near.normal * (0.0015f - near.away);
    }
    for (u32 round = 0; round < 3; ++round) {
        for (u32 i = 1; i + 1 < points; ++i) made.n[i] = normalize(made.n[i - 1] + made.n[i] * 2.0f + made.n[i + 1]);
    }
    lock = made;
}

void Weaver::grow(const Style& style, const Piece& piece, Vec3 direction, f32 row, f32 length, i32 side) {
    const f32 volume = lerp(m_wish.volume, 0.35f, m_wish.flat);
    const f32 lift = clamp(lerp(piece.lift[0], piece.lift[1], row) * volume * lerp(1.0f, 0.55f, m_wish.flat) * (piece.what == Piece::What::Part ? chance(0.9f, 1.12f) : chance(0.72f, 1.32f)), 0.002f, m_wish.front ? 0.0045f : m_wish.flat > 0.5f ? 0.006f : 0.2f), puff = piece.puff * volume * (1.0f - m_wish.flat);
    Lock lock;
    lock.chance = chance(), lock.around = aroundOf(direction), lock.up = row, lock.deep = piece.deep, lock.loose = piece.loose, lock.spike = piece.spike;
    lock.width = lerp(piece.width[0], piece.width[1], row) * chance(0.70f, 1.25f), lock.root = piece.root, lock.tip = piece.tip;
    Vec3 p = m_skull.on(direction, lift * 0.45f), v{};
    // Hair that is cut at one height all around: as long as it takes to get there
    f32 bottom = -1.0f;
    u32 kSteps = 30;
    if (piece.bottom > 0.0f) {
        bottom = 1.70f - (1.70f - piece.bottom) * m_wish.length * (1.0f + piece.uneven * chance(-1.0f, 1.0f));
        length = max((p.y - bottom) * 1.35f + 0.02f, 0.05f), kSteps = 60;
        if (p.y < bottom + 0.02f) return;
    }
    const f32 step = bottom > 0.0f ? max(length / (piece.loose ? 20.0f : 34.0f), 0.007f) : length / static_cast<f32>(kSteps - 1), odd = chance(-1.0f, 1.0f), mess = piece.mess * chance(-1.0f, 1.0f);
    if (inRoom(p)) return;
    const f32 turn = lock.chance * kTwoPi;
    lock.stands = piece.what == Piece::What::Part ? Vec3{1, 0, 0} : Vec3{cos(turn), 0.4f, sin(turn)};
    lock.p[0] = p, lock.count = kSteps;
    // On one side more of it lies before the shoulder than on the other, and it goes in strands
    const f32 before = 1.22f + 0.24f * smooth(0.35f, 0.9f, 0.5f + 0.5f * sin(lock.around * 9.0f + row * 5.0f)) * (lock.around * m_lean > 0.0f ? 1.0f : 0.45f);
    const f32 over = (style.parted ? style.parting : 0.0f), away = side ? static_cast<f32>(side) : p.x > over ? 1.0f : -1.0f;
    for (u32 i = 1; i < kSteps; ++i) {
        const f32 t = min(static_cast<f32>(i) * step / length, 1.0f);
        const Near here = m_skull.near(p);
        const Vec3 round = normalize(cross(Vec3{0, 1, 0}, p - Skull::kMiddle) + kTiny);
        // What is swept to one side goes down where the head ends there, and not on into the air
        const f32 swept = piece.side * p.x > 0.0f && abs(piece.side) > 0.3f ? smooth(0.078f, 0.035f, abs(p.x)) : 1.0f;
        const f32 parts = piece.bottom > 0.0f || piece.part < 0.9f ? 1.0f : smooth(0.088f, 0.048f, abs(p.x)); // short hair beside a parting, the same
        // On the top hair goes to its side of the parting; behind the crown there is none
        Vec3 wanted = Vec3{away, 0, 0} * (piece.part * parts * (1.0f - 0.5f * t) * smooth(0.085f, 0.02f, p.z)) + Vec3{0, 0, 1} * (piece.back * (piece.back > 0.0f ? smooth(0.105f, 0.045f, p.z) : 1.0f)) + kDown * (piece.down + (piece.up < 0.3f && piece.out < 0.5f ? 0.7f * smooth(0.04f, 0.085f, p.z) * smooth(1.68f, 1.74f, p.y) : 0.0f) + 0.9f * (1.0f - swept) + 0.8f * (1.0f - parts)) + Vec3{1, 0, 0} * (piece.side * swept); // (behind the crown there is nowhere to go but down)
        // It lies on the head and does not stand off from it, unless it is told to
        wanted = across(wanted, here.normal * (1.0f - smooth(0.02f, 0.05f, here.away))) + round * piece.swirl + Vec3{0, 1, 0} * (piece.up * swept * (piece.up < 0.3f && piece.back > 0.0f ? smooth(0.085f, 0.03f, p.z) : 1.0f)) + here.normal * piece.out; // (where nothing pulls it back, it would stand)
        wanted = normalize(wanted + kTiny) + round * mess;
        const f32 hangs = saturate(piece.fall * t * 1.6f * max(volume, 1.0f)), holds = piece.bottom > 0.0f ? smooth(1.61f, 1.67f, p.y) : 1.0f; // long hair leaves the head where that is widest
        wanted = normalize(lerp(normalize(wanted), kDown, hangs));
        v = i == 1 ? wanted : normalize(v * 0.55f + wanted * 0.45f);
        p += v * step;
        const f32 off = lift * (piece.what == Piece::What::Part ? 1.0f + 0.5f * smooth(0.25f, 0.06f, t) * smooth(0.0f, 0.04f, t) : 0.45f + 0.55f * smooth(0.0f, 0.2f, t)) + puff * sin(kPi * min(1.0f, t * 1.15f));
        const Near near = m_skull.near(p);
        if (near.away < off) {
            Vec3 out = near.normal;
            if (style.open && p.y < m_skull.shoulder() + 0.04f && out.y > 0.3f) out = normalize(Vec3{out.x * 0.15f, out.y * 0.5f, abs(aroundOf(p - Skull::kMiddle)) < 1.4f ? -0.9f : 0.9f}); // it slides off a shoulder
            p += out * ((off - near.away) * (out == near.normal ? 1.0f : 1.6f));
        } else if (near.away < 0.05f) p -= near.normal * (lerp(0.6f * holds, 0.06f * smooth(1.60f, 1.50f, p.y), hangs) * (near.away - off) * (1.0f - saturate(piece.out + piece.up)));
        else if (near.away < 0.14f) p -= near.normal * (0.06f * smooth(1.60f, 1.50f, p.y) * (near.away - off) * (1.0f - saturate(piece.out + piece.up)));
        if (piece.down > piece.back && !style.covers && inEar(p)) { // it ends at the ear
            lock.count = i;
            break;
        }
        if (length < 0.1f && p.y < 1.580f + 0.014f * lock.chance) { // short hair ends where the nape does: farther down it would go through the neck
            lock.count = i;
            break;
        }
        keepOut(p, near.normal, style.covers);
        if (style.open && p.y < m_skull.shoulder() + 0.06f) { // hair that is longer lies before a shoulder or behind it
            const f32 z = p.z - 0.02f, angle = atan2(p.x, -z), r = sqrt(p.x * p.x + z * z), sits = abs(angle), to = sits < before ? min(sits, 1.12f) : max(sits, 1.72f);
            const f32 turned = lerp(sits, to, 0.2f * smooth(m_skull.shoulder() + 0.03f, m_skull.shoulder() - 0.03f, p.y)) * sign(angle);
            p = {sin(turned) * r, p.y, 0.02f - cos(turned) * r};
        }
        // Hair hangs from the head: it does not wander out along a shoulder
        if (p.y < 1.74f && length > 0.13f && piece.out < 0.2f && piece.up < 0.2f && piece.curl <= 0.0f) {
            const f32 most = (p.z < -0.01f ? 0.080f : lerp(0.102f, 0.082f, smooth(0.02f, 0.06f, p.z) * smooth(1.66f, 1.58f, p.y))) + 0.022f * lock.chance, is = abs(p.x); // (in front it frames the face)
            if (is > most) p.x = sign(p.x) * lerp(is, most, 0.30f * smooth(1.765f, 1.67f, p.y));
        }
        if (!piece.over && p.z < 0.0f && p.y < 1.745f) { // not over the face
            const f32 angle = atan2(p.x, -(p.z - 0.012f)), least = (piece.guard + 10.0f * smooth(1.60f, 1.50f, p.y) + 5.0f * odd) * kDegrees * smooth(1.745f, 1.715f, p.y) * (1.0f - 0.8f * smooth(1.46f, 1.38f, p.y));
            if (abs(angle) < least) {
                const f32 to = lerp(abs(angle), least, 0.6f) * (angle == 0.0f ? away : sign(angle)), r = sqrt(p.x * p.x + square(p.z - 0.012f));
                p = {sin(to) * r, p.y, 0.012f - cos(to) * r};
            }
        }
        lock.p[i] = p;
        if (p.y < bottom) {
            lock.count = i + 1;
            break;
        }
    }
    if (lock.count < 4) return;
    if (distance(lock.p[0], lock.p[lock.count - 1]) < 0.3f * static_cast<f32>(lock.count) * step && piece.curl <= 0.0f && length < 0.12f) return; // pushed together by an ear: only a scrap
    length = min(length, static_cast<f32>(lock.count) * step);
    const u32 points = pointsFor(piece, length);
    finish(lock, points, lift, style.covers);
    wind(piece, lock, length);
    if (piece.rope) {
        f32 radii[Lock::kMost];
        for (u32 i = 0; i < lock.count; ++i) {
            const f32 t = static_cast<f32>(i) / static_cast<f32>(lock.count - 1);
            radii[i] = 0.5f * lock.width * m_wish.width * lerp(piece.root, piece.tip, t) * (1.0f + 0.10f * sin(t * 37.0f + lock.chance * 20.0f)) * (i + 1 == lock.count ? 0.45f : 1.0f);
        }
        return rope(lock, {radii, lock.count}, m_wish.detail > 0.74f ? 5 : 3);
    }
    ribbon(lock);
}

// Drawn tight to one point: for tails, buns and braids
void Weaver::gather(const Piece& piece, Vec3 direction, f32 row) {
    Vec2 at = piece.to_;
    if (piece.twin && direction.x < 0.0f) at.x = -at.x;
    const Vec3 target = hairDirection(at.x * kDegrees, at.y);
    const f32 lift = max(lerp(piece.lift[0], piece.lift[1], row) * lerp(m_wish.volume, 0.5f, m_wish.flat) * chance(0.75f, 1.35f), 0.002f) + (m_wish.detail > 0.74f ? 0.0f : 0.0028f); // (the scalp of a crowd is coarse and lies higher)
    Lock lock;
    lock.chance = chance(), lock.around = aroundOf(direction), lock.up = row, lock.deep = piece.deep, lock.loose = piece.loose, lock.spike = piece.spike;
    lock.width = lerp(piece.width[0], piece.width[1], row) * chance(0.9f, 1.1f), lock.root = piece.root, lock.tip = piece.tip;
    if (inRoom(m_skull.on(direction, lift))) return;
    const f32 far = acos(clamp(dot(direction, target), -1.0f, 1.0f)) * 0.125f;
    if (far < 0.012f) return;
    if (const f32 a = abs(lock.around) / kDegrees; row == 0.0f && a > 63.0f && a < 87.0f && target.y > -0.1f) return; // what grows before the ear is too short for that
    const f32 meters = far * min(piece.reach, 1.0f); // what it really covers
    const u32 points = pointsFor(piece, meters);
    // A little sag, and not all of them end at the same place
    const Vec3 aim = normalize(target + Vec3{chance(-0.08f, 0.08f), chance(-0.08f, 0.08f), chance(-0.08f, 0.08f)});
    lock.count = max(points, 5u);
    for (u32 i = 0; i < lock.count; ++i) {
        const f32 t = static_cast<f32>(i) / static_cast<f32>(lock.count - 1) * piece.reach;
        // From the forehead up and over, as it is combed, and not along the edge
        const Vec3 by = normalize(direction + aim * 0.8f + Vec3{0, 1.15f * smooth(95.0f * kDegrees, 30.0f * kDegrees, abs(lock.around)), 0});
        Vec3 d = normalize(toward(normalize(toward(direction, by, t)), normalize(toward(by, aim, t)), t) + kDown * (piece.fall * 0.25f * sin(kPi * t)));
        // The shortest way to the nape would lead over the temple, where no hair is
        if (const f32 a = aroundOf(d); abs(a) < 82.0f * kDegrees) d = hair::toward(a, max(asin(clamp(d.y, -1.0f, 1.0f)), m_line.at(a) + 0.02f));
        const f32 off = lift * (0.22f + 0.78f * smooth(0.0f, 0.3f, t)) + piece.puff * m_wish.volume * (1.0f - m_wish.flat) * sin(kPi * t);
        lock.p[i] = m_skull.on(d, off), lock.n[i] = m_skull.normal(d);
        // Over the ear and not below it
        for (const Room& room : m_rooms) {
            const f32 y = lock.p[i].y - room.at.y, z = lock.p[i].z - room.at.z, wide = room.radius + 0.008f;
            if (room.out > 0.0f && lock.p[i].x * room.at.x > 0.0f && abs(z) < wide) lock.p[i].y += max(sqrt(wide * wide - z * z) - y, 0.0f) * smooth(-1.6f * wide, -0.6f * wide, y);
        }
        keepOut(lock.p[i], lock.n[i], false);
    }
    for (u32 round = 0; round < 3; ++round) { // what gave way to an ear or to the hairline has no corner there
        Vec3 last = lock.p[0];
        for (u32 i = 1; i + 1 < lock.count; ++i) {
            const Vec3 now = lock.p[i];
            lock.p[i] = (last + lock.p[i + 1] + now * 2.0f) * 0.25f, last = now;
        }
    }
    wind(piece, lock, meters);
    for (u32 k = 1; k < lock.count; ++k) {
        if (const Near near = m_skull.near(lock.p[k]); near.away < 0.001f) lock.p[k] += near.normal * (0.001f - near.away);
    }
    ribbon(lock);
}

void Weaver::locks(const Style& style, const Piece& piece) {
    const u32 rows = piece.what == Piece::What::Part ? 1 : piece.rowCount;
    const f32 crowd = m_wish.detail > 0.74f ? 1.0f : 0.72f;
    for (u32 r = 0; r < rows; ++r) {
        const f32 row = rows > 1 ? static_cast<f32>(r) / static_cast<f32>(rows - 1) : 0.0f, up = piece.rows[r];
        const f32 length = lerp(piece.length[0], piece.length[1], row);
        if (piece.what == Piece::What::Part) {
            const u32 each = max(static_cast<u32>(static_cast<f32>(piece.count) * m_wish.count * crowd + 0.5f), 2u);
            for (i32 side = -1; side <= 1; side += 2) {
                if (piece.only && side != piece.only) continue;
                for (u32 i = 0; i < each; ++i) {
                    const f32 along = (static_cast<f32>(i) + 0.5f + chance(-0.2f, 0.2f)) / static_cast<f32>(each);
                    grow(style, piece, frontal(style, piece.rows[0] + along * (piece.rows[max(piece.rowCount, 1u) - 1] - piece.rows[0]), static_cast<f32>(side)), along, lerp(piece.length[0], piece.length[1], along) * m_wish.length * (1.0f + piece.uneven * chance(-1.0f, 1.0f)), side);
                }
            }
            continue;
        }
        // Fewer where the head is smaller around
        const u32 count = max(static_cast<u32>(static_cast<f32>(piece.count) * m_wish.count * crowd * (piece.curl > 0.0f ? 1.0f + 0.6f * m_wish.straight : 1.0f) * lerp(1.0f, 0.62f, saturate(up)) + 0.5f), 1u);
        const f32 from = piece.from * kDegrees, to = piece.to * kDegrees;
        const bool whole = piece.from <= 0.0f && piece.to >= 180.0f, twice = piece.from > 0.0f && piece.to < 180.0f;
        for (u32 i = 0; i < count; ++i) {
            const f32 place = (static_cast<f32>(i) + 0.5f + chance(-0.22f, 0.22f) + (whole ? 0.5f * static_cast<f32>(r % 2) : 0.0f)) / static_cast<f32>(count);
            f32 angle;
            if (whole) angle = place * kTwoPi - kPi;
            else if (twice) angle = place < 0.5f ? -lerp(from, to, place * 2.0f) : lerp(from, to, place * 2.0f - 1.0f);
            else if (piece.from <= 0.0f) angle = lerp(-to, to, place);
            else angle = lerp(from, kTwoPi - from, place), angle = angle > kPi ? angle - kTwoPi : angle;
            if (piece.only && angle * static_cast<f32>(piece.only) < 0.0f) continue;
            const Vec3 direction = hairDirection(clamp(angle, -kPi, kPi), clamp(up + chance(-0.03f, 0.03f), -0.3f, 0.98f));
            if (piece.gathered) gather(piece, direction, row);
            else grow(style, piece, direction, row, length * m_wish.length * (1.0f + piece.uneven * chance(-1.0f, 1.0f)), 0);
        }
    }
}

// --- What is bound together ---------------------------------------------------------------------------------------------------

// A line that begins in a direction and falls
void Weaver::hang(Lock& way, Vec3 from, Vec3 direction, f32 length, f32 stiff, f32 lift, i32 slides) const {
    constexpr u32 kSteps = 26;
    way.count = kSteps;
    const f32 step = length / static_cast<f32>(kSteps - 1);
    Vec3 p = from, v = normalize(direction + Vec3{0.0f, 0.0f, -0.55f * static_cast<f32>(slides)});
    for (u32 i = 0; i < kSteps; ++i) {
        way.p[i] = p;
        const Near near = m_skull.near(p);
        way.n[i] = near.normal;
        // (To the front it goes at once, or it would lie on the shoulder like a scarf)
        v = normalize(v + (slides && p.y > m_skull.shoulder() - 0.02f && -p.z * static_cast<f32>(slides) < 0.07f ? normalize(kDown + Vec3{0.0f, 0.0f, -0.85f * static_cast<f32>(slides)}) : kDown) * (step * 26.0f * (1.0f - stiff)));
        // What comes to lie on a shoulder slides down before it or behind it
        if (near.normal.y > 0.22f && near.away < lift + 0.02f && p.y < m_skull.shoulder() + 0.05f && abs(p.z - 0.01f) < 0.085f) v = normalize(v + Vec3{-0.25f * sign(p.x), 0.0f, (slides ? slides > 0 : p.z < 0.02f) ? -1.0f : 1.0f} * (near.normal.y * 1.1f));
        p += v * step;
        const f32 off = lerp(near.away, lift, smooth(0.0f, 0.2f, static_cast<f32>(i) / kSteps));
        if (const Near next = m_skull.near(p); next.away < min(lift, off)) p += next.normal * (min(lift, off) - next.away);
        keepOut(p, near.normal, false);
    }
    for (u32 round = 0; round < 3; ++round) {
        for (u32 i = 1; i + 1 < kSteps; ++i) way.n[i] = normalize(way.n[i - 1] + way.n[i] * 2.0f + way.n[i + 1]);
    }
}

Vec3 Weaver::begin(const Piece& piece, f32 side, Vec3& direction) const {
    if (piece.chin) {
        const Vec3 at = jaw(piece.at.x * side * kDegrees, piece.at.y);
        direction = m_skull.normal(at) * piece.away.x + Vec3{0, 0, -1} * piece.away.y + kDown;
        return m_skull.on(at, piece.off);
    }
    const Vec3 at = hairDirection(piece.at.x * side * kDegrees, piece.at.y);
    direction = m_skull.normal(at) * piece.away.x + Vec3{0, 1, 0} * piece.away.y + kDown * 0.02f;
    return m_skull.on(at, piece.off + (piece.what == Piece::What::Braid ? piece.radius * 0.5f : 0.004f));
}
void Weaver::path(const Piece& piece, f32 side, f32 length, Span<Vec3> joints) const {
    Vec3 direction;
    const Vec3 start = begin(piece, side, direction);
    Lock way;
    hang(way, start, direction, length, 0.0f, piece.radius * lerp(1.0f, m_wish.volume, 0.6f) * 0.9f + 0.004f, piece.slides);
    for (u32 i = 0; i < joints.size(); ++i) joints[i] = way.p[i * (way.count - 1) / static_cast<u32>(joints.size())];
}

void Weaver::tail(const Piece& piece, f32 side) {
    const f32 around = piece.at.x * side * kDegrees;
    Vec3 direction;
    const Vec3 start = begin(piece, side, direction);
    const f32 length = piece.length[0] * m_wish.length;
    if (length < 0.03f) return;
    if (m_wish.front && !piece.chin && abs(piece.at.x) > 70.0f) return; // it hangs inside of the hood
    Lock way;
    way.chance = chance(), way.around = around, way.up = piece.at.y;
    for (u32 i = 0; i < m_swings.size() && piece.sways; ++i) {
        if (!m_swings[i].open && !m_swings[i].beard && distance(m_swings[i].at[0], start) < 0.035f) way.swing = static_cast<i32>(i);
    }
    const f32 thick = piece.radius * lerp(1.0f, m_wish.volume, 0.6f);
    hang(way, start, direction, length, 0.0f, thick * 0.9f + 0.004f, piece.slides);
    if (piece.chin) {
        for (u32 i = 0; i < m_swings.size(); ++i) way.swing = m_swings[i].beard ? static_cast<i32>(i) : way.swing;
    }
    if (piece.what == Piece::What::Braid) {
        const f32 turns = length / (thick * 5.2f);
        plait(way, thick, piece.taper, turns);
        // Its end is tied, and a brush of hair hangs out
        const Vec3 end = way.p[way.count - 1], last = normalize(end - way.p[way.count - 3]);
        const f32 thin = thick * (1.0f - piece.taper);
        ring(end, last, thin * 0.95f, 0.012f, false, ties);
        if (piece.rings) jewel(way, thick, piece.taper);
        const Vec3 aside = normalize(across(Vec3{1, 0, 0}, last)), beside = cross(last, aside);
        const u32 brush = m_wish.detail > 0.74f ? 6 : 3;
        for (u32 i = 0; i < brush; ++i) {
            const f32 angle = static_cast<f32>(i) / static_cast<f32>(brush) * kTwoPi;
            const Vec3 out = aside * cos(angle) + beside * sin(angle);
            Lock lock;
            lock.count = 5, lock.width = thin * 1.9f, lock.root = 0.6f, lock.tip = 0.1f, lock.chance = way.chance, lock.swing = way.swing, lock.around = around, lock.up = piece.at.y;
            for (u32 k = 0; k < 5; ++k) {
                const f32 t = static_cast<f32>(k) / 4.0f;
                lock.p[k] = end + last * (0.004f + t * 0.055f) + out * (thin * (0.45f + 0.55f * sin(kPi * min(t * 1.2f, 1.0f)))), lock.n[k] = out;
            }
            ribbon(lock);
        }
        return;
    }
    // Locks around the line, tied at its beginning
    const u32 count = max(static_cast<u32>(static_cast<f32>(piece.count) * m_wish.count * (m_wish.detail > 0.74f ? 1.0f : 0.5f) + 0.5f), 4u);
    ring(lerp(way.p[0], way.p[1], 0.4f), way.p[1] - way.p[0], thick * 0.52f, 0.014f, false, piece.rings ? metal : ties);
    if (piece.rings) jewel(way, thick * 1.02f, piece.taper);
    const u32 points = max(pointsFor(piece, length), 7u);
    for (u32 i = 0; i < count; ++i) {
        const bool inner = i % 4 == 3;
        const f32 angle = (static_cast<f32>(i) + chance(-0.3f, 0.3f)) / static_cast<f32>(count) * kTwoPi, less = 1.0f - piece.uneven * chance(0.0f, 2.0f), far = inner ? 0.45f : 1.0f;
        Lock lock;
        lock.count = points, lock.width = piece.width[0] * chance(0.85f, 1.15f), lock.root = 0.45f, lock.tip = piece.tip, lock.chance = chance(), lock.swing = way.swing, lock.around = angle, lock.up = piece.at.y, lock.deep = inner ? 1 : 0;
        const f32 lean = chance(-0.4f, 0.4f);
        for (u32 k = 0; k < points; ++k) {
            const f32 t = static_cast<f32>(k) / static_cast<f32>(points - 1), at = t * less * static_cast<f32>(way.count - 1);
            const u32 a = min(static_cast<u32>(at), way.count - 2);
            const Vec3 along = normalize(way.p[a + 1] - way.p[a]);
            const Vec3 aside = normalize(across(abs(along.x) < 0.8f ? Vec3{1, 0, 0} : Vec3{0, 0, 1}, along)), beside = cross(along, aside);
            const f32 turn = angle + lean * t, wide = thick * far * (t < 0.3f ? lerp(0.35f, 1.0f, smooth(0.0f, 0.3f, t)) : lerp(1.0f, 1.0f - piece.taper, (t - 0.3f) / 0.7f));
            const Vec3 out = aside * cos(turn) + beside * sin(turn);
            lock.p[k] = lerp(way.p[a], way.p[a + 1], at - static_cast<f32>(a)) + out * wide, lock.n[k] = out;
            if (const Near near = m_skull.near(lock.p[k]); near.away < 0.004f) lock.p[k] += near.normal * (0.004f - near.away);
        }
        wind(piece, lock, length);
        for (u32 k = 0; k < lock.count; ++k) { // waves may have gone into the back
            if (const Near near = m_skull.near(lock.p[k]); near.away < 0.002f) lock.p[k] += near.normal * (0.002f - near.away);
        }
        ribbon(lock);
    }
}

void Weaver::bun(const Piece& piece, f32 side) {
    if (m_wish.flat > 0.5f) return; // there is no room for it under a hat
    const Vec3 direction = hairDirection(piece.at.x * side * kDegrees, piece.at.y), normal = m_skull.normal(direction);
    const f32 r = piece.radius * lerp(1.0f, m_wish.volume, 0.5f) * lerp(1.0f, m_wish.length, 0.35f);
    const Vec3 middle = m_skull.on(direction, piece.off + r * 0.62f);
    Vec3 aside, beside;
    orthonormalBasis(normal, aside, beside);
    // A dark core, so that nobody looks through it
    Lock core;
    core.count = 7, core.chance = 0.5f, core.around = aroundOf(direction), core.up = piece.at.y;
    f32 radii[7];
    for (u32 i = 0; i < 7; ++i) {
        const f32 v = static_cast<f32>(i) / 6.0f * 2.0f - 1.0f;
        core.p[i] = middle + normal * (v * r * 0.78f), core.n[i] = aside, radii[i] = r * 0.86f * sqrt(max(1.0f - v * v, 0.02f));
    }
    rope(core, {radii, 7}, 9, 0.55f);
    const u32 count = max(static_cast<u32>(static_cast<f32>(piece.count) * (m_wish.detail > 0.74f ? 1.0f : 0.6f)), 5u);
    for (u32 i = 0; i < count; ++i) {
        Lock lock;
        lock.count = m_wish.detail > 0.74f ? 13 : 8, lock.chance = chance(), lock.around = core.around, lock.up = piece.at.y, lock.width = piece.width[0] * chance(0.9f, 1.2f), lock.root = 0.7f, lock.tip = 0.45f;
        const f32 begin = (static_cast<f32>(i) + chance(-0.25f, 0.25f)) / static_cast<f32>(count) * kTwoPi, bow = chance(0.90f, 1.10f), wound = chance(1.7f, 3.5f); // some of them cross others
        for (u32 k = 0; k < lock.count; ++k) {
            const f32 t = static_cast<f32>(k) / static_cast<f32>(lock.count - 1), up = lerp(-0.75f, 1.52f, t), turn = begin + t * wound * side;
            const Vec3 out = normalize((aside * cos(turn) + beside * sin(turn)) * cos(up) + normal * sin(up));
            lock.p[k] = middle + out * (r * bow), lock.n[k] = out;
        }
        ribbon(lock);
    }
    for (u32 i = 0; m_wish.detail > 0.74f && i < 12; ++i) { // ends that came out of it
        Lock hairs;
        hairs.count = 7, hairs.width = r * chance(0.3f, 0.5f), hairs.root = 1.0f, hairs.tip = 0.8f, hairs.loose = true, hairs.chance = chance(), hairs.around = core.around, hairs.up = piece.at.y;
        const f32 begin = chance(0.0f, kTwoPi), high = chance(-0.3f, 0.9f);
        for (u32 k = 0; k < hairs.count; ++k) {
            const f32 t = static_cast<f32>(k) / static_cast<f32>(hairs.count - 1), up = high + t * 0.5f, turn = begin + t * 1.3f * side;
            const Vec3 out = normalize((aside * cos(turn) + beside * sin(turn)) * cos(up) + normal * sin(up));
            hairs.p[k] = middle + out * (r * (0.98f + 0.42f * t * t)) + kDown * (r * 0.25f * t * t), hairs.n[k] = out;
        }
        ribbon(hairs);
    }
    ring(m_skull.on(direction, piece.off + r * 0.12f), normal, r * 0.80f, 0.010f, false, ties);
}

// A braid like a wreath
void Weaver::around(const Piece& piece) {
    if (m_wish.flat > 0.5f) return;
    Lock way;
    way.count = 48, way.chance = chance(), way.up = piece.rows[0];
    const f32 from = piece.from * kDegrees, to = piece.to * kDegrees;
    const bool whole = piece.to >= 180.0f && piece.from <= 0.0f;
    for (i32 side = whole ? 1 : -1; side <= 1; side += 2) {
        for (u32 i = 0; i < way.count; ++i) {
            const f32 t = static_cast<f32>(i) / static_cast<f32>(way.count - 1), angle = whole ? t * kTwoPi - kPi : lerp(from, to, t) * static_cast<f32>(side);
            const Vec3 d = hairDirection(angle, lerp(piece.rows[0], piece.rows[max(piece.rowCount, 1u) - 1], whole ? 0.5f + 0.5f * cos(angle) : t));
            way.p[i] = m_skull.on(d, piece.lift[0] + piece.radius * 0.4f), way.n[i] = m_skull.normal(d);
            keepOut(way.p[i], way.n[i], false);
        }
        f32 meters = 0.0f;
        for (u32 i = 1; i < way.count; ++i) meters += distance(way.p[i - 1], way.p[i]);
        plait(way, piece.radius * lerp(1.0f, m_wish.volume, 0.5f), whole ? 0.0f : piece.taper, min(meters / (piece.radius * 5.2f), 10.0f));
    }
}

// Braids that lie on the head from the forehead to the nape, and hang on from there
void Weaver::rows(const Style& style, const Piece& piece) {
    const u32 count = max(piece.count, 1u);
    const f32 hanging = piece.length[0] * m_wish.length;
    for (u32 i = 0; i < count; ++i) {
        // From side to side; `from` and `to` are degrees from the middle here
        const f32 place = (static_cast<f32>(i) + 0.5f) / static_cast<f32>(count);
        const bool twice = piece.from > 0.0f;
        const f32 lean = (twice ? (place < 0.5f ? -lerp(piece.from, piece.to, place * 2.0f) : lerp(piece.from, piece.to, place * 2.0f - 1.0f)) : lerp(-piece.to, piece.to, place)) * kDegrees;
        if (piece.only && lean * static_cast<f32>(piece.only) < 0.0f) continue;
        Lock way;
        way.chance = chance(), way.around = lean, way.up = 0.5f;
        // Around an axis from ear to ear, in a plane that leans to the side
        const auto at = [&](f32 turn) { return normalize(Vec3{sin(lean), cos(lean) * sin(turn), -cos(lean) * cos(turn)}); };
        const auto grows = [&](Vec3 d) { return asin(d.y) > m_line.at(aroundOf(d)) + 0.02f; };
        f32 begin = 1.5f, end = 1.5f;
        while (begin > 0.0f && grows(at(begin - 0.04f))) begin -= 0.04f;
        while (end < 3.9f && grows(at(end + 0.04f))) end += 0.04f;
        const u32 lying = 22;
        f32 meters = 0.0f;
        for (u32 k = 0; k < lying; ++k) {
            const Vec3 d = at(lerp(begin, end, static_cast<f32>(k) / static_cast<f32>(lying - 1)));
            way.p[k] = m_skull.on(d, style.scalp + piece.radius * 0.35f), way.n[k] = m_skull.normal(d);
            keepOut(way.p[k], way.n[k], false);
            if (k) meters += distance(way.p[k], way.p[k - 1]);
        }
        way.count = lying;
        if (hanging > 0.03f) {
            Lock rest;
            hang(rest, way.p[lying - 1], normalize(way.p[lying - 1] - way.p[lying - 2]), hanging, 0.0f, piece.radius + 0.004f, piece.slides);
            for (u32 k = 1; k < rest.count; k += 1) way.p[way.count] = rest.p[k], way.n[way.count] = rest.n[k], ++way.count;
            meters += hanging;
        }
        if (inRoom(way.p[0])) continue;
        plait(way, piece.radius * lerp(1.0f, m_wish.volume, 0.4f), hanging > 0.03f ? piece.taper : 0.15f, min(meters / (piece.radius * 6.0f), 10.0f));
        if (hanging > 0.03f) {
            const Vec3 tip = way.p[way.count - 1], last = tip - way.p[way.count - 2];
            ring(tip, last, piece.radius * (1.0f - piece.taper) * 1.1f, 0.012f, true, piece.rings ? metal : ties);
        }
    }
}

// --- Skin and masses ----------------------------------------------------------------------------------------------------------

// Hair close to the scalp, as columns from the hairline to the crown
void Weaver::scalp(const Style& style) {
    if (style.scalp <= 0.0f) return;
    const bool near = m_wish.detail > 0.74f;
    const u32 columns = near ? 96 : 40, rows = near ? 9 : 5;
    const f32 flat = lerp(1.0f, 0.5f, m_wish.flat);
    Lock none;
    for (u32 i = 0; i < columns; ++i) {
        u32 before = 0;
        const u32 number = min(style.dark, 7u) * 64 + i % 64;
        for (u32 j = 0; j <= rows; ++j) {
            const f32 t = static_cast<f32>(j) / static_cast<f32>(rows), up = min(t * t * 0.4f + t * 0.6f, 1.0f) * min(style.bare, 1.0f);
            u32 at = 0;
            bool bare = false;
            for (u32 k = 0; k < 2; ++k) {
                const f32 angle = static_cast<f32>(i + k) / static_cast<f32>(columns) * kTwoPi - kPi;
                const f32 ragged = 0.018f * sin(static_cast<f32>((i + k) * 37 % 101)) * (1.0f - smooth(0.0f, 0.3f, up)) * (1.0f - smooth(1.0f, 1.4f, abs(angle)));
                const Vec3 d = hairDirection(angle, up + ragged), n = m_skull.normal(d), along = normalize(across(hairDirection(angle, min(up + 0.1f, 1.0f)) - hairDirection(angle, max(up - 0.1f, 0.0f)) + Vec3{0, 1e-4f, 0}, n));
                const bool shorn = style.shorn >= 1.0f || up < style.shorn * smooth(38.0f * kDegrees, 62.0f * kDegrees, abs(angle));
                bare |= shorn; // that is painted into the skin
                const f32 lift = (near ? 0.0f : 0.0016f) + lerp(0.0014f, max(style.scalp * flat, 0.0018f), smooth(0.0f, 0.16f, up)) + 0.0026f * smooth(0.35f, 0.8f, up) + 0.0016f * (1.0f - smooth(8.0f * kDegrees, 18.0f * kDegrees, abs(abs(angle) - 76.0f * kDegrees)));
                const Vec3 color = m_color({0.12f, 0.5f, angle, up, true});
                const u32 one = vertex(hair, m_skull.on(d, lift), n, along, {static_cast<f32>(number) + (k ? 0.998f : 0.002f), 1.0f + clamp(t, 0.002f, 0.998f)}, color, none);
                if (!k) at = one;
            }
            if (j && !bare && hair.positions[before].y < m_wish.under) hair.indices.pushAll(before, at, before + 1), hair.indices.pushAll(before + 1, at, at + 1);
            before = at;
        }
    }
}

// A round mass for thick and curly hair, uneven and dark: the locks on it are what is seen
void Weaver::shell(const Piece& piece) {
    const bool near = m_wish.detail > 0.74f;
    const u32 columns = near ? 48 : 28, rows = near ? 12 : 8;
    Lock none;
    const f32 size = lerp(m_wish.volume, 0.12f, m_wish.flat) * lerp(1.0f, m_wish.length, 0.55f);
    for (u32 i = 0; i < columns; ++i) {
        const u32 number = min(piece.deep, 7u) * 64 + i % 64;
        u32 before = 0;
        for (u32 j = 0; j <= rows; ++j) {
            const f32 t = static_cast<f32>(j) / static_cast<f32>(rows);
            u32 at = 0;
            for (u32 k = 0; k < 2; ++k) {
                const f32 angle = static_cast<f32>((i + k) % columns) / static_cast<f32>(columns) * kTwoPi - kPi;
                const Vec3 d = hairDirection(angle, t), n = m_skull.normal(d);
                const f32 lumps = 1.0f + 0.12f * sin(d.x * 23.0f + d.z * 17.0f) * sin(d.y * 21.0f + d.x * 9.0f);
                const f32 lift = 0.003f + lerp(piece.lift[0], piece.lift[1], t) * size * lumps * smooth(0.0f, 0.22f, t + 0.04f);
                Vec3 p = m_skull.on(d, 0.0f) + normalize(n + d * 1.5f) * lift;
                keepOut(p, n, true);
                const u32 one = vertex(hair, p, normalize(n + d), normalize(across(Vec3{0, -1, 0.01f}, n)), {static_cast<f32>(number) + (k ? 0.998f : 0.002f), 4.0f + clamp(t * 0.9f + 0.08f, 0.002f, 0.998f)}, m_color({0.4f, 0.5f, angle, t, false}), none);
                if (!k) at = one;
            }
            if (j && hair.positions[before].y < m_wish.under) hair.indices.pushAll(before, at, before + 1), hair.indices.pushAll(before + 1, at, at + 1);
            before = at;
        }
    }
}

// About how many triangles it will be: long, dense and curly at once would be far too many, so there are fewer locks then
f32 Weaver::braided(const Style& style) const {
    f32 all = 0.0f;
    for (const Piece& piece : style.pieces) {
        if (piece.what == Piece::What::Rows) all += static_cast<f32>(piece.count) * 640.0f;
        if (piece.what == Piece::What::Braid) all += (piece.twin ? 2.0f : 1.0f) * (piece.radius < 0.0125f ? 640.0f : 1500.0f);
    }
    return m_wish.detail > 0.74f ? all : all * 0.3f;
}

f32 Weaver::weight(const Style& style) const {
    f32 all = 0.0f;
    for (const Piece& piece : style.pieces) {
        if (piece.what == Piece::What::Tail) all += static_cast<f32>(piece.count) * (piece.twin ? 2.0f : 1.0f) * m_wish.count * static_cast<f32>(pointsFor(piece, piece.length[0] * m_wish.length) - 1) * 4.0f;
        if ((piece.what != Piece::What::Locks && piece.what != Piece::What::Part) || (piece.loose && m_wish.detail <= 0.74f)) continue;
        const f32 falls = 0.02f + (1.72f - piece.bottom) * m_wish.length * 1.2f;
        const f32 meters = piece.gathered ? 0.12f : piece.bottom > 0.0f ? falls : 0.5f * (piece.length[0] + piece.length[1]) * m_wish.length;
        const f32 count = piece.what == Piece::What::Part ? static_cast<f32>(piece.count) * 2.0f : static_cast<f32>(piece.count * piece.rowCount) * 0.83f;
        all += count * m_wish.count * static_cast<f32>(pointsFor(piece, meters) - 1) * (piece.rope ? 10.0f : piece.loose || piece.deep > 2 ? 2.0f : m_wish.detail > 1.4f && piece.deep == 0 && meters > 0.1f ? 6.0f : 4.0f);
    }
    return all;
}

void Weaver::weave(const Style& style) {
    const bool near = m_wish.detail > 0.74f;
    const f32 most = near ? max((m_wish.detail > 1.4f ? 10300.0f * m_wish.budget : 8200.0f) - max(braided(style) - 1000.0f, 0.0f), 4200.0f) : max(4600.0f - braided(style), 2200.0f); // of the locks alone: braids are as many as they are
    if (const f32 much = weight(style); much > most) m_wish.count *= most / much, m_wish.width *= pow(much / most, near ? 0.4f : 0.6f);
    scalp(style);
    for (const Piece& piece : style.pieces) {
        if (piece.loose && !near) { // in a crowd nobody sees single hairs, but what hangs beside a face is missed: there it is one thin lock
            if (piece.guard > 40.0f || piece.what != Piece::What::Locks) continue;
            Piece one = piece;
            one.loose = false, one.count = max(piece.count / 2, 2u), one.width[0] = one.width[1] = 0.009f, one.tip = 0.2f;
            locks(style, one);
            continue;
        }
        switch (piece.what) {
            case Piece::What::Locks:
            case Piece::What::Part: locks(style, piece); break;
            case Piece::What::Tail:
            case Piece::What::Braid:
                for (i32 side = piece.twin ? -1 : 1; side <= 1; side += 2) tail(piece, static_cast<f32>(side));
                break;
            case Piece::What::Bun:
                for (i32 side = piece.twin ? -1 : 1; side <= 1; side += 2) bun(piece, static_cast<f32>(side));
                break;
            case Piece::What::Ring: around(piece); break;
            case Piece::What::Rows: rows(style, piece); break;
            case Piece::What::Shell: shell(piece); break;
            case Piece::What::Beard: beard(piece); break;
            case Piece::What::Mustache: mustache(piece); break;
            case Piece::What::Patch: patch(piece); break;
        }
    }
}

} // namespace nt::packs::models::hair
