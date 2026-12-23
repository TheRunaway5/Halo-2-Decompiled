#include "halo2/forge_dynamics.hpp"
#include "halo2/forge_geometry.hpp"
#include "halo2/forge_world.hpp"
#include "halo2/nonhost_movement_prediction.hpp"
#include "halo2/simulation.hpp"
#include <iostream>
using namespace halo2;
namespace {
void check(bool value, const char *message) {
  if (!value)
    throw std::runtime_error(message);
}
ForgeObject normal(ForgePiece piece, Vec3 position, unsigned id = 1) {
  ForgeObject object{piece, position};
  object.physics = ForgeMode::normal;
  object.id = id;
  return object;
}
const CollisionWorld empty({});
const CollisionWorld floor_map({{{-8, -8, 0}, {8, -8, 0}, {8, 8, 0}}, {{-8, -8, 0}, {8, 8, 0}, {-8, 8, 0}}});
Body player(float x, float y) {
  return {{x, y, tu15_biped_origin_height}, {2, 0, 0}, .75f, .15f};
}
void map_drop() {
  for (unsigned i = 0; i < unsigned(ForgePiece::spawn); ++i) {
    const auto piece = ForgePiece(i);
    const auto &info = forge_pieces[i];
    ForgeDynamics scene;
    scene.sync({{normal(piece, {.2f, .1f, 2})}});
    for (int j = 0; j < 15; ++j)
      scene.step(floor_map);
    check(std::abs(scene.poses()[0].position.z - (2 - .5f * retail_gravity * .25f)) < .02f,
          "Drop must use TU1.5 world units and gravity");
    for (int j = 0; j < 165; ++j)
      scene.step(floor_map);
    const auto &o = scene.poses()[0];
    const bool awake = scene.step(floor_map);
    std::cout << info.name << " height " << o.position.z << " spin " << length(o.rotation) << " active "
              << awake << '\n';
    check(std::abs(o.position.z - info.half_size.z) < .025f, "Piece failed to settle on map triangles");
    check(!awake, "A settled object still rebuilds the collision tree");
    const auto displacement = o.position.x;
    const auto actor = player(displacement - info.half_size.x - .147f, .14f);
    scene.step(floor_map, std::span(&actor, 1));
    if (piece == ForgePiece::block || piece == ForgePiece::crate)
      check(o.position.x > displacement + .015f && length(o.rotation) > .001f,
            "An off-centre player push failed to wake and rotate a small object");
    else
      check(o.position.x == displacement, "A settled building piece moved under player pressure");
  }
}
void contacts() {
  ForgeDynamics scene;
  ForgeObject deck{ForgePiece::deck, {0, 0, 1}};
  ForgeObject wall{ForgePiece::wall, {1.5f, 0, 2}};
  wall.physics = ForgeMode::phased;
  auto crate = normal(ForgePiece::crate, {0, 0, 3});
  crate.rotation = {.2f, .15f, .15f};
  scene.sync({{crate, deck, wall}});
  check(scene.poses().size() == 1, "Fixed or phased structures fell");
  for (int i = 0; i < 180; ++i)
    scene.step(empty);
  const auto pose = scene.poses()[0];
  std::cout << "Crate settled " << pose.position.x << " " << pose.position.y << " " << pose.position.z << " "
            << length(pose.rotation) << '\n';
  check(std::abs(pose.position.z - 1.5f) < .02f && std::abs(pose.rotation.x) < .01f &&
            std::abs(pose.rotation.y) < .01f,
        "Angled landing did not rotate and stabilize");
  scene.sync({{crate, wall}});
  scene.step(empty);
  check(scene.poses()[0].position.z < pose.position.z && scene.poses()[0].position.z < 2,
        "Removing support failed to wake the piece or reset it to the editor pose");
  auto box = normal(ForgePiece::block, {0, 0, 1});
  scene.sync({{box, normal(ForgePiece::block, {0, 0, 2.5f}, 2)}});
  for (int i = 0; i < 240; ++i)
    scene.step(floor_map);
  const auto stack = scene.poses();
  std::cout << "Stack " << stack[0].position.z << " " << stack[1].position.z << '\n';
  check(std::abs(stack[0].position.z - .5f) < .02f && std::abs(stack[1].position.z - 1.5f) < .02f,
        "Two Normal pieces did not stack");
  check(!scene.step(floor_map), "Stack never went to sleep");
  auto bottom = stack.front();
  bottom.position.x += 3;
  check(scene.receive(std::span(&bottom, 1)), "Relocation did not move the bottom piece");
  for (int i = 0; i < 18; ++i)
    scene.step(floor_map);
  check(scene.poses()[1].position.z < 1.f, "Sleeping piece stayed in the air after its support moved");
  scene.sync({{normal(ForgePiece::block, {0, 0, 4})}});
  const Body prop{{0, 0, tu15_biped_origin_height}, {}, 1, .5f};
  for (int i = 0; i < 120; ++i)
    scene.step(empty, std::span(&prop, 1));
  check(std::abs(scene.poses()[0].position.z - 1.5f) < .04f, "Falling piece missed a native prop contact");
  check(!scene.step(empty, std::span(&prop, 1)), "Resting piece on prop did not sleep");
  for (int i = 0; i < 15; ++i)
    scene.step(empty);
  check(scene.poses()[0].position.z < 1.1f, "Piece did not wake after native prop retirement");
  // A real doorway has no triangles down its centre. A small crate can
  // pass through the aperture and come to rest against a phased back wall.
  auto mover = normal(ForgePiece::crate, {-1, 0, .375f});
  wall.position.z = .75f;
  scene.sync({{mover, {ForgePiece::arch, {0, 0, .75f}}, wall}});
  for (int i = 0; i < 60; ++i) {
    const auto actor = player(scene.poses()[0].position.x - .522f, scene.poses()[0].position.y);
    scene.step(floor_map, std::span(&actor, 1));
  }
  const auto x = scene.poses()[0].position.x;
  std::cout << "After doorway " << x << '\n';
  check(x > .55f && x < 1.15f, "Door aperture or phased wall contact diverged from placed faces");
}
void device_support() {
  auto bsp = std::make_shared<const CollisionWorld>(floor_map);
  std::vector<CollisionTriangle> platform(floor_map.triangles().begin(), floor_map.triangles().end());
  const auto height = [&](float z) {
    for (auto &t : platform)
      t.a.z = t.b.z = t.c.z = z;
    return CollisionWorld::compose(bsp, {{}, platform, {}}, {});
  };
  auto layers = height(1);
  ForgeDynamics scene;
  scene.sync({{normal(ForgePiece::floor, {0, 0, 2})}});
  for (int i = 0; i < 90; ++i)
    scene.step(*layers.all, {}, layers.bsp.get());
  check(std::abs(scene.poses()[0].position.z - 1.0625f) < .002f &&
            !scene.step(*layers.all, {}, layers.bsp.get()),
        "Moving scenery suffix did not support a dropped floor");
  layers = height(-1);
  for (int i = 0; i < 90; ++i)
    scene.step(*layers.all, {}, layers.bsp.get());
  check(std::abs(scene.poses()[0].position.z - .0625f) < .002f,
        "Sleeping floor remained aloft after device moved");
}
void replica() {
  ForgeVariant variant{{normal(ForgePiece::block, {0, 0, 2}, 41), {ForgePiece::arch, {0, 2, 4}}}};
  ForgeWorld host(variant), guest(variant);
  host.sync_motion(variant);
  guest.sync_motion(variant);
  const auto frozen = guest.solid_view();
  check(host.step_motion(empty, {}) && host.move_replica({}) == false, "No movement at release");
  check(guest.move_replica(host.moving()) && !guest.move_replica(host.moving()),
        "Replica did not match exactly once");
  const auto after = guest.solid_view();
  check(frozen != after && frozen->triangles()[0].a.z > after->triangles()[0].a.z,
        "Moving a replica mutated its retained collision view");
  auto invalid = variant.objects[0];
  invalid.position.x = INFINITY;
  check(!guest.move_replica(std::span(&invalid, 1)), "Replica accepted nonfinite motion");
  invalid.position = {3, 2, 1};
  invalid.id = 8;
  check(!guest.move_replica(std::span(&invalid, 1)), "Replica rebound a deleted piece ID");
  variant.objects[0].position.z = 4;
  ForgeWorld changed(variant);
  changed.sync_motion(variant, &host);
  check(changed.moving()[0].position.z == 4, "An editor reposition retained old motion");
}
void blasts() {
  // Game-only pressure against the nearest point, with a moment arm for
  // off-centre contact. The same effect farther away should move less.
  const auto launch = [](float distance) {
    ForgeDynamics scene;
    scene.sync({{normal(ForgePiece::block, {0, 0, .5f})}});
    for (unsigned i = 0; i < 40; ++i)
      scene.step(floor_map);
    check(!scene.step(floor_map), "Expected sleeping blast target");
    const std::array pulse{ForgeBlast{{-distance, .24f, .5f}, 3.f, 5.f}};
    scene.step(floor_map, {}, nullptr, pulse);
    return scene.poses().front();
  };
  const auto near = launch(1.f), far = launch(3.f), outside = launch(4.f);
  check(near.position.x > far.position.x && far.position.x > .01f && std::abs(near.rotation.z) > .01f,
        "Explosion did not cause distance-dependent motion and rotation");
  check(outside.position.x == 0, "A distant blast moved a piece");

  ForgeDynamics scene;
  const std::array pulse{ForgeBlast{{-1, 0, .5f}, 4.f, 5.f}};
  auto crate = normal(ForgePiece::crate, {1, 0, .375f});
  ForgeObject wall{ForgePiece::wall, {0, 0, .75f}};
  scene.sync({{crate, wall}});
  scene.step(floor_map, {}, nullptr, pulse);
  check(std::abs(scene.poses()[0].position.x - 1) < .0001f, "Pressure passed through an intact Forge wall");
  scene.sync({{crate, {ForgePiece::arch, {0, 0, .75f}}}});
  scene.step(floor_map, {}, nullptr, pulse);
  check(scene.poses()[0].position.x > 1.02f, "Pressure failed to travel through an open arch");
  wall.breakable = true;
  wall.id = 15;
  scene.sync({{wall}});
  check(!scene.step(floor_map, {}, nullptr, std::array{ForgeBlast{{0, 0, -.8f}, 3.f, 1.f}}) &&
            scene.broken().empty(),
        "Pressure crossed the map floor");
  const std::array invalid{ForgeBlast{{}, 0, 1}, ForgeBlast{{}, 3, 0}, ForgeBlast{{}, 3, NAN},
                           ForgeBlast{{NAN, 0, 0}, 3, 1}};
  check(!scene.step(empty, {}, nullptr, invalid), "Invalid pressure input changed the layout");
  wall.piece = ForgePiece::arch;
  scene.sync({{wall}});
  check(!scene.step(empty, {}, nullptr, std::array{ForgeBlast{{0, 0, .75f}, .25f, 5.f}}),
        "Breakage used a bounding box across the open arch");
  check(scene.step(empty, {}, nullptr, std::array{ForgeBlast{{0, .8f, .75f}, .03f, 1.f}}) &&
            scene.solids()->size() == 0,
        "An event inside a closed part did not break that part's owner");
}
void break_support() {
  ForgeDynamics scene;
  ForgeObject deck{ForgePiece::deck, {0, 0, 1}, {}, 0, forge_no_placement, ForgeMode::phased, 29, true};
  scene.sync({{deck, normal(ForgePiece::block, {0, 0, 2})}});
  for (unsigned i = 0; i < 100; ++i)
    scene.step(floor_map);
  check(!scene.step(floor_map), "Supported piece failed to sleep before platform destruction");
  const auto height = scene.poses()[0].position.z;
  const std::array pulse{ForgeBlast{{1.8f, 0, 1.2f}, .2f, 1.f}};
  check(scene.step(floor_map, {}, nullptr, pulse) && scene.broken().size() == 1 && scene.broken()[0] == 29,
        "Phased platform did not report destruction");
  for (unsigned i = 0; i < 15; ++i)
    scene.step(floor_map);
  check(scene.poses()[0].position.z < height - .3f, "A sleeping piece remained on a destroyed platform");
  for (unsigned i = 0; i < 60; ++i)
    scene.step(floor_map);
  check(std::abs(scene.poses()[0].position.z - .5f) < .01f, "Destroyed platform retained contact faces");
}
} // namespace
int main() try {
  map_drop();
  contacts();
  device_support();
  replica();
  blasts();
  break_support();
  std::cout << "Forge motion, gravity, contacts, settle, push, edits and replica copies passed\n";
} catch (const std::exception &e) {
  std::cerr << e.what() << '\n';
  return 1;
}
