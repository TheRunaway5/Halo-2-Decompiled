#include "halo2/collision.hpp"
#include "halo2/datum_pool.hpp"
#include "halo2/math.hpp"
#include "halo2/multiplayer_object_runtime.hpp"
#include "halo2/player_action_edges.hpp"
#include "halo2/player_command.hpp"
#include "halo2/source_game_variant.hpp"
#include "halo2/source_tag_metadata.hpp"
#include "halo2/transform.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <filesystem>
#include <iostream>
#include <string_view>
#include <vector>

using namespace halo2;
namespace {
void check(bool pass, const char* reason) {
  if (!pass) throw FormatError(reason);
}

std::uint32_t spawn_scorpion(const Cache& cache, MultiplayerObjectRuntime& objects) {
  const auto scenario = std::ranges::find_if(cache.tags(), [](const auto& tag) { return tag.group == "scnr"; });
  check(scenario != cache.tags().end(), "Coagulation has no authored scenario");
  const auto metadata = cache.load_source_tag_metadata(scenario->datum);
  const Bytes root(metadata.bytes_at(metadata.source_address(), 0x128));
  const auto count = root.u32(0x120);
  const Bytes placements(metadata.bytes_at(root.u32(0x124), std::size_t(count) * 0x90));
  for (unsigned row = 0; row < count; ++row) {
    if (placements.slice(row * 0x90 + 0x14, 1)[0] != std::byte{3}) continue;
    const auto vehicle = objects.create_netgame_object(row);
    if (vehicle == null_datum) continue;
    const auto tag = cache.query_tag({.handle = TagHandle{objects.object_definition(vehicle)}});
    check(tag && tag->name == "objects\\vehicles\\scorpion\\scorpion", "Heavy placement did not produce a Scorpion");
    return vehicle;
  }
  throw FormatError("No authored Coagulation Scorpion admitted");
}

void put_float(std::span<std::byte, 0x5c> command, unsigned offset, float value) {
  const auto bits = std::bit_cast<std::uint32_t>(value);
  for (unsigned n = 0; n < 4; ++n) command[offset + n] = std::byte(bits >> (8 * n));
}

Vec3 read_velocity(const SourceRuntimeMemory& memory, std::uint32_t body) {
  const Bytes velocity(memory.view(body + 0x88u, 12));
  return {velocity.f32(0), velocity.f32(4), velocity.f32(8)};
}
}

