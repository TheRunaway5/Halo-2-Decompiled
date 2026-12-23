#pragma once
#include "halo2/forge.hpp"
#include "halo2/forge_geometry.hpp"
#include "halo2/forge_session.hpp"
#include "halo2/multiplayer.hpp"
#include <algorithm>
#include <bit>
#include <cstdlib>
#include <iostream>
#include <set>

namespace halo2 {
// Shared placements must have identical indices and variant meanings on
// both peers. Also include the donor name so a missing map fails loading.
inline std::uint64_t forge_catalog_fingerprint(const LevelContent &content) {
  std::uint64_t value = 14695981039346656037ull;
  const auto mix = [&](std::uint32_t v) {
    for (unsigned n = 0; n < 32; n += 8)
      value = (value ^ ((v >> n) & 255u)) * 1099511628211ull;
  };
  for (unsigned i = 0; i < content.objects.size(); ++i) {
    const auto &row = content.objects[i];
    if (row.forge_source_map.empty()) continue;
    mix(i);
    mix(row.definition);
    mix(row.variant);
    mix(std::bit_cast<std::uint32_t>(row.scale));
    for (unsigned char c : row.forge_source_map) mix(c);
    mix(0);
  }
  return value;
}

// The saved layout holds spawn positions. During play, substitute the
// current rigid transforms only in the view drawn by this machine.
class ForgeRuntime {
public:
  void start(const ForgeVariant &layout) { local_ = layout; }

  bool update_local(MultiplayerMatch &match, const ForgeVariant &layout) {
    if (!same_forge_layout(layout, local_)) {
      match.apply_forge(layout, false);
      local_ = layout;
    }
    // Ordinary static solo editing can pause. Dropped bodies need the
    // native clock even while the monitor is still flying.
    return std::ranges::any_of(local_.objects, [](const auto &o) {
      return o.breakable || forge_copy(o.piece) || forge_placement(o.piece) ||
             (forge_structure(o.piece) && o.physics == ForgeMode::normal);
    });
  }

  void synchronize(ForgeSession &session, MultiplayerMatch &match, bool host) {
    if (revision_ != session.revision()) {
      revision_ = session.revision();
      handles_.clear();
      reported_.clear();
      moved_.clear();
      broken_.clear();
      sample_tick_.reset();
      damage_tick_.reset();
      damage_samples_ = 0;
    }
    if (host) {
      handles_.clear();
      for (const auto &o : session.layout().objects)
        if (forge_copy(o.piece))
          handles_.push_back(match.forge_copy_handle(o.id));
      const auto tick = std::uint32_t(match.simulation().ticks());
      session.publish_motion(tick, match.forge_moving(), handles_, match.forge_broken());
      if (trace_) observe_damage(match, tick);
    } else if (auto sample = session.take_motion()) {
      match.forge_move_replica(sample->pieces, sample->broken);
      if (trace_) observe_damage(match, sample->tick);
      handles_ = std::move(sample->handles);
    }
  }

  void draw(ForgeGeometry &geometry, std::vector<Vertex> &vertices, const ForgeVariant &layout,
            std::span<const ForgeObject> moving, std::span<const unsigned> broken, const ForgeEditor *monitor) {
    const auto selected = monitor ? monitor->selected() : std::nullopt;
    if (moving.empty() && (monitor || broken.empty())) {
      geometry.append(vertices, layout.objects, monitor != nullptr, selected);
      return;
    }
    view_ = layout.objects;
    for (std::size_t i = 0; i < view_.size(); ++i) {
      auto &o = view_[i];
      if (!forge_structure(o.piece) || o.physics != ForgeMode::normal ||
          (monitor && monitor->holding() && selected == i))
        continue;
      const auto pose = std::ranges::find(moving, o.id, &ForgeObject::id);
      if (pose != moving.end() && pose->piece == o.piece) {
        o.position = pose->position;
        o.rotation = pose->rotation;
      }
    }
    if (!monitor && !broken.empty())
      std::erase_if(view_, [&](const auto &o) {
        return o.breakable && std::ranges::find(broken, o.id) != broken.end();
      });
    geometry.append(vertices, view_, monitor != nullptr, selected);
  }

