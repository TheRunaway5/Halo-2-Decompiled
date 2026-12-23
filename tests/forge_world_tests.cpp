#include "halo2/forge_placements.hpp"
#include "halo2/forge_world.hpp"
#include "halo2/nonhost_movement_prediction.hpp"
#include <iostream>
#include <numbers>
#include <stdexcept>

using namespace halo2;
namespace {
const CollisionWorld empty({});
Body player(Vec3 feet) {
  return {feet + Vec3{0, 0, tu15_biped_origin_height}, {}, .75f, .15f};
}
void check(bool valid, const char *reason) {
  if (!valid)
    throw std::runtime_error(reason);
}
void editable_placements() {
  LevelContent content;
  auto assets = std::make_shared<NativeUnitInteractionAssets>();
  assets->netgame_placements.emplace(4, 0);
  content.unit_interactions = assets;
  content.objects.resize(7);
  for (auto &row : content.objects) {
    row.definition = 1;
    row.type = 11;
  }
  auto &vehicle = content.objects[0];
  vehicle.type = 1;
  vehicle.netgame_row = 4;
  vehicle.flags = 1;
  content.objects[2] = vehicle; // Another template for the same spawn.
  content.objects[3].model_attachment = ScenarioObject::ModelAttachment{0};
  content.objects[4].flags = 1; // Script-only prop.
  content.objects[5].definition = null_datum;
  content.objects[6].type = 6;
  check(forge_placement_type(content, 0) == ForgePiece::vehicle &&
            forge_placement_type(content, 1) == ForgePiece::prop,
        "editor missed an ordinary vehicle or prop");
  for (std::size_t i = 2; i <= content.objects.size(); ++i)
    check(forge_placement_type(content, i) == ForgePiece::count, "admitted an unowned or non-editable placement");
  ForgeWorld world({{{ForgePiece::vehicle, {}, {}, 0, 0}, {ForgePiece::prop, {}, {}, 0, 1}}}, &content);
  auto body = player({});
  check(!world.solids().size() && !world.markers(0, body, empty),
        "dynamic spawn created a duplicate solid or player trigger");
}
void predicted_collision() {
  ForgeWorld world({{{ForgePiece::deck, {-3, 0, -.125f}},
                     {ForgePiece::wall, {0, 0, .75f}},
                     {ForgePiece::ramp, {3, 0, .5f}}}});
  // The non-host mover operates on capsule feet in the composed collision
  // view. The host tests exercise the independent TU1.5 player solver.
  const auto layer = CollisionWorld::compose(std::make_shared<CollisionWorld>(empty),
      {{}, {}, {}, world.solids().triangles()}, {});
  const auto move = [&](Vec3 position, Vec3 velocity) {
    Body body{position, velocity, .75f, .15f};
    layer.all->move(body, 1.f / 30);
    return body;
  };
  const auto floor = move({-3, 0, .75f}, {0, 0, -30});
  check(floor.grounded && std::abs(floor.position.z) < .001f && std::abs(floor.velocity.z) < .001f,
        "did not land on platform");
  const auto wall = move({-1, 0, 0}, {60, 0, 0});
  check(wall.position.x < -.27f && std::abs(wall.velocity.x) < .001f, "high speed pass through wall");
  const auto ramp = move({3, 0, .6f}, {0, 0, -18});
  check(ramp.grounded && ramp.support_normal.x < -.4f && ramp.support_normal.z > .8f,
        "ramp plane lost its slope");
}
void starts() {
  ForgeWorld world({{{ForgePiece::block, {0, 0, .5f}},
                     {ForgePiece::spawn, {0, 0, 0}},
                     {ForgePiece::spawn, {1, 0, 0}, {0, 0, .75f}},
                     {ForgePiece::spawn, {2, 0, 0}}}});
  auto body = player({-1, 0, 0});
  check(world.spawn(0, body, empty) == .75f && body.position.x == 1, "blocked spawn was chosen");
  check(world.spawn(1, body, empty) == 0 && body.position.x == 2, "starts did not rotate");
  check(world.spawn(0, body, empty, Spawn{{5, 5, 2}, 1}) == 1 && body.position.x == 5,
        "play here did not override start");
  ForgeWorld stock(ForgeVariant{});
  check(!stock.spawn(0, body, empty) && body.position.x == 5, "empty variant changed spawn");
  const CollisionWorld map({{{-1, -1, .4f}, {1, -1, .4f}, {0, 1, .4f}}});
  check(!stock.spawn(0, body, map, Spawn{}) && body.position.x == 5,
        "play here admitted an occupied destination");
}
void split_screen() {
  ForgeWorld single({{{ForgePiece::spawn, {0, 0, 0}}}});
  auto first = player({-2, 0, 0}), second = player({2, 0, 0});
  check(single.spawn(0, first, empty) == 0, "first player missed the only Forge start");
  const std::array occupied{first};
  check(!single.spawn(1, second, empty, {}, occupied) && second.position.x == 2,
        "second player lost the stock spawn when the only Forge start was occupied");
  ForgeWorld multiple({{{ForgePiece::spawn, {.1f, 0, 0}},
                        {ForgePiece::spawn, {0, 0, 1}}}});
  check(multiple.spawn(1, second, empty, Spawn{}, occupied) == 0 && second.position.z > 1,
        "spawn selection failed to skip overlapping capsules or rejected another floor");
  ForgeWorld pads({{{ForgePiece::sender, {2, 0, 0}}, {ForgePiece::receiver, {0, 0, 0}}}});
  auto after = player({2, 0, 0});
  check(!pads.markers(1, after, empty, occupied) && after.position.x == 2,
        "teleported onto another player");
  check(pads.markers(1, after, empty) == 0 && after.position.x == 0,
        "teleporter remained blocked after the exit cleared");
}
void markers() {
  ForgeWorld world({{{ForgePiece::sender, {0, 0, 0}, {}, 2},
                     {ForgePiece::receiver, {1, 0, 0}, {}, 1},
                     {ForgePiece::receiver, {3, 0, 0}, {0, 0, 1}, 2},
                     {ForgePiece::sender, {3, 0, 0}, {}, 1},
                     {ForgePiece::lift, {6, 0, 0}, {0, -std::numbers::pi_v<float> / 4, 0}}}});
  auto after = player({0, 0, 0});
  check(world.markers(0, after, empty) == 1 &&
        after.position.x == 3, "teleporter channel or exit yaw mismatch");
  check(!world.markers(0, after, empty) && after.position.x == 3,
        "teleporter immediately chained");
  check(world.markers(1, after, empty) == 0 && after.position.x == 1,
        "teleport cooldown leaked to another player");
  after = player({6, 0, 0});
  world.markers(2, after, empty);
  check(after.velocity.x > 4 && after.velocity.z > 4 && !after.grounded,
        "gravity lift ignored rotation");
}
void breakables() {
  ForgeObject wall{ForgePiece::wall, {0, 0, .75f}, {}, 0, forge_no_placement, ForgeMode::fixed, 42, true};
  auto rear = wall;
  rear.position.x = 1;
  rear.id = 27;
  ForgeVariant layout{{rear, wall}};
  ForgeWorld host(layout), guest(layout);
  host.sync_motion(layout);
  guest.sync_motion(layout);
  const auto initial = host.solid_view();
  const std::array pulse{ForgeBlast{{-1, 0, .75f}, 3, 4}};
  check(host.step_motion(empty, {}, nullptr, pulse) && host.broken().size() == 1 && host.broken()[0] == 42,
        "Breakable cover vanished too early in the event");
  check(guest.move_replica(host.moving(), host.broken()) && !guest.move_replica(host.moving(), host.broken()),
        "Fixed-only breakage was not replicated exactly once");
  check(initial->size() == 24 && guest.solids().size() == 12 && host.solids().size() == 12,
        "Breakage mutated a retained view or left stale triangles");
  const auto origin = Vec3{-1, 0, .75f};
  for (const auto *owner : {&host, &guest}) {
    const auto hit = owner->solids().raycast(origin, {1, 0, 0}, 3);
    check(hit && hit->distance == 1.875f && hit->source.surface >= 0 && hit->source.surface < 12,
          "Destroyed wall occluded the remaining structure or shifted surface identity");
  }
  check(host.step_motion(empty, {}, nullptr, pulse) && host.solids().size() == 0 && host.broken().size() == 2,
        "Next event did not pass through a previously destroyed wall");
  check(guest.move_replica({}, host.broken()) && guest.solids().size() == 0,
        "Empty collision bank did not reach a replica");
  check(!guest.move_replica({}, std::array{42u, 42u}) && !guest.move_replica({}, std::array{99u}) &&
            guest.broken().size() == 2,
        "Invalid snapshot partially replaced broken IDs");
  check(guest.move_replica({}, {}) && guest.solids().size() == 24 && guest.broken().empty(),
        "Empty destruction snapshot could not restore a replica");

  std::swap(layout.objects[0], layout.objects[1]);
  layout.objects[0].color = 3;
  layout.objects.push_back({ForgePiece::spawn, {4, 1, 0}});
  ForgeWorld edited(layout);
  edited.sync_motion(layout, &host);
  check(edited.broken().size() == 2 && edited.solids().size() == 0 && edited.broken()[0] == 42,
        "Unrelated editing, repaint or reorder resurrected a wall");
  layout.objects[0].rotation.z = .3f;
  ForgeWorld moved(layout);
  moved.sync_motion(layout, &edited);
  check(moved.broken().size() == 1 && moved.broken()[0] == 27 && moved.solids().size() == 12,
        "Repositioning failed to reset only the edited structure");
  layout.objects[1].breakable = false;
  ForgeWorld restored(layout);
  restored.sync_motion(layout, &moved);
  check(restored.broken().empty() && restored.solids().size() == 24,
        "Disabling breakability left invisible collision");

  layout.objects[0].physics = ForgeMode::normal;
  ForgeWorld loose(layout), replica(layout);
  loose.sync_motion(layout);
  replica.sync_motion(layout);
  check(loose.step_motion(empty, {}, nullptr, pulse) && loose.broken().size() == 1 &&
            loose.moving().size() == 1 && loose.moving().front().id == 42 && loose.solids().size() == 12,
        "Destroyed moving piece invalidated the pose table");
  check(replica.move_replica(loose.moving(), loose.broken()) && replica.solids().size() == 12 &&
            replica.moving().size() == 1 && !loose.step_motion(empty, {}),
        "A broken Normal piece retained simulation or lost its replica ID");
}
void breakable_capacity() {
  // This also exercises multiple events in one tick. All walls start in
  // the same composed map, and each event must see the prior opening.
  ForgeVariant layout;
  std::vector<ForgeBlast> pulses;
  for (unsigned i = 0; i < forge_breakable_limit; ++i) {
    layout.objects.push_back({ForgePiece::wall, {float(i), 0, .75f}, {}, 0, forge_no_placement,
                              ForgeMode::fixed, 1000 - i, true});
    pulses.push_back({{-1, 0, .75f}, float(i + 2), 4});
  }
  ForgeWorld host(layout), replica(layout);
  host.sync_motion(layout);
  replica.sync_motion(layout);
  const auto initial = host.solid_view();
  check(host.step_motion(*initial, {}, nullptr, pulses) && host.broken().size() == forge_breakable_limit &&
            host.solids().size() == 0 && initial->size() == 12 * forge_breakable_limit,
        "Same-tick events did not see earlier destruction in a full layout");
  check(replica.move_replica({}, host.broken()) && replica.solids().size() == 0 &&
            replica.broken().back() == layout.objects.back().id,
        "The final breakable slot did not survive replication");
  layout.objects.back().position.y = 2;
  ForgeWorld edited(layout);
  edited.sync_motion(layout, &host);
  check(edited.broken().size() == forge_breakable_limit - 1 && edited.solids().size() == 12,
        "Moving the last breakable failed to reset its damage");
}
} // namespace

int main() {
  try {
    editable_placements();
    predicted_collision();
    starts();
    split_screen();
    markers();
    breakables();
    breakable_capacity();
  } catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}
