#pragma once
#include "halo2/forge_monitor.hpp"
#include "halo2/forge_session.hpp"
#include "halo2/multiplayer.hpp"
#include "halo2/object_light_query.hpp"
#include "halo2/renderer.hpp"
#include "halo2/source_object_view.hpp"
#include <array>
#include <cstdlib>
#include <iostream>

namespace halo2 {
// Editing has one camera per machine. Each remote editor has a different
// object-space pose and a lighting history independent of the parked biped.
class ForgeAvatars {
public:
  ForgeAvatars(const Cache &cache, Mesh &mesh) : model_(cache, mesh) {
    if (!model_.available())
      std::cerr << "Forge Monitor model unavailable. Install Halo 2 campaign maps to see other editors.\n";
  }

  // Snapshot once before WORLD selection. Both the native and the interpolated
  // player bank must make the same decision, including on a mode transition.
  void update(const MultiplayerState &world, unsigned local, bool editing, const ForgeSession *session) {
    for (unsigned slot = 0; slot < multiplayer_capacity; ++slot) {
      auto &entry = slots_[slot];
      const auto &player = world.players[slot];
      if (!player.connected || entry.player != player.source_player) {
        entry = {};
        if (!player.connected) continue;
        entry.player = player.source_player;
      }
      // Do not show a biped during the join window before a peer has
      // published its first camera. Never draw our own shell over its eye.
      entry.pose = session && slot != local ? session->monitor(slot) : std::nullopt;
      entry.hidden = slot == local ? editing : session && (!session->monitor_known(slot) || entry.pose);
      if (!entry.pose) entry.light = {};
    }
  }

  bool hides(unsigned slot) const { return slots_[slot].hidden; }

  void publish(ForgeSession &session, unsigned slot, const Camera &camera) const {
    const auto previous = session.monitor(slot);
    session.set_monitor(ForgeSession::Monitor{camera.position, camera.yaw, camera.pitch});
    if (trace_ && (!previous || length(previous->position - camera.position) > .001f))
      std::cout << "ONLINE Forge camera slot=" << slot << " x=" << camera.position.x
                << " y=" << camera.position.y << " z=" << camera.position.z
                << " yaw=" << camera.yaw << " pitch=" << camera.pitch << std::endl;
  }

  bool hides_owner(const MultiplayerState &world, std::uint32_t owner) const {
    if (owner == null_datum) return false;
    for (unsigned slot = 0; slot < multiplayer_capacity; ++slot) {
      if (!hides(slot)) continue;
      const auto &p = world.players[slot];
      if (owner == p.source_unit || owner == p.source_weapon || owner == p.secondary_weapon.datum)
        return true;
    }
    return false;
  }

  void draw(std::vector<ModelObjectDraw> &draws, const SourceObjectViewLod &view, unsigned local,
            Vec3 camera, float distance_scale, std::int32_t frame, const ObjectLightingDefinition &definition,
            const BspLighting &lighting, const BspSurfaceLighting &surfaces, const CollisionWorld &collision,
            const ObjectSkyLightingDefinition *sky) {
    for (unsigned slot = 0; slot < multiplayer_capacity; ++slot) {
      auto &entry = slots_[slot];
      if (slot == local || !entry.pose) continue;
      const auto &pose = *entry.pose;
      const Vec3 origin = pose.position;
      if (!model_.available() || !view.in_frustum(origin, model_.radius())) continue;
      auto &light = entry.light;
      const float distance = length(origin - camera) * distance_scale;
      const bool due = object_lighting_query_due(light, frame, origin, distance, false);
      ObjectLightQueryContext context;
      context.bank_valid = source_object_light_query_bank_valid(lighting);
      context.object_type = 0;
      context.definition_flags = model_.object_flags();
      context.biped_state = source_biped_light_query_initial_state(model_.physics_flags(), 0);
      const auto query = due ? source_object_light_query(context, [&](unsigned mode) {
        return query_object_lightmap(surfaces, collision, origin,
            ObjectLightMapQueryContext{mode, !(light.sample_valid && light.lighting_valid), 1.f, light.target});
      }, [&] { return query_object_sky_lightmap(surfaces, sky, origin); }) : ObjectLightQueryAdmission{};
      update_object_lighting_cache(light, definition, 0, frame, origin, {}, due,
          query.accepted ? query.query.sample : std::nullopt);
      entry.vertices = model_.pose(origin, pose.yaw, pose.pitch);
      auto &draw = draws.emplace_back();
      draw.vertices = entry.vertices;
      draw.lighting = light.lighting;
      draw.pstencil_sun_caster = true;
      if (trace_ && (!entry.reported || length(origin - *entry.reported) > .05f)) {
        std::cout << "ONLINE Forge avatar viewer=" << local << " slot=" << slot << " model=monitor vertices="
                  << draw.vertices.size() << " x=" << origin.x << " y=" << origin.y << " z=" << origin.z
                  << " yaw=" << pose.yaw << " pitch=" << pose.pitch << std::endl;
        entry.reported = origin;
      }
    }
  }

  void body_drawn(unsigned viewer, unsigned slot, unsigned vertices) {
    if (!trace_ || viewer == slot || !slots_[slot].reported || !vertices) return;
    std::cout << "ONLINE Forge avatar viewer=" << viewer << " slot=" << slot
              << " model=player vertices=" << vertices << std::endl;
    slots_[slot].reported.reset();
  }

private:
  struct Slot {
    std::uint32_t player = null_datum;
    bool hidden{};
    std::optional<ForgeSession::Monitor> pose;
    std::optional<Vec3> reported;
    ObjectLightingCache light;
    std::vector<Vertex> vertices;
  };
  ForgeMonitor model_;
  std::array<Slot, multiplayer_capacity> slots_{};
  const bool trace_ = std::getenv("HALO2_TRACE_FORGE") != nullptr;
};
} // namespace halo2
