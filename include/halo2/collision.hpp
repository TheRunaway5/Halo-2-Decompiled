#pragma once
#include "halo2/content.hpp"
#include <memory>
#include <optional>
namespace halo2 {
// Existing host triangle backend's closest-point calculation.
Vec3 collision_triangle_closest_point(Vec3,const CollisionTriangle&);
struct RayHit {
  float distance{};
  Vec3 position, normal;
  std::size_t triangle{};
  CollisionSurfaceIdentity source;
  std::uint8_t surface_flags{};
  bool backface{}; // Authored plane orientation before host normal flipping.
  std::uint16_t material{}; // Global material, resolved by the triangle importer.
};
struct Body {
  Vec3 position, velocity;
  float height{}, radius{};
  bool grounded{};
  float maximum_slope_cosine = .65f;
  Vec3 support_normal{0, 0, 1};
  // Actual native solver contact. This is not a retail Havok material query.
  std::optional<std::size_t> support_triangle;
  float landing_speed{}; // Native incoming downward speed at a support contact.
};
// Host triangle BVH/capsule solver, not a port of Havok or retail contact code.
class CollisionWorld {
public:
  struct Layers {
    std::span<const CollisionTriangle> scenery, devices, props;
    std::span<const CollisionTriangle> forge{};
  };
  struct PreviousLayers {
    std::shared_ptr<const CollisionWorld> fixed, all;
    bool fixed_changed = true;
  };
  struct Composition;
  explicit CollisionWorld(std::vector<CollisionTriangle> triangles);
  // All three views share one triangle bank. Each retains its original BVH,
  // triangle indices and candidate order. Retained views force copy-on-write.
  // Recomposition invalidates borrowed spans; layer inputs must be independent.
  static Composition compose(const std::shared_ptr<const CollisionWorld> &bsp,
                             Layers, PreviousLayers);
  std::optional<RayHit> raycast(Vec3 origin, Vec3 direction,
                                float distance) const;
  // The editor picks its live pieces separately. A previous playtest's
  // committed geometry must not hide a moved or deleted piece.
  std::optional<RayHit> raycast_without_forge(Vec3 origin, Vec3 direction, float distance) const;
  // Broad phase only. These are candidate indices into triangles(), including
  // other faces in the same leaf. Callers perform their own narrow phase.
  std::vector<std::size_t> query(Vec3 low, Vec3 high) const;
  void move(Body &, float dt) const;
  bool overlaps(Vec3 feet, float height, float radius) const;
  std::size_t size() const { return count_; }
  std::span<const CollisionTriangle> triangles() const {
    return std::span<const CollisionTriangle>(*geometry_).first(count_);
  }
  struct AuthorityNode {
    Vec3 low, high;
    std::uint32_t begin{},end{};
    int left=-1,right=-1;
  };
  struct AuthorityCheckpoint {
    std::uint32_t version=1;
    std::vector<CollisionTriangle> triangles;
    std::vector<std::uint32_t> order;
    std::vector<AuthorityNode> nodes;
  };
  // BVH traversal order affects tie contacts and iterative capsule response.
  // Retain its exact values; importing triangles alone would rebuild that order.
  AuthorityCheckpoint authority_checkpoint()const;
  static std::shared_ptr<const CollisionWorld> restore_authority(const AuthorityCheckpoint &);

private:
  using Node=AuthorityNode;
  struct Acceleration {
    std::vector<std::uint32_t> order;
    std::vector<Node> nodes;
  };
  // The BVH is built on first query (or immediately with
  // HALO2_REFERENCE_EAGER_COLLISION_BUILDS=1). Moving devices recompose the
  // layers every tick while nothing may query them; the deferred tree is the
  // same builder over the same immutable triangle prefix.
  struct LazyAcceleration;
  std::shared_ptr<std::vector<CollisionTriangle>> geometry_;
  std::size_t count_{};
  std::shared_ptr<LazyAcceleration> acceleration_;
  CollisionWorld(std::shared_ptr<std::vector<CollisionTriangle>>, std::size_t,
                 std::shared_ptr<const Acceleration> = {});
  CollisionWorld(std::shared_ptr<std::vector<CollisionTriangle>>, std::size_t,
                 std::shared_ptr<LazyAcceleration>);
  const Acceleration &acceleration() const;
  static bool eager_builds();
  static std::shared_ptr<const Acceleration> accelerate(std::span<const CollisionTriangle>);
  static int build(std::span<const CollisionTriangle>, Acceleration &,
                   std::size_t begin, std::size_t end);
  std::optional<RayHit> raycast_impl(Vec3, Vec3, float, bool include_forge) const;
  bool resolve(Body &) const;
};
struct CollisionWorld::Composition {
  std::shared_ptr<const CollisionWorld> bsp, fixed, all;
};
} // namespace halo2
