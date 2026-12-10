#include "native_tu15_frame_misc_harness.hpp"
#include "platform/native_tu15_final_startup_reset_ai_globals.hpp"
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

using namespace frame_misc_harness;
namespace owner = halo2::native_final_startup_reset_ai_globals_detail;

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
    if (i % 4u == 0u) c.abi.eflags |= 0x400u;
    else if (i % 4u == 1u) c.abi.eflags &= ~0x400u;
    for (std::uint32_t a = stack - 0x20u; a < stack + 0x20u; a += 4u) c.memory.put(a, std::uint32_t(rng()));
    const std::uint32_t g = 0x11001000u;
    const std::uint32_t q = 0x11002000u;
    for (std::uint32_t a = g - 0x400u; a < g + 0x400u; a += 4u) c.memory.put(a, std::uint32_t(rng()));
    for (std::uint32_t a = q; a < q + 0x60u; a += 4u) c.memory.put(a, std::uint32_t(rng()));
    c.memory.put(0x5020a8u, g);
    c.memory.put(0x5020a4u, q);
    if (i % 20u == 19u) c.memory.drop(q);
    return c;
}

int main(int argc, char **argv) {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_FINAL_STARTUP_RESET_AI_GLOBALS");
    auto native = [](WorldState &s) { return owner::bridge(s, original::native_frame_misc_reference_1d0250); };
    auto orig = [](WorldState &s) { original::run_1d0250(s); };
    std::mt19937 rng(0x1d0250u);
    Totals totals;
    for (unsigned i = 0; i < cases; ++i) {
        auto c = make_case(i, rng);
        if (i == 0 && !census_mode) check_refusals(c, native);
        if (!compare(i, c, native, orig, totals)) return 1;
    }
    report(cases, totals, owner::coverage().load(), owner::branch_count, mode);
    return 0;
}
