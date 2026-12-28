// Where shrunk suitcases end up. The boxes are the game's own meshes, the places are from its levels.
#include "map_scale.h"
#include "placement.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace {

using bls::Case;
using bls::Placed;
using bls::Vec;

int failures = 0;

void check(bool ok, const char* what) {
    if (!ok) {
        std::printf("FAIL: %s\n", what);
        ++failures;
    }
}

// Every case to the scale the plugin would choose: `target`, or its own when that is smaller.
std::vector<Placed> shrink(std::vector<Case> cases, float target) {
    for (Case& c : cases) c.target = std::min(c.scale, target);
    return bls::resize(cases);
}

bool near(float a, float b, float slack = 0.1f) { return std::fabs(a - b) <= slack; }

constexpr Vec kGreenMin{-70.95f, -63.4f, -47.7f}, kGreenMax{70.95f, 63.4f, -0.24f};
constexpr Vec kPlaidMin{-82.8f, -65.2f, -46.2f}, kPlaidMax{82.8f, 76.7f, 0.3f};
constexpr int kQuarter = 16384;

Case after(Case c, const Placed& p) {
    c.location = p.location;
    c.scale = p.scale;
    return c;
}

float edge(const Case& c, bool top) {
    float z = top ? -1e9f : 1e9f;
    for (int i = 0; i < 8; ++i) {
        const float v = toWorld(c, {i & 1 ? c.boxMax.x : c.boxMin.x, i & 2 ? c.boxMax.y : c.boxMin.y,
                                    i & 4 ? c.boxMax.z : c.boxMin.z}).z;
        z = top ? std::max(z, v) : std::min(z, v);
    }
    return z;
}
float farY(const Case& c) {
    float y = -1e9f;
    for (int i = 0; i < 8; ++i)
        y = std::max(y, toWorld(c, {i & 1 ? c.boxMax.x : c.boxMin.x, i & 2 ? c.boxMax.y : c.boxMin.y,
                                    i & 4 ? c.boxMax.z : c.boxMin.z}).y);
    return y;
}
float bottom(const Case& c) { return edge(c, false); }
float top(const Case& c) { return edge(c, true); }

} // namespace

