#include "native_tu15_frame_misc_harness.hpp"
#include "rendering/world/native_tu15_texture_camera_set_object.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

using namespace frame_misc_harness;
namespace owner = halo2::native_texture_camera_set_object_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool) {
    log_call(mix(entry_hash(s, target), site));
    s.pop();
    if (target == 0x32a4e0u) {
        s.gp[0] = 0x4c6194u;
        s.gp[1] ^= (0x33u + policy);
    }
}
#include "body.inc"
#include "reference.inc"
} // namespace original

static std::uint32_t fbits(float v) { return std::bit_cast<std::uint32_t>(v); }

static Case make_case(unsigned i, std::mt19937 &rng) {
    Case c;
    const std::uint32_t stack = 0x20002000u + (std::uint32_t(rng() % 32u) * 4u);
    random_abi(rng, c, stack);
    for (std::uint32_t a = stack - 0x40u; a < stack + 0x40u; a += 4u) c.memory.put(a, std::uint32_t(rng()));
    for (std::uint32_t a = 0x4c6150u; a < 0x4c6200u; a += 4u) c.memory.put(a, std::uint32_t(rng()));
    c.memory.put(0x515edcu, std::uint32_t(rng()));
    c.memory.put(0x46a110u, fbits(0.1f));
    c.memory.put(0x46a360u, fbits(2.5f));
    const std::uint32_t scen = 0x11000000u;
    const std::uint32_t obj_tbl = 0x11010000u;
    const std::uint32_t obj_data = 0x11020000u;
    const std::uint32_t obj_ptr = 0x11030000u;
    const std::uint32_t names = 0x11040000u;
    const unsigned shape = i % 10u;
    c.memory.put(0x4ecc20u, shape == 0u ? 0u : scen);
    c.memory.put(scen + 0x4cu, names);
    c.memory.put(0x4ecbd0u, obj_tbl);
    c.memory.put(obj_tbl + 0x44u, obj_data);
    const std::uint32_t idx = (shape == 1u) ? 0xffffffffu : (0x00010000u | (rng() % 8u));
    c.abi.gp[6] = idx;
    const std::uint32_t slot = idx & 0xffffu;
    c.memory.put(obj_data + slot * 12u + 8u, obj_ptr);
    c.memory.put(obj_ptr + 0xacu, std::uint32_t(rng() % 16u), 2);
    c.memory.put(stack + 4u, std::uint32_t(rng()));
    std::uint32_t fov = fbits(1.2f);
    if (shape == 2u) fov = fbits(0.0f);
    else if (shape == 3u) fov = fbits(-0.0f);
    else if (shape == 4u) fov = fbits(0.02f);
    else if (shape == 5u) fov = fbits(3.8f);
    else if (shape == 6u) fov = 0x7fc00001u;
    else if (shape == 7u) fov = fbits(0.1f + float(rng() % 200u) * 0.01f);
    c.memory.put(stack + 8u, fov);
    if (shape == 9u) c.memory.drop(obj_ptr);
    return c;
}

int main(int argc, char **argv) {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_TEXTURE_CAMERA_SET_OBJECT");
    auto native = [](WorldState &s) { return owner::bridge(s, original::native_frame_misc_reference_255e0, original::dispatch); };
    auto orig = [](WorldState &s) { original::run_255e0(s); };
    std::mt19937 rng(0x255e0u);
    Totals totals;
    for (unsigned i = 0; i < cases; ++i) {
        auto c = make_case(i, rng);
        if (i == 0 && !census_mode) check_refusals(c, native);
        if (!compare(i, c, native, orig, totals)) return 1;
    }
    report(cases, totals, owner::coverage().load(), owner::branch_count, mode);
    return 0;
}
