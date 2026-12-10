#include "native_tu15_frame_misc_harness.hpp"
#include "rendering/world/native_tu15_texture_camera_find_top_screen.hpp"
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

using namespace frame_misc_harness;
namespace owner = halo2::native_texture_camera_find_top_screen_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
#include "body.inc"
#include "reference.inc"
} // namespace original

static Case make_case(unsigned i, std::mt19937 &rng) {
    Case c;
    const std::uint32_t stack = 0x20002000u + (std::uint32_t(rng() % 32u) * 4u);
    random_abi(rng, c, stack);
    for (std::uint32_t a = stack - 0x20u; a < stack + 0x20u; a += 4u) c.memory.put(a, std::uint32_t(rng()));
    const std::uint32_t n0 = 0x11000000u;
    const std::uint32_t n1 = 0x11000100u;
    const std::uint32_t n2 = 0x11000200u;
    const std::uint32_t n3 = 0x11000300u;
    c.abi.gp[2] = n0;
    const unsigned shape = i % 6u;
    if (shape == 0u) { c.memory.put(n0 + 0x10u, 0u); c.memory.put(n0 + 4u, 0u); }
    else if (shape == 1u) { c.memory.put(n0 + 0x10u, 0u); c.memory.put(n0 + 4u, 1u + (rng() % 5u)); }
    else if (shape == 2u) { c.memory.put(n0 + 0x10u, n1); c.memory.put(n1 + 0x10u, 0u); }
    else if (shape == 3u) { c.memory.put(n0 + 0x10u, n1); c.memory.put(n1 + 0x10u, n2); c.memory.put(n2 + 0x10u, n3); c.memory.put(n3 + 0x10u, 0u); }
    else if (shape == 4u) { c.memory.put(n0 + 0x10u, n1); c.memory.put(n1 + 0x10u, n2); c.memory.put(n2 + 0x10u, 0u); }
    else { c.memory.put(n0 + 0x10u, n1); c.memory.drop(n1); }
    return c;
}

int main(int argc, char **argv) {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_TEXTURE_CAMERA_FIND_TOP_SCREEN");
    auto native = [](WorldState &s) { return owner::bridge(s, original::native_frame_misc_reference_23590b); };
    auto orig = [](WorldState &s) { original::run_23590b(s); };
    std::mt19937 rng(0x23590bu);
    Totals totals;
    for (unsigned i = 0; i < cases; ++i) {
        auto c = make_case(i, rng);
        if (i == 0 && !census_mode) check_refusals(c, native);
        if (!compare(i, c, native, orig, totals)) return 1;
    }
    report(cases, totals, owner::coverage().load(), owner::branch_count, mode);
    return 0;
}
