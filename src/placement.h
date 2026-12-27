#pragma once

#include <vector>

namespace bls {

struct Vec {
    float x, y, z;
};

// Engine angles: 65536 is a full turn.
struct Rot {
    int pitch, yaw, roll;
};

// One suitcase as the level has it. The box is the mesh's own, before the scale and the rotation.
struct Case {
    Vec location;
    Rot rotation;
    float scale;
    Vec boxMin, boxMax;
};

struct Placed {
    Vec location;
    float scale;
};

// The world position of a point of the mesh.
Vec toWorld(const Case& c, Vec local);

// Scales every case down to `target`; one already at or below it keeps its size. A case shrinks towards the spot it
// stands on, so it stays on the floor; one that stands on another case follows that case's surface down, and one that
// leans on something moves up to it.
std::vector<Placed> shrink(const std::vector<Case>& cases, float target);

} // namespace bls
