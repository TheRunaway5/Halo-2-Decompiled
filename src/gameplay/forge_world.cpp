#include "halo2/forge_world.hpp"
#include "halo2/forge_geometry.hpp"
#include "halo2/forge_placements.hpp"
#include "halo2/nonhost_movement_prediction.hpp"
#include <numbers>

namespace halo2 {
namespace {
constexpr Vec3 origin_offset{0, 0, tu15_biped_origin_height};

std::vector<CollisionTriangle> build_solids(const ForgeVariant &variant) {
  std::vector<CollisionTriangle> triangles;
  for (const auto &piece : variant.objects)
    append_forge_collision(piece, triangles);
  return triangles;
}

bool on_pad(Vec3 feet, const ForgeObject &pad) {
  const auto delta = feet - pad.position;
  const float z = dot(delta, forge_basis(pad.rotation).up);
  return z >= -.15f && z <= .5f && dot(delta, delta) - z * z <= .25f;
}
} // namespace

ForgeWorld::ForgeWorld(const ForgeVariant &variant, const LevelContent *authority)
    : solids_(std::make_shared<const CollisionWorld>(build_solids(variant))) {
  unsigned vehicles = 0, props = 0;
  for (const auto &piece : variant.objects) {
    if (piece.piece == ForgePiece::spawn)
      spawns_.push_back({piece.position, piece.rotation.z});
    else if (forge_placement(piece.piece) || forge_copy(piece.piece)) {
      const auto bounded = [](Vec3 v, float limit) {
        return std::abs(v.x) <= limit && std::abs(v.y) <= limit && std::abs(v.z) <= limit;
      };
      if (!authority || !forge_template_matches(*authority, piece) ||
          !bounded(piece.position, forge_coordinate_limit) || !bounded(piece.rotation, std::numbers::pi_v<float>) ||
          piece.physics > ForgeMode::phased)
        continue;
      if (forge_copy(piece.piece)) {
        auto &count = piece.piece == ForgePiece::new_vehicle ? vehicles : props;
        if (piece.id && count < forge_copy_limit(piece.piece) && copies_.try_emplace(piece.id, Copy{piece}).second)
          ++count;
      } else
        placements_.try_emplace(piece.placement, Placement{piece.position, piece.rotation, piece.physics});
    } else if (forge_pieces.at(unsigned(piece.piece)).marker)
      markers_.push_back(piece);
  }
}

void ForgeWorld::sync_motion(const ForgeVariant &variant, const ForgeWorld *previous) {
  if (std::ranges::none_of(variant.objects, [](const ForgeObject &obj) {
        return (obj.physics == ForgeMode::normal || obj.breakable) && forge_structure(obj.piece);
      })) {
    dynamics_.reset();
    return;
  }
  auto next = std::make_shared<ForgeDynamics>();
  next->sync(variant, previous ? previous->dynamics_.get() : nullptr);
  dynamics_ = std::move(next);
  if (previous && previous->dynamics_) solids_ = dynamics_->solids();
}
bool ForgeWorld::step_motion(const CollisionWorld &world, std::span<const Body> occupants,
                             const CollisionWorld *bsp, std::span<const ForgeBlast> blasts) {
  if (!dynamics_ || !dynamics_->step(world, occupants, bsp, blasts)) return false;
  solids_ = dynamics_->solids();
  return true;
}
std::span<const ForgeObject> ForgeWorld::moving() const {
  return dynamics_ ? dynamics_->poses() : std::span<const ForgeObject>{};
}
std::span<const unsigned> ForgeWorld::broken() const {
  return dynamics_ ? dynamics_->broken() : std::span<const unsigned>{};
}
bool ForgeWorld::move_replica(std::span<const ForgeObject> poses, std::span<const unsigned> broken) {
  if (!dynamics_ || !dynamics_->receive(poses, broken)) return false;
  solids_ = dynamics_->solids();
  return true;
}

bool ForgeWorld::place(Body &body, Vec3 feet, const CollisionWorld &map,
                       std::span<const Body> occupants) const {
  // Native bipeds are separate from both triangle banks. Compare the
  // vertical capsule axes so players on different floors can share XY.
  const auto origin = feet + origin_offset;
  for (const auto &other : occupants) {
    if (other.radius <= 0) continue;
    const auto delta = other.position - origin;
    const float radii = body.radius + other.radius;
    const float gap = std::max({0.f, delta.z + radii - body.height, radii - delta.z - other.height});
    if (delta.x * delta.x + delta.y * delta.y + gap * gap < radii * radii)
      return false;
  }
  if (map.overlaps(feet, body.height, body.radius) ||
      solids_->overlaps(feet, body.height, body.radius))
    return false;
  // A capsule buried entirely inside a closed piece touches no triangles.
  // Its first exit crosses the back of an outward-facing triangle.
  const auto hit = solids_->raycast(feet + Vec3{0, 0, body.radius}, {0, 0, 1}, 8);
  if (hit && hit->backface)
    return false;
  body.position = origin;
  body.velocity = {};
  body.grounded = false;
  body.support_triangle.reset();
  body.support_normal = {0, 0, 1};
  return true;
}

std::optional<float> ForgeWorld::spawn(unsigned slot, Body &body, const CollisionWorld &map,
                                       std::optional<Spawn> start, std::span<const Body> occupants) {
  if (slot < cooldowns_.size())
    cooldowns_[slot] = 0;
  if (start && place(body, start->position, map, occupants))
    return start->facing;
  for (std::size_t i = 0; i < spawns_.size(); ++i) {
    const auto &point = spawns_[next_spawn_];
    next_spawn_ = (next_spawn_ + 1) % spawns_.size();
    if (place(body, point.position, map, occupants))
      return point.facing;
  }
  return {};
}

std::optional<float> ForgeWorld::markers(unsigned slot, Body &after, const CollisionWorld &map,
                                         std::span<const Body> occupants) {
  if (markers_.empty())
    return {};
  if (cooldowns_.size() <= slot)
    cooldowns_.resize(slot + 1);
  auto &cooldown = cooldowns_[slot];
  if (cooldown && --cooldown)
    return {};
  for (const auto &pad : markers_) {
    if (pad.piece == ForgePiece::receiver || !on_pad(after.position - origin_offset, pad))
      continue;
    if (pad.piece == ForgePiece::lift) {
      after.velocity = forge_basis(pad.rotation).up * 5.8f;
      after.grounded = false;
      cooldown = 12;
      break;
    }
    if (pad.piece == ForgePiece::sender) {
      for (const auto &exit : markers_)
        if (exit.piece == ForgePiece::receiver && exit.color == pad.color &&
            place(after, exit.position, map, occupants)) {
          cooldown = 30;
          return exit.rotation.z;
        }
    }
  }
  return {};
}
} // namespace halo2
