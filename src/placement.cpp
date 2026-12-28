#include "placement.h"

#include <algorithm>
#include <cmath>
#include <numeric>

namespace bls {
namespace {

constexpr float kTouch = 4.0f;  // cases this close count as touching: the levels leave small gaps and overlaps
constexpr float kCorner = 8.0f; // corners this close to the lowest one carry it too: a case settles a little askew
constexpr float kAtEdge = 5.0f; // this close to its railing a case is there: the physics has settled it
constexpr float kFlat = 0.966f; // cosine of 15 degrees: tilted by more than this, a case leans on something

Vec operator+(Vec a, Vec b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
Vec operator-(Vec a, Vec b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
Vec operator*(Vec a, float s) { return {a.x * s, a.y * s, a.z * s}; }
float dot(Vec a, Vec b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
Vec cross(Vec a, Vec b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }

struct Axes {
    Vec x, y, z;
};

Axes axes(Rot r) {
    const float unit = 6.28318530718f / 65536.0f;
    const float sp = std::sin(r.pitch * unit), cp = std::cos(r.pitch * unit);
    const float sy = std::sin(r.yaw * unit), cy = std::cos(r.yaw * unit);
    const float sr = std::sin(r.roll * unit), cr = std::cos(r.roll * unit);
    return {{cp * cy, cp * sy, sp},
            {sr * sp * cy - cr * sy, sr * sp * sy + cr * cy, -sr * cp},
            {-(cr * sp * cy + sr * sy), cy * sr - cr * sp * sy, cr * cp}};
}

struct Box {
    Vec centre;
    Vec half[3]; // the box's half edges in the world
    Vec foot;    // the middle of its lowest corners
    float top;
    float farY;
    Vec lean; // for a leaning case, level, from the foot to as far as the case reaches over
};

Box boxOf(const Case& c) {
    const Axes a = axes(c.rotation);
    const Vec size = (c.boxMax - c.boxMin) * (0.5f * c.scale);
    Box box{toWorld(c, (c.boxMin + c.boxMax) * 0.5f), {a.x * size.x, a.y * size.y, a.z * size.z}, {}, 0, 0, {}};
    Vec corners[8];
    for (int i = 0; i < 8; ++i)
        corners[i] = box.centre + box.half[0] * (i & 1 ? 1.0f : -1.0f) + box.half[1] * (i & 2 ? 1.0f : -1.0f) +
                     box.half[2] * (i & 4 ? 1.0f : -1.0f);
    float low = corners[0].z;
    box.top = low;
    box.farY = corners[0].y;
    for (const Vec& v : corners) {
        low = std::min(low, v.z);
        box.top = std::max(box.top, v.z);
        box.farY = std::max(box.farY, v.y);
    }
    int carrying = 0;
    for (const Vec& v : corners)
        if (v.z <= low + kCorner) {
            box.foot = box.foot + v;
            ++carrying;
        }
    box.foot = box.foot * (1.0f / carrying);
    box.foot.z = low;

    Vec over = box.centre - box.foot;
    over.z = 0;
    const float length = std::sqrt(dot(over, over));
    if (std::max({std::fabs(a.x.z), std::fabs(a.y.z), std::fabs(a.z.z)}) < kFlat && length > 1.0f) {
        over = over * (1.0f / length);
        float reach = 0;
        for (const Vec& v : corners) reach = std::max(reach, dot(v - box.foot, over));
        box.lean = over * reach;
    }
    return box;
}

// Separating axes of two boxes.
bool touch(const Box& a, const Box& b) {
    Vec lines[15];
    int n = 0;
    for (const Vec& h : a.half) lines[n++] = h;
    for (const Vec& h : b.half) lines[n++] = h;
    for (const Vec& g : a.half)
        for (const Vec& h : b.half) lines[n++] = cross(g, h);
    const Vec between = b.centre - a.centre;
    for (const Vec& line : lines) {
        const float length = std::sqrt(dot(line, line));
        if (length < 1e-3f) continue; // parallel edges
        float reach = kTouch * length;
        for (const Vec& h : a.half) reach += std::fabs(dot(h, line));
        for (const Vec& h : b.half) reach += std::fabs(dot(h, line));
        if (std::fabs(dot(between, line)) > reach) return false;
    }
    return true;
}

} // namespace

Vec toWorld(const Case& c, Vec local) {
    const Axes a = axes(c.rotation);
    return c.location + (a.x * local.x + a.y * local.y + a.z * local.z) * c.scale;
}

std::vector<Placed> resize(const std::vector<Case>& cases) {
    std::vector<Box> boxes;
    for (const Case& c : cases) boxes.push_back(boxOf(c));

    // From the bottom up, so that what carries a case is placed before the case.
    std::vector<size_t> order(cases.size());
    std::iota(order.begin(), order.end(), size_t{0});
    std::sort(order.begin(), order.end(), [&](size_t a, size_t b) { return boxes[a].foot.z < boxes[b].foot.z; });

    std::vector<Placed> placed(cases.size());
    const auto factor = [&](size_t i) { return placed[i].scale / cases[i].scale; };
    for (size_t at = 0; at < order.size(); ++at) {
        const size_t i = order[at];
        size_t under = i;
        for (size_t k = 0; k < at; ++k) {
            const size_t j = order[k];
            const float middle = (boxes[j].foot.z + boxes[j].top) * 0.5f;
            if (boxes[i].foot.z < middle || !touch(boxes[i], boxes[j])) continue; // beside it, not on it
            if (under == i || boxes[j].top > boxes[under].top) under = j;
        }
        placed[i].scale = cases[i].target;
        Vec foot = boxes[i].foot;
        if (cases[i].settles) {
            placed[i].location = boxes[i].centre + (cases[i].location - boxes[i].centre) * factor(i);
            continue;
        }
        if (under != i)
            foot = placed[under].location + (foot - cases[under].location) * factor(under);
        else
            foot = foot + boxes[i].lean * (1.0f - factor(i)); // up to what it leans on
        placed[i].location = foot + (cases[i].location - boxes[i].foot) * factor(i);
        if (cases[i].edgeY == kNoEdge) continue;
        Case there = cases[i];
        there.location = placed[i].location;
        there.scale = placed[i].scale;
        const float shift = cases[i].edgeY - boxOf(there).farY;
        if (std::fabs(shift) >= kAtEdge) placed[i].location.y += shift;
    }
    return placed;
}

Placed resizeOnWall(const Case& machine) {
    const Vec held{(machine.boxMin.x + machine.boxMax.x) * 0.5f, machine.boxMax.y, machine.boxMin.z};
    Case placed = machine;
    placed.scale = machine.target;
    placed.location = machine.location + toWorld(machine, held) - toWorld(placed, held);
    return {placed.location, placed.scale};
}

} // namespace bls
