#pragma once
#include "halo2/cache.hpp"
#include <vector>

namespace halo2 {
// Load once before mesh upload. Each returned pose owns its vertices so
// different views and editors can submit independently in the same frame.
class ForgeMonitor {
public:
  ForgeMonitor(const Cache &, Mesh &);
  bool available() const { return !vertices_.empty(); }
  float radius() const { return radius_; }
  std::uint16_t object_flags() const { return object_flags_; }
  std::uint32_t physics_flags() const { return physics_flags_; }
  std::vector<Vertex> pose(Vec3 position, float yaw, float pitch) const;

private:
  std::vector<Vertex> vertices_;
  float radius_{};
  std::uint16_t object_flags_{};
  std::uint32_t physics_flags_{};
};
} // namespace halo2