int main(int argc, char** argv) try {
  check(argc == 4, "Prepared MCC maps, rifle name and scratch directory are required");
  const auto map = std::filesystem::path(argv[1]) / "coagulation.map";
  if (std::string_view(argv[1]).empty() || !std::filesystem::is_regular_file(map)) return 77;
  const std::string_view name = argv[2];
  check(name == "sniper_rifle" || name == "beam_rifle", "Unknown sniper rifle");
  const bool beam = name == "beam_rifle";
  Cache cache(map, map.parent_path());
  check(cache.is_mcc(), "Ricochet regression requires prepared MCC content");
  const auto content = cache.load_content(0, true);
  unsigned weapon_option = 0;
  for (unsigned option = 3; option <= 20; ++option) {
    const auto found = content.weapons.find(cache.slayer_starting_weapon(option));
    if (found != content.weapons.end() && found->second.name.ends_with(std::string("\\") + std::string(name))) {
      weapon_option = option;
      break;
    }
  }
  check(weapon_option != 0, "Authored sniper starting weapon is unavailable");
  const auto& rifle = content.weapons.at(cache.slayer_starting_weapon(weapon_option));

  auto variant = source_game_variant_default(0);
  source_game_variant_set(variant, 0x59, weapon_option);
  source_game_variant_set(variant, 78, 1); // Original heavy vehicle option for Scorpion.
  source_game_variant_set(variant, 2, 0);
  source_game_variant_set(variant, 10, 0);
  MultiplayerObjectRuntime objects(cache, 0, argv[3]);
  check(objects.owns_physics(), "Native physics not admitted");
  auto& world = objects.tu15_world();
  auto& memory = world.memory();
  objects.configure_session(variant, 1, 30, 0x12345678u);
  auto config = source_default_player_configuration();
  constexpr std::uint32_t profile = 0x6005b000u;
  memory.write(profile, std::as_bytes(std::span(config)));
  auto sanitize = world.prepare_source_call();
  sanitize.gp[2] = profile;
  world.run_actual(0x14e7b0u, sanitize);
  memory.read(profile, std::as_writable_bytes(std::span(config)));
  DatumPool players(memory, world.player_pool());
  const auto player = players.allocate_at(0);
  const SourceMachineIdentity local_identity{0x02, 0x15, 0x10, 0x28, 0x40, 0x01};
  world.construct_player(player, 0, config, local_identity);
  const auto unit = world.birth_player(player);
  check(unit != null_datum, "Source player birth failed");
  world.set_local_player(player, 0);
  world.set_player_input_user(player, 0);
  const auto vehicle = spawn_scorpion(cache, objects);
  for (unsigned n = 0; n < 22; ++n) objects.step_objects();
  const auto equipment = objects.player_equipment(unit);
  check(equipment.current[0] >= 0 && equipment.current[0] < 4 &&
      equipment.definitions[unsigned(equipment.current[0])] == rifle.datum,
      "Actual player birth did not equip the declared sniper");

  // Position the player in front of the authored Scorpion. Collision and
  // damage material resolution are left to the ordinary projectile update.
  const auto transform = objects.object_transform(vehicle);
  const auto forward = normalized(Vec3{transform.basis[0].x, transform.basis[0].y, 0.f});
  const auto staging = objects.object_sphere(vehicle).center + forward * 7.f;
  const CollisionWorld geometry(content.collision);
  const auto floor = geometry.raycast(staging + Vec3{0, 0, 4}, {0, 0, -1}, 8.f);
  check(bool(floor), "No actual floor in front of the Scorpion");
  const auto position = floor->position + Vec3{0, 0, .035f};
  const auto target = transform.position + forward * .7f + Vec3{0, 0, .42f};
  const auto aim = target - (position + Vec3{0, 0, content.player.camera_height});
  world.set_object_position(unit, position);
  std::array<std::byte, 0x5c> command;
  initialize_source_neutral_command(command);
  objects.prepare_player_look(player, unit, command);
  const float yaw = std::atan2(aim.y, aim.x) - Bytes(command).f32(4);
  const float pitch = std::atan2(aim.z, std::hypot(aim.x, aim.y)) - Bytes(command).f32(8);

  constexpr unsigned first_shot = 80, second_shot = 116;
  const unsigned single_shot = beam ? first_shot : second_shot;
  const unsigned multiple_shot = beam ? second_shot : first_shot;
  unsigned tick = 0, single_bounces = 0, multiple_bounces = 0, material = 0;
  std::uint32_t projectile_body = 0;
  bool continued_same_tick = false, continued_next_tick = false, stopped_after_multiple = false;
  std::vector<unsigned> beam_shots;
  struct Observation {
    MultiplayerObjectRuntime& objects;
    ~Observation() { objects.observe_physics_stores_read_only({}); }
  } observation{objects};
  objects.observe_physics_stores_read_only([&](auto, const auto& store) {
    if (beam && store.instruction == 0x10a38fu &&
        Bytes(memory.view(store.address - 0x1a4u, 4)).u32(0) == rifle.projectile)
      beam_shots.push_back(tick);
    if (store.instruction == 0xfdf69u) {
      projectile_body = 0;
      const auto body = store.address - 0x1aau;
      if (Bytes(memory.view(body, 4)).u32(0) != rifle.projectile) return;
      projectile_body = body;
      if (tick == single_shot + 1 && read_velocity(memory, body).z > rifle.projectile_speed * .75f)
        continued_next_tick = true;
    }
    if (projectile_body == 0) return;
    if (store.instruction == 0xffe88u && store.address == projectile_body + 0x132u)
      material = Bytes(store.written).u16(0);
    if (store.instruction == 0x1000f5u) {
      const auto response = Bytes(store.written).u32(0);
      if (response == (beam ? 4u : 5u) && material == 91u) {
        single_bounces += tick == single_shot;
        multiple_bounces += tick == multiple_shot;
      }
      if (tick == multiple_shot && response == 0 && material == 48u && multiple_bounces >= 2)
        stopped_after_multiple = true;
    }
    if (tick == single_shot && single_bounces == 1 && store.instruction == 0xb97a4u &&
        store.address == projectile_body + 0x90u && read_velocity(memory, projectile_body).z > rifle.projectile_speed * .75f)
      continued_same_tick = true;
  });
  const auto unit_body = objects.source_object_body(unit);
  const auto rifle_body = objects.source_object_body(equipment.weapons[unsigned(equipment.current[0])]);
  const auto ledger = [&] {
    const Bytes magazine(memory.view(rifle_body + 0x224u, 16));
    return std::array{magazine.u16(0), magazine.u16(6), magazine.u16(8)};
  };
  const auto initial_ledger = ledger();
  auto previous_ledger = initial_ledger;
  // Give the second shot time to finish its firing state before pressing X.
  constexpr unsigned reload_tick = 158;
  const auto pickup_threshold = source_pickup_hold_threshold(content.pickup_hold_seconds);
  unsigned reload_edges = 0, reload_mode_entries = 0;
  bool beam_overheated = false;
  std::vector<std::pair<unsigned, bool>> beam_heat_transitions;
  for (; tick <= (beam ? 330 : 270); ++tick) {
    initialize_source_neutral_command(command);
    const bool beam_rapid_trigger = beam && tick >= 190 && tick < 255 && tick % 2 == 0;
    if (tick == first_shot || tick == second_shot || beam_rapid_trigger) {
      command[0] = std::byte{0x40};
      command[2] = std::byte{1};
      put_float(command, 0x14, 1.f);
    }
    const auto pickup = source_pickup_buttons(tick == reload_tick, 0, false, 0, pickup_threshold);
    command[0x1c] = std::byte(pickup);
    command[0x1d] = std::byte(pickup >> 8u);
    put_float(command, 4, yaw);
    put_float(command, 8, pitch);
    world.populate_weapon_selection(unit, command, false);
    objects.prepare_player_look(player, unit, command);
    objects.populate_weapon_targeting(player, unit, command);
    objects.deliver_command(player, unit, command);
    objects.step_objects();
    const auto unit_flags = Bytes(memory.view(unit_body + 0x148u, 4)).u32(0);
    if (unit_flags & 0x10000000u) ++reload_edges;
    if (beam) {
      const bool overheated = (Bytes(memory.view(rifle_body + 0x16cu, 2)).u16(0) & 2u) != 0;
      if (overheated != beam_overheated) {
        beam_heat_transitions.emplace_back(tick, overheated);
        beam_overheated = overheated;
        std::cout << "overheat tick=" << tick << " active=" << overheated << '\n';
      }
    }
    const auto updated_ledger = ledger();
    if (updated_ledger != previous_ledger) {
      std::cout << "magazine tick=" << tick << " mode=" << updated_ledger[0]
          << " reserve=" << updated_ledger[1] << " loaded=" << updated_ledger[2] << '\n';
      if (updated_ledger[0] == 1 && previous_ledger[0] != 1) ++reload_mode_entries;
      previous_ledger = updated_ledger;
    }
  }
  std::cout << name << " Scorpion reflections single=" << single_bounces << " multiple=" << multiple_bounces
      << " same-tick motion=" << continued_same_tick << " next-tick motion=" << continued_next_tick
      << " terminal contact=" << stopped_after_multiple << '\n';
  check(single_bounces == 1 && multiple_bounces >= 2, "Authored Scorpion contact lost sniper ricochet responses");
  check(continued_same_tick && continued_next_tick, "Reflected projectile did not continue its source flight");
  check(stopped_after_multiple, "Same-tick ricochets did not reach the ordinary terminating material");
  check(reload_edges == 1, "Ordinary X press did not produce a single original reload request");
  if (beam) {
    check(reload_mode_entries == 0 && initial_ledger == previous_ledger, "Beam Rifle accepted a magazine reload");
    check(beam_shots == std::vector<unsigned>{80, 116, 190, 200},
        "Beam Rifle changed its admitted firing cadence during rapid trigger pulses");
    check(beam_heat_transitions == std::vector<std::pair<unsigned, bool>>{{201, true}, {291, false}},
        "Beam Rifle changed its overheat and cooling ticks");
  } else {
    check(reload_mode_entries == 1 && previous_ledger[0] == 0 && initial_ledger[2] == previous_ledger[2] &&
        initial_ledger[1] == previous_ledger[1] + 2, "S2 did not replace both fired rounds from reserve");
  }
  return 0;
} catch (const std::exception& error) {
  std::cerr << error.what() << '\n';
  return 1;
}