  // The online harness checks both ends against the actual gameplay
  // banks. Receiving an editor record alone cannot satisfy this check.
  void observe(const ForgeVariant &layout, const MultiplayerState &frame,
               std::span<const ForgeObject> moving, std::span<const unsigned> broken, const LevelContent &content) {
    if (!trace_) return;
    for (const auto id : broken)
      if (broken_.insert(id).second)
        std::cout << "ONLINE Forge broken id=" << id << " revision=" << revision_
                  << " tick=" << frame.tick << std::endl;
    if (!moving.empty() && (!sample_tick_ || std::int32_t(frame.tick - *sample_tick_) >= 15)) {
      sample_tick_ = frame.tick;
      for (const auto &pose : moving)
        std::cout << "ONLINE Forge pose id=" << pose.id << " revision=" << revision_
                  << " tick=" << frame.tick << " height=" << pose.position.z
                  << " x=" << pose.position.x << " y=" << pose.position.y << std::endl;
      if (std::ranges::any_of(layout.objects, &ForgeObject::breakable))
        for (unsigned slot = 0; slot < frame.players.size(); ++slot) {
          const auto &p = frame.players[slot];
          if (p.connected && !p.dead)
            std::cout << "ONLINE Forge actor slot=" << slot << " tick=" << frame.tick
                      << " pitch=" << p.pitch << " yaw=" << p.yaw << " x=" << p.position.x
                      << " y=" << p.position.y << " z=" << p.position.z << " inventory="
                      << unsigned(p.grenades[0]) << "," << unsigned(p.grenades[1]) << std::endl;
        }
    }
    std::size_t index = 0;
    for (const auto &o : layout.objects) {
      if (forge_structure(o.piece) && o.physics == ForgeMode::normal) {
        const auto pose = std::ranges::find(moving, o.id, &ForgeObject::id);
        if (pose != moving.end() && pose->position.z < o.position.z - .05f && moved_.insert(o.id).second)
          std::cout << "ONLINE Forge falling id=" << o.id << " revision=" << revision_ << std::endl;
      }
      if (!forge_copy(o.piece) || index >= handles_.size()) continue;
      const auto handle = handles_[index++];
      if (handle == null_datum || reported_.contains(handle)) continue;
      const bool vehicle = o.piece == ForgePiece::new_vehicle;
      const bool exists = vehicle ? std::ranges::any_of(frame.world_vehicles, [&](const auto &v) {
        return v.handle == handle && v.placement == o.placement;
      }) : std::ranges::any_of(frame.source_dynamic_objects, [&](const auto &p) {
        return p.object == handle && p.type == 11 && p.definition == content.objects.at(o.placement).definition;
      });
      if (exists && std::ranges::any_of(frame.source_body_poses, [&](const auto &p) {
            return p.object == handle && !p.nodes.empty();
          })) {
        reported_.insert(handle);
        std::cout << "ONLINE Forge live " << (vehicle ? "vehicle" : "prop") << " id=" << o.id
                  << " generation=" << handle << " revision=" << revision_
                  << " donor=" << content.objects.at(o.placement).forge_source_map
                  << " definition=" << content.objects.at(o.placement).definition << std::endl;
      }
    }
  }
private:
  // Rendered player snapshots can lag motion packets. Compare both peers'
  // actual installed transforms on the same authority tick after a break.
  void observe_damage(const MultiplayerMatch &match, std::uint32_t tick) {
    if (match.forge_broken().empty() || damage_tick_ == tick || damage_samples_ >= 45) return;
    damage_tick_ = tick;
    ++damage_samples_;
    for (const auto &pose : match.forge_moving())
      std::cout << "ONLINE Forge impulse id=" << pose.id << " tick=" << tick
                << " x=" << pose.position.x << " y=" << pose.position.y << " z=" << pose.position.z
                << " rotation=" << pose.rotation.x << ',' << pose.rotation.y << ',' << pose.rotation.z << std::endl;
  }
  ForgeVariant local_;
  std::vector<ForgeObject> view_;
  std::vector<std::uint32_t> handles_;
  unsigned revision_{};
  std::optional<std::uint32_t> sample_tick_;
  std::optional<std::uint32_t> damage_tick_;
  unsigned damage_samples_{};
  const bool trace_ = std::getenv("HALO2_TRACE_FORGE") != nullptr;
  std::set<unsigned> reported_, moved_, broken_;
};
} // namespace halo2
