#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Navigation/Grid.h>
#include <Nothonics/Navigation/NavWorld.h>

namespace nt::navigation {
namespace {

constexpr i32 kStepX[8] = {1, 0, -1, 0, 1, -1, -1, 1}, kStepY[8] = {0, 1, 0, -1, 1, 1, -1, -1};
// Costs are whole numbers, so that every computer finds the same way: 1 is 1000.
constexpr u32 kStraight = 1000, kDiagonal = 1414;

// The cost of standing there; kBlocked if a part of the character would not.
u32 costAt(const GridMap& map, Vec2i cell, u32 size) {
    if (size <= 1) return map.cost(cell);
    u32 most = 0;
    for (u32 y = 0; y < size; ++y) {
        for (u32 x = 0; x < size; ++x) {
            const u32 cost = map.cost({cell.x + static_cast<i32>(x), cell.y + static_cast<i32>(y)});
            if (cost == GridMap::kBlocked) return GridMap::kBlocked;
            most = max(most, cost);
        }
    }
    return most;
}

// 0 if the step cannot be made.
u32 stepCost(const GridMap& map, Vec2i from, u32 direction, const GridPathOptions& options) {
    const u32 cost = costAt(map, {from.x + kStepX[direction], from.y + kStepY[direction]}, options.size);
    if (cost == GridMap::kBlocked) return 0;
    if (direction < 4) return cost * kStraight;
    const bool a = costAt(map, {from.x + kStepX[direction], from.y}, options.size) != GridMap::kBlocked, b = costAt(map, {from.x, from.y + kStepY[direction]}, options.size) != GridMap::kBlocked;
    if (options.cutCorners ? !a && !b : !a || !b) return 0;
    return cost * kDiagonal;
}

// At least what is left, if every cell costs 1.
u32 estimate(Vec2i from, Vec2i to, bool diagonal) {
    const u32 x = static_cast<u32>(abs(from.x - to.x)), y = static_cast<u32>(abs(from.y - to.y));
    return diagonal ? min(x, y) * kDiagonal + (max(x, y) - min(x, y)) * kStraight : (x + y) * kStraight;
}

template <typename Entry, typename Before>
void pushHeap(Array<Entry>& heap, const Entry& entry, Before before) {
    u32 at = heap.size();
    heap.push(entry);
    while (at > 0) {
        const u32 parent = (at - 1) / 2;
        if (!before(entry, heap[parent])) break;
        heap[at] = heap[parent];
        at = parent;
    }
    heap[at] = entry;
}
template <typename Entry, typename Before>
Entry popHeap(Array<Entry>& heap, Before before) {
    const Entry top = heap[0], last = heap.back();
    heap.pop();
    u32 at = 0;
    const u32 count = heap.size();
    for (u32 child = 1; child < count; child = 2 * at + 1) {
        if (child + 1 < count && before(heap[child + 1], heap[child])) ++child;
        if (!before(heap[child], last)) break;
        heap[at] = heap[child];
        at = child;
    }
    if (count > 0) heap[at] = last;
    return top;
}

} // namespace

void GridMap::resize(u32 width, u32 height, u8 cost) {
    NT_ASSERT(width <= 32768 && height <= 32768, "a grid has at most 32768 cells along a side");
    m_width = width;
    m_height = height;
    m_costs.clear();
    m_costs.resize(width * height);
    for (u8& c : m_costs) c = cost;
    ++m_revision;
}

void GridMap::setCost(Vec2i cell, u8 cost) {
    if (!contains(cell)) return;
    m_costs[indexOf(cell)] = cost;
    ++m_revision;
}

void GridMap::fill(Vec2i first, Vec2i last, u8 cost) {
    for (i32 y = max(first.y, 0); y <= min(last.y, static_cast<i32>(m_height) - 1); ++y) {
        for (i32 x = max(first.x, 0); x <= min(last.x, static_cast<i32>(m_width) - 1); ++x) m_costs[indexOf({x, y})] = cost;
    }
    ++m_revision;
}

// --- Paths --------------------------------------------------------------------------------------------------

bool GridPathFinder::find(const GridMap& map, Vec2i from, Vec2i to, Array<Vec2i>& path, const GridPathOptions& options) {
    path.clear();
    if (costAt(map, from, options.size) == GridMap::kBlocked) return false;
    const u32 cells = map.width() * map.height();
    if (m_stamps.size() < cells) {
        m_stamps.resize(cells);
        m_costs.resize(cells);
        m_parents.resize(cells);
    }
    if (++m_stamp == 0) {
        for (u32& stamp : m_stamps) stamp = 0;
        m_stamp = 1;
    }
    // Of ways that look as good, the one that is nearer to its end goes first.
    const auto before = [](const Entry& a, const Entry& b) { return a.total != b.total ? a.total < b.total : a.left != b.left ? a.left < b.left : a.cell < b.cell; };
    const u32 start = map.indexOf(from);
    m_heap.clear();
    m_stamps[start] = m_stamp;
    m_costs[start] = 0;
    m_parents[start] = start;
    pushHeap(m_heap, {estimate(from, to, options.diagonal), estimate(from, to, options.diagonal), start}, before);
    u32 best = start, bestLeft = ~0u, looked = 0;
    bool found = false;
    while (!m_heap.empty() && looked < options.maxCells) {
        const Entry entry = popHeap(m_heap, before);
        const Vec2i cell = map.cellOf(entry.cell);
        if (entry.total - entry.left > m_costs[entry.cell]) continue; // a better way came later
        ++looked;
        if (entry.left < bestLeft) best = entry.cell, bestLeft = entry.left;
        if (cell == to) {
            found = true;
            break;
        }
        for (u32 d = 0; d < (options.diagonal ? 8u : 4u); ++d) {
            const u32 step = stepCost(map, cell, d, options);
            if (step == 0) continue;
            const Vec2i next{cell.x + kStepX[d], cell.y + kStepY[d]};
            const u32 index = map.indexOf(next), cost = m_costs[entry.cell] + step;
            if (m_stamps[index] == m_stamp && m_costs[index] <= cost) continue;
            m_stamps[index] = m_stamp;
            m_costs[index] = cost;
            m_parents[index] = entry.cell;
            const u32 left = estimate(next, to, options.diagonal);
            pushHeap(m_heap, {cost + left, left, index}, before);
        }
    }
    for (u32 at = best;; at = m_parents[at]) {
        path.push(map.cellOf(at));
        if (at == start) break;
    }
    for (u32 i = 0; i < path.size() / 2; ++i) swap(path[i], path[path.size() - 1 - i]);
    return found;
}

bool gridLineOfSight(const GridMap& map, Vec2i from, Vec2i to, u32 size) {
    // Every cell that the line touches. At a corner of four cells, both beside it must be free.
    const u32 cost = costAt(map, from, size);
    if (cost == GridMap::kBlocked) return false;
    const i32 dx = abs(to.x - from.x), dy = abs(to.y - from.y), sx = to.x > from.x ? 1 : -1, sy = to.y > from.y ? 1 : -1;
    Vec2i cell = from;
    i64 error = static_cast<i64>(dx) - dy;
    for (i32 left = dx + dy; left > 0; --left) {
        if (error == 0) {
            if (costAt(map, {cell.x + sx, cell.y}, size) != cost || costAt(map, {cell.x, cell.y + sy}, size) != cost) return false;
            cell.x += sx, cell.y += sy;
            error += 2 * (static_cast<i64>(dx) - dy);
            --left;
        } else if (error > 0) {
            cell.x += sx;
            error -= 2ll * dy;
        } else {
            cell.y += sy;
            error += 2ll * dx;
        }
        if (costAt(map, cell, size) != cost) return false;
    }
    return true;
}

void smoothGridPath(const GridMap& map, Array<Vec2i>& path, u32 size) {
    if (path.size() < 3) return;
    u32 kept = 1;
    for (u32 at = 0; at + 1 < path.size();) {
        u32 next = at + 1;
        // The first cell that cannot be seen ends it: what is behind can seldom be.
        while (next + 1 < path.size() && gridLineOfSight(map, path[at], path[next + 1], size)) ++next;
        path[kept++] = path[next];
        at = next;
    }
    path.resize(kept);
}

// --- Flow fields --------------------------------------------------------------------------------------------

void FlowField::build(const GridMap& map, Span<const Vec2i> goals, const GridPathOptions& options) {
    m_width = map.width();
    m_height = map.height();
    m_options = options;
    struct Entry {
        u32 cost, cell;
    };
    const auto before = [](const Entry& a, const Entry& b) { return a.cost != b.cost ? a.cost < b.cost : a.cell < b.cell; };
    const u32 cells = m_width * m_height;
    Array<Entry> heap;
    Array<u32> costs;
    costs.resize(cells);
    m_next.clear();
    m_next.resize(cells);
    for (u32 i = 0; i < cells; ++i) costs[i] = ~0u, m_next[i] = 8;
    for (const Vec2i goal : goals) {
        if (costAt(map, goal, options.size) == GridMap::kBlocked || costs[map.indexOf(goal)] == 0) continue;
        costs[map.indexOf(goal)] = 0;
        pushHeap(heap, {0, map.indexOf(goal)}, before);
    }
    while (!heap.empty()) {
        const Entry entry = popHeap(heap, before);
        if (entry.cost > costs[entry.cell]) continue;
        const Vec2i cell = map.cellOf(entry.cell);
        const u32 here = costAt(map, cell, options.size);
        for (u32 d = 0; d < (options.diagonal ? 8u : 4u); ++d) {
            // Characters walk the other way: they come onto this cell.
            const Vec2i from{cell.x + kStepX[d], cell.y + kStepY[d]};
            if (stepCost(map, cell, d, options) == 0) continue;
            const u32 cost = entry.cost + here * (d < 4 ? kStraight : kDiagonal), index = map.indexOf(from);
            if (cost >= costs[index]) continue;
            costs[index] = cost;
            m_next[index] = static_cast<u8>(d < 4 ? (d + 2) & 3 : 4 + ((d - 4 + 2) & 3));
            pushHeap(heap, {cost, index}, before);
        }
    }
    m_distances.clear();
    for (const u32 cost : costs) m_distances.push(cost == ~0u ? kUnreachable : static_cast<f32>(cost) / static_cast<f32>(kStraight));
}

f32 FlowField::distance(Vec2i cell) const {
    if (cell.x < 0 || cell.y < 0 || static_cast<u32>(cell.x) >= m_width || static_cast<u32>(cell.y) >= m_height) return kUnreachable;
    return m_distances[static_cast<u32>(cell.y) * m_width + static_cast<u32>(cell.x)];
}

Vec2i FlowField::next(Vec2i cell) const {
    if (distance(cell) >= kUnreachable) return cell;
    const u8 direction = m_next[static_cast<u32>(cell.y) * m_width + static_cast<u32>(cell.x)];
    return direction > 7 ? cell : Vec2i{cell.x + kStepX[direction], cell.y + kStepY[direction]};
}

Vec2 FlowField::slope(Vec2i cell) const {
    // In the open, straight down from the higher distances. Beside something, along the steps: they do not cut corners.
    const f32 here = distance(cell);
    if (here >= kUnreachable || here == 0.0f) return {};
    bool open = true;
    for (u32 d = 0; d < 8 && open; ++d) open = distance({cell.x + kStepX[d], cell.y + kStepY[d]}) < kUnreachable;
    const Vec2 down{distance({cell.x - 1, cell.y}) - distance({cell.x + 1, cell.y}), distance({cell.x, cell.y - 1}) - distance({cell.x, cell.y + 1})};
    if (open && lengthSquared(down) > 0.25f) return down / length(down);
    const Vec2i to = next(cell);
    const Vec2 step{static_cast<f32>(to.x - cell.x), static_cast<f32>(to.y - cell.y)};
    return lengthSquared(step) > 0.0f ? step / length(step) : Vec2{};
}

Vec2 FlowField::direction(Vec2 position) const {
    const Vec2i own{static_cast<i32>(floor(position.x)), static_cast<i32>(floor(position.y))};
    const f32 px = position.x - 0.5f, py = position.y - 0.5f, x = floor(px), y = floor(py), tx = px - x, ty = py - y;
    if (distance(own) >= kUnreachable) return {};
    Vec2 sum{};
    for (u32 i = 0; i < 4; ++i) {
        const Vec2i cell{static_cast<i32>(x) + static_cast<i32>(i & 1), static_cast<i32>(y) + static_cast<i32>(i >> 1)};
        if (distance(cell) >= kUnreachable) { // beside something: to the middle of the next cell, which touches nothing
            const Vec2i to = next(own);
            const Vec2 way = Vec2{static_cast<f32>(to.x) + 0.5f, static_cast<f32>(to.y) + 0.5f} - position;
            return to == own || lengthSquared(way) < 1e-8f ? Vec2{} : normalize(way);
        }
        sum += slope(cell) * (((i & 1) != 0 ? tx : 1.0f - tx) * ((i >> 1) != 0 ? ty : 1.0f - ty));
    }
    const f32 size = length(sum);
    if (size > 0.1f) return sum / size;
    return slope(own); // the cells around do not agree
}

// ------------------------------------------------------------------------------------------------------------

GridMap gridFromWorld(const NavWorld& world, const Aabb& box, f32 cellSize) {
    const Vec3 size = box.size();
    GridMap map(static_cast<u32>(clamp(ceil(size.x / cellSize), 1.0f, 32768.0f)), static_cast<u32>(clamp(ceil(size.z / cellSize), 1.0f, 32768.0f)), GridMap::kBlocked);
    const f32 middle = box.center().y;
    Array<f32> heights;
    heights.resize(map.width() * map.height());
    for (f32& h : heights) h = kMaxF32;
    const NavFilter filter;
    for (u32 t = 0; t < world.tileCount(); ++t) {
        const NavMesh* tile = world.tile(t);
        if (!tile) continue;
        for (u32 i = 0; i < tile->polygons().size(); ++i) {
            const u32 polygon = NavWorld::polygonAt(t, i), count = world.cornerCount(polygon);
            Aabb around = Aabb::empty();
            for (u32 c = 0; c < count; ++c) around.expand(world.corner(polygon, c));
            const auto cellAt = [&](f32 v, f32 low, u32 cells) { return static_cast<i32>(clamp(floor((v - low) / cellSize), 0.0f, static_cast<f32>(cells - 1))); };
            if (around.max.x < box.min.x || around.min.x > box.max.x || around.max.z < box.min.z || around.min.z > box.max.z) continue;
            for (i32 y = cellAt(around.min.z, box.min.z, map.height()); y <= cellAt(around.max.z, box.min.z, map.height()); ++y) {
                for (i32 x = cellAt(around.min.x, box.min.x, map.width()); x <= cellAt(around.max.x, box.min.x, map.width()); ++x) {
                    const Vec3 p{box.min.x + (static_cast<f32>(x) + 0.5f) * cellSize, 0.0f, box.min.z + (static_cast<f32>(y) + 0.5f) * cellSize};
                    bool inside = true;
                    for (u32 c = 0; c < count && inside; ++c) {
                        const Vec3 a = world.corner(polygon, c), b = world.corner(polygon, c + 1);
                        inside = (b.z - a.z) * (p.x - a.x) - (b.x - a.x) * (p.z - a.z) >= 0.0f;
                    }
                    if (!inside) continue;
                    const f32 height = world.heightAt(polygon, p);
                    if (height < box.min.y || height > box.max.y || abs(height - middle) >= abs(heights[map.indexOf({x, y})] - middle)) continue;
                    heights[map.indexOf({x, y})] = height;
                    map.setCost({x, y}, static_cast<u8>(clamp(world.cost(polygon, filter) + 0.5f, 1.0f, 255.0f)));
                }
            }
        }
    }
    return map;
}

} // namespace nt::navigation
