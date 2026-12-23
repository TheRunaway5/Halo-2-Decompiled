#include "halo2/forge_dynamics.hpp"
#include "halo2/forge_geometry.hpp"
#include "halo2/nonhost_movement_prediction.hpp"
#include "halo2/simulation.hpp"
#include "collision/capsule_distance.hpp"
#include <numbers>

namespace halo2 {
namespace {
// Custom pieces have no phmo tags. Integrate their actual closed mesh parts
// at the game's tick rate. The resulting faces are also the ones published
// to the native structure and ray owners.
constexpr float skin = .0004f;
constexpr unsigned sleep_ticks = 12;
constexpr unsigned immobile = ~0u;
float square(Vec3 v) {
  return dot(v, v);
}
bool same(Vec3 a, Vec3 b) {
  return a.x == b.x && a.y == b.y && a.z == b.z;
}
bool bounded(Vec3 v, float limit) {
  return std::abs(v.x) <= limit && std::abs(v.y) <= limit && std::abs(v.z) <= limit;
}
Vec3 limited(Vec3 v, float limit) {
  const float speed = length(v);
  return speed > limit ? v * (limit / speed) : v;
}
Vec3 local(const AuthoredBasis &basis, Vec3 v) {
  return {dot(basis.forward, v), dot(basis.left, v), dot(basis.up, v)};
}
Vec3 angles(const AuthoredBasis &basis) {
  const auto f = basis.forward;
  const auto horizontal = std::hypot(f.x, f.y);
  const float pitch = std::atan2(f.z, horizontal);
  if (horizontal < 1e-6f)
    return {0, pitch, std::atan2(-basis.left.x, basis.left.y)};
  return {std::atan2(basis.left.z, basis.up.z), pitch, std::atan2(f.y, f.x)};
}
struct Bounds {
  Vec3 low{INFINITY, INFINITY, INFINITY}, high{-INFINITY, -INFINITY, -INFINITY};
  void add(Vec3 p) {
    low = minimum(low, p);
    high = maximum(high, p);
  }
  bool overlaps(const Bounds &b, float gap = skin) const {
    const auto d = maximum(low - b.high, b.low - high);
    return d.x <= gap && d.y <= gap && d.z <= gap;
  }
};

struct Hull {
  std::vector<Vec3> points, normals, edges;
  std::vector<CollisionTriangle> faces;
  Bounds bounds;
  void transform(const Hull &model, Vec3 position, const AuthoredBasis &basis) {
    const auto point = [&](Vec3 p) { return position + basis.rotate(p); };
    bounds = {};
    for (std::size_t i = 0; i < points.size(); ++i)
      bounds.add(points[i] = point(model.points[i]));
    for (std::size_t i = 0; i < normals.size(); ++i)
      normals[i] = basis.rotate(model.normals[i]);
    for (std::size_t i = 0; i < edges.size(); ++i)
      edges[i] = basis.rotate(model.edges[i]);
    for (std::size_t i = 0; i < faces.size(); ++i) {
      const auto &t = model.faces[i];
      auto &f = faces[i];
      f.a = point(t.a);
      f.b = point(t.b);
      f.c = point(t.c);
      f.source_normal = basis.rotate(t.source_normal);
    }
  }
};
void add_axis(std::vector<Vec3> &axes, Vec3 v) {
  v = normalized(v);
  if (std::ranges::none_of(axes, [&](Vec3 n) { return std::abs(dot(n, v)) > .99999f; }))
    axes.push_back(v);
}

// Integrate tetrahedra formed by each outward triangle and the pivot.
// Concavities and apertures contribute neither mass nor contact surfaces.
struct Model {
  std::vector<Hull> parts;
  Vec3 center{};
  float inverse_mass{};
  AuthoredBasis inverse_inertia{};
  explicit Model(ForgePiece piece) {
    std::vector<CollisionTriangle> triangles;
    append_forge_collision({piece}, triangles);
    auto rest = std::span(triangles);
    float mass = 0;
    Vec3 xx{}, xy{}; // diagonal moments, then xy, yz, zx
    for (auto count : forge_convex_parts(piece)) {
      if (rest.size() < count)
        throw FormatError("Forge part exceeds its mesh");
      auto &h = parts.emplace_back();
      h.faces.assign(rest.begin(), rest.begin() + count);
      rest = rest.subspan(count);
      for (const auto &t : h.faces) {
        add_axis(h.normals, t.source_normal);
        const float volume = dot(t.a, cross(t.b, t.c)) / 6.f;
        const Vec3 sum = t.a + t.b + t.c;
        mass += volume;
        center = center + sum * (volume * .25f);
        for (const auto v : {t.a, t.b, t.c, sum}) {
          xx = xx + Vec3{v.x * v.x, v.y * v.y, v.z * v.z} * (volume * .05f);
          xy = xy + Vec3{v.x * v.y, v.y * v.z, v.z * v.x} * (volume * .05f);
        }
        for (auto v : {t.a, t.b, t.c})
          if (std::ranges::none_of(h.points, [&](Vec3 p) { return square(p - v) < 1e-10f; }))
            h.points.push_back(v);
      }
      for (const auto &t : h.faces) {
        // Only actual edges contribute axes, not a planar quad's diagonal.
        for (const auto &[a, b] : {std::pair{t.a, t.b}, std::pair{t.b, t.c}, std::pair{t.c, t.a}})
          if (std::ranges::any_of(h.faces, [&](const auto &other) {
                return std::abs(dot(other.source_normal, t.source_normal)) < .99999f &&
                       std::abs(dot(a - other.a, other.source_normal)) < 1e-5f &&
                       std::abs(dot(b - other.a, other.source_normal)) < 1e-5f;
              }))
            add_axis(h.edges, b - a);
      }
    }
    if (!rest.empty())
      throw FormatError("Forge hull partition omitted faces");
    if (parts.empty())
      return;
    if (!(mass > 0))
      throw FormatError("Forge structure has no closed volume");
    inverse_mass = 1.f / mass;
    center = center * inverse_mass;
    xx = xx - Vec3{center.x * center.x, center.y * center.y, center.z * center.z} * mass;
    xy = xy - Vec3{center.x * center.y, center.y * center.z, center.z * center.x} * mass;
    const Vec3 x{xx.y + xx.z, -xy.x, -xy.z}, y{-xy.x, xx.x + xx.z, -xy.y}, z{-xy.z, -xy.y, xx.x + xx.y};
    const float determinant = dot(x, cross(y, z));
    if (!(determinant > 0))
      throw FormatError("Singular Forge inertia tensor");
    inverse_inertia = {cross(y, z) / determinant, cross(z, x) / determinant, cross(x, y) / determinant};
  }
};
const Model &model(ForgePiece piece) {
  static const auto catalog = [] {
    std::vector<Model> result;
    for (unsigned i = 0; i < unsigned(ForgePiece::spawn); ++i)
      result.emplace_back(ForgePiece(i));
    return result;
  }();
  return catalog.at(unsigned(piece));
}

// Sleep is conditional on the actual support still being there. Keep
// values, never pointers to a frame's occupant list or a replaced map bank.
struct Supports {
  struct Face {
    std::size_t row;
    Vec3 a, b, c;
  };
  struct Piece {
    unsigned slot;
    Vec3 position, rotation;
  };
  std::vector<Face> faces;
  std::vector<Piece> pieces;
  std::vector<Body> actors;
  std::vector<unsigned> breakable;
  void clear() {
    faces.clear();
    pieces.clear();
    actors.clear();
    breakable.clear();
  }
  bool changed(const CollisionWorld &world, std::span<const ForgeObject> poses,
               std::span<const Body> occupants, std::span<const unsigned> broken) const {
    for (const auto id : breakable)
      if (std::ranges::find(broken, id) != broken.end())
        return true;
    for (const auto &face : faces) {
      if (face.row >= world.size())
        return true;
      const auto &t = world.triangles()[face.row];
      if (!same(face.a, t.a) || !same(face.b, t.b) || !same(face.c, t.c))
        return true;
    }
    for (const auto &piece : pieces) {
      const auto &pose = poses[piece.slot];
      if (square(pose.position - piece.position) > 1e-6f || square(pose.rotation - piece.rotation) > 1e-6f)
        return true;
    }
    for (const auto &actor : actors) {
      if (std::ranges::none_of(occupants, [&](const Body &b) {
            return b.radius == actor.radius && std::abs(b.height - actor.height) < .002f &&
                   square(b.position - actor.position) < 4e-6f;
          }))
        return true;
    }
    return false;
  }
};
struct Rigid {
  ForgeObject authored;
  const Model *shape;
  unsigned index;
  AuthoredBasis basis;
  Vec3 center, velocity{}, spin{}, correction{};
  unsigned quiet{};
  bool supported{}, broken{};
  Bounds bounds;
  std::vector<Hull> parts;
  std::vector<std::size_t> map_candidates;
  Supports rest;

