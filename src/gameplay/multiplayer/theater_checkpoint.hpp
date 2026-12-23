#pragma once
#include "halo2/effect_sound.hpp"
#include "halo2/hud.hpp"
#include "halo2/multiplayer_pose_continuity.hpp"
#include "halo2/multiplayer_runtime_receipt.hpp"
#include "halo2/multiplayer_scene_runtime_values.hpp"
#include "halo2/multiplayer_scoreboard.hpp"
#include "halo2/muzzle_effects.hpp"
#include "halo2/native_locomotion.hpp"
#include "halo2/native_vehicle_camera.hpp"
#include "halo2/player_screen_flash.hpp"
#include "halo2/pstencil/point_lights.hpp"
#include "halo2/rumble.hpp"
#include "halo2/source_match_authority.hpp"
#include "halo2/source_authority_codec.hpp"
#include "halo2/theater_film.hpp"
#include "runtime/continuation_wire.hpp"
#include "halo2/source_combat_attachments.hpp"
#include "halo2/source_gameplay_fade_tu15.hpp"
#include "halo2/source_map_effects.hpp"
#include "halo2/source_scenery_scene.hpp"
#include "halo2/source_weather_world.hpp"
#include "halo2/world_effects.hpp"
#include <algorithm>

namespace halo2 {
// The enclosing film authenticates the entire private archive before it can
// reach this decoder. The stable identity below couples its two independently
// validated owners across executors. No renderer callback or address is saved.
struct TheaterMatchStart {
  static constexpr std::size_t limit=128ull*1024*1024;
  static auto binding(const TheaterFilm &film,unsigned command) {
    continuation_wire::Writer writer{2048,{}};
    writer.string("Halo2Forever:mp-clip-v1");writer.string(film.map);
    for(auto value:{film.bsp,film.players,film.seed,film.presentation_seed,command})writer.u(value,4);
    return continuation_wire::digest(writer.bytes);
  }
  static std::vector<std::byte> encode(const TheaterFilm &film,unsigned command,SourceMatchAuthority &owner,
      const NativeVehicleCamera &camera,const MultiplayerState &state,std::span<const unsigned> ids,
      std::uint32_t primary,std::uint32_t auxiliary) {
    const auto key=binding(film,command);
    continuation_wire::Writer writer{limit,{}};
    writer.u(1,4);writer.u(primary,4);writer.u(auxiliary,4);
    writer.blob(NativeVehicleCamera::encode_checkpoint(camera.checkpoint(key)),8192);
    // Retain the completed samples as well as observer history. Drawing the
    // initial paused frame must not run an extra 30 Hz camera update.
    for(const auto slot:ids) {
      const auto &p=state.players.at(slot);
      for(const auto *sample:{&p.source_player_camera,&p.source_vehicle_camera,&p.source_death_camera}) {
        writer.boolean(sample->has_value());
        if(!*sample)continue;
        const auto &v=**sample;
        for(auto vector:{v.position,v.forward,v.up})for(auto value:{vector.x,vector.y,vector.z})writer.real(value);
        writer.real(v.horizontal_fov);writer.real(v.aim_displacement);writer.u(v.camera_mode,1);
      }
    }
    writer.blob(encode_source_authority(owner.checkpoint(key)),limit);
    return std::move(writer.bytes);
  }
  struct View {
    std::optional<NativeDeathCameraView> player,vehicle,death;
  };
  std::array<View,4> views;
  std::uint32_t primary{},auxiliary{};
  void restore(const TheaterFilm &film,std::span<const std::byte> bytes,SourceMatchAuthority &owner,
      NativeVehicleCamera &camera,std::span<const unsigned> ids) {
    const auto key=binding(film,film.start_tick);
    continuation_wire::Reader reader{bytes};
    continuation_wire::need(bytes.size()<=limit && reader.u(4)==1);
    primary=std::uint32_t(reader.u(4));auxiliary=std::uint32_t(reader.u(4));
    const auto camera_blob=reader.blob(8192);
    for(auto &view:std::span(views).first(ids.size()))
      for(auto *sample:{&view.player,&view.vehicle,&view.death})if(reader.boolean()) {
        auto &v=sample->emplace();
        for(auto *vector:{&v.position,&v.forward,&v.up})*vector={reader.real(),reader.real(),reader.real()};
        v.horizontal_fov=reader.real();v.aim_displacement=reader.real();v.camera_mode=std::uint8_t(reader.u(1));
      }
    const auto native_blob=reader.blob(limit);
    reader.end();
    const auto native=decode_source_authority(native_blob);
    const auto admissions=owner.player_admissions(ids);
    const auto observer=NativeVehicleCamera::decode_checkpoint(camera_blob,key,
        std::uint32_t(native.match.simulation.ticks),admissions);
    // NativeVehicleCamera validates its owner against the *installed* state.
    // Keep a rollback transaction until both sides have passed validation.
    const auto original=owner.checkpoint(key);
    auto staged=owner.prepare(native,key,admissions);
    if(!owner.commit(std::move(staged)))throw FormatError("Could not restore Theater match");
    try {
      auto prepared=camera.prepare(observer,key);
      if(!camera.commit(std::move(prepared)))throw FormatError("Could not restore Theater observer");
    } catch(...) {
      auto rollback=owner.prepare(original,key);
      if(!owner.commit(std::move(rollback)))throw FormatError("Could not recover Theater initial match");
      throw;
    }
  }
};

// Private to a single local playback. The native and presentation snapshots
// travel together, and are retired before any resident resource owner exits.
// Nothing here is read from a film or written into a clip.
struct TheaterMatchCheckpoint {
  unsigned command{};
  std::size_t next_team_change{};
  // The session never transfers these to another process. Keep the native
  // transaction directly so playback doesn't serialize and inflate each cut.
  SourceMatchAuthority::Checkpoint native;
  Simulation::ReplicaCheckpoint replica;
  MultiplayerState current,previous;
  MultiplayerRuntimeReceiptValues receipt;
  MultiplayerPoseContinuity::Values pose;
  MultiplayerSceneRuntimeValues scene;
  SourceSceneryScene::Checkpoint scenery;
  NativeVehicleCamera::Checkpoint camera;
  std::optional<std::uint32_t> camera_tick;
  std::array<NativeLocomotion::Checkpoint,multiplayer_capacity> gait;
  std::array<bool,multiplayer_capacity> gait_dual{},gait_unavailable{};
  std::array<std::uint32_t,multiplayer_capacity> gait_units{},gait_weapons{};
  NativeMuzzleEffects::Checkpoint muzzle;
  NativeWorldEffects::Checkpoint world;
  SourceMapEffects::Checkpoint map;
  SourceCombatAttachments::Checkpoint combat;
  NativeEffectSounds::Checkpoint sounds;
  pstencil::PointLights::Checkpoint lights;
  SourceGameplayFadePresentationTu15 fade;
  bool fade_available{};
  std::array<RumblePlayer,4> rumble;
  std::array<PlayerScreenFlashPlayer,4> flashes;
  std::uint64_t flash_tick{};
  std::vector<MultiplayerHud::Checkpoint> hud;
  std::optional<MultiplayerScoreboard::Checkpoint> scoreboard;
  double weather_time{};
  std::vector<std::byte> weather;

