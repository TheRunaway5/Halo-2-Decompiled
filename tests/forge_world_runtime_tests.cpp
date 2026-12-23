#define SDL_MAIN_HANDLED
#include "halo2/forge_placements.hpp"
#include "halo2/forge_world.hpp"
#include "halo2/multiplayer_world.hpp"
#include "halo2/source_authority_options.hpp"
#include <SDL.h>
#include <algorithm>
#include <cstdlib>
#include <iostream>

using namespace halo2;
namespace {
void check(bool ok, const char *why) {
  if (!ok)
    throw FormatError(why);
}
void rigid_bodies(const std::filesystem::path &map) {
  if (!std::filesystem::is_regular_file(map)) {
    std::cout << "Skipping vehicle and prop scene without " << map.filename() << '\n';
    return;
  }
  MultiplayerOptions options;
  options.map = map;
  options.local_players = 1;
  options.session_random_seed = 0x22de570u;
  options.forge_variant = std::make_shared<ForgeVariant>();
  MultiplayerPreparedWorld world(options);
  auto &objects = *world.source_objects;
  world.bind_source_local_views(world.local_slots);
  // Give 15D890 the same two-second netgame birth window used by the
  // Headlong destruction fixture. Vehicles need not exist on tick one.
  for (unsigned tick = 0; tick < 60; ++tick)
    world.match.step({});
  std::uint32_t vehicle = null_datum, prop = null_datum;
  for (const auto &object : objects.live_objects()) {
    if (object.parent != null_datum || (object.type != 1 && object.type != 11))
      continue;
    const auto tag = world.cache->query_tag({.handle = TagHandle{object.definition}});
    if (!tag)
      continue;
    if (object.type == 1 && tag->name.ends_with("\\warthog"))
      vehicle = object.object;
    if (object.type == 11 && tag->name.ends_with("\\fusion_coil"))
      prop = object.object;
    if (vehicle != null_datum && prop != null_datum)
      break;
  }
  check(vehicle != null_datum, "Missing Headlong Warthog");
  check(prop != null_datum, "Missing Headlong fusion coil");
  const auto &scene = world.match.simulation().scene();
  const auto &content = world.match.level_content();
  const auto placement = [&](std::uint32_t handle) {
    const auto index = scene.get(handle).placement;
    const auto row = content.objects.at(index).netgame_row;
    return unsigned(row < 0 ? index : content.unit_interactions->netgame_placements.at(unsigned(row)));
  };
  const auto vehicle_row = placement(vehicle), prop_row = placement(prop);
  check(forge_placement_type(content, vehicle_row) == ForgePiece::vehicle, "Expected editable vehicle row");
  check(forge_placement_type(content, prop_row) == ForgePiece::prop, "Expected editable prop row");
  const auto spawn_anchor = [&] {
    const auto &memory = objects.memory();
    const auto scenario = Bytes(memory.view(0x4ecc20u, 4)).u32(0);
    const auto table = Bytes(memory.view(scenario + 0x124u, 4)).u32(0);
    const auto row = content.objects.at(vehicle_row).netgame_row;
    check(row >= 0, "Expected an ordinary Headlong netgame vehicle");
    Vec3 position;
    memory.read(table + unsigned(row) * 0x90u + 0x40u, std::as_writable_bytes(std::span(&position, 1)));
    return position;
  };
  const auto original_anchor = spawn_anchor();
  const auto root = objects.object_transform(vehicle);
  const auto deck = root.position + Vec3{0, 0, 1.0f};
  const auto drop = deck + Vec3{0, 0, 1.0f};
  const auto count = objects.live_objects().size();
  world.match.apply_forge({{{ForgePiece::vehicle, drop, {}, 0, prop_row},
                            {ForgePiece::prop, drop, {}, 0, vehicle_row},
                            {ForgePiece::vehicle, drop, {}, 0, forge_no_placement}}}, false);
  check(length(objects.object_transform(vehicle).position - root.position) < .001f &&
            length(objects.object_transform(prop).position - drop) > .1f,
        "Wrong type or invalid placement moved a live object");
  const auto yaw = std::atan2(root.basis[0].y, root.basis[0].x);
  ForgeVariant placements{{{ForgePiece::vehicle, drop, {0, 0, yaw}, 0, vehicle_row},
                           {ForgePiece::prop, drop + root.basis[1] * 1.2f, {.12f, .18f, .3f}, 0, prop_row},
                           {ForgePiece::deck, deck - Vec3{0, 0, .125f}}}};
  world.match.apply_forge(placements, false);
  const auto check_pose = [&](std::uint32_t handle, const ForgeObject &marker) {
    const auto pose = objects.object_transform(handle);
    const auto expected = forge_basis(marker.rotation);
    check(length(pose.position - marker.position) < .001f, "Marker missed native object position");
    check(length(pose.basis[0] - expected.forward) < .001f && length(pose.basis[2] - expected.up) < .001f,
          "Marker lost native orientation");
    check(length(scene.get(handle).position - pose.position) < .001f, "Scene retained stale native placement");
  };
  check_pose(vehicle, placements.objects[0]);
  check_pose(prop, placements.objects[1]);
  check(length(spawn_anchor() - drop) < .001f, "Abandonment still measured against stock vehicle spawn");
  check(objects.live_objects().size() == count, "Marker duplicated an authored object");
  const auto height = [&](unsigned object) { return objects.object_transform(object).position.z - deck.z; };
  for (unsigned tick = 0; tick < 36; ++tick)
    world.match.step({});
  const float supported_vehicle = height(vehicle), supported_prop = height(prop);
  std::cerr << "Headlong Warthog / fusion coil height over deck " << supported_vehicle << " / "
            << supported_prop << '\n';
  check(supported_vehicle >= -.15f && supported_vehicle < .8f, "Vehicle did not land on Forge deck");
  check(supported_prop >= -.15f && supported_prop < .8f, "Prop did not land on Forge deck");
  placements.objects.pop_back();
  world.match.apply_forge(placements, false);
  check(std::abs(height(vehicle) - supported_vehicle) < .001f && std::abs(height(prop) - supported_prop) < .001f,
        "Unrelated geometry edit reset simulated objects");
  for (unsigned tick = 0; tick < 24; ++tick)
    world.match.step({});
  std::cerr << "After deck removal " << height(vehicle) << " / " << height(prop) << '\n';
  check(height(vehicle) < supported_vehicle - .25f, "Vehicle remained on a removed platform");
  check(height(prop) < supported_prop - .25f, "Prop remained on a removed platform");
  placements.objects[1].position.z += .5f;
  const auto before = height(vehicle);
  world.match.apply_forge(placements, false);
  check_pose(prop, placements.objects[1]);
  check(std::abs(height(vehicle) - before) < .001f, "Moving one marker reset another body");
  world.match.destroy_world_object(prop);
  world.match.apply_forge(placements, false);
  check(!scene.object_lifetimes().contains(prop), "Editing resurrected a retired generation");
  const auto replacement = world.match.create_world_object(prop_row);
  check(replacement != prop, "Prop did not receive a fresh generation");
  world.match.step({});
  check_pose(replacement, placements.objects[1]);
  world.match.apply_forge({}, false);
  check(length(spawn_anchor() - original_anchor) < .001f, "Vehicle spawn owner retained a deleted marker");
  check(length(objects.object_transform(vehicle).position - content.objects.at(vehicle_row).position) < .001f &&
            length(objects.object_transform(replacement).position - content.objects.at(prop_row).position) < .001f,
        "Deleting markers did not restore the stock poses");
  std::cout << "Headlong native vehicle and prop markers, rotation, replacement and restoration passed\n";

  // An additional vehicle and two independent objects sharing a single
  // prop template must coexist with both originals and their timers.
  const auto raised = drop + Vec3{0, 0, .5f};
  ForgeVariant copies{{{ForgePiece::new_vehicle, raised, {0, 0, yaw}, 0, vehicle_row, ForgeMode::fixed, 20},
                       {ForgePiece::new_prop, raised + root.basis[1] * 1.25f, {}, 0, prop_row, ForgeMode::normal, 21},
                       {ForgePiece::new_prop, raised - root.basis[1] * 1.25f, {}, 0, prop_row, ForgeMode::phased, 22},
                       {ForgePiece::deck, deck + Vec3{0, 0, .375f}}}};
  world.match.apply_forge(copies, false);
  const auto extra = world.match.forge_copy_handle(20);
  const auto loose = world.match.forge_copy_handle(21);
  const auto anchored = world.match.forge_copy_handle(22);
  check(extra != null_datum && loose != null_datum && anchored != null_datum &&
            extra != vehicle && loose != replacement && anchored != replacement && loose != anchored,
        "New native object was absent or shared an existing generation");
  const auto netgame = unsigned(content.objects.at(vehicle_row).netgame_row);
  check(objects.netgame_object(netgame) == vehicle && length(spawn_anchor() - original_anchor) < .001f,
        "New vehicle took over the original equipment row");
  check(scene.get(extra).forge_copy && scene.get(loose).forge_copy && scene.get(anchored).forge_copy,
        "Native copy lost its scene identity");
  std::vector<std::uint32_t> children;
  for (const auto &o : scene.objects()) {
    if (o.handle == null_datum || o.attachment_parent != extra) continue;
    check(o.forge_copy && objects.object_parent(o.handle) == extra, "Child attached to another vehicle generation");
    children.push_back(o.handle);
  }
  check(!children.empty(), "Missing Warthog model attachment");
  check_pose(extra, copies.objects[0]);
  check_pose(loose, copies.objects[1]);
  check_pose(anchored, copies.objects[2]);
  for (unsigned tick = 0; tick < 24; ++tick)
    world.match.step({});
  check_pose(extra, copies.objects[0]);
  check_pose(anchored, copies.objects[2]);
  check(objects.object_transform(loose).position.z < raised.z - .25f, "Normal copy failed to fall");
  const auto fallen = objects.object_transform(loose).position;
  copies.objects[2].position.z += .35f;
  std::swap(copies.objects[0], copies.objects[1]);
  world.match.apply_forge(copies, false);
  check(world.match.forge_copy_handle(20) == extra && world.match.forge_copy_handle(21) == loose &&
            world.match.forge_copy_handle(22) == anchored &&
            length(objects.object_transform(loose).position - fallen) < .001f,
        "Reordering or moving another copy reset a live generation");
  check_pose(anchored, copies.objects[2]);
  copies.objects[1].physics = ForgeMode::normal;
  world.match.apply_forge(copies, false);
  for (unsigned tick = 0; tick < 20; ++tick)
    world.match.step({});
  check(objects.object_transform(extra).position.z < raised.z - .25f, "Released vehicle stayed anchored");
  world.match.apply_forge({}, false);
  for (const auto handle : {extra, loose, anchored})
    check(!scene.object_lifetimes().contains(handle), "Removed Forge copy still has a live source body");
  for (const auto handle : children)
    check(!scene.object_lifetimes().contains(handle), "Removed vehicle left a live attached child");
  check(objects.netgame_object(netgame) == vehicle && scene.object_lifetimes().contains(replacement),
        "Retiring copies removed stock generations");
  std::cout << "Headlong additional native Warthog, attachments, prop copies, modes and retirement passed\n";

  // Gameplay can retire a body without deleting its saved spawn. Changing
  // the layout while the timer is active must neither reset nor skip it.
  ForgeVariant timed{{copies.objects[2]}};
  world.match.apply_forge(timed, false);
  const auto first = world.match.forge_copy_handle(22);
  check(first != null_datum && first != anchored, "Reused retired copy identity");
  world.match.destroy_world_object(first);
  world.match.step({});
  for (unsigned i = 1; i < 900; ++i) {
    if (i == 450) {
      timed.objects.front().color = 3;
      world.match.apply_forge(timed, false);
    }
    world.match.step({});
    check(world.match.forge_copy_handle(22) == null_datum, "Destroyed copy returned early");
  }
  world.match.step({});
  const auto reborn = world.match.forge_copy_handle(22);
  check(reborn != null_datum && reborn != first && scene.get(reborn).forge_copy,
        "Destroyed copy was not replaced with a fresh native generation");
  check_pose(reborn, timed.objects.front());
  world.match.apply_forge({}, false);
  check(!scene.object_lifetimes().contains(reborn), "Deleting the marker left a respawned body");
  std::cout << "Headlong prop respawn after 900 ticks across an edit passed\n";
}
void cross_map(MultiplayerPreparedWorld &world, Vec3 feet) {
  const auto &content = world.match.level_content();
  const auto &scene = world.match.simulation().scene();
  const auto find = [&](int type, std::string_view name) {
    for (unsigned i = 0; i < content.objects.size(); ++i) {
      const auto &row = content.objects[i];
      if (row.type != type || row.forge_source_map != "headlong") continue;
      const auto *tag = world.cache->find_tag({row.definition});
      if (tag && tag->name.ends_with(name)) return i;
    }
    throw FormatError("Missing Headlong template " + std::string(name));
  };
  const auto vehicle = find(1, "\\warthog"), prop = find(11, "\\fusion_coil");
  check(forge_placement_type(content, vehicle) == ForgePiece::new_vehicle &&
        forge_placement_type(content, prop) == ForgePiece::new_prop,
        "Imported template was available as a stock spawn");
  const auto before = std::ranges::count_if(scene.objects(), [](const auto &o) {
    return o.handle != null_datum && o.forge_copy;
  });
  check(!before, "Imported template obtained a live identity before placement");
  const auto pose = feet + Vec3{0, 0, 2};
  ForgeVariant layout{{{ForgePiece::new_vehicle, pose, {}, 0, vehicle, ForgeMode::fixed, 400, false,
                        content.objects[vehicle].definition},
                       {ForgePiece::new_prop, pose + Vec3{0, 1.5f, 0}, {}, 0, prop, ForgeMode::fixed, 401,
                        false, content.objects[prop].definition}}};
  auto invalid = layout;
  invalid.objects.front().source_definition = content.objects[prop].definition;
  invalid.objects.back().source_definition = 0;
  world.match.apply_forge(invalid, false);
  check(world.match.forge_copy_handle(400) == null_datum && world.match.forge_copy_handle(401) == null_datum,
        "Accepted an imported template with a mismatched or missing tag");
  world.match.apply_forge(layout, false);
  for (int tick = 0; tick < 3; ++tick) world.match.step({});
  const auto v = world.match.forge_copy_handle(400), p = world.match.forge_copy_handle(401);
  check(v != null_datum && p != null_datum && v != p && scene.get(v).forge_copy && scene.get(p).forge_copy,
        "Cross-map spawn failed");
  check(world.source_objects->object_definition(v) == content.objects.at(vehicle).definition &&
        world.source_objects->object_definition(p) == content.objects.at(prop).definition &&
        !world.source_objects->world_nodes(v).empty() && !world.source_objects->world_nodes(p).empty(),
        "Imported object lost its definition or live model");
  check(std::ranges::any_of(scene.objects(), [&](const auto &o) {
          return o.handle != null_datum && o.attachment_parent == v && o.forge_copy;
        }), "Imported Warthog lost its attachment");
  world.match.apply_forge({}, false);
  check(!scene.object_lifetimes().contains(v) && !scene.object_lifetimes().contains(p),
        "Cross-map deletion left a live root");
  std::cout << "Headlong Warthog and fusion coil on Lockout passed, including attachment and retirement\n";

  // Exercise each picker row, including alternate model variants and
  // repeated shared definitions from different source maps.
  unsigned vehicles = 0, props = 0;
  for (unsigned i = 0; i < content.objects.size(); ++i) {
    const auto &row = content.objects[i];
    if (row.forge_source_map.empty()) continue;
    const auto kind = forge_placement_type(content, i);
    check(forge_copy(kind), "Unexpected donor template type");
    const auto *tag = world.cache->find_tag({row.definition});
    check(tag && (kind != ForgePiece::new_vehicle || tag->name.starts_with("objects\\vehicles\\")),
          "Imported a stationary weapon as a vehicle");
    std::cout << "Testing " << row.forge_source_map << ' ' << tag->name << " variant " << row.variant << std::endl;
    const auto id = 500 + i;
    world.match.apply_forge({{{kind, pose, {}, 0, i, ForgeMode::normal, id, false, row.definition}}}, false);
    world.match.step({});
    const auto handle = world.match.forge_copy_handle(id);
    if (handle == null_datum || !scene.get(handle).forge_copy ||
        world.source_objects->object_definition(handle) != row.definition ||
        world.source_objects->world_nodes(handle).empty())
      throw FormatError("Failed to instantiate " + row.forge_source_map + " template " + std::string(tag->name));
    world.match.apply_forge({}, false);
    check(!scene.object_lifetimes().contains(handle), "Imported template survived removal");
    ++(kind == ForgePiece::new_vehicle ? vehicles : props);
  }
  std::cout << "Instantiated and retired " << vehicles << " vehicle and " << props
            << " prop templates on Lockout\n";
}
void players(const std::filesystem::path &path) {
  MultiplayerOptions options;
  options.map = path;
  options.local_players = 2;
  options.forge_variant = std::make_shared<ForgeVariant>();
  options.forge_slot = 1;
  const auto peer = source_authority_options(options);
  check(peer.forge_slot == options.forge_slot && !peer.forge_variant,
        "Presentation replica lost its template bank or inherited an editor layout");
  MultiplayerPreparedWorld world(options);
  check(world.match.source_engine_owned() && world.source_objects && world.source_objects->owns_physics(),
        "Forge lost TU1.5 player authority");
  check(world.matches(options), "Forge failed to retain its prepared world");
  options.forge_variant.reset();
  check(!world.matches(options), "Stock session reused Forge world");

  const auto slot = world.local_slots.at(0);
  const auto other = world.local_slots.at(1);
  const auto unit = world.match.player(slot).source_current_object;
  const auto other_unit = world.match.player(other).source_current_object;
  check(unit != null_datum && other_unit != null_datum, "Expected two local on-foot players");
  const auto stock_start = world.source_objects->biped_motion(other_unit).position;
  const auto &player = world.match.unit(slot);
  const auto &map = world.match.simulation().collision();
  std::vector<Vec3> starts;
  for (const auto &start : world.cache->spawns()) {
    const auto feet = start.position + Vec3{0, 0, .4f};
    if (length(feet - stock_start) > 3 && !map.overlaps(feet, player.body.height, player.body.radius) &&
        (starts.empty() || length(feet - starts.front()) > 3))
      starts.push_back(feet);
    if (starts.size() == 2)
      break;
  }
  check(starts.size() == 2, "Expected two separated clear positions above stock starts");
  const auto motion = [&] {
    const auto biped = world.source_objects->biped_motion(unit);
    check(length(biped.position - world.match.unit(slot).body.position) < .001f,
          "Forge moved presentation without moving the native biped");
    return biped;
  };
  const auto platform = [](Vec3 feet) {
    return ForgeObject{ForgePiece::deck, feet - Vec3{0, 0, .125f}};
  };
  ForgeVariant variant{{platform(starts[0]), platform(starts[1]),
                        {ForgePiece::spawn, starts[0], {0, 0, .4f}}}};
  world.match.apply_forge(variant, true);
  check(length(motion().position - starts[0]) < .02f, "Did not apply authored player start");
  check(length(world.source_objects->biped_motion(other_unit).position - stock_start) < .001f,
        "Second local player lost the stock start when the only Forge start was occupied");
  for (unsigned tick = 0; tick < 15; ++tick)
    world.match.step({});
  std::cerr << "Player height over deck " << motion().position.z - starts[0].z
            << " native support flags " << motion().support_flags << '\n';
  check(std::abs(motion().position.z - starts[0].z - .01f) < .04f && player.body.grounded &&
            !(motion().support_flags & 1u),
        "Player fell through the raised platform");
  std::array<Controls, multiplayer_capacity> input{};
  input[slot].jump = true;
  world.match.step(input);
  check(motion().velocity.z > 0, "Jump did not reach the native biped");

  world.match.forge_test_player(slot, Spawn{starts[0]});
  for (unsigned tick = 0; tick < 10; ++tick)
    world.match.step({});
  check(!(motion().support_flags & 1u), "Expected a standing player before removing the floor");
  world.match.apply_forge({}, false);
  for (unsigned tick = 0; tick < 15; ++tick)
    world.match.step({});
  check(motion().position.z < starts[0].z - .15f, "Player retained support after floor deletion");

  variant.objects.back() = {ForgePiece::sender, starts[0], {}, 1};
  variant.objects.push_back({ForgePiece::receiver, starts[1], {0, 0, .75f}, 1});
  world.match.apply_forge(variant, false);
  world.match.forge_test_player(slot, Spawn{starts[1]});
  check(length(motion().position - starts[1]) < .02f, "Play Here failed");
  const auto serial = world.match.player(slot).source_teleport_serial;
  world.match.apply_forge(variant, true, Spawn{starts[0]});
  world.match.step({});
  check(length(motion().position - starts[1]) < .03f &&
            world.match.player(slot).source_teleport_serial == serial + 1,
        "Player failed to traverse the Forge teleporter");
  variant.objects.back() = {ForgePiece::lift, starts[1]};
  world.match.apply_forge(variant, true, Spawn{starts[1]});
  world.match.step({});
  check(motion().velocity.z > 4, "Gravity lift failed to launch the native biped");
  const auto center = starts[0] + Vec3{0, 0, 1};
  ForgeVariant moving{{platform(starts[0]), {ForgePiece::crate, center, {}, 0, forge_no_placement,
                                             ForgeMode::normal, 17}}};
  world.match.apply_forge(moving, false);
  check(world.match.forge_moving().size() == 1, "Normal structural piece was not admitted");
  for (unsigned tick = 0; tick < 14; ++tick)
    world.match.step({});
  const auto pose = world.match.forge_moving().front();
  check(pose.id == 17 && pose.position.z < center.z - .08f, "Normal piece did not fall during live play");
  const auto hit = world.match.simulation().forge_collision()->raycast(center + Vec3{0, 0, 2}, {0, 0, -1}, 4);
  check(hit && std::abs(hit->position.z - pose.position.z - .375f) < .04f,
        "Normal piece motion left stale collision geometry");
  moving.objects.push_back({ForgePiece::spawn, starts[1]});
  world.match.apply_forge(moving, false);
  check(length(world.match.forge_moving().front().position - pose.position) < .001f,
        "Editing another item discarded motion");
  world.match.apply_forge({}, false);
  check(world.match.forge_moving().empty() && !world.match.simulation().forge_collision(),
        "Moving piece survived clear");
  if (std::filesystem::is_regular_file(path.parent_path() / "headlong.map"))
    cross_map(world, starts[0]);
  std::cout << "Forge player placement, platform, jump, teleporter and lift passed on "
            << options.map.filename() << '\n';
}
} // namespace

int main(int argc, char **argv) try {
  if (argc != 2 || !std::filesystem::is_regular_file(argv[1]))
    return 77;
  const auto *scratch = std::getenv("HALO2_TEST_SCRATCH");
  check(scratch && *scratch, "Run through tools/run_test.py");
  SDL_setenv("XDG_CACHE_HOME", scratch, 1);
  players(argv[1]);
  rigid_bodies(std::filesystem::path(argv[1]).parent_path() / "headlong.map");
} catch (const std::exception &e) {
  std::cerr << e.what() << '\n';
  return 1;
}
