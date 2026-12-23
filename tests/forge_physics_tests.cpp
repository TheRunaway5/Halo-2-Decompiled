#include "halo2/forge_physics.hpp"
#include "halo2/forge_world.hpp"
#include "halo2/native_tu15_collision_component.hpp"
#include "halo2/native_tu15_mopp_aabb_traversal.hpp"
#include "halo2/source_runtime_memory.hpp"
#include <iostream>

using namespace halo2;
namespace {
void check(bool value, const char *why) {
  if (!value)
    throw FormatError(why);
}

// Minimal structure with one authored surface key. Use the actual query,
// key filter and shape constructors, independently of player movement.
struct Scene {
  static constexpr std::uint32_t bsp = 0x9000, shape = 0x9400, code = 0x9500;
  static constexpr std::uint32_t bounds = 0x9600, keys = 0x9640, cache = 0x9680, data = 0x9700;
  SourceRuntimeMemory memory;
  NativeTu15PhysicsFrameFp fp;
  ForgePhysics forge;
  template<class T> void set(std::uint32_t p, T value) {
    memory.write(p, std::as_bytes(std::span(&value, 1)));
  }
  std::uint32_t word(std::uint32_t p) const {
    return Bytes(memory.view(p, 4)).u32(0);
  }
  Scene() {
    using enum SourceRuntimeMemory::Access;
    memory.mount(bsp, std::vector<std::byte>(0x2000), ReadWrite, "structure fixture");
    for (auto field : {0x4ecc18, 0x52be78, 0x46a0d0, 0x48b880})
      memory.mount(field, std::array<std::byte, 4>{}, ReadWrite, "structure operands");
    set(0x4ecc18, bsp);
    set(0x52be78, shape);
    set(0x46a0d0, 1.f);
    set(0x48b880, .01f);
    set(bsp + 0x138, 1u);
    set(bsp + 0x13c, 0x9200u);
    set(bsp + 0x140, 2u);
    set(bsp + 0x144, 0x9300u);
    set(0x9200, 0x12345678u);
    set(0x9300, 0xabcdef01u);
    set(shape, 0x46214cu);
    set(shape + 0x10, code);
    set(code, Vec3{-32, -32, -32});
    set(code + 12, 262144.f);
    set(code + 0x20, 0x35u);
    set(code + 0x30, std::array<std::uint8_t, 5>{0x53, 0x20, 0, 0, 9});
  }
  std::vector<std::uint32_t> query(Vec3 low, Vec3 high) {
    ForgePhysics::Binding binding(forge, memory);
    check(word(word(bsp + 0x13c)) == 0x12345678u &&
          word(word(bsp + 0x144)) == 0xabcdef01u, "stock instance metadata changed");
    set(bounds, low);
    set(bounds + 16, high);
    set(keys, std::array{data, 0u, 128u});
    NativeTu15MoppAabbSetupServices setup;
    setup.traverse = [&](auto local, auto start, const auto &variables, auto &state, auto depth) {
      native_tu15_traverse_mopp_aabb(memory, local, start, variables, state, depth, {});
    };
    native_tu15_query_mopp_aabb_shape(memory, shape, bounds, keys, cache, fp, 0, setup);
    check(word(keys + 4) > 0 && word(data) == 0x20000009, "stock MOPP key was lost");
    std::vector<std::uint32_t> extra;
    for (unsigned i = 1; i < word(keys + 4); ++i)
      extra.push_back(word(data + 4 * i));
    return extra;
  }
  void resolve(std::uint32_t key, const CollisionTriangle &t) {
    ForgePhysics::Binding binding(forge, memory);
    constexpr std::uint32_t output = 0x9b00;
    set(0x9a00, std::array{key, output});
    native_tu15_resolve_surface_component(memory, {0x9a00},
        {{0x9a10}, {0x9a30}, {0x9a50}, {0x9a60}, 0x9a70}, fp);
    check(word(output) == 0x4620d0 && word(output + 8) == key && word(output + 0x14) == 3,
          "native resolver did not construct a triangle");
    std::uint32_t p = output + 0x20;
    for (const auto point : {t.a, t.b, t.c}) {
      const Bytes vertex(memory.view(p, 12));
      check(length(Vec3{vertex.f32(0), vertex.f32(4), vertex.f32(8)} - point) < .0001f,
            "physics triangle differs from editor geometry");
      p += 16;
    }
  }
};
} // namespace

int main() try {
  Scene scene;
  ForgeWorld first({{{ForgePiece::deck, {0, 0, -.125f}}, {ForgePiece::wall, {10, 0, 0}}}});
  scene.forge.install(scene.memory, first.solids());
  const Vec3 low{-.1f, -.1f, -.05f}, high{.1f, .1f, .05f};
  const auto deck = scene.query(low, high);
  check(scene.word(Scene::shape + 0x10) == Scene::code && scene.word(Scene::bsp + 0x13c) == 0x9200 &&
        scene.word(Scene::bsp + 0x144) == 0x9300, "collision data escaped into streaming");
  check(deck.size() == 2, "query did not isolate the deck top");
  for (const auto key : deck) {
    const auto index = (key >> 16) & 0x1fffu;
    const auto hit = scene.forge.hit(index);
    check((key & 0xe000ffffu) == 0xa0000002u && hit.instance == 2 && hit.surface == index,
          "wrong instanced contact identity");
    scene.resolve(key, first.solids().triangles()[index]);
  }
  const auto installed_code = [&] {
    ForgePhysics::Binding binding(scene.forge, scene.memory);
    return scene.word(Scene::shape + 0x10);
  };
  const auto code = installed_code();
  const bool ordinary = scene.memory.try_write_extent(code, 1).has_value();
  const Vec3 delta{0, 0, 1};
  ForgeWorld moved({{{ForgePiece::deck, {0, 0, .875f}}, {ForgePiece::wall, {10, 0, 0}}}});
  scene.forge.install(scene.memory, moved.solids());
  check(!ordinary || installed_code() == code, "motion remounted a same-size collision tree");
  check(scene.query(low, high).empty(), "motion left stale contact geometry");
  const auto raised = scene.query(low + delta, high + delta);
  check(raised.size() == 2, "moved deck has no contact geometry");
  for (const auto key : raised)
    scene.resolve(key, moved.solids().triangles()[(key >> 16) & 0x1fffu]);
  ForgeVariant many;
  for (unsigned i = 0; i < 100; ++i)
    many.objects.push_back({ForgePiece::crate, {10.f + float(i % 10), float(i / 10), 0}});
  many.objects.push_back({ForgePiece::ramp, {}, {0, 0, .4f}});
  ForgeWorld edited(many);
  scene.forge.install(scene.memory, edited.solids());
  const auto ramp = scene.query(low, high);
  check(ramp.size() == 2, "stale deck or missing rotated ramp");
  for (const auto key : ramp) {
    check((key & 0xffffu) == 3, "surface indices did not advance to a new instance");
    scene.resolve(key, edited.solids().triangles()[0x2000 + ((key >> 16) & 0x1fffu)]);
  }
  scene.forge.install(scene.memory, CollisionWorld({}));
  check(scene.query(low, high).empty() && scene.word(Scene::shape + 0x10) == Scene::code &&
        scene.word(Scene::bsp + 0x13c) == 0x9200 && scene.word(Scene::bsp + 0x144) == 0x9300,
        "deleting the last solid failed to restore stock data");
  std::cout << "Forge native structure queries, contact geometry and edit replacement passed\n";
} catch (const std::exception &error) {
  std::cerr << error.what() << '\n';
  return 1;
}
