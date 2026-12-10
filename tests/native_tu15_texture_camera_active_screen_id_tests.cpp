#include "native_tu15_frame_misc_harness.hpp"
#include "rendering/world/native_tu15_texture_camera_active_screen_id.hpp"
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

using namespace frame_misc_harness;
namespace owner = halo2::native_texture_camera_active_screen_id_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
static std::uint32_t g_top_ret = 0u;
static void run_23590b(WorldState &s) {
    log_call(mix(entry_hash(s, 0x23590bu), 0x14aa9au));
    s.pop();
    s.gp[0] = g_top_ret;
}
#include "body.inc"
#include "reference.inc"
} // namespace original

static Case make_case(unsigned i, std::mt19937 &rng) {
    Case c;
    const std::uint32_t stack = 0x20002000u + (std::uint32_t(rng() % 32u) * 4u);
    random_abi(rng, c, stack);
    for (std::uint32_t a = stack - 0x20u; a < stack + 0x20u; a += 4u) c.memory.put(a, std::uint32_t(rng()));
    const std::uint32_t top = 0x11000000u;
    c.memory.put(top + 0x70u, std::uint32_t(rng()));
    const unsigned shape = i % 5u;
    if (shape == 0u) { c.memory.put(0x55c5f0u, 0u); original::g_top_ret = 0u; }
    else if (shape == 1u) { c.memory.put(0x55c5f0u, top); original::g_top_ret = 0u; }
    else if (shape == 4u) { c.memory.put(0x55c5f0u, top); original::g_top_ret = top; c.memory.drop(top); }
    else { c.memory.put(0x55c5f0u, top); original::g_top_ret = top; }
    return c;
}

int main(int argc, char **argv) {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_TEXTURE_CAMERA_ACTIVE_SCREEN_ID");
    auto native = [](WorldState &s) { return owner::bridge(s, original::native_frame_misc_reference_14aa8c, original::run_23590b); };
    auto orig = [](WorldState &s) { original::run_14aa8c(s); };
    std::mt19937 rng(0x14aa8cu);
    Totals totals;
    for (unsigned i = 0; i < cases; ++i) {
        auto c = make_case(i, rng);
        if (i == 0 && !census_mode) check_refusals(c, native);
        if (!compare(i, c, native, orig, totals)) return 1;
    }
    report(cases, totals, owner::coverage().load(), owner::branch_count, mode);
    return 0;
}