  std::size_t bytes()const {
    // Charge the full native banks even when backed by sparse temporary
    // files. Include the collision trees and navigation copied by the match.
    const auto storage=[]<class T>(const std::vector<T> &v){return v.capacity()*sizeof(T);};
    const auto geometry=[&](const auto &tree) {
      return storage(tree.triangles)+storage(tree.nodes)+storage(tree.order);
    };
    const auto &sim=native.match.simulation;
    // Replica cuts retain the composed BSP, device banks and scene through
    // shared owners. Budget conservatively for a full-sized native snapshot.
    if(replica.valid())return sizeof(*this)+storage(weather)+storage(hud)+128ull*1024*1024;
    auto total=sizeof(*this)+storage(weather)+storage(hud)+sim.object_bodies.capacity()+
        storage(sim.bsp_geometry.collision)+storage(sim.bsp_geometry.navigation)+
        geometry(sim.bsp_collision)+NativeVehicleCamera::checkpoint_allocation(camera);
    for(const auto &sector:sim.bsp_geometry.navigation)
      total+=storage(sector.polygon)+storage(sector.portals);
    if(sim.fixed_collision)total+=geometry(*sim.fixed_collision);
    if(sim.all_collision)total+=geometry(*sim.all_collision);
    for(const auto &region:native.world.world.bank.regions)
      total+=region.bytes.size()+region.committed.size();
    for(const auto &file:native.world.world.arena.files)total+=file.bytes.size();
    return total;
  }

