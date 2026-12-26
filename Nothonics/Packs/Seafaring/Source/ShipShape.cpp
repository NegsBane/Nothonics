#include "ShipShape.h"

#include <Nothonics/Geometry/Fracture.h>
#include <Nothonics/Geometry/ModelFile.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Packs/Seafaring/Looks.h>

namespace nt::packs::seafaring {

using namespace geometry;

namespace {

struct SlotName {
    const char* name;
    Stuff stuff;
};
constexpr SlotName kSlots[] = {
    {"hull", kHull}, {"bottom", kBottom}, {"stripe", kBand}, {"deck", kDeck}, {"timber", kTimber}, {"dark", kDark}, {"metal", kGold}, {"trim", kGold},
    {"glass", kGlass}, {"split", kSplit}, {"paint", kPaint}, {"figure", kFigure}, {"patch", kPatch},
};

StringView before(StringView text, const char* mark) {
    const usize at = text.find(mark);
    return at == StringView::kNotFound ? text : text.substr(0, static_cast<u32>(at));
}

// The number of a material of a file in the list of the whole ship
u32 lookOf(StringView named, ShipShape& out) {
    ShipShape::Look look;
    const StringView surface = before(named, "@"), slot = surface.size() < named.size() ? named.substr(surface.size() + 1) : StringView();
    look.surface = String(surface), look.cloth = slot == "cloth", look.sail = slot == "sail";
    for (const SlotName& known : kSlots) {
        if (slot == known.name) look.stuff = known.stuff;
    }
    if (surface == "Iron") look.stuff = kIron;
    if (surface == "Rope") look.stuff = kRope;
    if (look.stuff == kBand) return kBand; // it is painted by the program
    if (look.stuff < kStuffs) {
        ShipShape::Look& first = out.looks[look.stuff];
        if (first.surface.empty()) first = look;
        if (first.surface == look.surface) return look.stuff;
    }
    for (u32 i = kStuffs; i < out.looks.size(); ++i) {
        const ShipShape::Look& known = out.looks[i];
        if (known.surface == look.surface && known.stuff == look.stuff && known.cloth == look.cloth && known.sail == look.sail) return i;
    }
    out.looks.push(move(look));
    return out.looks.size() - 1;
}

bool numberAfter(StringView name, StringView start, u32& number) {
    if (!name.startsWith(start) || name.size() == start.size()) return false;
    number = 0;
    u32 i = start.size();
    for (; i < name.size() && name[i] >= '0' && name[i] <= '9'; ++i) number = number * 10 + static_cast<u32>(name[i] - '0');
    return i > start.size() && i < name.size() && name[i] == '_';
}

} // namespace

bool readShip(Span<const ModelData> files, ShipShape& out) {
    ShipParts parts;
    buildShip(parts, out.plan);
    out.looks.clear(), out.looks.resize(kStuffs);
    for (u32 i = 0; i < kStuffs; ++i) out.looks[i].stuff = i;
    for (const ModelData& file : files) {
        Array<u32> looks;
        for (const MaterialInfo& material : file.materials) looks.push(lookOf(material.name.view(), out));
        for (u32 n = 0; n < file.nodes.size(); ++n) {
            const NodeInfo& node = file.nodes[n];
            const StringView name = node.name.view();
            const Mat4 place = file.worldMatrix(static_cast<i32>(n));
            if (node.mesh < 0) {
                if (name.startsWith("light")) out.lights.push(place.columns[3].xyz());
                continue;
            }
            Mesh mesh = file.meshes[static_cast<u32>(node.mesh)];
            mesh.submeshes = mesh.resolvedSubmeshes();
            for (Submesh& s : mesh.submeshes) {
                s.material = s.material < looks.size() ? looks[s.material] : kTimber;
                if (s.material != kBand || mesh.uvs.empty()) continue;
                // Meters up and along the ship become the picture of paintStripe. No other material shares these vertices
                Array<bool> done;
                done.resize(mesh.uvs.size());
                for (u32 i = s.firstIndex; i < s.firstIndex + s.indexCount; ++i) {
                    const u32 v = mesh.indices[i];
                    if (done[v]) continue;
                    done[v] = true;
                    const Vec2 uv = mesh.uvs[v];
                    mesh.uvs[v] = {(1.0f - uv.y) / kStripeLength, uv.x / kStripeHeight};
                }
            }
            u32 part = 0;
            if (numberAfter(name, "p", part)) {
                if (part >= parts.meshes.size()) return false;
                mesh.transform(place);
                *parts.meshes[part] = move(mesh);
                ++out.replaced;
                continue;
            }
            // Yards and all that turns stand where they turn; the rest is in the ship's own space
            mesh.transform(place);
            ShipShape::Piece& piece = out.pieces.emplace();
            piece.name = node.name, piece.mesh = move(mesh);
            geometry::mergeSubmeshes(piece.mesh);
            geometry::makeModelLods(piece.mesh, piece.lods);
        }
    }
    Fracture broken;
    Mesh whole;
    return out.replaced > 0 && assembleFracture(parts.parts.span(), {}, 0.03f, broken, &whole) && out.model.prepare(move(broken), move(whole));
}

} // namespace nt::packs::seafaring
