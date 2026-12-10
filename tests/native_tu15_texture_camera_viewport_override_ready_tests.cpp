#include "native_tu15_frame_misc_harness.hpp"
#include "rendering/world/native_tu15_texture_camera_viewport_override_ready.hpp"
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

using namespace frame_misc_harness;
namespace owner = halo2::native_texture_camera_viewport_override_ready_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
static std::uint32_t g_blocked = 0u;
static void run_14cd61(WorldState &s) {
    log_call(mix(entry_hash(s, 0x14cd61u), 0x14cd8du));
    s.pop();
    s.gp[0] = (s.gp[0] & 0xffffff00u) | (g_blocked & 0xffu);
}
#include "body.inc"
#include "reference.inc"
} // namespace original

static Case make_case(unsigned i, std::mt19937 &rng) {
    Case c;
    const std::uint32_t stack = 0x20002000u + (std::uint32_t(rng() % 32u) * 4u);
    random_abi(rng, c, stack);
    for (std::uint32_t a = stack - 0x20u; a < stack + 0x20u; a += 4u) c.memory.put(a, std::uint32_t(rng()));
    const unsigned shape = i % 5u;
    original::g_blocked = (shape == 0u) ? 1u : 0u;
    const std::uint32_t base = rng();
    c.memory.put(0x55d68cu, base);
    c.memory.put(0x55c448u, base + (shape == 1u ? (rng() % 0xc8u) : (0xc8u + (rng() % 500u))));
    if (shape == 4u) c.memory.drop(0x55d68cu);
    return c;
}

int main(int argc, char **argv) {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_TEXTURE_CAMERA_VIEWPORT_OVERRIDE_READY");
    auto native = [](WorldState &s) {
        return owner::bridge(s, original::native_frame_misc_reference_14cd8d, original::run_14cd61);
    };
    auto orig = [](WorldState &s) { original::run_14cd8d(s); };
    std::mt19937 rng(0x14cd8du);
    Totals totals;
    for (unsigned i = 0; i < cases; ++i) {
        auto c = make_case(i, rng);
        if (i == 0 && !census_mode) check_refusals(c, native);
        if (!compare(i, c, native, orig, totals)) return 1;
    }
    report(cases, totals, owner::coverage().load(), owner::branch_count, mode);
    return 0;
}
