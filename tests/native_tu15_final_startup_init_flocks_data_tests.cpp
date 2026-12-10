#include "native_tu15_frame_misc_harness.hpp"
#include "platform/native_tu15_final_startup_init_flocks_data.hpp"
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

using namespace frame_misc_harness;
namespace owner = halo2::native_final_startup_init_flocks_data_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
static std::uint32_t g_mask = 7u, g_idx = 0u;
static void run_16e450(WorldState &s) { log_call(mix(entry_hash(s, 0x16e450u), 0u)); s.pop(); s.gp[4] += 12u; s.gp[0] ^= 0x11u; }
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool) {
    if (target == 0x16e450u) { run_16e450(s); return; }
    log_call(mix(entry_hash(s, target), site));
    s.pop();
    if (target == 0x700001u) {
        s.gp[4] += 4u;
        const std::uint32_t k = g_idx++;
        s.gp[0] = ((g_mask >> (k % 3u)) & 1u) ? (0x12000000u + (k % 3u) * 0x100u) : 0u;
    }
}
#include "body.inc"
#include "reference.inc"
} // namespace original

static Case make_case(unsigned i, std::mt19937 &rng) {
    Case c;
    const std::uint32_t stack = 0x20002000u + (std::uint32_t(rng() % 32u) * 4u);
    random_abi(rng, c, stack);
    for (std::uint32_t a = stack - 0x40u; a < stack + 0x40u; a += 4u) c.memory.put(a, std::uint32_t(rng()));
    const std::uint32_t alloc = 0x11000000u, vtbl = 0x11000100u;
    c.memory.put(0x51df2cu, alloc);
    c.memory.put(alloc, vtbl);
    c.memory.put(vtbl, 0x700001u);
    c.memory.put(0x50eef4u, std::uint32_t(rng()));
    c.memory.put(0x50eef0u, std::uint32_t(rng()));
    c.memory.put(0x50eeecu, std::uint32_t(rng()));
    c.memory.put(0x1200002au + 0u * 0x100u, std::uint32_t(rng()), 1);
    c.memory.put(0x1200002au + 1u * 0x100u, std::uint32_t(rng()), 1);
    c.memory.put(0x1200002au + 2u * 0x100u, std::uint32_t(rng()), 1);
    original::g_mask = i % 8u;
    if (i % 24u == 23u) c.memory.drop(0x51df2cu);
    return c;
}

int main(int argc, char **argv) {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_FINAL_STARTUP_INIT_FLOCKS_DATA");
    auto route = [](WorldState &s, std::uint32_t target, std::uint32_t site) {
        if (target == 0x16e450u) original::run_16e450(s);
        else original::dispatch(s, target, site, false);
    };
    auto native = [&](WorldState &s) { original::g_idx = 0u; return owner::bridge(s, original::native_frame_misc_reference_265e80, route); };
    auto orig = [](WorldState &s) { original::g_idx = 0u; original::run_265e80(s); };
    std::mt19937 rng(0x265e80u);
    Totals totals;
    for (unsigned i = 0; i < cases; ++i) {
        auto c = make_case(i, rng);
        if (i == 0 && !census_mode) check_refusals(c, native);
        if (!compare(i, c, native, orig, totals)) return 1;
    }
    report(cases, totals, owner::coverage().load(), owner::branch_count, mode);
    return 0;
}