  Rigid(const ForgeObject &object, unsigned slot)
      : authored(object), shape(&model(object.piece)), index(slot), basis(forge_basis(object.rotation)),
        center(object.position + basis.rotate(shape->center)), parts(shape->parts) {
    transform();
  }
  Vec3 position() const { return center - basis.rotate(shape->center); }
  bool awake() const { return !broken && index != immobile && quiet < sleep_ticks; }
  bool pushable() const { return authored.piece == ForgePiece::block || authored.piece == ForgePiece::crate; }
  float inverse_mass() const { return awake() ? shape->inverse_mass : 0; }
  Vec3 inertia(Vec3 torque) const {
    return awake() ? basis.rotate(shape->inverse_inertia.rotate(local(basis, torque))) : Vec3{};
  }
  Vec3 speed(Vec3 point) const { return velocity + cross(spin, point - center); }
  void transform() {
    bounds = {};
    for (std::size_t i = 0; i < parts.size(); ++i) {
      parts[i].transform(shape->parts[i], position(), basis);
      bounds.add(parts[i].bounds.low);
      bounds.add(parts[i].bounds.high);
    }
  }
  void integrate(float dt) {
    supported = false;
    correction = {};
    velocity.z -= retail_gravity * dt;
    center = center + velocity * dt;
    if (square(spin) > 1e-12f) {
      const float rate = length(spin), theta = rate * dt;
      const auto axis = spin / rate;
      const float c = std::cos(theta), s = std::sin(theta);
      const auto rotate = [&](Vec3 v) {
        return v * c + cross(axis, v) * s + axis * (dot(axis, v) * (1 - c));
      };
      basis.forward = normalized(rotate(basis.forward));
      basis.up = normalized(cross(basis.forward, rotate(basis.left)));
      basis.left = cross(basis.up, basis.forward);
    }
    transform();
  }
};

// SAT over both sets of face normals and the edge pairs. The normal always
// points from the second participant toward the first.
struct Features {
  std::span<const Vec3> points, normals, edges;
  const Hull *hull;
  const CollisionTriangle *triangle;
  explicit Features(const Hull &h)
      : points(h.points), normals(h.normals), edges(h.edges), hull(&h), triangle(nullptr) {}
  Features(std::span<const Vec3> p, std::span<const Vec3> n, std::span<const Vec3> e,
           const CollisionTriangle &t)
      : points(p), normals(n), edges(e), hull(nullptr), triangle(&t) {}
  bool contains(Vec3 p) const {
    if (triangle)
      return square(p - collision_triangle_closest_point(p, *triangle)) < 1e-6f;
    for (const auto &f : hull->faces)
      if (dot(p - f.a, f.source_normal) > .001f)
        return false;
    return true;
  }
  std::pair<float, float> project(Vec3 n) const {
    float low = INFINITY, high = -INFINITY;
    for (auto p : points) {
      const float v = dot(p, n);
      low = std::min(low, v);
      high = std::max(high, v);
    }
    return {low, high};
  }
};
struct Overlap {
  Vec3 normal{};
  float depth = INFINITY, first{}, second{};
  bool test(const Features &a, const Features &b, Vec3 n) {
    const auto [min_a, max_a] = a.project(n);
    const auto [min_b, max_b] = b.project(n);
    const float positive = max_b - min_a, negative = max_a - min_b;
    if (positive < -skin || negative < -skin)
      return false;
    if (positive < depth - 1e-5f) {
      depth = positive;
      normal = n;
      first = min_a;
      second = max_b;
    }
    if (negative < depth - 1e-5f) {
      depth = negative;
      normal = n * -1;
      first = -max_a;
      second = -min_b;
    }
    return true;
  }
  bool intersects(const Features &a, const Features &b) {
    for (auto n : b.normals)
      if (!test(a, b, n))
        return false;
    for (auto n : a.normals)
      if (!test(a, b, n))
        return false;
    for (auto e : a.edges)
      for (auto f : b.edges) {
        const auto n = cross(e, f);
        if (square(n) > 1e-9f && !test(a, b, normalized(n)))
          return false;
      }
    return true;
  }
};

// Sequential impulses at the support vertices keep a broad deck level and
// transfer off-centre impacts into spin. A player is kinematic here: Havok
// resolves the other side of the contact against the published surface.
struct Contact {
  Rigid &a;
  Rigid *b;
  Vec3 point, normal, external;
  float depth, bounce{}, load{};
  Vec3 friction{};
  std::optional<std::size_t> map_face{};
  const Body *actor{};
  void remember(Rigid &piece, const CollisionWorld &map) const {
    auto &rest = piece.rest;
    const Rigid *support = nullptr;
    if (&piece == &a && normal.z > .5f)
      support = b;
    else if (&piece == b && normal.z < -.5f)
      support = &a;
    else
      return;
    if (support && support->authored.breakable &&
        (rest.breakable.empty() || rest.breakable.back() != support->authored.id))
      rest.breakable.push_back(support->authored.id);
    if (support && support->index != immobile) {
      const unsigned i = support->index;
      if (rest.pieces.empty() || rest.pieces.back().slot != i)
        rest.pieces.push_back({i, support->position(), angles(support->basis)});
    } else if (map_face) {
      if (rest.faces.empty() || rest.faces.back().row != *map_face) {
        const auto &t = map.triangles()[*map_face];
        rest.faces.push_back({*map_face, t.a, t.b, t.c});
      }
    } else if (actor)
      rest.actors.push_back(*actor);
  }
  Vec3 relative() const { return a.speed(point) - (b ? b->speed(point) : external); }
  void correct() {
    const float sum = a.inverse_mass() + (b ? b->inverse_mass() : 0);
    if (!(sum > 0))
      return;
    const auto offset = a.correction - (b ? b->correction : Vec3{});
    const float distance = std::clamp(depth - .0001f - dot(offset, normal), 0.f, .03f);
    const auto move = normal * (distance / sum);
    a.correction = a.correction + move * a.inverse_mass();
    if (b)
      b->correction = b->correction - move * b->inverse_mass();
    const auto closing = dot(relative(), normal);
    if (closing < -.9f)
      bounce = -closing * .08f;
    if (normal.z > .5f)
      a.supported = true;
    if (b && normal.z < -.5f)
      b->supported = true;
  }
  float effective(Vec3 n) const {
    const auto coefficient = [&](const Rigid &r) {
      const Vec3 moment = cross(point - r.center, n);
      return r.inverse_mass() + dot(moment, r.inertia(moment));
    };
    return coefficient(a) + (b ? coefficient(*b) : 0);
  }
  void impulse(Vec3 v) {
    a.velocity = a.velocity + v * a.inverse_mass();
    a.spin = a.spin + a.inertia(cross(point - a.center, v));
    if (b) {
      b->velocity = b->velocity - v * b->inverse_mass();
      b->spin = b->spin - b->inertia(cross(point - b->center, v));
    }
  }
  void solve() {
    const auto k = effective(normal);
    if (!(k > 0))
      return;
    const float next = std::max(0.f, load + (bounce - dot(relative(), normal)) / k);
    impulse(normal * (next - load));
    load = next;
    const auto v = relative();
    const auto tangent = v - normal * dot(v, normal);
    if (square(tangent) < 1e-12f)
      return;
    const auto target = limited(friction - tangent / effective(normalized(tangent)), load * .68f);
    impulse(target - friction);
    friction = target;
  }
};

// A level, vertical impact whose projected centre of mass lies in the
// support polygon has a solution with zero angular impulse. Resolve that
// normal component exactly. Sequential impulses alone can introduce enough
// spurious angular motion to topple an upright, narrow rail.
void vertical_support(Rigid &body, std::span<const Contact> contacts) {
  if (body.velocity.z >= 0 || std::abs(body.velocity.x) + std::abs(body.velocity.y) > .0001f ||
      square(body.spin) > 1e-8f || contacts.size() < 3)
    return;
  const auto support = [](const Contact &c) {
    return c.normal.z > .99999f && (!c.b || !c.b->awake()) && square(c.external) == 0;
  };
  bool area = false;
  for (const auto &p : contacts)
    if (support(p)) {
      const auto radius = p.point - body.center;
      bool left = false, right = false;
      for (const auto &q : contacts)
        if (support(q)) {
          const float side = cross(radius, q.point - body.center).z;
          left |= side > 1e-6f;
          right |= side < -1e-6f;
          if (left && right)
            break;
        }
      if (left != right)
        return;
      area |= left;
    }
  if (area)
    body.velocity.z = body.velocity.z < -.9f ? -body.velocity.z * .08f : 0;
}

void collide(std::vector<Contact> &contacts, Rigid &a, Rigid *b, const Features &first,
             const Features &second) {
  Overlap hit;
  if (!hit.intersects(first, second))
    return;
  const Vec3 n = hit.normal;
  if (b && !b->awake() && b->index != immobile && b->pushable() &&
      (hit.depth > .002f || dot(a.velocity, n) < -.08f))
    b->quiet = 0;
  const auto before = contacts.size();
  const auto insert = [&](Vec3 point) {
    for (std::size_t i = before; i < contacts.size(); ++i)
      if (square(point - contacts[i].point) < 1e-8f)
        return;
    contacts.push_back({a, b, point, n, {}, hit.depth});
  };
  Vec3 sum{};
  unsigned count = 0;
  for (const auto p : first.points) {
    if (dot(p, n) - hit.first > .001f)
      continue;
    const Vec3 contact = p + n * (hit.depth * .5f);
    if (second.contains(p + n * hit.depth))
      insert(contact);
    sum = sum + contact;
    ++count;
  }
  if (second.hull)
    for (const auto p : second.points) {
      if (hit.second - dot(p, n) > .001f)
        continue;
      if (first.contains(p - n * hit.depth))
        insert(p - n * (hit.depth * .5f));
    }
  // Crossing edges can meet without either support vertex projecting
  // inside the opposite face. Clamp to the shared contact bounds.
  if (contacts.size() == before && count) {
    Vec3 point = sum / float(count);
    if (second.triangle)
      point = collision_triangle_closest_point(point, *second.triangle);
    else
      point = minimum(maximum(point, second.hull->bounds.low), second.hull->bounds.high);
    insert(point);
  }
}
void collide_map(std::vector<Contact> &contacts, Rigid &body, const CollisionWorld &world) {
  for (auto index : body.map_candidates) {
    const auto &face = world.triangles()[index];
    if (face.source.record == CollisionSurfaceIdentity::forge_record)
      continue;
    const std::array vertices{face.a, face.b, face.c};
    Bounds bounds;
    for (auto v : vertices)
      bounds.add(v);
    if (!body.bounds.overlaps(bounds))
      continue;
    const auto n = normalized(cross(face.b - face.a, face.c - face.a));
    if (!(square(n) > .99f))
      continue;
    const std::array edges{normalized(face.b - face.a), normalized(face.c - face.b),
                           normalized(face.a - face.c)};
    const Features triangle(vertices, std::span(&n, 1), edges, face);
    const auto first = contacts.size();
    for (const auto &part : body.parts)
      if (part.bounds.overlaps(bounds))
        collide(contacts, body, nullptr, Features(part), triangle);
    for (auto i = first; i < contacts.size(); ++i)
      contacts[i].map_face = index;
  }
}

bool occupant_contact(Rigid &piece, const Body &other, Contact &contact) {
  if (!(other.radius > 0 && other.height > 0) || !bounded(other.position, forge_coordinate_limit + 10) ||
      !bounded(other.velocity, 100))
    return false;
  const auto base = other.position - Vec3{0, 0, tu15_biped_origin_height};
  const auto a = base + Vec3{0, 0, other.radius},
             b = base + Vec3{0, 0, std::max(other.radius, other.height - other.radius)};
  constexpr float gap = .018f; // Native character controller contact tolerance.
  const float range = other.radius + gap;
  if (!piece.bounds.overlaps({a, b}, range))
    return false;
  float closest = range * range;
  bool found = false;
  for (const auto &hull : piece.parts) {
    if (!hull.bounds.overlaps({a, b}, range))
      continue;
    for (const auto &face : hull.faces) {
      const auto [axis, surface] = capsule_distance(a, b, face);
      const auto delta = surface - axis;
      const float distance = square(delta);
      if (distance >= closest)
        continue;
      closest = distance;
      contact.point = surface;
      contact.normal = distance > 1e-10f ? normalized(delta) : face.source_normal * -1;
      contact.external = other.velocity;
      contact.actor = &other;
      contact.depth = other.radius - std::sqrt(distance);
      found = true;
    }
  }
  return found && (contact.depth > 0 || dot(contact.relative(), contact.normal) < -.005f);
}
} // namespace

struct ForgeDynamics::Impl {
  std::vector<Rigid> bodies;
  std::vector<ForgeObject> poses;
  std::vector<unsigned> broken;
  std::vector<Contact> contacts;

