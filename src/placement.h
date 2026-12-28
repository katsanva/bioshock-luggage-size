#pragma once

#include <limits>
#include <vector>

namespace bls {

struct Vec {
    float x, y, z;
};

// Engine angles: 65536 is a full turn.
struct Rot {
    int pitch, yaw, roll;
};

constexpr float kNoEdge = std::numeric_limits<float>::infinity();

// One suitcase as the level has it. The box is the mesh's own, before the scale and the rotation.
struct Case {
    Vec location;
    Rot rotation;
    float scale;  // now
    float target; // wanted
    Vec boxMin, boxMax;
    float edgeY = kNoEdge; // the case belongs against a railing at this y, coming from below it
    bool settles = false;  // a mask, sunk into the floor in places: it shrinks about its middle and drops the rest
};

struct Placed {
    Vec location;
    float scale;
};

// The world position of a point of the mesh.
Vec toWorld(const Case& c, Vec local);

// Brings every case to its target scale. A case shrinks towards the spot it stands on and grows from it, so it stays on
// the floor; one that stands on another case follows that case's surface, and one that leans on something keeps touching
// it. A case that belongs against a railing moves up to it, and what lies on top of it follows.
std::vector<Placed> resize(const std::vector<Case>& cases);

// A machine at its target scale. Its back, the far y of its box, stays on the wall and its lower edge stays as high.
Placed resizeOnWall(const Case& machine);

} // namespace bls
