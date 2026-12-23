#include "halo2/content.hpp"
#include "halo2/forge_geometry.hpp"
#include <iostream>
#include <map>
#include <stdexcept>

namespace {
using namespace halo2;
void check(bool value, const char *message) {
  if (!value)
    throw std::runtime_error(message);
}
void check_piece(const ForgeGeometry &geometry, ForgePiece piece) {
  const auto &info = forge_pieces.at(unsigned(piece));
  const ForgeObject object{piece, {3, -1, .5f}, {.36f, -.42f, 1.3f}, 1};
  const std::array objects{object};
  const auto basis = forge_basis(object.rotation);
  std::vector<Vertex> editor, active, highlighted;
  geometry.append(editor, objects, true);
  geometry.append(active, objects, false, 0);
  geometry.append(highlighted, objects, true, 0);
  check(editor.size() && editor.size() % 3 == 0, "Missing Forge mesh");
  check(highlighted.size() == editor.size() && highlighted[0].color.y > editor[0].color.y,
        "Selected piece is not highlighted");
  if (forge_editor_only(piece))
    check(active.empty(), "Visible respawn marker in player mode");
  else
    check(active.size() == editor.size() && active[0].color.y == editor[0].color.y,
          "Player mode changed piece");
  std::vector<CollisionTriangle> solids;
  append_forge_collision(object, solids);
  check(info.marker ? solids.empty() : solids.size() * 3 == editor.size(), "Forge collision coverage");
  for (const auto &v : editor) {
    check(v.material == 1 && v.bsp_cluster == -1 && !v.lightmap, "Invalid dynamic world binding");
    check(std::abs(length(v.normal) - 1) < .0001f && std::abs(dot(v.tangent, v.normal)) < .0001f,
          "Invalid vertex frame");
    const auto p = v.source_local_position;
    check(length(object.position + basis.rotate(p) - v.position) < .0001f, "Placement transform mismatch");
    check(std::abs(p.x) <= info.half_size.x + .0001f && std::abs(p.y) <= info.half_size.y + .0001f &&
              std::abs(p.z - (info.marker ? info.half_size.z : 0)) <= info.half_size.z + .0001f,
          "Outside palette bounds");
  }
  if (info.marker) {
    const auto hit = forge_hit(object, object.position + basis.up * 2, basis.up * -1, 3);
    check(hit && std::abs(*hit - 1.25f) < .0001f, "Hollow marker cannot be selected");
    check(!forge_hit(object, object.position + basis.up * .62f, basis.forward, 5),
          "Respawn marker obstructs the camera from inside");
    Vec3 normal;
    check(!forge_hit(object, object.position + basis.up * 2, basis.up * -1, 3, &normal) &&
              forge_support(object, basis.up) == 0,
          "Gameplay marker catches surface placement");
    return;
  }
  for (auto n : {Vec3{0, 0, 1}, normalized(Vec3{.5f, .23f, -.8f}), basis.up}) {
    const auto support = forge_support(object, n);
    float contact = 100;
    for (const auto &v : editor)
      contact = std::min(contact, dot(v.position - object.position, n) + support);
    check(std::abs(contact) < .0001f, "Incorrect rotated support distance");
  }
  // Every solid must be closed and consistently wound. Spawn checks rely
  // on the first hit from inside being the back of an outward-facing face.
  using Key = std::array<int, 3>;
  const auto key = [](Vec3 p) {
    return Key{int(std::round(p.x * 1000)), int(std::round(p.y * 1000)), int(std::round(p.z * 1000))};
  };
  std::map<std::pair<Key, Key>, int> edges;
  float volume = 0;
  for (std::size_t i = 0; i < solids.size(); ++i) {
    const auto &t = solids[i];
    const auto first = i * 3;
    for (unsigned k = 0; k < 3; ++k) {
      const auto p = key(editor[first + k].source_local_position),
                 q = key(editor[first + (k + 1) % 3].source_local_position);
      ++edges[{p, q}];
      --edges[{q, p}];
    }
    check(length(t.a - editor[first].position) + length(t.b - editor[first + 1].position) +
                  length(t.c - editor[first + 2].position) <
              .0001f,
          "Collision geometry does not match visual geometry");
    const auto normal = normalized(cross(t.b - t.a, t.c - t.a));
    check(dot(normal, editor[first].normal) > .999f && dot(normal, t.source_normal) > .999f,
          "Winding mismatch");
    volume += dot(t.a - object.position, cross(t.b - t.a, t.c - t.a)) / 6;
  }
  for (const auto &edge : edges)
    check(edge.second == 0, "Open or flipped geometry");
  check(volume > 0, "Inward winding");
}
void run() {
  Mesh mesh;
  mesh.materials.emplace_back();
  ForgeGeometry geometry(mesh);
  check(mesh.materials.size() == 2 && mesh.materials[1].world_pass, "Material registration");
  const auto &plate = mesh.materials[1].diffuse;
  check(plate.format == 11 && !plate.mips.empty() && plate.mips.back().width == 1 &&
            plate.mips.back().offset + plate.mips.back().size == plate.pixels.size(),
        "Incomplete Forge texture");
  for (unsigned i = 0; i < forge_pieces.size(); ++i)
    check_piece(geometry, ForgePiece(i));
  const ForgeObject opening{ForgePiece::arch};
  check(!forge_hit(opening, {-1, 0, 0}, {1, 0, 0}, 2), "Picking blocks the doorway");
  check(forge_hit(opening, {-1, .9f, 0}, {1, 0, 0}, 2) == .75f, "Door jamb cannot be grabbed");
  const ForgeObject ramp{ForgePiece::ramp};
  check(!forge_hit(ramp, {.5f, 0, 2}, {0, 0, -1}, 1.74f) &&
            forge_hit(ramp, {.5f, 0, 2}, {0, 0, -1}, 2) == 1.75f,
        "Ramp selection ignores slope or range");
  Vec3 normal;
  const auto slope = normalized(Vec3{-.5f, 0, 1});
  check(forge_hit(ramp, {.5f, 0, 2}, {0, 0, -1}, 2, &normal) && dot(normal, slope) > .999f,
        "Ramp front normal");
  check(forge_hit(ramp, {0, 0, -.2f}, {0, 0, 1}, 1, &normal) && dot(normal, slope) < -.999f,
        "Ramp back normal must face the camera");
  check(forge_support(ramp, slope * -1) < .0001f, "Ramp support used the empty half of the wedge");
  const ForgeObject wall{ForgePiece::wall, {0, 4, 0}, {0, 0, 1.57079633f}};
  check(forge_hit(wall, {0, 0, 0}, {0, 2, 0}, 10, &normal) == 3.875f && normal.y < -.999f,
        "Rotated wall selection");
  std::vector<Vertex> out;
  const std::array painted{ForgeObject{ForgePiece::floor, {}, {}, 1},
                           ForgeObject{ForgePiece::floor, {}, {}, 2}};
  geometry.append(out, painted, true);
  check(out[0].color.x > out[out.size() / 2].color.x && out[0].color.z < out[out.size() / 2].color.z,
        "Forge paint colors were lost");
}
} // namespace
int main() {
  try {
    run();
  } catch (const std::exception &error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
