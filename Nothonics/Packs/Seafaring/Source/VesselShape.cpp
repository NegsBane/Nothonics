#include "ShipShape.h"

#include <Nothonics/Core/Log.h>
#include <Nothonics/Geometry/Fracture.h>
#include <Nothonics/Geometry/ModelFile.h>
#include <Nothonics/Math/Scalar.h>

// The smaller vessels, from their files alone: Models/Blender/VesselKit.py says what the names in them mean.

namespace nt::packs::seafaring {

using namespace geometry;

const char* shipName(ShipKind kind) {
    static constexpr const char* kNames[] = {"GreatShip", "FishingBoat", "Cog", "Unireme", "Bireme", "RowBoat", "Canoe"};
    return kNames[min(static_cast<u32>(kind), static_cast<u32>(ShipKind::Count) - 1)];
}

f32 HullTable::at(f32 y, f32 z) const {
    if (half.empty() || y < box.min.y || z < box.min.z || z > box.max.z) return 0.0f;
    const f32 up = saturate((y - box.min.y) / (box.max.y - box.min.y)) * (kUp - 1), along = (z - box.min.z) / (box.max.z - box.min.z) * (kAlong - 1);
    const u32 row = min(static_cast<u32>(up), kUp - 2), column = min(static_cast<u32>(along), kAlong - 2);
    const f32 u = up - static_cast<f32>(row), v = along - static_cast<f32>(column);
    const f32* const p = half.data() + row * kAlong + column;
    return lerp(lerp(p[0], p[1], v), lerp(p[kAlong], p[kAlong + 1], v), u);
}

u32 ShipPlan::deckOf(f32 y) const {
    u32 at = 0;
    for (u32 i = 0; i < floors.size(); ++i) {
        // Halfway up a stair one belongs to the upper deck
        const f32 above = i ? floors[i - 1] : deck;
        if (y < (above + floors[i]) * 0.5f) at = i + 1;
    }
    return at;
}

f32 ShipPlan::width(f32 y, f32 z) const { return kind == ShipKind::GreatShip ? hullWidth(y, z) : table.at(y, z); }

namespace {

constexpr f32 kSides[] = {-1.0f, 1.0f};

bool measure(const Mesh& hull, HullTable& out) {
    out.box = hull.bounds();
    out.half.clear(), out.half.resize(HullTable::kUp * HullTable::kAlong);
    const Vec3 size = out.box.max - out.box.min;
    if (size.y < 0.1f || size.z < 0.1f) return false;
    const auto row = [&](f32 y) { return (y - out.box.min.y) / size.y * (HullTable::kUp - 1); };
    const auto column = [&](f32 z) { return (z - out.box.min.z) / size.z * (HullTable::kAlong - 1); };
    // Each triangle of the right side leaves its width at all places that it covers, seen from the side
    for (u32 i = 0; i + 2 < hull.indices.size(); i += 3) {
        const Vec3 a = hull.positions[hull.indices[i]], b = hull.positions[hull.indices[i + 1]], c = hull.positions[hull.indices[i + 2]];
        if (max(a.x, max(b.x, c.x)) <= 0.0f) continue;
        const Vec2 pa{column(a.z), row(a.y)}, pb{column(b.z), row(b.y)}, pc{column(c.z), row(c.y)};
        const f32 area = (pb.x - pa.x) * (pc.y - pa.y) - (pc.x - pa.x) * (pb.y - pa.y);
        if (abs(area) < 1e-7f) continue;
        const u32 x0 = static_cast<u32>(max(0.0f, floor(min(pa.x, min(pb.x, pc.x))))), x1 = min(static_cast<u32>(max(0.0f, ceil(max(pa.x, max(pb.x, pc.x))))), HullTable::kAlong - 1);
        const u32 y0 = static_cast<u32>(max(0.0f, floor(min(pa.y, min(pb.y, pc.y))))), y1 = min(static_cast<u32>(max(0.0f, ceil(max(pa.y, max(pb.y, pc.y))))), HullTable::kUp - 1);
        for (u32 y = y0; y <= y1; ++y) {
            for (u32 x = x0; x <= x1; ++x) {
                const Vec2 p{static_cast<f32>(x), static_cast<f32>(y)};
                const f32 v = ((p.x - pa.x) * (pc.y - pa.y) - (pc.x - pa.x) * (p.y - pa.y)) / area, w = ((pb.x - pa.x) * (p.y - pa.y) - (p.x - pa.x) * (pb.y - pa.y)) / area;
                if (v < -1e-3f || w < -1e-3f || v + w > 1.001f) continue;
                f32& half = out.half[y * HullTable::kAlong + x];
                half = max(half, a.x + (b.x - a.x) * v + (c.x - a.x) * w);
            }
        }
    }
    // The edge is lower in the middle than at the ends: above it the hull is as wide as there
    for (u32 y = 1; y < HullTable::kUp; ++y) {
        for (u32 x = 0; x < HullTable::kAlong; ++x) {
            f32& half = out.half[y * HullTable::kAlong + x];
            if (half <= 0.0f) half = out.half[(y - 1) * HullTable::kAlong + x];
        }
    }
    return true;
}

bool number(StringView name, StringView start, u32& value, StringView& rest) {
    if (!name.startsWith(start)) return false;
    u32 i = start.size();
    value = 0;
    for (; i < name.size() && name[i] >= '0' && name[i] <= '9'; ++i) value = value * 10 + static_cast<u32>(name[i] - '0');
    if (i == start.size()) return false;
    rest = i < name.size() ? name.substr(i + 1) : StringView();
    return true;
}

// How a part can be mended, how strong it is, and whether it keeps the water out: by its name
void judge(StringView what, FracturePart& part, f32& skin, ShipPlan::Repair& repair) {
    const Mesh& mesh = *part.mesh;
    repair.box = mesh.bounds();
    repair.how = ShipPlan::Mending::Yes;
    const Vec3 middle = (repair.box.min + repair.box.max) * 0.5f, size = repair.box.max - repair.box.min;
    if (what == "keel" || what == "post" || what == "foot") part.strength = what == "keel" ? 5.0f : 3.0f, repair.how = ShipPlan::Mending::No;
    else if (what == "ram") part.strength = 8.0f, repair.how = ShipPlan::Mending::No; // it is made to run into things
    else if (what == "mast" || what == "spar") part.strength = 1.4f, repair.how = ShipPlan::Mending::No;
    else if (what == "beam") part.strength = 1.5f;
    else if (what == "deck") {
        repair.how = ShipPlan::Mending::Boards;
        const bool aside = size.x > size.z; // boards lie along the ship, or from side to side
        const Vec3 x = aside ? Vec3{1, 0, 0} : Vec3{0, 0, -1};
        repair.patch = Transform{{middle.x, repair.box.max.y, middle.z}, Quat::fromMat3(Mat3::fromColumns(x, cross(Vec3{0, 1, 0}, x), {0, 1, 0})), Vec3{1.0f}};
        repair.size = {0.42f * max(size.x, size.z), 0.5f * min(size.x, size.z)};
    } else if (what == "plank") {
        skin = 0.05f, repair.how = ShipPlan::Mending::Boards, repair.inside = true;
        // From the middle of one end to that of the other, and out of the hull
        Vec3 low{}, high{};
        f32 lows = 0.0f, highs = 0.0f;
        for (const Vec3 p : mesh.positions) {
            if (p.z < repair.box.min.z + 0.12f * size.z) low += p, lows += 1.0f;
            if (p.z > repair.box.max.z - 0.12f * size.z) high += p, highs += 1.0f;
        }
        const f32 side = middle.x < 0.0f ? -1.0f : 1.0f;
        const Vec3 along = normalize(high / max(highs, 1.0f) - low / max(lows, 1.0f));
        Vec3 up{0, 0, 0}, center{};
        for (const Vec3 p : mesh.positions) center += p;
        center = center / static_cast<f32>(max(mesh.positions.size(), 1u));
        // Across the plank: where its points lie highest above the middle, seen near the middle
        for (const Vec3 p : mesh.positions) {
            const Vec3 off = p - center;
            if (abs(dot(off, along)) < 0.3f * size.z) up += off * (off.y > 0.0f ? 1.0f : -1.0f);
        }
        up -= along * dot(up, along);
        const f32 much = length(up);
        up = much > 1e-4f ? up / much : Vec3{0, 1, 0};
        Vec3 out = normalize(cross(along, up));
        if (out.x * side < 0.0f) out = -out;
        f32 most = 0.0f, across = 0.0f;
        for (const Vec3 p : mesh.positions) {
            const Vec3 off = p - center;
            if (abs(dot(off, along)) < 0.3f * size.z) most = max(most, dot(off, out)), across = max(across, abs(dot(off, up)));
        }
        const Vec3 x = normalize(cross(up, out));
        repair.patch = Transform{center + out * most, Quat::fromMat3(Mat3::fromColumns(x, cross(out, x), out)), Vec3{1.0f}};
        repair.size = {0.4f * length(high / max(highs, 1.0f) - low / max(lows, 1.0f)), min(across, 0.3f)};
    }
}

Transform placed(const Mat4& m) {
    return Transform{m.columns[3].xyz(), normalize(Quat::fromMat3(Mat3::fromColumns(m.columns[0].xyz(), m.columns[1].xyz(), m.columns[2].xyz()))), Vec3{1.0f}};
}

} // namespace

bool readVessel(ShipKind kind, Span<const ModelData> files, ShipShape& out) {
    ShipPlan& plan = out.plan;
    plan = {};
    const bool small = kind == ShipKind::RowBoat || kind == ShipKind::Canoe; // no mast, no sail and no flag
    plan.paddled = kind == ShipKind::Canoe;
    plan.kind = kind, plan.mastCount = plan.sailCount = plan.flagCount = small ? 0 : 1, plan.gunCount = plan.doorCount = 0, plan.flagMast = 0, plan.rooms = false;
    out.looks.clear(), out.looks.resize(kStuffs);
    for (u32 i = 0; i < kStuffs; ++i) out.looks[i].stuff = i;

    Array<UniquePtr<Mesh>> meshes;
    Array<String> names;
    ShipPlan::SailSpot& sail = plan.sails[0];
    Vec3 corners[4]{};
    f32 deck = 0.0f;
    u32 found = 0, oars[2] = {kMaxU32, kMaxU32};
    Mesh lines;
    const auto spot = [](Array<Vec3>& list, u32 index, Vec3 at) {
        if (list.size() <= index) list.resize(index + 1);
        list[index] = at;
    };
    for (const ModelData& file : files) {
        Array<u32> looks;
        for (const MaterialInfo& material : file.materials) looks.push(lookOf(material.name.view(), out));
        for (u32 n = 0; n < file.nodes.size(); ++n) {
            const NodeInfo& node = file.nodes[n];
            const StringView name = node.name.view();
            const Mat4 place = file.worldMatrix(static_cast<i32>(n));
            const Vec3 at = place.columns[3].xyz();
            u32 index = 0;
            StringView rest;
            if (node.mesh < 0) {
                if (name == "deck") deck = at.y;
                else if (name == "cabin") plan.cabin = at, plan.hasCabin = true;
                else if (name == "castle_a") plan.castle.foot = at;
                else if (name == "castle_b") plan.castle.top = at;
                else if (number(name, "deck", index, rest) && index > 0 && index < 4) {
                    while (plan.floors.size() < index) plan.floors.push(0.0f);
                    plan.floors[index - 1] = at.y;
                } else if (number(name, "stair", index, rest) && index < 8) {
                    while (plan.ways.size() <= index) plan.ways.emplace();
                    (rest == "a" ? plan.ways[index].top : plan.ways[index].foot) = at;
                }
                else if (name == "helm") plan.helmFeet = at;
                else if (number(name, "seat", index, rest) && index < 4) { // seat0_a: looks astern, seat1_f: ahead
                    while (plan.seats.size() <= index) plan.seats.emplace();
                    plan.seats[index].at = at, plan.seats[index].yaw = rest == "a" ? kPi : 0.0f;
                }
                else if (name.startsWith("light")) out.lights.push(at);
                else if (number(name, "sail0_", index, rest) && index < 4) corners[index] = at, ++found;
                else if (number(name, "sailon_", index, rest)) sail.part = index;
                else if (number(name, "post", index, rest)) spot(plan.posts, index, at);
                else if (number(name, "rail", index, rest)) spot(plan.boarding, index, at);
                else if (number(name, "flag", index, rest) && index < 2) plan.flags[index] = at;
                else if (number(name, "rope", index, rest) && rest.size() == 2) plan.lines.push({static_cast<u32>(rest[1] - '0') + (rest[0] == 'y' ? 4 : 0), at});
                continue;
            }
            if (number(name, "oar", index, rest)) { // all of a bank are the same
                const u32 bank = rest.empty() ? 0u : min(static_cast<u32>(rest[0] - '0'), 1u);
                plan.oars.push({at, place.columns[0].x < 0.0f ? -1.0f : 1.0f, bank});
                if (oars[bank] != kMaxU32) continue;
                oars[bank] = out.pieces.size();
            }
            Mesh mesh = file.meshes[static_cast<u32>(node.mesh)];
            if (name == "lines") {
                mesh.transform(place);
                lines = move(mesh);
                continue;
            }
            mesh.submeshes = mesh.resolvedSubmeshes();
            for (Submesh& s : mesh.submeshes) s.material = s.material < looks.size() ? looks[s.material] : kTimber;
            if (number(name, "p", index, rest)) {
                mesh.transform(place);
                while (meshes.size() <= index) meshes.emplace(), names.emplace();
                meshes[index] = makeUnique<Mesh>(move(mesh)), names[index] = String(rest);
                ++out.replaced;
                continue;
            }
            // What turns stays around its own middle; the rest is in the space of the ship
            if (name.startsWith("on") || name == "patch") mesh.transform(place);
            else if (name == "yard0") sail.pivot = at;
            else if (name == "bundle0") sail.lean = placed(place).rotation;
            else if (number(name, "rudder", index, rest)) plan.rudders.push({placed(place), 0});
            else if (number(name, "door", index, rest) || name == "door0" || name == "door1") {
                const u32 leaf = name == "door1" ? 1 : 0;
                plan.doors[leaf].hinge = at, plan.doors[leaf].side = leaf ? 1.0f : -1.0f, plan.doorCount = 2;
            } else if (number(name, "oar", index, rest)) plan.oarLength[plan.oars.back().bank] = mesh.bounds().max.x, plan.oarInside[plan.oars.back().bank] = -mesh.bounds().min.x;
            ShipShape::Piece& piece = out.pieces.emplace();
            piece.name = number(name, "oar", index, rest) ? String::format("oar%u", plan.oars.back().bank) : node.name, piece.mesh = move(mesh);
            geometry::mergeSubmeshes(piece.mesh);
            geometry::makeModelLods(piece.mesh, piece.lods);
        }
    }
    if (meshes.empty() || found != (small ? 0u : 4u) || (small && plan.seats.empty()) || !measure(lines, plan.table)) {
        NT_LOG_ERROR("Ship", "%u parts, %u corners of a sail, %u corners of a hull in %u files", meshes.size(), found, static_cast<u32>(lines.positions.size()), static_cast<u32>(files.size()));
        return false;
    }

    // --- Its parts
    Array<FracturePart> parts;
    for (u32 i = 0; i < meshes.size(); ++i) {
        if (!meshes[i]) return NT_LOG_ERROR("Ship", "part %u of %u is missing", i, meshes.size()), false;
        FracturePart part;
        part.mesh = meshes[i].get();
        f32 skin = 0.0f;
        ShipPlan::Repair repair;
        const StringView what = names[i].view();
        judge(what, part, skin, repair);
        parts.push(part), plan.skin.push(skin), plan.repairs.push(repair);
        const Aabb box = repair.box;
        if (what == "foot" && plan.masts[0].joint == 0.0f) plan.masts[0].foot = {0, deck, (box.min.z + box.max.z) * 0.5f}, plan.masts[0].joint = box.max.y, plan.masts[0].radius = 0.5f * (box.max.x - box.min.x);
        if (what == "lintel") plan.doors[(box.min.x + box.max.x) < 0.0f ? 0 : 1].part = i;
        if (what == "mast") plan.masts[0].lower = plan.masts[0].upper = i, plan.masts[0].top = box.max.y;
        if (what == "post") { // what is farthest back carries the rudder
            for (ShipPlan::Rudder& rudder : plan.rudders) {
                if (rudder.part == 0 || box.max.z > plan.repairs[rudder.part].box.max.z) rudder.part = i;
            }
        }
        if (what == "keel" && plan.oarPart == 0) plan.oarPart = i;
    }

    // --- The sail, and the places on it
    sail.mast = 0, sail.square = true, sail.columns = 13, sail.rows = 10;
    for (u32 i = 0; i < 4; ++i) sail.corners[i] = corners[i] - sail.pivot;
    sail.yard = max(sail.corners[1].x, -sail.corners[0].x) * 1.07f;
    const Aabb& box = plan.table.box;
    plan.deck = deck;
    plan.ropes = {0, small ? -100.0f : deck, plan.masts[0].foot.z + 0.72f}; // without a sail there is nobody at its ropes
    for (ShipPlan::Seat& seat : plan.seats) seat.floor = deck;
    plan.front = box.min.z - 0.8f, plan.back = box.max.z + 0.3f;
    // Over the rail where the hull is wide
    const f32 length_ = box.max.z - box.min.z, middle = (box.max.z + box.min.z) * 0.5f;
    plan.climbFront = middle - 0.27f * length_, plan.climbBack = middle + 0.2f * length_, plan.climbIn = min(1.6f, 0.45f * plan.table.at(deck, middle));

    // Dry as high as the deck, or as the edge of an open boat
    f32 low = box.min.y + 0.08f;
    const f32 high = kind == ShipKind::FishingBoat ? 0.7f : kind == ShipKind::RowBoat ? 0.38f : kind == ShipKind::Canoe ? 0.28f : deck - 0.04f;
    // (One sees where it ends, in the open boat and below the decks: it reaches into the planks, or a line of water would lie there. Its
    // rows are close where the waves are)
    if (!plan.floors.empty()) low = min(plan.floors.back() - 0.12f, -0.6f);
    const f32 heights[DrySpace::kUp] = {low, min(-0.45f, lerp(low, 0.0f, 0.5f)), 0.0f, 0.45f, max(0.9f, lerp(0.45f, high, 0.4f)), high};
    if (plan.floors.empty()) plan.dry.setHeights(low, high);
    else for (u32 row = 0; row < DrySpace::kUp; ++row) plan.dry.heights[row] = heights[row];
    plan.dry.front = box.min.z + 0.35f, plan.dry.back = box.max.z - 0.35f;
    if (!plan.floors.empty()) { // only as far as anybody comes
        f32 first = 1e9f, last = -1e9f;
        for (u32 i = 0; i < parts.size(); ++i) {
            if (!(names[i] == "wall") || plan.repairs[i].box.min.y > deck - 0.5f) continue;
            first = min(first, plan.repairs[i].box.min.z), last = max(last, plan.repairs[i].box.max.z);
        }
        if (first < last) plan.dry.front = max(plan.dry.front, first - 0.2f), plan.dry.back = min(plan.dry.back, last + 0.2f);
    }
    for (u32 row = 0; row < DrySpace::kUp; ++row) {
        const f32 y = plan.dry.heights[row], step = plan.dry.along(1) - plan.dry.along(0);
        for (u32 i = 0; i < DrySpace::kAlong; ++i) {
            // It is straight between its places, and the hull is round: wider by what would be missing in between
            const f32 z = plan.dry.along(i), here = plan.table.at(y, z);
            f32 missing = 0.0f;
            for (const f32 side : kSides) missing = max(missing, plan.table.at(y, z + side * step * 0.5f) - 0.5f * (here + plan.table.at(y, z + side * step)));
            plan.dry.half[row][i] = here > 0.02f ? here + missing + 0.02f : 0.0f;
        }
    }
    plan.rowsAlways = kind == ShipKind::Unireme || kind == ShipKind::Bireme;
    constexpr Vec2 kViews[] = {{8.0f, 2.6f}, {6.4f, 1.5f}, {8.0f, 2.2f}, {8.6f, 4.1f}, {9.6f, 4.9f}, {4.6f, 0.9f}, {4.6f, 0.9f}}; // over the ornament at a galley's stern
    plan.rooms = !plan.floors.empty();
    plan.room = kViews[static_cast<u32>(kind)].x, plan.lift = kViews[static_cast<u32>(kind)].y;
    physics::makeFloatCells(lines, 5, 14, plan.cells);

    Fracture broken;
    Mesh whole;
    const bool afloat = !plan.cells.empty(), solid = afloat && assembleFracture(parts.span(), {}, 0.03f, broken, &whole);
    if (!solid) NT_LOG_ERROR("Ship", afloat ? "One of %u parts is not closed" : "Nothing of %u parts swims", parts.size());
    return solid && out.model.prepare(move(broken), move(whole));
}

// --- How they sail ------------------------------------------------------------------------------------------------------------------

Rowing rowingOf(ShipKind kind) {
    switch (kind) {
    case ShipKind::FishingBoat: return {2.2f, 0.7f, 2.3f};
    case ShipKind::Unireme: return {5.2f, 0.9f, 1.75f};
    case ShipKind::Bireme: return {6.4f, 1.0f, 1.7f};
    case ShipKind::RowBoat: return {4.0f, 1.1f, 2.0f};
    case ShipKind::Canoe: return {4.7f, 1.3f, 1.35f};
    default: return {};
    }
}

void describeSmall(const ShipPlan& plan, physics::VesselDesc& desc) {
    desc = {};
    for (const physics::FloatCell& cell : plan.cells) desc.cells.push(cell);
    physics::divideHolds(desc.cells, plan.kind == ShipKind::FishingBoat || plan.oarsOnly() ? 1 : 3);
    desc.waterline = 0.0f;
    // She lies level: her weight is below the middle of what she displaces
    f32 volume = 0.0f, along = 0.0f;
    for (const physics::FloatCell& cell : desc.cells) {
        const f32 wet = cell.area * clamp(-cell.bottom.y, 0.0f, cell.height);
        volume += wet, along += wet * cell.bottom.z;
    }
    const f32 draft = -plan.table.box.min.y;
    desc.ballast = {0, 0, volume > 0.0f ? along / volume : 0.0f};
    if (plan.sailCount) {
        const ShipPlan::SailSpot& spot = plan.sails[0];
        physics::SailDesc sail;
        sail.center = spot.pivot + (spot.corners[0] + spot.corners[1] + spot.corners[2] + spot.corners[3]) * 0.25f;
        sail.center.x = 0.0f;
        sail.area = 0.5f * length(cross(spot.corners[1] - spot.corners[2], spot.corners[3] - spot.corners[0]));
        sail.mostAngle = 0.95f;
        desc.sails.push(sail);
    }
    // Water comes over the edge of the open boat, and through the gratings of the others
    desc.hatches.push({{0, max(plan.deck, 0.7f) + 0.15f, 0.5f}, plan.kind == ShipKind::FishingBoat ? 1.0f : plan.oarsOnly() ? 0.2f : 0.5f});
    desc.rudderAt = {0, -0.6f * draft, plan.table.box.max.z - 0.6f};
    desc.leaking = 0.15f;
    // How she answers the wind, the water and the rudder. A light boat gains speed at once and loses it as fast; the galleys are long
    // and keep their course; the cog is round, heels most and turns well
    struct Manner {
        f32 wind, heeling, fast, slow, aside, rudder, rudderSlow;
        f32 steady, damped; // see VesselDesc::steady; and how fast the water takes the swing out of her
        f32 deep; // where her weight pulls, m below the water: small hulls would follow every wave, and nobody could fight on them
    };
    constexpr Manner kManners[] = {{}, {1.0f, 0.06f, 0.016f, 0.012f, 0.5f, 0.045f, 0.15f, 0.8f, 6.0f, 1.8f}, {4.2f, 0.12f, 0.009f, 0.008f, 0.5f, 0.018f, 0.10f, 0.6f, 3.0f, 2.0f}, {5.2f, 0.05f, 0.009f, 0.007f, 0.7f, 0.013f, 0.10f, 0.65f, 3.5f, 2.4f}, {9.6f, 0.05f, 0.008f, 0.006f, 0.7f, 0.012f, 0.10f, 0.65f, 3.5f, 3.0f},
                                    {0.0f, 0.0f, 0.020f, 0.030f, 0.6f, 0.02f, 0.10f, 0.8f, 6.0f, 0.8f}, {0.0f, 0.0f, 0.016f, 0.022f, 0.6f, 0.02f, 0.10f, 0.8f, 6.0f, 0.8f}}; // these two turn by their oars
    desc.calms = plan.oarsOnly() ? 7.0f : 0.0f;
    const Manner& m = kManners[static_cast<u32>(plan.kind)];
    desc.ballast.y = -max(m.deep, draft), desc.steady = m.steady, desc.dragUpSlow = m.damped;
    desc.windPower = m.wind, desc.heeling = m.heeling, desc.dragAhead = m.fast, desc.dragAheadSlow = m.slow, desc.dragAside = m.aside, desc.rudderPower = m.rudder, desc.rudderSlow = m.rudderSlow;
}

} // namespace nt::packs::seafaring
