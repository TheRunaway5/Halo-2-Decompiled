#define SDL_MAIN_HANDLED
#include "halo2/forge_world.hpp"
#include "halo2/multiplayer_world.hpp"
#include "halo2/native_lag_compensation.hpp"
#include <SDL.h>
#include <cstdlib>
#include <iostream>

using namespace halo2;
namespace {
void check(bool ok, const char *why) {
  if (!ok)
    throw FormatError(why);
}

// A clear segment, then the same segment across a wall, after an edit
// retaining the same triangle count, through a doorway and after deletion.
void geometry(MultiplayerPreparedWorld &world) {
  const auto &sim = world.match.simulation();
  constexpr std::uint32_t mask = 0x04800005u;
  const Vec3 axis{1, 0, 0}, delta = axis * 4;
  Vec3 origin{};
  bool clear = false;
  for (const auto &spawn : world.cache->spawns()) {
    origin = spawn.position + Vec3{0, 0, .62f};
    if (!sim.collision().raycast(origin, axis, 4) &&
        !world.source_objects->particle_collision(mask, origin, delta)) {
      clear = true;
      break;
    }
  }
  check(clear, "Expected an unobstructed segment near a stock start");
  const auto before = sim.collision().size();
  for (float depth : {1.5f, 2.5f}) {
    world.match.apply_forge({{{ForgePiece::wall, origin + axis * depth}}}, false);
    const auto host = sim.collision().raycast(origin, axis, 4);
    check(sim.forge_collision() && host && host->source.record == CollisionSurfaceIdentity::forge_record &&
              std::abs(host->distance - (depth - .125f)) < .001f,
          "Host ray missed a placed or moved wall");
    check(!sim.collision().raycast_without_forge(origin, axis, 4) &&
              !sim.structure_collision().raycast(origin, axis, 4),
          "Committed Forge solids obscured the editor's map-only view");
    const auto native = world.source_objects->particle_collision(mask, origin, delta);
    check(native && native->structure && native->type == 3 && dot(native->normal, axis) < -.99f &&
              std::abs(native->fraction * 4 - host->distance) < .001f &&
              length(native->position - host->position) < .001f,
          "TU1.5 and host collision disagree about the Forge contact");
    check(!world.source_objects->particle_collision(mask & ~4u, origin, delta),
          "BSP-only ray hit an excluded instance");
    check(!world.source_objects->particle_collision(mask, native->position, axis * -.5f),
          "Ray leaving a Forge surface immediately hit it again");
  }
  world.match.apply_forge({{{ForgePiece::arch, origin + axis * 2}}}, false);
  check(!world.source_objects->particle_collision(mask, origin, delta),
        "Doorway opening was blocked");
  const Vec3 down{0, 0, -4};
  const auto floor = world.source_objects->particle_collision(mask, origin, down);
  check(floor && floor->fraction < .8f, "Expected a floor below an authored start");
  world.match.apply_forge({{{ForgePiece::floor, floor->position + Vec3{0, 0, -.5f}}}}, false);
  const auto nearest = world.source_objects->particle_collision(mask, origin, down);
  check(nearest && nearest->fraction == floor->fraction && nearest->type == floor->type &&
            nearest->material == floor->material,
        "Placed geometry displaced a nearer map hit");
  world.match.apply_forge({}, false);
  check(!sim.forge_collision() && sim.collision().size() == before &&
            !sim.collision().raycast(origin, axis, 4) &&
            !world.source_objects->particle_collision(mask, origin, delta),
        "Removed Forge geometry still blocks contact");
}

unsigned loadout(const MultiplayerOptions &options) {
  const Cache cache(options.map, options.shared_maps);
  for (unsigned choice = 3; choice <= 20; ++choice) {
    try {
      const auto *tag = cache.find_tag(TagHandle{cache.slayer_starting_weapon(choice)});
      if (tag && tag->name.ends_with("battle_rifle"))
        return choice;
    } catch (const FormatError &) {
      // Some choices have no resident weapon on this map.
    }
  }
  throw FormatError("Expected a precision projectile in the map loadout");
}

// Exercise live player input and observe the final collision packet used
// by the host after replaying a remote player's shot at their viewed tick.
void projectile(MultiplayerPreparedWorld &world) {
  auto &match = world.match;
  const auto slot = world.local_slots.front();
  auto *lag = match.lag_compensation();
  check(lag, "Expected a host with enhanced netcode");
  std::array<Controls, multiplayer_capacity> input{};
  const auto step = [&] {
    const auto tick = match.simulation().ticks();
    if (tick > 2)
      match.set_remote_view(slot, NetcodeViewTime{std::uint16_t(tick - 2), 0});
    match.step(input);
  };
  for (unsigned i = 0; i < 75; ++i)
    step();
  const auto &unit = match.unit(slot);
  const auto eye = unit.body.position + Vec3{0, 0, unit.definition.camera_height};
  const auto player = match.state().players[slot];
  float yaw = player.yaw;
  for (unsigned i = 0; i < 16; ++i) {
    yaw = std::remainder(player.yaw + i * .39269908f, 6.28318531f);
    if (!match.simulation().collision().raycast(eye, direction(yaw), 2.5f) &&
        !world.source_objects->particle_collision(0x04800005u, eye, direction(yaw) * 2.5f))
      break;
    check(i < 15, "No clear sightline for the shooter");
  }
  const auto axis = direction(yaw);
  const auto center = eye + axis * 1.5f;
  match.apply_forge({{{ForgePiece::wall, center, {0, 0, yaw}}}}, false);
  const auto aim = [&] {
    const auto p = match.state().players[slot];
    input[slot].yaw += std::remainder(yaw - p.yaw, 6.28318531f);
    input[slot].pitch -= p.pitch;
    step();
  };
  for (unsigned i = 0; i < 20; ++i)
    aim();
  std::vector<NativeLagCompensation::QueryRecord> observations;
  lag->observe([&](const auto &q) { observations.push_back(q); });
  input[slot].fire = true;
  for (unsigned i = 0; i < 20 && observations.empty(); ++i)
    aim();
  lag->observe({});
  check(!observations.empty(), "Shot never reached the TU1.5 rewind query");
  const auto &q = observations.front();
  check(q.rewound && q.result_type == 3 && q.hit == null_datum &&
            std::abs(dot(center - q.point, axis) - .125f) < .01f,
        "Remote shot did not stop at the placed wall after host rewind");
}

Vec3 push(MultiplayerPreparedWorld &world) {
  auto &match = world.match;
  const auto slot = world.local_slots.front();
  const auto other = world.local_slots.back();
  match.apply_forge({}, false);
  // Find a clear straight run over an actual map spawn, away from the
  // second player. The synthetic deck raises both objects above the floor.
  std::optional<Vec3> clear;
  for (const auto &start : world.cache->spawns()) {
    const auto feet = start.position + Vec3{0, 0, .4f};
    if (length(feet - match.unit(other).body.position) < 3) continue;
    bool blocked = false;
    for (const float offset : {-.8f, 0.f, .8f})
      blocked |= match.simulation().collision().overlaps(feet + Vec3{offset, 0, 0}, 1.1f, .5f);
    if (!blocked) {
      clear = feet;
      break;
    }
  }
  check(bool(clear), "No open run for the player push");
  const auto feet = *clear;
  const auto initial = feet + Vec3{0, 0, .375f};
  ForgeVariant variant{{{ForgePiece::deck, feet - Vec3{0, 0, .125f}},
                        {ForgePiece::crate, initial, {}, 0, forge_no_placement, ForgeMode::normal, 12}}};
  match.apply_forge(variant, false);
  match.forge_test_player(slot, Spawn{feet - Vec3{.8f, 0, 0}});
  std::array<Controls, multiplayer_capacity> controls{};
  for (unsigned i = 0; i < 18; ++i) match.step(controls);
  const auto resting = match.forge_moving().front().position;
  check(length(resting - initial) < .02f, "Crate moved before a player touched it");
  controls[slot].forward = 1;
  for (unsigned i = 0; i < 30; ++i) {
    match.step(controls);
    if (match.forge_moving().front().position.x > resting.x + .15f) break;
  }
  const auto moved = match.forge_moving().front();
  const auto player = match.unit(slot).body.position;
  std::cout << "Normal crate travel " << moved.position.x - resting.x
            << " player gap " << moved.position.x - player.x << '\n';
  check(moved.position.x > resting.x + .1f && moved.position.x - player.x > .35f,
        "Native player input failed to move a rested Normal crate");
  const auto ray = world.source_objects->particle_collision(0x04800005u,
      moved.position + Vec3{0, 0, 1}, {0, 0, -2});
  check(ray && ray->type == 3 && std::abs(ray->position.z - moved.position.z - .375f) < .08f,
        "A moved crate left an obsolete native collision surface");
  return feet;
}

// Throw using the native player action on the same raised deck. One real
// detonation must move a rested crate and remove a fixed destructible.
void blast(MultiplayerPreparedWorld &world, Vec3 feet) {
  auto &match = world.match;
  const auto slot = world.local_slots.front();
  const auto normal = feet + Vec3{.9f, 0, .375f};
  const auto fragile = feet + Vec3{-.9f, 0, .375f};
  ForgeVariant layout{{{ForgePiece::deck, feet - Vec3{0, 0, .125f}},
                       {ForgePiece::crate, normal, {}, 0, forge_no_placement, ForgeMode::normal, 31},
                       {ForgePiece::crate, fragile, {}, 0, forge_no_placement, ForgeMode::fixed, 32, true}}};
  match.apply_forge(layout, false);
  match.forge_test_player(slot, Spawn{feet, 1.57079633f});
  std::array<Controls, multiplayer_capacity> controls{};
  controls[slot].pitch = -1.5f;
  controls[slot].yaw = 1.57079633f;
  for (unsigned i = 0; i < 15; ++i) match.step(controls);
  const auto ray = [&] {
    return world.source_objects->particle_collision(0x04800005u,
        fragile + Vec3{0, 0, .75f}, {0, 0, -.9f});
  };
  check(ray().has_value(), "Destructible crate was missing from the initial native collision");
  match.take_grenade_events();
  std::optional<Vec3> detonation;
  auto projectile = null_datum;
  Vec3 before;
  for (unsigned tick = 0; tick < 150 && !detonation; ++tick) {
    before = match.forge_moving().front().position;
    check(match.forge_broken().empty(), "Destructible broke before detonation");
    controls[slot].grenade = tick == 0;
    match.step(controls);
    // A bounce also publishes a contact effect into this transport.
    // Require retirement of the actual thrown object before accepting it.
    const auto live = match.grenade_projectiles();
    for (const auto &grenade : live) projectile = grenade.datum;
    for (const auto &event : match.take_grenade_events())
      if (event.kind == NativeGrenadeEvent::Detonated && projectile != null_datum &&
          event.projectile == projectile && live.empty()) {
        const auto state = match.state();
        for (const auto &effect : state.grenade_detonations)
          if (effect.projectile == projectile && effect.effect == event.effect) detonation = effect.position;
      }
  }
  check(bool(detonation), "Player action did not produce a native detonation");
  controls[slot].grenade = false;
  const auto offset = *detonation - feet;
  for (unsigned i = 0; i < 4; ++i) match.step(controls);
  const auto travel = match.forge_moving().front().position - before;
  std::cout << "Native blast offset " << offset.x << ',' << offset.y << ',' << offset.z
            << " Normal travel " << length(travel) << " broken " << match.forge_broken().size() << '\n';
  check(match.forge_broken().size() == 1 && match.forge_broken().front() == 32 && !ray(),
        "Destructible crate survived or left obsolete native collision");
  check(length(before - normal) < .02f && length(travel) > .03f && dot(travel, normal - *detonation) > 0,
        "Native blast failed to push a resting Normal crate away");
  // A fresh destructible in the same place must survive while the old
  // detonation remains in the presentation history.
  layout.objects.back().id = 33;
  match.apply_forge(layout, false);
  for (unsigned i = 0; i < 5; ++i) match.step(controls);
  check(match.forge_broken().empty() && ray() && !match.state().grenade_detonations.empty(),
        "Retained presentation event retriggered a Forge blast");
}
} // namespace

int main(int argc, char **argv) try {
  if (argc != 2 || !std::filesystem::is_regular_file(argv[1]))
    return 77;
  const auto *scratch = std::getenv("HALO2_TEST_SCRATCH");
  check(scratch && *scratch, "Run through tools/run_test.py");
  SDL_setenv("XDG_CACHE_HOME", scratch, 1);
  MultiplayerOptions options;
  options.map = argv[1];
  options.source_object_savegame_directory = std::filesystem::path(scratch) / "trace";
  options.local_players = 2;
  options.forge_variant = std::make_shared<ForgeVariant>();
  options.session_random_seed = 0x12345678u;
  options.netcode_mode = NetcodeMode::balanced;
  options.starting_weapon = loadout(options);
  options.variant.values.set(89, int(options.starting_weapon));
  MultiplayerPreparedWorld world(options);
  geometry(world);
  projectile(world);
  blast(world, push(world));
  std::cout << "Forge host, TU1.5 collision rays and rewound projectile passed\n";
} catch (const std::exception &e) {
  std::cerr << e.what() << '\n';
  return 1;
}
