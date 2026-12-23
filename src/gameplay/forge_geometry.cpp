#include "halo2/forge_geometry.hpp"
#include "halo2/content.hpp"
#include <algorithm>
#include <cmath>
#include <numbers>

namespace halo2 {
namespace {
// A single local triangle list per model is shared by picking, player
// collision and presentation. Keep the apertures and ramps in all three.
enum class Finish { panel, trim, paint, lamp };
struct Face {
  std::array<Vec3, 3> point;
  std::array<Vec2, 3> uv;
  Vec3 normal, tangent;
  Finish finish;
};
struct Shape {
  std::vector<Face> faces;
  std::vector<unsigned> parts;
  void triangle(Vec3 a, Vec3 b, Vec3 c, Finish finish, Vec2 u = {}, Vec2 v = {1, 0}, Vec2 w = {1, 1}) {
    faces.push_back({{a, b, c}, {u, v, w}, normalized(cross(b - a, c - a)), normalized(b - a), finish});
  }
  void quad(Vec3 a, Vec3 b, Vec3 c, Vec3 d, Finish finish) {
    const float width = std::max(1.f, std::round(length(b - a)));
    const float height = std::max(1.f, std::round(length(d - a)));
    triangle(a, b, c, finish, {}, {width, 0}, {width, height});
    triangle(a, c, d, finish, {}, {width, height}, {0, height});
    faces.back().tangent = normalized(b - a);
  }
  void box(Vec3 lo, Vec3 hi, Finish finish = Finish::panel) {
    parts.push_back(12);
    const Vec3 x{hi.x - lo.x, 0, 0}, y{0, hi.y - lo.y, 0}, z{0, 0, hi.z - lo.z};
    for (const auto &[a, b] : {std::pair{x, y}, std::pair{y, z}, std::pair{z, x}}) {
      quad(lo, lo + b, lo + a + b, lo + a, finish);
      quad(hi, hi - a, hi - a - b, hi - b, finish);
    }
  }
  // Eight-sided cargo shells and pillar collars with contrasting chamfers.
  void chamfered(float r, float cut, float low, float high, Finish finish) {
    parts.push_back(28);
    const float s = r - cut;
    const std::array<Vec3, 8> corners{{{r, -s, low},
                                       {r, s, low},
                                       {s, r, low},
                                       {-s, r, low},
                                       {-r, s, low},
                                       {-r, -s, low},
                                       {-s, -r, low},
                                       {s, -r, low}}};
    const Vec3 rise{0, 0, high - low};
    const auto uv = [&](Vec3 p) { return Vec2{.5f + p.x / (2 * r), .5f + p.y / (2 * r)}; };
    for (unsigned i = 0; i < corners.size(); ++i) {
      const auto a = corners[i], b = corners[(i + 1) % corners.size()];
      quad(a, b, b + rise, a + rise, i % 2 ? Finish::trim : finish);
      if (i && i + 1 < corners.size()) {
        const auto c = corners[0];
        triangle(c, b, a, finish, uv(c), uv(b), uv(a));
        triangle(c + rise, a + rise, b + rise, finish, uv(c), uv(a), uv(b));
      }
    }
  }
  void handrail(float length, float z, float across, bool along_x) {
    const auto post = [&](float along, float side, float height) {
      return along_x ? Vec3{along, across + side, z + height} : Vec3{across + side, along, z + height};
    };
    for (float center : {-length + .0625f, 0.f, length - .0625f})
      box(post(center - .0625f, -.05f, 0), post(center + .0625f, .05f, .4f), Finish::trim);
    box(post(-length, -.0625f, .4f), post(length, .0625f, .5f), Finish::paint);
  }
  void marker(ForgePiece piece, float radius) {
    // A segmented collar and an arrow head mark the exit/facing direction.
    constexpr unsigned segments = 16;
    const auto radial = [&](unsigned i) {
      return direction((i % segments) * (2 * std::numbers::pi_v<float> / segments)) * radius;
    };
    constexpr Vec3 rise{0, 0, .045f};
    for (unsigned i = 0; i < segments; ++i) {
      const auto a = radial(i), b = radial(i + 1);
      quad(a, b, b + rise, a + rise, Finish::trim);
      quad(a + rise, b + rise, b * .76f + rise, a * .76f + rise, i % 4 == 0 ? Finish::trim : Finish::lamp);
    }
    triangle({-.35f * radius, -.47f * radius, .05f}, {.68f * radius, 0, .05f},
             {-.35f * radius, .47f * radius, .05f}, Finish::lamp);
    if (forge_placement(piece) || forge_copy(piece)) {
      // Editor-only symbols for a map's real vehicle or loose prop.
      if (forge_template_piece(piece) == ForgePiece::vehicle) {
        box({-.34f, -.16f, .24f}, {.34f, .16f, .4f}, Finish::paint);
        box({-.16f, -.15f, .4f}, {.1f, .15f, .54f}, Finish::lamp);
        for (float x : {-.21f, .21f})
          for (float y : {-.19f, .19f})
            box({x - .08f, y - .04f, .16f}, {x + .08f, y + .04f, .32f}, Finish::trim);
      } else {
        box({-.19f, -.19f, .17f}, {.19f, .19f, .55f}, Finish::paint);
        box({-.2f, -.2f, .34f}, {.2f, .2f, .38f}, Finish::lamp);
      }
      return;
    }
    if (piece == ForgePiece::spawn) {
      // Arrow on a short mast, visible above a placed floor even from the side.
      box({-.08f, -.035f, .05f}, {-.035f, .035f, .66f}, Finish::paint);
      triangle({-.035f, 0, .43f}, {.33f, 0, .56f}, {-.035f, 0, .69f}, Finish::lamp);
      return;
    }
    // Inward and outward chevrons distinguish the two ends of a teleporter.
    // A lift has three rising rungs on each side.
    const bool lift = piece == ForgePiece::lift;
    for (float y : {-.33f, .33f}) {
      for (unsigned i = 0; i < (lift ? 3u : 2u); ++i) {
        const float z = .16f + i * .17f;
        const float apex = z + (piece == ForgePiece::sender ? -.1f : .1f);
        const Vec3 width{0, 0, .055f}, center{0, y, apex};
        for (float x : {-.17f, .17f}) {
          const Vec3 side{x, y, z};
          quad(side, center, center + width, side + width, Finish::lamp);
        }
      }
    }
  }
};

Shape make_shape(ForgePiece piece) {
  Shape s;
  const auto h = forge_pieces.at(unsigned(piece)).half_size;
  switch (piece) {
  case ForgePiece::block:
  case ForgePiece::floor:
  case ForgePiece::deck:
  case ForgePiece::wall:
    s.box(h * -1, h);
    break;
  case ForgePiece::crate:
    s.chamfered(h.x, .07f, -h.z, -.29f, Finish::paint);
    s.chamfered(.35f, .07f, -.29f, .29f, Finish::panel);
    s.chamfered(h.x, .07f, .29f, h.z, Finish::paint);
    break;
  case ForgePiece::column:
    s.chamfered(h.x, .06f, -h.z, -.82f, Finish::paint);
    s.chamfered(.21f, .08f, -.82f, .82f, Finish::panel);
    s.chamfered(h.x, .06f, .82f, h.z, Finish::paint);
    break;
  case ForgePiece::barrier:
    s.box(h * -1, {h.x, h.y, -.12f}, Finish::trim);
    s.box({-.11f, -h.y, -.12f}, {.11f, h.y, .17f});
    s.box({-.13f, -h.y, .17f}, {.13f, h.y, h.z}, Finish::paint);
    break;
  case ForgePiece::railing:
    s.handrail(h.y, -h.z, 0, false);
    break;
  case ForgePiece::arch:
  case ForgePiece::window:
    s.box(h * -1, {h.x, -.75f, .5f});
    s.box({-h.x, .75f, -h.z}, {h.x, h.y, .5f});
    s.box({-h.x, -h.y, .5f}, h, Finish::paint);
    if (piece == ForgePiece::window)
      s.box({-h.x, -.75f, -h.z}, {h.x, .75f, -.25f}, Finish::trim);
    break;
  case ForgePiece::ramp:
  case ForgePiece::slope: {
    s.parts.push_back(8);
    const Vec3 a{-h.x, -h.y, -h.z}, b{h.x, -h.y, -h.z}, c{h.x, -h.y, h.z}, side{0, 2 * h.y, 0};
    s.quad(a, c, c + side, a + side, Finish::panel);
    s.quad(a, a + side, b + side, b, Finish::trim);
    s.quad(b, b + side, c + side, c, Finish::panel);
    s.triangle(a, b, c, Finish::paint);
    s.triangle(a + side, c + side, b + side, Finish::paint, {}, {1, 1}, {1, 0});
    break;
  }
  case ForgePiece::bridge:
    s.box(h * -1, {h.x, h.y, -.125f});
    for (float side : {-1.f, 1.f})
      s.handrail(h.x, -.125f, side * (h.y - .0625f), true);
    break;
  case ForgePiece::bunker:
    s.box({-h.x, -h.y, .5f}, h, Finish::trim);
    s.box(h * -1, {-.75f, h.y, .5f});
    s.box({-.75f, -h.y, -h.z}, {.75f, -.75f, .5f});
    s.box({.75f, -h.y, -h.z}, {h.x, h.y, -.25f}, Finish::paint);
    for (float y : {-1.f, .75f})
      s.box({.75f, y, -.25f}, {h.x, y + .25f, .5f});
    break;
  case ForgePiece::spawn:
  case ForgePiece::vehicle:
  case ForgePiece::prop:
  case ForgePiece::new_vehicle:
  case ForgePiece::new_prop:
  case ForgePiece::sender:
  case ForgePiece::receiver:
  case ForgePiece::lift:
    s.marker(piece, h.x);
    break;
  case ForgePiece::count:
    break;
  }
  return s;
}
const Shape &shape(ForgePiece piece) {
  static const auto catalog = [] {
    std::array<Shape, forge_pieces.size()> result;
    for (unsigned i = 0; i < result.size(); ++i)
      result[i] = make_shape(ForgePiece(i));
    return result;
  }();
  return catalog.at(unsigned(piece));
}

// Seamless brushed plate. A chamfered recess, corner fasteners, hazard
// hashes and a narrow vent are stamped into the texture, so detail costs
// no extra draws and never changes a player's footing.
Texture plate() {
  constexpr int size = 128;
  Texture texture;
  texture.width = texture.height = size;
  texture.format = 11;
  std::vector<std::byte> pixels;
  unsigned grain = 1;
  for (int y = 0; y < size; ++y)
    for (int x = 0; x < size; ++x) {
      const int dx = std::min(x, size - 1 - x), dy = std::min(y, size - 1 - y);
      const int edge = std::min({dx, dy, dx + dy - 12});
      grain = grain * 1664525u + 1013904223u;
      int tone = 205 - y / 12 + int(grain >> 28) - 8;
      if (edge < 1)
        tone = 55;
      else if (edge == 1)
        tone = 242;
      else if (edge < 7)
        tone -= 42;
      else if (edge == 7)
        tone = 104;
      else if (edge < 11)
        tone -= 20;
      if ((dx - 6) * (dx - 6) + (dy - 6) * (dy - 6) < 8)
        tone = dy < 6 ? 74 : 171;
      if (y >= 12 && y < 18 && x > 46 && x < 82 && ((x + y) % 9) < 4)
        tone -= 76;
      if (y >= 108 && y < 114 && dx > 41)
        tone = (x % 5) < 3 ? 57 : 146;
      if (y == 114 && dx > 41)
        tone = 240;
      const auto t = std::byte(tone);
      pixels.insert(pixels.end(), {t, t, t, std::byte{255}});
    }
  std::size_t offset = 0;
  for (unsigned w = size; w; w /= 2) {
    texture.mips.push_back({w, w, offset, w * w * 4});
    for (unsigned y = 0; y + 1 < w; y += 2)
      for (unsigned x = 0; x + 1 < w; x += 2) {
        const auto i = offset + (y * w + x) * 4;
        const auto t = std::byte(
            (int(pixels[i]) + int(pixels[i + 4]) + int(pixels[i + 4 * w]) + int(pixels[i + 4 * w + 4])) / 4);
        pixels.insert(pixels.end(), {t, t, t, std::byte{255}});
      }
    offset += w * w * 4;
  }
  texture.pixels = std::move(pixels);
  return texture;
}

Vec3 color(Vec3 paint, Finish finish, Vec3 normal, bool highlighted) {
  const Vec3 steel{.58f, .66f, .72f};
  auto base = finish == Finish::trim    ? steel * .43f
              : finish == Finish::panel ? steel * .38f + paint * .62f
                                        : paint;
  const float shade = .65f + .18f * normal.z + .17f * normal.x - .1f * normal.y;
  base = finish == Finish::lamp ? base * 1.4f : base * shade;
  return highlighted ? base * .4f + Vec3{.08f, .85f, .45f} : base;
}
} // namespace

std::span<const unsigned> forge_convex_parts(ForgePiece piece) {
  if (forge_pieces.at(unsigned(piece)).marker) return {};
  return shape(piece).parts;
}

void append_forge_collision(const ForgeObject &object, std::vector<CollisionTriangle> &out) {
  if (forge_pieces.at(unsigned(object.piece)).marker)
    return;
  const auto basis = forge_basis(object.rotation);
  const auto point = [&](Vec3 p) { return object.position + basis.rotate(p); };
  for (const auto &face : shape(object.piece).faces) {
    const auto &[a, b, c] = face.point;
    const CollisionSurfaceIdentity id{-1, CollisionSurfaceIdentity::forge_record, std::int32_t(out.size())};
    out.push_back({point(a), point(b), point(c), 0, 0, id, basis.rotate(face.normal)});
  }
}

std::optional<float> forge_hit(const ForgeObject &object, Vec3 origin, Vec3 dir, float limit, Vec3 *normal) {
  if (!(limit >= 0) || !(dot(dir, dir) > 1e-16f))
    return {};
  const auto &info = forge_pieces.at(unsigned(object.piece));
  if (info.marker && normal)
    return {};
  const auto basis = forge_basis(object.rotation);
  const auto local = [&](Vec3 v) {
    return Vec3{dot(v, basis.forward), dot(v, basis.left), dot(v, basis.up)};
  };
  const auto o = local(origin - object.position), d = local(normalized(dir));
  const auto h = info.half_size;
  // The visible rings are hollow. Treat a marker's entire editing volume as
  // grabbable, but let rays pass through the openings in physical pieces.
  const auto center = info.marker ? Vec3{0, 0, h.z} : Vec3{};
  float near = 0, far = limit;
  for (const auto &[p, v, r] :
       {std::array{o.x, d.x, h.x}, std::array{o.y, d.y, h.y}, std::array{o.z - center.z, d.z, h.z}}) {
    if (std::abs(v) < 1e-7f) {
      if (std::abs(p) > r)
        return {};
    } else {
      const auto a = (-r - p) / v, b = (r - p) / v;
      near = std::max(near, std::min(a, b));
      far = std::min(far, std::max(a, b));
    }
    if (near > far)
      return {};
  }
  // Entering monitor mode at a respawn places the eye inside its marker.
  // Let the reticle reach pieces ahead until the camera has flown clear.
  if (info.marker)
    return near > 0 ? std::optional{near} : std::nullopt;
  std::optional<float> hit;
  for (const auto &face : shape(object.piece).faces) {
    const auto &[a, b, c] = face.point;
    const auto e = b - a, f = c - a, q = o - a, p = cross(d, f);
    const float det = dot(e, p);
    if (std::abs(det) < 1e-8f)
      continue;
    const float u = dot(q, p) / det;
    const auto r = cross(q, e);
    const float v = dot(d, r) / det, t = dot(f, r) / det;
    if (u >= 0 && v >= 0 && u + v <= 1 && t >= 0 && t <= limit) {
      hit = limit = t;
      if (normal)
        *normal = basis.rotate(face.normal) * (det > 0 ? 1.f : -1.f);
    }
  }
  return hit;
}

float forge_support(const ForgeObject &object, Vec3 world_normal) {
  if (forge_pieces.at(unsigned(object.piece)).marker)
    return 0;
  const auto basis = forge_basis(object.rotation);
  const Vec3 local{dot(world_normal, basis.forward), dot(world_normal, basis.left), dot(world_normal, basis.up)};
  float support = 0;
  for (const auto &face : shape(object.piece).faces)
    for (auto p : face.point)
      support = std::max(support, -dot(local, p));
  return support;
}

ForgeGeometry::ForgeGeometry(Mesh &mesh) : material_(unsigned(mesh.materials.size())) {
  auto &m = mesh.materials.emplace_back();
  m.name = "forge/industrial_plate";
  m.source_surface_material = SourceSurfaceMaterial::CoatedMetal;
  m.world_pass = true;
  m.diffuse = plate();
}

void ForgeGeometry::append(std::vector<Vertex> &world, std::span<const ForgeObject> objects, bool editing,
                           std::optional<unsigned> highlighted) const {
  constexpr std::array<Vec3, forge_colors.size()> palette{{{.58f, .66f, .72f},
                                                           {1, .16f, .1f},
                                                           {.1f, .47f, 1},
                                                           {1, .8f, .19f},
                                                           {.22f, .86f, .38f},
                                                           {.74f, .34f, 1},
                                                           {1, .42f, .1f},
                                                           {.08f, .88f, 1}}};
  std::size_t count = world.size();
  for (const auto &object : objects)
    if (editing || !forge_editor_only(object.piece))
      count += shape(object.piece).faces.size() * 3;
  world.reserve(count);
  for (unsigned i = 0; i < objects.size(); ++i) {
    const auto &object = objects[i];
    if (!editing && forge_editor_only(object.piece))
      continue;
    const auto basis = forge_basis(object.rotation);
    const auto paint = palette.at(object.color);
    for (const auto &face : shape(object.piece).faces) {
      Vertex v;
      v.material = material_;
      v.normal = basis.rotate(face.normal);
      v.tangent = basis.rotate(face.tangent);
      v.binormal = cross(v.normal, v.tangent);
      v.color = color(paint, face.finish, v.normal, editing && i == highlighted);
      for (unsigned k = 0; k < 3; ++k) {
        v.source_local_position = face.point[k];
        v.position = object.position + basis.rotate(face.point[k]);
        v.uv = face.finish == Finish::lamp ? Vec2{.5f, .5f} : face.uv[k];
        world.push_back(v);
      }
    }
  }
}
} // namespace halo2
