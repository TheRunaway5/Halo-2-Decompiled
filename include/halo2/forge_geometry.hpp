#pragma once
#include "halo2/forge_variant.hpp"
#include <optional>
#include <span>
#include <vector>

namespace halo2 {
struct CollisionTriangle;

void append_forge_collision(const ForgeObject &, std::vector<CollisionTriangle> &);
// Counts partition the collision triangles into their closed convex parts.
std::span<const unsigned> forge_convex_parts(ForgePiece);
// Return the nearest hit in world units. A surface query requests a normal
// pointing back toward the camera and ignores nonphysical gameplay markers.
std::optional<float> forge_hit(const ForgeObject &, Vec3 origin, Vec3 direction, float limit,
                               Vec3 *normal = nullptr);
// Distance from a supporting plane to the object's pivot along its normal.
float forge_support(const ForgeObject &, Vec3 world_normal);

// Register the shared metal material before renderer upload. Each view can
// then submit a single opaque triangle list alongside its dynamic scenery.
class ForgeGeometry {
public:
  explicit ForgeGeometry(Mesh &);
  void append(std::vector<Vertex> &world, std::span<const ForgeObject> objects, bool editing,
              std::optional<unsigned> highlighted = {}) const;

private:
  unsigned material_;
};
} // namespace halo2
