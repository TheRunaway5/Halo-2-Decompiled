#include "native_tu15_frame_misc_harness.hpp"
#include "rendering/world/native_tu15_texture_camera_screen_blocks_viewport.hpp"
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

using namespace frame_misc_harness;
namespace owner = halo2::native_texture_camera_screen_blocks_viewport_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
static std::uint32_t g_ui_active = 1u, g_screen_id = 6u;
static void run_14aa8c(WorldState &s) {
    log_call(mix(entry_hash(s, 0x14aa8cu), 0x14cd78u));
    s.pop();
    s.gp[0] = g_screen_id;
}
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool) {
    log_call(mix(entry_hash(s, target), site));
    s.pop();
    if (target == 0x13b2e0u) s.gp[0] = (s.gp[0] & 0xffffff00u) | (g_ui_active & 0xffu);
}
#include "body.inc"
#include "reference.inc"
} // namespace original

static Case make_case(unsigned i, std::mt19937 &rng) {
    Case c;
    const std::uint32_t stack = 0x20002000u + (std::uint32_t(rng() % 32u) * 4u);
    random_abi(rng, c, stack);
    for (std::uint32_t a = stack - 0x20u; a < stack + 0x20u; a += 4u) c.memory.put(a, std::uint32_t(rng()));
    const std::uint32_t gg = 0x11000000u;
    c.memory.put(0x4f3218u, gg);
    c.memory.put(gg + 8u, 3u);
    original::g_ui_active = 1u;
    original::g_screen_id = 6u;
    const unsigned shape = i % 6u;
    if (shape == 0u) original::g_ui_active = 0u;
    else if (shape == 1u) c.memory.put(gg + 8u, 2u);
    else if (shape == 2u) original::g_screen_id = 6u;
    else if (shape == 3u) original::g_screen_id = 9u;
    else if (shape == 4u) original::g_screen_id = 12u;
    else if (shape == 5u) c.memory.drop(gg);
    return c;
}

int main(int argc, char **argv) {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_TEXTURE_CAMERA_SCREEN_BLOCKS_VIEWPORT");
    auto native = [](WorldState &s) {
        return owner::bridge(s, original::native_frame_misc_reference_14cd61,
                             original::run_14aa8c, original::dispatch);
    };
    auto orig = [](WorldState &s) { original::run_14cd61(s); };
    std::mt19937 rng(0x14cd61u);
    Totals totals;
    for (unsigned i = 0; i < cases; ++i) {
        auto c = make_case(i, rng);
        if (i == 0 && !census_mode) check_refusals(c, native);
        if (!compare(i, c, native, orig, totals)) return 1;
    }
    report(cases, totals, owner::coverage().load(), owner::branch_count, mode);
    return 0;
}
