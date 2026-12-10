#include "native_tu15_frame_misc_harness.hpp"
#include "rendering/world/native_tu15_texture_camera_bind_water_geometry.hpp"
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

using namespace frame_misc_harness;
namespace owner = halo2::native_texture_camera_bind_water_geometry_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool) {
    log_call(mix(entry_hash(s, target), site));
    s.pop();
    if (target == 0x32a660u) {
        s.gp[4] -= s.gp[0];
    } else if (target == 0x1707a0u) {
        s.gp[4] += 8u;
        s.gp[0] ^= 0x1111u;
    } else if (target == 0x170820u) {
        s.gp[4] += 12u;
        s.gp[0] ^= 0x2222u;
    }
}
#include "body.inc"
#include "reference.inc"
} // namespace original

static Case make_case(unsigned i, std::mt19937 &rng) {
    Case c;
    const std::uint32_t stack = 0x20004000u + (std::uint32_t(rng() % 32u) * 4u);
    random_abi(rng, c, stack);
    const std::uint32_t scen = 0x11000000u;
    const std::uint32_t entries = 0x11010000u;
    const std::uint32_t tags = 0x11020000u;
    const std::uint32_t bsp_data = 0x11030000u;
    const std::uint32_t water_data = 0x11040000u;
    for (std::uint32_t a = stack - 0x2080u; a < stack - 0x1f80u; a += 4u) c.memory.put(a, std::uint32_t(rng()));
    for (std::uint32_t a = stack - 0x20u; a < stack + 0x20u; a += 4u) c.memory.put(a, std::uint32_t(rng()));
    c.memory.put(0x4c6709u, 1u, 1);
    c.memory.put(0x4c670cu, 1u);
    c.memory.put(0x4ecc20u, scen);
    c.memory.put(scen + 8u, 4u);
    c.memory.put(scen + 0xcu, entries);
    c.memory.put(entries + 1u * 8u + 4u, 0x00010002u);
    c.memory.put(0x4f0414u, tags);
    c.memory.put(tags + 2u * 16u + 8u, bsp_data);
    c.memory.put(bsp_data + 4u, 0x00010003u);
    c.memory.put(4u, 0x00010003u); // when bsp_data == 0 (tag null path)
    c.memory.put(tags + 3u * 16u + 8u, water_data);
    c.memory.put(water_data + 0x48u, 7u);
    c.memory.put(0x474d10u, 0x11050000u);
    c.memory.put(0x474ce8u, 0x11050010u);
    c.memory.put(0x474d08u, 0x11050020u);
    c.memory.put(0x4d1858u, 0u);
    c.memory.put(0x4d185cu, 0u);
    const unsigned shape = i % 7u;
    if (shape == 0u) c.memory.put(0x4c6709u, 0u, 1);
    else if (shape == 1u) c.memory.put(0x4c670cu, 0xffffffffu);
    else if (shape == 2u) c.memory.put(0x4c670cu, 0x0000fffdu); // negative int16 != -1
    else if (shape == 3u) c.memory.put(0x4c670cu, 5u); // >= bsp_count (4)
    else if (shape == 4u) c.memory.put(entries + 1u * 8u + 4u, 0xffffffffu); // bsp datum NONE
    else if (shape == 6u) c.memory.drop(0x4ecc20u);
    return c;
}

int main(int argc, char **argv) {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_TEXTURE_CAMERA_BIND_WATER_GEOMETRY");
    auto native = [](WorldState &s) { return owner::bridge(s, original::native_frame_misc_reference_3ea50, original::dispatch); };
    auto orig = [](WorldState &s) { original::run_3ea50(s); };
    std::mt19937 rng(0x3ea50u);
    Totals totals;
    for (unsigned i = 0; i < cases; ++i) {
        auto c = make_case(i, rng);
        if (i == 0 && !census_mode) check_refusals(c, native);
        if (!compare(i, c, native, orig, totals)) return 1;
    }
    report(cases, totals, owner::coverage().load(), owner::branch_count, mode);
    return 0;
}
