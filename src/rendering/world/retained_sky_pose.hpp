#pragma once
#include "halo2/sky.hpp"
#include "rendering/models/model_pose_effects.hpp"

namespace halo2 {
// One slot per camera. The match owns the immutable model, bones and sky
// definition for longer than the slot. Updating this slot ends the old view.
class RetainedSkyPose {
  const RenderModel *model_{};
  const SkyDefinition *sky_{};
  unsigned material_{};
  Vec3 eye_{};
  std::vector<Vec3> scaled_;
  std::vector<Vertex> vertices_;
  ModelPoseEffects effects_;
public:
  struct Stats {std::size_t builds{},translations{},hits{};};
  std::span<const Vertex> update(const RenderModel &,const SkyDefinition &,Vec3 eye,
                                 unsigned material,Stats *stats=nullptr);
};
}
