#include "halo2/forge_monitor.hpp"
#include "halo2/forge_pieces.hpp"
#include "halo2/model.hpp"
#include "halo2/model_selection.hpp"
#include "halo2/object_lighting.hpp"
#include <cmath>
#include <filesystem>
#include <iterator>
#include <limits>

namespace halo2 {
ForgeMonitor::ForgeMonitor(const Cache &cache, Mesh &mesh) {
  // Multiplayer shared has no Monitor biped. These stock levels contain
  // its full render model and authored shell, lens and illumination passes.
  // A prepared MCC map must pass the ordinary native shader admission.
  if (cache.is_vista()) return;
  for (const auto *file : {"08a_deltacliffs.map", "04b_floodlab.map", "06a_sentinelwalls.map",
                           "08b_deltacontrol.map", "07a_highcharity.map"}) {
    const auto path = cache.shared_directory() / file;
    std::error_code error;
    if (!std::filesystem::is_regular_file(std::filesystem::symlink_status(path, error))) continue;
    try {
      const Cache source(path, cache.shared_directory(), cache.original_data());
      if (source.is_vista() || source.is_custom_mcc() || source.is_mcc() != cache.is_mcc()) continue;
      const auto *unit = source.query_tag({.group = tag_groups::biped, .name = R"(objects\characters\monitor\monitor)",
                                           .require_address = true, .minimum_size = 0x268});
      if (!unit) continue;
      const Bytes definition(source.tag_payload(unit->handle()));
      const auto radius = definition.f32(4);
      if (!(radius > 0 && std::isfinite(radius))) continue;
      const auto variant = source.load_initial_model_definition(unit->datum).default_variant;
      const auto selection = source.load_initial_model_selection(unit->datum, variant);
      auto model = source.load_model(unit->datum, true, variant, selection, 5);
      if (model.bones.empty() || model.mesh.vertices.empty()) continue;
      auto vertices = pose_model_world(model, {});
      // Center the camera on monitor_root. Its bind translation places
      // the floating sphere above the biped's ground-relative origin.
      const auto center = model.bones.front().bind.translation;
      std::vector<Material> prepared;
      std::vector<std::size_t> slots(model.mesh.materials.size(), std::numeric_limits<std::size_t>::max());
      for (auto &vertex : vertices) {
        if (vertex.material >= slots.size()) throw FormatError("Monitor vertex exceeds its material bank");
        auto &slot = slots[vertex.material];
        if (slot == std::numeric_limits<std::size_t>::max()) {
          auto &material = model.mesh.materials[vertex.material];
          if ((source.is_mcc() && !source.is_preserved_native_shader(TagHandle{material.source_shader_datum})) ||
              material.lods.empty() || !prepare_dynamic_material(source, material, {}, true, 0.f))
            throw FormatError("Monitor requires an authored dynamic pass: " + material.name);
          slot = mesh.materials.size() + prepared.size();
          if (slot > std::numeric_limits<std::uint32_t>::max()) throw FormatError("Monitor material index overflow");
          prepared.push_back(std::move(material));
        }
        vertex.material = std::uint32_t(slot);
        vertex.position = vertex.position - center;
      }
      mesh.materials.insert(mesh.materials.end(), std::make_move_iterator(prepared.begin()),
                            std::make_move_iterator(prepared.end()));
      vertices_ = std::move(vertices);
      radius_ = radius;
      object_flags_ = definition.u16(2);
      physics_flags_ = definition.u32(0x264);
      return;
    } catch (const FormatError &) {
      // Partial installs may still have another complete campaign owner.
    }
  }
}

std::vector<Vertex> ForgeMonitor::pose(Vec3 position, float yaw, float pitch) const {
  auto world = vertices_;
  const auto basis = forge_basis({0, pitch, yaw});
  for (auto &vertex : world) {
    vertex.position = position + basis.rotate(vertex.position);
    vertex.normal = basis.rotate(vertex.normal);
    vertex.tangent = basis.rotate(vertex.tangent);
    vertex.binormal = basis.rotate(vertex.binormal);
    vertex.incident = basis.rotate(vertex.incident);
  }
  return world;
}
} // namespace halo2
