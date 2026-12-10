#include "native_tu15_frame_misc_harness.hpp"
#include "platform/native_tu15_final_startup_alloc_pool_memory.hpp"
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

using namespace frame_misc_harness;
namespace owner = halo2::native_final_startup_alloc_pool_memory_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
static std::uint32_t g_alloc_ret = 0u;
static void run_33b3ac(WorldState &s) {
    log_call(mix(entry_hash(s, 0x33b3acu), 0x149640u));
    s.pop();
    s.gp[4] += 16u;
    s.gp[0] = g_alloc_ret;
}
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool) {
    log_call(mix(entry_hash(s, target), site));
    s.pop();
    if (target == 0x2dbc2eu) s.gp[0] ^= 0xdeadbeefu;
}
#include "body.inc"
#include "reference.inc"
} // namespace original

static Case make_case(unsigned i, std::mt19937 &rng) {
    Case c;
    const std::uint32_t stack = 0x20002000u + (std::uint32_t(rng() % 32u) * 4u);
    random_abi(rng, c, stack);
    for (std::uint32_t a = stack - 0x40u; a < stack + 0x40u; a += 4u) c.memory.put(a, std::uint32_t(rng()));
    c.memory.put(0x48605cu, std::uint32_t(rng()));
    const std::uint32_t raw_base = 0x12000000u + (std::uint32_t(rng() % 256u) * 4u);
    const std::uint32_t aligned = (raw_base + 0x1000u) & 0xfffff000u;
    c.memory.put(aligned - 8u, 0u);
    c.memory.put(aligned - 4u, 0u);
    const unsigned shape = i % 5u;
    original::g_alloc_ret = (shape == 0u) ? 0u : raw_base;
    if (shape == 4u) c.memory.drop(0x48605cu);
    return c;
}

int main(int argc, char **argv) {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_FINAL_STARTUP_ALLOC_POOL_MEMORY");
    auto route = [](WorldState &s, std::uint32_t target, std::uint32_t site) {
        if (target == 0x33b3acu) original::run_33b3ac(s);
        else original::dispatch(s, target, site, false);
    };
    auto native = [&](WorldState &s) { return owner::bridge(s, original::native_frame_misc_reference_149630, route); };
    auto orig = [](WorldState &s) { original::run_149630(s); };
    std::mt19937 rng(0x149630u);
    Totals totals;
    for (unsigned i = 0; i < cases; ++i) {
        auto c = make_case(i, rng);
        if (i == 0 && !census_mode) check_refusals(c, native);
        if (!compare(i, c, native, orig, totals)) return 1;
    }
    report(cases, totals, owner::coverage().load(), owner::branch_count, mode);
    return 0;
}
