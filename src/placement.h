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
    float scale;  // now
    float target; // wanted
    Vec boxMin, boxMax;
};

struct Placed {
    Vec location;
    float scale;
};

// The world position of a point of the mesh.
Vec toWorld(const Case& c, Vec local);

// Brings every case to its target scale. A case shrinks towards the spot it stands on and grows from it, so it stays on
// the floor; one that stands on another case follows that case's surface, and one that leans on something keeps touching
// it.
std::vector<Placed> resize(const std::vector<Case>& cases);

} // namespace bls