  const ForgeObject &pose(const Rigid &piece) const {
    return piece.index == immobile ? piece.authored : poses[piece.index];
  }
  void update_broken() {
    broken.clear();
    for (const auto &piece : bodies)
      if (piece.broken)
        broken.push_back(piece.authored.id);
  }

  bool visible(const CollisionWorld &world, const Rigid &piece, Vec3 origin, Vec3 point) const {
    const Vec3 delta = point - origin;
    const float distance = length(delta);
    if (distance <= 2 * skin)
      return true;
    const auto start = origin + delta * (skin / distance);
    const auto limit = distance - 2 * skin;
    // Include a map contact at the endpoint. A structure's base may
    // sit flush against the far side of the floor that provides cover.
    if (world.raycast_without_forge(start, delta, distance))
      return false;
    const Bounds segment{minimum(start, point), maximum(start, point)};
    for (const auto &other : bodies)
      if (&other != &piece && !other.broken && other.bounds.overlaps(segment) &&
          forge_hit(pose(other), start, delta, limit))
        return false;
    return true;
  }

  bool detonate(const CollisionWorld &world, const ForgeBlast &blast) {
    if (!(blast.radius > 0 && blast.strength > 0) || !std::isfinite(blast.radius) ||
        !std::isfinite(blast.strength) || !bounded(blast.position, 2 * forge_coordinate_limit))
      return false;
    // All objects see the same cover for this event. Defer removing
    // breakables until every candidate has been tested. A later event in
    // the same tick can then pass through the newly opened space.
    std::vector<Rigid *> destroyed;
    for (auto &piece : bodies) {
      if (piece.broken || (piece.index == immobile && !piece.authored.breakable) ||
          !piece.bounds.overlaps({blast.position, blast.position}, blast.radius))
        continue;
      // Use the nearest point of a real convex part. A blast in a doorway
      // should not hit a wall spanning the arch's empty centre.
      Vec3 point{};
      float distance = blast.radius;
      for (const auto &part : piece.parts) {
        if (Features(part).contains(blast.position)) {
          point = blast.position;
          distance = 0;
          break;
        }
        for (const auto &face : part.faces) {
          const auto p = collision_triangle_closest_point(blast.position, face);
          const auto d = length(p - blast.position);
          if (d < distance) {
            point = p;
            distance = d;
          }
        }
      }
      if (!(distance < blast.radius) || !visible(world, piece, blast.position, point))
        continue;
      if (piece.authored.breakable && piece.authored.id) {
        destroyed.push_back(&piece);
        continue;
      }
      if (piece.index == immobile)
        continue;
      piece.quiet = 0;
      // Custom geometry has no per-tag impulse scale. Use the supplied
      // game response with linear distance falloff and the actual inertia.
      Vec3 direction = normalized(point - blast.position);
      if (square(direction) < .5f)
        direction = normalized(piece.center - blast.position);
      if (square(direction) < .5f)
        direction = {0, 0, 1};
      const auto impulse = direction * (std::min(blast.strength, 20.f) * (1.f - distance / blast.radius));
      piece.velocity = limited(piece.velocity + impulse * piece.inverse_mass(), 20.f);
      piece.spin = limited(piece.spin + piece.inertia(cross(point - piece.center, impulse)), 12.f);
    }
    for (auto *piece : destroyed) {
      piece->broken = true;
      piece->velocity = {};
      piece->spin = {};
    }
    return !destroyed.empty();
  }

