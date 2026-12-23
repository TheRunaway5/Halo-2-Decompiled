#pragma once
#include "halo2/collision.hpp"
#include "halo2/forge_variant.hpp"

namespace halo2 {
// The match consumes completed game detonations once, on the host.
struct ForgeBlast {
  Vec3 position{};
  float radius{}, strength{};
};
// Rigid motion for the custom, untagged structures. The authority integrates
// once per simulation tick. A replica only consumes poses for matching IDs.
class ForgeDynamics {
public:
  ForgeDynamics();
  ~ForgeDynamics();
  void sync(const ForgeVariant &, const ForgeDynamics *previous = nullptr);
  bool step(const CollisionWorld &, std::span<const Body> occupants = {}, const CollisionWorld *bsp = nullptr,
            std::span<const ForgeBlast> blasts = {});
  bool receive(std::span<const ForgeObject> poses, std::span<const unsigned> broken = {});
  std::span<const ForgeObject> poses() const;
  std::span<const unsigned> broken() const;
  std::shared_ptr<const CollisionWorld> solids() const;

private:
  struct Impl;
  std::unique_ptr<Impl> impl_;
};
} // namespace halo2
