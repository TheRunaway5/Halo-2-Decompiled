#include "native_tu15_frame_misc_harness.hpp"
#include "platform/native_tu15_final_startup_init_pool_allocator.hpp"
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

using namespace frame_misc_harness;
namespace owner = halo2::native_final_startup_init_pool_allocator_detail;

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
    const unsigned shape = i % 6u;
    const std::uint32_t buf = (shape % 2u == 0u) ? 0x11000000u : (0x11000000u | (1u + (rng() % 15u)));
    c.memory.put(0x51df44u, buf);
    c.memory.put(0x51df48u, 0u, 1);
    const std::uint32_t pool = (shape == 0u || shape == 1u) ? (0u - 0x105410u) : 0x12000000u;
    c.memory.put(0x48605cu, pool);
    c.memory.put(0x486070u, std::uint32_t(rng()));
    if (pool == 0x12000000u) {
        for (std::uint32_t a = pool + 0x105410u; a < pool + 0x105440u; a += 4u) c.memory.put(a, std::uint32_t(rng()));
    }
    if (shape == 5u) c.memory.drop(0x51df44u);
    return c;
}

int main(int argc, char **argv) {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_FINAL_STARTUP_INIT_POOL_ALLOCATOR");
    auto native = [](WorldState &s) { return owner::bridge(s, original::native_frame_misc_reference_149680); };
    auto orig = [](WorldState &s) { original::run_149680(s); };
    std::mt19937 rng(0x149680u);
    Totals totals;
    for (unsigned i = 0; i < cases; ++i) {
        auto c = make_case(i, rng);
        if (i == 0 && !census_mode) check_refusals(c, native);
        if (!compare(i, c, native, orig, totals)) return 1;
    }
    report(cases, totals, owner::coverage().load(), owner::branch_count, mode);
    return 0;
}
