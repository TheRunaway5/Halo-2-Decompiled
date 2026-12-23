#pragma once
#include "halo2/collision.hpp"

namespace halo2 {
// Closest pair on a capsule's central axis and the triangle, respectively.
std::pair<Vec3, Vec3> capsule_distance(Vec3 a, Vec3 b, const CollisionTriangle &);
} // namespace halo2