  // Only mutable weather rows cross a seek. The same resident resources
  // remain in place and regenerate their per-view admissions each frame.
  template<class Visit> static void weather_banks(SourceWeatherWorld &owner,Visit visit) {
    for(const auto &[datum,entry]:owner.definitions()) {
      auto &state=owner.definition(datum);
      visit(state.weather);
      for(auto &plate:state.definition.plates)visit(plate.authored);
      for(auto &resource:state.particles) {
        visit(resource.system());
        if(resource.published()) {
          visit(resource.render_rows());
          visit(resource.state_rows());
        }
      }
    }
  }
  void capture_weather(SourceWeatherWorld &owner) {
    weather_banks(owner,[&](std::span<const std::byte> bytes) {
      weather.insert(weather.end(),bytes.begin(),bytes.end());
    });
  }
  void restore_weather(SourceWeatherWorld &owner)const {
    std::span<const std::byte> remaining(weather);
    weather_banks(owner,[&](std::span<std::byte> bytes) {
      if(bytes.size()>remaining.size())throw FormatError("Theater weather resource changed");
      std::ranges::copy(remaining.first(bytes.size()),bytes.begin());
      remaining=remaining.subspan(bytes.size());
    });
    if(!remaining.empty())throw FormatError("Theater weather resource lost a particle system");
  }
  void restore_gait(std::array<std::unique_ptr<NativeLocomotion>,multiplayer_capacity> &slots)const {
    for(unsigned i=0;i<slots.size();++i) {
      if(!gait[i].valid()) { slots[i].reset();continue; }
      auto staged=NativeLocomotion::prepare_replacement(gait[i],slots[i]);
      if(!NativeLocomotion::commit_replacement(staged,slots[i]))
        throw FormatError("Theater lost a local animation owner");
    }
  }
  void restore_effects(NativeMuzzleEffects &muzzle_effects,NativeWorldEffects &world_effects,
      SourceMapEffects &map_effects,SourceCombatAttachments &attachments,
      NativeEffectSounds &effect_sounds,pstencil::PointLights &point_lights,
      SourceEffectRandom random,const ParticleCollisionQuery &collision)const {
    auto first=muzzle_effects.prepare_restore(muzzle,random,collision);
    auto third=world_effects.prepare_restore(world,random,collision);
    auto scenery=map_effects.prepare_restore(map);
    auto objects=attachments.prepare_restore(combat);
    auto pending=effect_sounds.prepare_restore(sounds);
    auto lighting=point_lights.prepare_restore(lights);
    if(!muzzle_effects.commit_restore(std::move(first)) ||
       !world_effects.commit_restore(std::move(third)) ||
       !map_effects.commit_restore(std::move(scenery)) ||
       !attachments.commit_restore(std::move(objects)) ||
       !effect_sounds.commit_restore(std::move(pending)) ||
       !point_lights.commit_restore(lighting))
      throw FormatError("Theater lost a local presentation owner");
    const auto seeds=world.random();
    random.primary=seeds[0];random.auxiliary=seeds[1];
  }
};
} // namespace halo2
