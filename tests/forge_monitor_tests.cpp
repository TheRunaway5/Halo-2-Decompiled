#include "halo2/forge_monitor.hpp"
#include "halo2/math.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <filesystem>
#include <iostream>
#include <numbers>

using namespace halo2;
namespace {
void check(bool condition, const char *message) {
  if (!condition) throw FormatError(message);
}
}

int main(int argc, char **argv) try {
  if (argc != 2 || !std::filesystem::is_regular_file(argv[1])) return 77;
  const Cache cache(argv[1]);
  Mesh mesh;
  constexpr unsigned first = 7;
  mesh.materials.resize(first);
  mesh.materials.front().name = "resident";
  const ForgeMonitor monitor(cache, mesh);
  check(mesh.materials.front().name == "resident", "Monitor replaced a resident material");
  if (!monitor.available()) {
    check(monitor.pose({}, 0, 0).empty() && mesh.materials.size() == first,
          "Missing Monitor left a partial model or materials");
    for (const auto *file : {"08a_deltacliffs.map", "04b_floodlab.map", "06a_sentinelwalls.map",
                             "08b_deltacontrol.map", "07a_highcharity.map"})
      check(!std::filesystem::is_regular_file(cache.shared_directory() / file),
            "Installed campaign failed to supply a complete Monitor");
    return 77;
  }
  check(monitor.radius() == .2f && monitor.object_flags() == 2 && monitor.physics_flags() == 19,
        "Monitor lost the stock biped's lighting inputs");
  check(mesh.materials.size() == first + 3, "Expected three used Monitor materials");
  const auto bind = monitor.pose({}, 0, 0);
  check(bind.size() == 3618, "Monitor geometry differs from stock LOD 5");
  constexpr std::array<std::string_view, 3> names{"monitor", "monitor_lens", "monitor_illum"};
  constexpr std::array<unsigned, 3> dimensions{256, 64, 8};
  std::array<unsigned, 3> counts{};
  for (const auto &v : bind) {
    check(v.material >= first && v.material < mesh.materials.size(), "Material index is not mesh-global");
    check(length(v.position) < .11f, "Monitor failed to center on the floating root");
    const auto &material = mesh.materials[v.material];
    const auto name = std::string_view(material.name).substr(material.name.find_last_of('\\') + 1);
    const auto found = std::ranges::find(names, name);
    check(found != names.end(), "Unexpected Monitor material");
    const auto slot = found - names.begin();
    if (!counts[slot]++) {
      check(material.forward_pass && material.forward_pass_index < material.passes.size() &&
                !material.diffuse.pixels.empty() && material.diffuse.width == dimensions[slot] &&
                material.diffuse.height == dimensions[slot],
            "Monitor material lost its compiled shader or texture after campaign cache release");
      std::cout << "Slot " << v.material << ' ' << material.name << ' ' << material.diffuse.width << "x"
                << material.diffuse.height << '\n';
    }
  }
  check(counts == std::array<unsigned, 3>{3378, 120, 120}, "Monitor is missing an authored surface");
  const Vec3 eye{4, 5, 6};
  constexpr float pi = std::numbers::pi_v<float>;
  for (const auto [yaw, pitch] : {Vec2{-1.1f, .73f}, Vec2{pi, 0}, Vec2{0, -.5f * pi}}) {
    const auto world = monitor.pose(eye, yaw, pitch);
    check(world.size() == bind.size(), "Changing editor orientation changed geometry");
    const auto forward = direction(yaw, pitch);
    const Vec3 left{-std::sin(yaw), std::cos(yaw), 0};
    const auto up = cross(forward, left);
    const auto rotate = [&](Vec3 v) { return forward * v.x + left * v.y + up * v.z; };
    Vec3 lens{};
    for (std::size_t i = 0; i < bind.size(); ++i) {
      const auto &a = bind[i], &b = world[i];
      check(a.material == b.material && a.uv.x == b.uv.x && a.uv.y == b.uv.y &&
                length((b.position - eye) - rotate(a.position)) < 1e-6f &&
                length(b.normal - rotate(a.normal)) < 1e-6f &&
                length(b.tangent - rotate(a.tangent)) < 1e-6f &&
                length(b.binormal - rotate(a.binormal)) < 1e-6f,
            "Monitor pose changed UVs, vertex order or tangent frame");
      if (mesh.materials[b.material].name.ends_with("\\monitor_lens")) lens = lens + (b.position - eye);
    }
    check(dot(normalized(lens), forward) > .99f, "Monitor lens did not follow the editor's camera");
  }
  std::cout << "Monitor " << bind.size() / 3 << " triangles, four camera poses and stock biped lighting passed\n";
} catch (const std::exception &e) {
  std::cerr << e.what() << '\n';
  return 1;
}