  bool advance(const CollisionWorld &world, std::span<const Body> occupants, const CollisionWorld *bsp) {
    float sweep = 0;
    bool active = false;
    for (auto &piece : bodies) {
      if (piece.broken || piece.index == immobile)
        continue;
      if (!piece.awake() && piece.rest.changed(world, poses, occupants, broken))
        piece.quiet = 0;
      if (!piece.awake() && piece.pushable())
        for (const auto &other : occupants) {
          Contact contact{piece, nullptr, {}, {}, {}, 0};
          if (occupant_contact(piece, other, contact) &&
              (contact.depth > .003f || dot(other.velocity, contact.normal) > .01f)) {
            piece.quiet = 0;
            break;
          }
        }
      if (!piece.awake())
        continue;
      active = true;
      piece.supported = false;
      const float radius = length(piece.bounds.high - piece.bounds.low) * .5f;
      const float travel =
          (length(piece.velocity) + radius * length(piece.spin) + retail_gravity * tick_seconds) *
          tick_seconds;
      sweep = std::max(sweep, travel);
    }
    if (!active)
      return false;
    const auto steps = std::clamp(unsigned(std::ceil(sweep / .045f)), 3u, 24u);
    const float dt = tick_seconds / float(steps);
    const float margin = sweep + .05f;
    const Vec3 extra{margin, margin, margin};
    // Each movement republishes the composed views. Reuse the immutable
    // structure tree and visit the small live scenery/device/prop suffix
    // directly, avoiding a complete map BVH rebuild on each moving tick.
    const auto &base =
        bsp && bsp->triangles().data() == world.triangles().data() && bsp->size() <= world.size() ? *bsp
                                                                                                  : world;
    for (auto &piece : bodies) {
      if (piece.broken || piece.index == immobile || (!piece.awake() && !piece.pushable()))
        continue;
      const Bounds swept{piece.bounds.low - extra, piece.bounds.high + extra};
      piece.map_candidates = base.query(swept.low, swept.high);
      for (auto i = base.size(); i < world.size(); ++i) {
        const auto &face = world.triangles()[i];
        if (face.source.record == CollisionSurfaceIdentity::forge_record)
          continue;
        Bounds range;
        range.add(face.a);
        range.add(face.b);
        range.add(face.c);
        if (swept.overlaps(range))
          piece.map_candidates.push_back(i);
      }
    }
    for (unsigned sub = 0; sub < steps; ++sub) {
      contacts.clear();
      for (auto &piece : bodies) {
        piece.correction = {};
        if (piece.awake())
          piece.integrate(dt);
      }
      for (auto &a : bodies) {
        if (!a.awake())
          continue;
        const auto start = contacts.size();
        collide_map(contacts, a, world);
        for (auto &b : bodies) {
          if (&a == &b || b.broken || (b.awake() && a.index > b.index) || !a.bounds.overlaps(b.bounds))
            continue;
          for (const auto &pa : a.parts)
            for (const auto &pb : b.parts)
              if (pa.bounds.overlaps(pb.bounds))
                collide(contacts, a, &b, Features(pa), Features(pb));
        }
        for (const auto &other : occupants) {
          Contact contact{a, nullptr, {}, {}, {}, 0};
          if (occupant_contact(a, other, contact))
            contacts.push_back(contact);
        }
        vertical_support(a, std::span(contacts).subspan(start));
      }
      for (auto &c : contacts)
        c.correct();
      for (unsigned i = 0; i < 5; ++i) {
        for (auto &c : contacts)
          c.solve();
        for (auto it = contacts.rbegin(); it != contacts.rend(); ++it)
          it->solve();
      }
      for (auto &piece : bodies)
        if (piece.awake()) {
          piece.center = piece.center + piece.correction;
          piece.velocity = limited(piece.velocity, 20.f);
          piece.spin = limited(piece.spin, 12.f);
          if (piece.supported)
            piece.spin = piece.spin * (1.f - 1.8f * dt);
        }
    }
    bool changed = false;
    for (auto &piece : bodies) {
      if (!piece.awake())
        continue;
      auto &pose = poses[piece.index];
      auto position = piece.position(), rotation = angles(piece.basis);
      if (!bounded(position, forge_coordinate_limit) || !bounded(rotation, std::numbers::pi_v<float>)) {
        // Stop at the last representable pose. Never send nonfinite values
        // or produce an unbounded fall beneath the addressable map.
        piece.basis = forge_basis(pose.rotation);
        piece.center = pose.position + piece.basis.rotate(piece.shape->center);
        piece.quiet = sleep_ticks;
      } else {
        changed |= !same(pose.position, position) || !same(pose.rotation, rotation);
        pose.position = position;
        pose.rotation = rotation;
        if (piece.supported && square(piece.velocity) < .0004f && square(piece.spin) < .0025f)
          ++piece.quiet;
        else
          piece.quiet = 0;
      }
      if (!piece.awake()) {
        piece.velocity = {};
        piece.spin = {};
        piece.transform();
        piece.rest.clear();
        for (const auto &c : contacts)
          c.remember(piece, world);
      }
    }
    contacts.clear();
    return changed;
  }
};

ForgeDynamics::ForgeDynamics() : impl_(std::make_unique<Impl>()) {}
ForgeDynamics::~ForgeDynamics() = default;
void ForgeDynamics::sync(const ForgeVariant &variant, const ForgeDynamics *previous) {
  auto next = std::make_unique<Impl>();
  const auto *old = previous ? previous->impl_.get() : impl_.get();
  for (const auto &object : variant.objects) {
    if (!forge_structure(object.piece))
      continue;
    const bool moving = object.physics == ForgeMode::normal;
    auto &body = next->bodies.emplace_back(object, moving ? unsigned(next->poses.size()) : immobile);
    if (moving)
      next->poses.push_back(object);
    if (!object.id)
      continue;
    for (const auto &prior : old->bodies) {
      if (prior.authored.id != object.id || prior.authored.piece != object.piece ||
          !same(prior.authored.position, object.position) || !same(prior.authored.rotation, object.rotation))
        continue;
      body.broken = prior.broken && object.breakable;
      if (!moving || prior.index == immobile)
        break;
      auto &pose = next->poses.back();
      const auto &last = old->poses[prior.index];
      pose.position = last.position;
      pose.rotation = last.rotation;
      body.center = prior.center;
      body.basis = prior.basis;
      body.velocity = prior.velocity;
      body.spin = prior.spin;
      // Recheck support on edits, including when a supporting deck was removed.
      body.transform();
      break;
    }
  }
  next->update_broken();
  impl_ = std::move(next);
}
bool ForgeDynamics::step(const CollisionWorld &map, std::span<const Body> occupants,
                         const CollisionWorld *bsp, std::span<const ForgeBlast> blasts) {
  bool destroyed = false;
  if (!blasts.empty()) {
    // The last substep can end with a small positional correction.
    for (auto &piece : impl_->bodies)
      if (piece.awake())
        piece.transform();
    for (const auto &blast : blasts)
      destroyed |= impl_->detonate(map, blast);
    if (destroyed)
      impl_->update_broken();
  }
  return impl_->advance(map, occupants, bsp) || destroyed;
}
std::span<const ForgeObject> ForgeDynamics::poses() const {
  return impl_->poses;
}
std::span<const unsigned> ForgeDynamics::broken() const {
  return impl_->broken;
}
bool ForgeDynamics::receive(std::span<const ForgeObject> poses, std::span<const unsigned> broken) {
  if (broken.size() > forge_breakable_limit)
    return false;
  for (auto at = broken.begin(); at != broken.end(); ++at) {
    if (!*at || std::find(broken.begin(), at, *at) != at ||
        std::ranges::none_of(impl_->bodies, [&](const Rigid &body) {
          return body.authored.breakable && body.authored.id == *at;
        }))
      return false;
  }
  bool changed = false;
  for (auto &body : impl_->bodies) {
    if (!body.authored.breakable)
      continue;
    const bool removed = std::ranges::find(broken, body.authored.id) != broken.end();
    changed |= body.broken != removed;
    body.broken = removed;
  }
  if (changed)
    impl_->update_broken();
  for (const auto &in : poses) {
    if (!in.id || !bounded(in.position, forge_coordinate_limit) ||
        !bounded(in.rotation, std::numbers::pi_v<float>))
      continue;
    for (auto &b : impl_->bodies) {
      if (b.index == immobile || in.id != b.authored.id || in.piece != b.authored.piece)
        continue;
      auto &out = impl_->poses[b.index];
      if (same(in.position, out.position) && same(in.rotation, out.rotation))
        break;
      out.position = in.position;
      out.rotation = in.rotation;
      b.basis = forge_basis(out.rotation);
      b.center = out.position + b.basis.rotate(b.shape->center);
      b.transform();
      changed = true;
      break;
    }
  }
  return changed;
}
std::shared_ptr<const CollisionWorld> ForgeDynamics::solids() const {
  std::vector<CollisionTriangle> results;
  for (const auto &body : impl_->bodies)
    if (!body.broken)
      append_forge_collision(impl_->pose(body), results);
  return std::make_shared<const CollisionWorld>(std::move(results));
}
} // namespace halo2
