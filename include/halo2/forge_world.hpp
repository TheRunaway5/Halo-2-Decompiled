#pragma once
#include "halo2/forge_dynamics.hpp"
#include <map>

namespace halo2 {
class MultiplayerObjectRuntime;
class SceneObjects;

// Compiled when a variant is activated or the editor enters player mode.
// Owns the extra triangles, markers and per-player pad cooldowns.
class ForgeWorld {
public:
  explicit ForgeWorld(const ForgeVariant &, const LevelContent *authority = nullptr);
  const CollisionWorld &solids() const { return *solids_; }
  std::shared_ptr<const CollisionWorld> solid_view() const { return solids_; }
  void sync_motion(const ForgeVariant &, const ForgeWorld *previous = nullptr);
  bool step_motion(const CollisionWorld &, std::span<const Body> occupants, const CollisionWorld *bsp = nullptr,
                   std::span<const ForgeBlast> blasts = {});
  std::span<const ForgeObject> moving() const;
  std::span<const unsigned> broken() const;
  bool move_replica(std::span<const ForgeObject>, std::span<const unsigned> broken = {});

  // Apply a pose once per native birth or edit. Only the authority owns
  // placements. Replicas receive the same roots as other scene objects.
  bool synchronize_placements(const LevelContent &, const SceneObjects &, MultiplayerObjectRuntime &,
                              const ForgeWorld *previous = nullptr);
  bool synchronize_copies(const LevelContent &, SceneObjects &, MultiplayerObjectRuntime &,
                          std::uint64_t tick, const ForgeWorld *previous = nullptr);
  std::uint32_t copy_handle(unsigned id) const;

  // Body positions are TU1.5 origins. Marker and explicit start positions
  // are at the feet. Occupants exclude the moving player. An engaged
  // return value requests a new facing (yaw).
  std::optional<float> spawn(unsigned slot, Body &, const CollisionWorld &map,
                             std::optional<Spawn> start = {}, std::span<const Body> occupants = {});
  std::optional<float> markers(unsigned slot, Body &, const CollisionWorld &map,
                               std::span<const Body> occupants = {});

private:
  struct Placement {
    Vec3 position, rotation;
    ForgeMode physics;
    std::uint32_t generation = null_datum;
  };
  struct Copy {
    ForgeObject target;
    std::uint32_t generation = null_datum;
    std::uint64_t retry_at{};
  };
  std::map<unsigned, Copy> copies_;
  std::map<std::size_t, Placement> placements_;
  bool spawns_installed_{};
  std::vector<unsigned> cooldowns_;
  std::vector<ForgeObject> markers_;
  std::vector<Spawn> spawns_;
  std::size_t next_spawn_{};
  std::shared_ptr<const CollisionWorld> solids_;
  std::shared_ptr<ForgeDynamics> dynamics_;
  bool place(Body &, Vec3 feet, const CollisionWorld &, std::span<const Body>) const;
};
} // namespace halo2
