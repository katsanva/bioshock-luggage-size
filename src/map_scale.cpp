#include "map_scale.h"

#include <cmath>
#include <cwctype>

namespace bls {
namespace {

struct Entry {
    const wchar_t* map;
    char mesh;
    int number;
    float scale;
};

// Every movable suitcase and Gene Bank that its map does not leave at 1.0.
constexpr Entry kScales[] = {
    {L"1-Welcome", 'C', 3, 0.3f}, {L"1-Welcome", 'C', 4, 0.5f}, {L"1-Welcome", 'D', 3, 0.7f},
    {L"1-Welcome", 'D', 7, 0.7f}, {L"1-Welcome", 'E', 4, 0.8f}, {L"1-Welcome", 'c', 1, 0.8f},
    {L"1-Welcome", 'o', 3, 0.5f}, {L"2-Fisheries", 'o', 1, 0.45f}, {L"2-Fisheries", 'o', 2, 0.45f},
    {L"2-Fisheries", 'o', 3, 0.45f}, {L"4-Recreation", 'C', 0, 0.7f}, {L"4-Recreation", 'C', 1, 0.5f},
    {L"6-Resi", 'o', 0, 0.5f}, {L"6-Slums", 'B', 0, 0.7f}, {L"6-Slums", 'B', 1, 0.6f}, {L"6-Slums", 'B', 2, 0.8f},
    {L"6-Slums", 'B', 3, 0.7f}, {L"6-Slums", 'B', 5, 0.8f}, {L"6-Slums", 'C', 0, 0.8f}, {L"6-Slums", 'C', 1, 0.7f},
    {L"6-Slums", 'C', 2, 0.7f}, {L"6-Slums", 'C', 3, 0.8f}, {L"6-Slums", 'C', 4, 0.7f}, {L"6-Slums", 'C', 5, 0.8f},
    {L"6-Slums", 'C', 6, 0.8f}, {L"6-Slums", 'C', 7, 0.7f}, {L"6-Slums", 'C', 8, 0.6f}, {L"6-Slums", 'C', 9, 0.8f},
    {L"6-Slums", 'C', 10, 0.7f}, {L"6-Slums", 'C', 11, 0.8f}, {L"6-Slums", 'C', 12, 0.8f},
    {L"6-Slums", 'C', 13, 0.8f}, {L"6-Slums", 'C', 14, 0.7f}, {L"6-Slums", 'C', 16, 0.8f},
    {L"6-Slums", 'C', 17, 0.8f}, {L"6-Slums", 'C', 18, 0.7f}, {L"6-Slums", 'C', 19, 0.7f}, {L"6-Slums", 'D', 0, 0.8f},
    {L"6-Slums", 'D', 1, 0.7f}, {L"6-Slums", 'D', 2, 0.5f}, {L"6-Slums", 'D', 3, 0.5f}, {L"6-Slums", 'D', 4, 0.5f},
    {L"6-Slums", 'D', 5, 0.6f}, {L"6-Slums", 'D', 6, 0.5f}, {L"6-Slums", 'D', 7, 0.5f}, {L"6-Slums", 'D', 8, 0.8f},
    {L"6-Slums", 'D', 9, 0.7f}, {L"6-Slums", 'D', 11, 0.7f}, {L"6-Slums", 'D', 12, 0.8f}, {L"6-Slums", 'D', 13, 0.8f},
    {L"6-Slums", 'D', 14, 0.6f}, {L"6-Slums", 'D', 15, 0.8f}, {L"6-Slums", 'D', 17, 0.7f},
    {L"6-Slums", 'D', 18, 0.7f}, {L"6-Slums", 'D', 19, 0.8f}, {L"6-Slums", 'D', 20, 0.7f}, {L"6-Slums", 'E', 0, 0.8f},
    {L"6-Slums", 'E', 1, 0.5f}, {L"6-Slums", 'E', 2, 0.8f}, {L"6-Slums", 'E', 6, 0.9f}, {L"6-Slums", 'E', 7, 0.9f},
    {L"6-Slums", 'E', 9, 0.8f}, {L"6-Slums", 'c', 0, 0.6f}, {L"7-Gauntlet", 'C', 0, 0.8f},
    {L"7-Gauntlet", 'C', 1, 0.8f}, {L"7-Gauntlet", 'C', 2, 0.8f}, {L"ChallengeRoomCombat", kGeneBank, 1, 0.8f},
};

constexpr Entry kOverGaps[] = {{L"6-Slums", 'C', 14, 0}, {L"6-Slums", 'C', 16, 0}, {L"6-Slums", 'D', 0, 0}};

constexpr struct {
    char mesh;
    int number;
    Vec home;
} kByRailing[] = {{'C', 1, {2737, -7140, -734}}, {'D', 4, {2773, -7095, -696}}, {'E', 6, {2574, -7061, -735}}};
constexpr float kRailingY = -7026; // two units clear of the railing's collision box
constexpr float kCarried = 100;

bool sameName(const wchar_t* a, const wchar_t* b) {
    while (*a && std::towlower(*a) == std::towlower(*b)) ++a, ++b;
    return *a == *b;
}

template <int N>
const Entry* find(const Entry (&entries)[N], const wchar_t* map, char mesh, int number) {
    for (const Entry& e : entries)
        if (e.mesh == mesh && e.number == number && sameName(e.map, map)) return &e;
    return nullptr;
}

} // namespace

float mapScale(const wchar_t* map, char mesh, int number) {
    if (mesh == kMask) return 1.25f; // all eight, in 1-Welcome
    const Entry* entry = find(kScales, map, mesh, number);
    return entry ? entry->scale : 1.0f;
}

bool coversGap(const wchar_t* map, char mesh, int number) { return find(kOverGaps, map, mesh, number) != nullptr; }

float railing(const wchar_t* map, char mesh, int number, Vec location) {
    if (!sameName(map, L"1-Welcome")) return kNoEdge;
    for (const auto& c : kByRailing)
        if (c.mesh == mesh && c.number == number && std::hypot(location.x - c.home.x, location.y - c.home.y) < kCarried &&
            std::fabs(location.z - c.home.z) < kCarried)
            return kRailingY;
    return kNoEdge;
}

} // namespace bls