int main() {
    // The engine's axes: yaw turns x towards y, pitch lifts x, roll lowers y.
    {
        Case c{{0, 0, 0}, {0, kQuarter, 0}, 1, 1, {-1, -1, -1}, {1, 1, 1}};
        check(near(toWorld(c, {1, 0, 0}).y, 1), "yaw turns x to y");
        c.rotation = {kQuarter, 0, 0};
        check(near(toWorld(c, {1, 0, 0}).z, 1), "pitch lifts x");
        c.rotation = {0, 0, kQuarter};
        check(near(toWorld(c, {0, 1, 0}).z, -1), "roll lowers y");
    }

    // A case on the floor stays on it and stays put, although its origin is near its top.
    {
        const Case green{{2736.7f, -7140, -734}, {0, -26623, 0}, 1, 1, kGreenMin, kGreenMax};
        const Case small = after(green, shrink({green}, 0.5f)[0]);
        check(small.scale == 0.5f, "a full-size case takes the target scale");
        check(near(bottom(small), bottom(green)), "it stays on the floor");
        check(near(top(small) - bottom(small), 0.5f * (top(green) - bottom(green))), "it is half as tall");
        check(near(small.location.x, green.location.x) && near(small.location.y, green.location.y), "it stays put");
    }

    // A Gene Bank in Neptune's Bounty, its back to a wall on the far x side: it keeps the wall and its lower edge.
    {
        const Case bank{{-2424.3f, -6994.3f, -596}, {0, -kQuarter, 0}, 1, 0.8f, {-79.1f, -54.3f, -103.1f},
                        {79.6f, 8, 134}};
        const Case small = after(bank, bls::resizeOnWall(bank));
        const Vec back{0.25f, 8, 0};
        check(small.scale == 0.8f, "the machine takes the target scale");
        check(near(toWorld(small, back).x, toWorld(bank, back).x), "its back stays on the wall");
        check(near(toWorld(small, back).y, toWorld(bank, back).y), "it stays centred");
        check(near(bottom(small), bottom(bank)), "its lower edge stays as high");
        Case again = small;
        again.target = 1;
        const Placed full = bls::resizeOnWall(again);
        check(near(full.location.x, bank.location.x) && near(full.location.y, bank.location.y) &&
                  near(full.location.z, bank.location.z),
              "back at full size it is where the map has it");
    }

    // The stack by the first Vita-Chamber: the plaid case lies on the green one.
    {
        const Case green{{2736.7f, -7140, -734}, {0, -26623, 0}, 1, 1, kGreenMin, kGreenMax};
        const Case plaid{{2773.5f, -7095.2f, -688}, {0, 30712, 0}, 1, 1, kPlaidMin, kPlaidMax};
        for (const bool plaidFirst : {false, true}) {
            const auto placed = plaidFirst ? shrink({plaid, green}, 0.5f) : shrink({green, plaid}, 0.5f);
            const Case low = after(green, placed[plaidFirst ? 1 : 0]), high = after(plaid, placed[plaidFirst ? 0 : 1]);
            check(near(bottom(low), bottom(green)), "the lower case stays on the floor");
            check(near(bottom(high) - top(low), 0.5f * (bottom(plaid) - top(green))), "the upper case follows it down");
            check(near(high.location.x - low.location.x, 0.5f * (plaid.location.x - green.location.x), 1.5f) &&
                      near(high.location.y - low.location.y, 0.5f * (plaid.location.y - green.location.y), 2.5f),
                  "the upper case stays over it");
        }
    }

    // Three high, with a middle case that was already smaller: each follows the one below it.
    {
        Case low{{0, 0, 0}, {}, 1, 1, kGreenMin, kGreenMax};
        Case middle = low, high = low;
        middle.scale = 0.8f;
        middle.location.z = top(low) + 47.7f * 0.8f;
        high.location.z = top(middle) + 47.7f;
        const auto placed = shrink({high, low, middle}, 0.5f);
        const Case a = after(low, placed[1]), b = after(middle, placed[2]), c = after(high, placed[0]);
        check(a.scale == 0.5f && b.scale == 0.5f && c.scale == 0.5f, "every case ends at the target");
        check(near(bottom(b), top(a)) && near(bottom(c), top(b)), "no gap and no overlap in the stack");
    }

    // On its edge, as many of them stand.
    {
        const Case green{{100, 200, 63.4f}, {0, 4096, -kQuarter}, 1, 1, kGreenMin, kGreenMax};
        const Case small = after(green, shrink({green}, 0.5f)[0]);
        check(near(bottom(small), bottom(green)), "a case on its edge stays on the floor");
        check(near(top(small) - bottom(small), 63.4f), "and is half as tall");
    }

    // Settled a little askew by the physics: it still shrinks to its middle, not to its lowest corner.
    {
        const Case green{{2749, -7137, -736}, {120, -26734, -150}, 1, 1, kGreenMin, kGreenMax};
        const Case small = after(green, shrink({green}, 0.5f)[0]);
        check(near(small.location.x, green.location.x, 1) && near(small.location.y, green.location.y, 1),
              "a case lying a little askew stays put");
        check(near(bottom(small), bottom(green)), "and stays on the floor");
    }

    // Leaning against a taller neighbour that stands a little lower: each keeps its own floor and place.
    {
        const Case standing{{0, 0, 63.4f - 6}, {0, 0, -kQuarter}, 1, 1, kGreenMin, kGreenMax};
        const Case lying{{20, 95, 47.7f}, {}, 1, 1, kGreenMin, kGreenMax};
        const auto placed = shrink({standing, lying}, 0.5f);
        check(near(bottom(after(lying, placed[1])), bottom(lying)), "a neighbour keeps its own floor");
        check(near(placed[1].location.x, 20) && near(placed[1].location.y, 95), "and its own place");
    }

    // Leaning 30 degrees over, to one side and to the other: it stays on the floor and still reaches what it leans on.
    for (const int side : {1, -1}) {
        const Case leaning{{40, 0, 0}, {side * 10923, 0, 0}, 1, 1, kGreenMin, kGreenMax};
        const Case small = after(leaning, shrink({leaning}, 0.5f)[0]);
        const auto reach = [side](const Case& c) {
            float far = -1e9f;
            for (int i = 0; i < 4; ++i)
                far = std::max(far, side * toWorld(c, {i & 1 ? c.boxMax.x : c.boxMin.x, 0,
                                                       i & 2 ? c.boxMax.z : c.boxMin.z}).x);
            return far;
        };
        check(near(bottom(small), bottom(leaning)), "a leaning case stays on the floor");
        check(near(reach(small), reach(leaning)), "and against what it leans on");
    }

    // Already small: a saved game made with the plugin, or a case the level made small.
    {
        const Case small{{1, 2, 3}, {0, 100, 0}, 0.3f, 0.3f, kGreenMin, kGreenMax};
        const Placed p = shrink({small}, 0.5f)[0];
        check(p.scale == 0.3f && near(p.location.x, 1) && near(p.location.y, 2) && near(p.location.z, 3, 0.01f),
              "a small case is left alone");
        check(shrink({}, 0.5f).empty(), "no cases");
    }

    // The Vita-Chamber stack at other sizes, and from a saved game that stored it at 0.5: the same place either way.
    {
        const Case green{{2736.7f, -7140, -734}, {0, -26623, 0}, 1, 1, kGreenMin, kGreenMax};
        const Case plaid{{2773.5f, -7095.2f, -688}, {0, 30712, 0}, 1, 1, kPlaidMin, kPlaidMax};
        const auto half = shrink({green, plaid}, 0.5f);
        for (const float scale : {0.7f, 1.0f}) {
            Case low = after(green, half[0]), high = after(plaid, half[1]);
            low.target = high.target = scale;
            const auto grown = bls::resize({high, low}), direct = shrink({plaid, green}, scale);
            low = after(low, grown[1]);
            high = after(high, grown[0]);
            check(low.scale == scale && high.scale == scale, "a small case grows to the new scale");
            check(near(bottom(low), bottom(green)), "it grows up from the floor");
            check(near(bottom(high) - top(low), scale * (bottom(plaid) - top(green))), "the upper case rises with it");
            for (const int i : {0, 1})
                check(near(grown[i].location.x, direct[i].location.x) && near(grown[i].location.y, direct[i].location.y) &&
                          near(grown[i].location.z, direct[i].location.z),
                      "growing back undoes the shrinking");
        }
    }

    // The Vita-Chamber cases go to the railing: each touches it, and the stack stays a stack.
    {
        Case green{{2737, -7140, -734}, {0, -26623, 0}, 1, 0.7f, kGreenMin, kGreenMax};
        Case plaid{{2773, -7095, -688}, {0, 30712, 0}, 1, 0.7f, kPlaidMin, kPlaidMax};
        Case tan{{2574, -7061, -735}, {0, -18432, -kQuarter}, 1, 0.7f, {-46.4f, -50.8f, -47.6f}, {46.4f, 50.8f, -1.2f}};
        const auto inPlace = bls::resize({green, plaid, tan});
        green.edgeY = bls::railing(L"1-Welcome", 'C', 1, green.location);
        plaid.edgeY = bls::railing(L"1-Welcome", 'D', 4, plaid.location);
        tan.edgeY = bls::railing(L"1-Welcome", 'E', 6, tan.location);
        const auto moved = bls::resize({green, plaid, tan});
        const Case g = after(green, moved[0]), p = after(plaid, moved[1]), t = after(tan, moved[2]);
        check(near(farY(g), -7026) && near(farY(p), -7026, 5) && near(farY(t), -7026, 5), "the cases reach the railing");
        check(near(bottom(g), bottom(green)) && near(bottom(t), bottom(tan)), "they stay on the floor");
        check(near(bottom(p) - top(g), 0.7f * (bottom(plaid) - top(green))), "the plaid case still lies on the green one");
        check(near(g.location.x, inPlace[0].location.x) && near(p.location.x, inPlace[1].location.x),
              "they move straight to it");
        const float over = p.location.y - inPlace[1].location.y;
        plaid.edgeY = bls::kNoEdge;
        check(over > 0 && near(bls::resize({green, plaid})[1].location.y - inPlace[1].location.y,
                               g.location.y - inPlace[0].location.y),
              "a case on top without a railing of its own moves with the one below");
        const auto again = bls::resize({g, p, t});
        check(near(again[0].location.y, g.location.y) && near(again[2].location.y, t.location.y),
              "a saved game made there changes nothing");
        check(bls::railing(L"1-Welcome", 'C', 1, {2737, -7300, -734}) == bls::kNoEdge, "a case carried away stays");
        check(bls::railing(L"0-Lighthouse", 'C', 1, green.location) == bls::kNoEdge, "only on that map");
    }

    // The owl mask on the lower floor of the restaurant, sunk into it: only its middle is sure to be above.
    {
        Case owl{{-6333, 3392, 2036}, {-7168, 25600, -17408}, 1.25f, 1, {-28.3f, -3.2f, -15.1f}, {-3.6f, 19.4f, 15.2f}};
        owl.target = 0.8f;
        owl.settles = true;
        const Case small = after(owl, bls::resize({owl})[0]);
        const Vec middle{-15.95f, 8.1f, 0.05f};
        const Vec was = toWorld(owl, middle), is = toWorld(small, middle);
        check(small.scale == 0.8f && near(is.x, was.x) && near(is.y, was.y) && near(is.z, was.z),
              "a mask shrinks about its middle");
        check(bottom(small) > bottom(owl), "and drops the rest");
    }

    // What the maps say.
    check(bls::mapScale(L"1-Welcome", 'C', 1) == 1.0f && bls::mapScale(L"1-Welcome", 'C', 3) == 0.3f, "map scales");
    check(bls::mapScale(L"1-Welcome", bls::kMask, 0) == 1.25f, "the masks' own scale");
    check(bls::mapScale(L"6-slums", 'C', 1) == 0.7f, "a map's name in another case");
    check(bls::coversGap(L"6-Slums", 'D', 0) && !bls::coversGap(L"1-Welcome", 'D', 0), "gaps are per map");

    if (failures == 0) std::printf("placement_test: ok\n");
    return failures;
}
