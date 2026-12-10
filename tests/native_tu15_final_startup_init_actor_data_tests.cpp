#include "native_tu15_frame_misc_harness.hpp"
#include "platform/native_tu15_final_startup_init_actor_data.hpp"
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

using namespace frame_misc_harness;
namespace owner = halo2::native_final_startup_init_actor_data_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
static std::uint32_t g_alloc_ret = 0u;
static void run_16e450(WorldState &s) { log_call(mix(entry_hash(s, 0x16e450u), 0x1e7dbeu)); s.pop(); s.gp[4] += 12u; s.gp[0] ^= 0x11u; }
static void run_166a80(WorldState &s) { log_call(mix(entry_hash(s, 0x166a80u), 0x1e7dfbu)); s.pop(); s.gp[4] += 4u; s.gp[0] ^= 0x22u; }
static void run_140c80(WorldState &s) { log_call(mix(entry_hash(s, 0x140c80u), 0x1e7e26u)); s.pop(); s.gp[4] += 20u; s.gp[0] = 0x13000000u ^ policy; }
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool) {
    if (target == 0x166a80u) { run_166a80(s); return; }
    if (target == 0x16e450u) { run_16e450(s); return; }
    log_call(mix(entry_hash(s, target), site));
    s.pop();
    if (target == 0x700001u) { s.gp[4] += 4u; s.gp[0] = g_alloc_ret; }
}
#include "body.inc"
#include "reference.inc"
} // namespace original

static Case make_case(unsigned i, std::mt19937 &rng) {
    Case c;
    const std::uint32_t stack = 0x20002000u + (std::uint32_t(rng() % 32u) * 4u);
    random_abi(rng, c, stack);
    for (std::uint32_t a = stack - 0x60u; a < stack + 0x40u; a += 4u) c.memory.put(a, std::uint32_t(rng()));
    const std::uint32_t alloc = 0x11000000u, vtbl = 0x11000100u, tbl = 0x12000000u;
    c.memory.put(0x51df2cu, alloc);
    c.memory.put(alloc, vtbl);
    c.memory.put(vtbl, 0x700001u);
    c.memory.put(tbl + 0x2au, std::uint32_t(rng()), 1);
    c.memory.put(0x4f2950u, 0x11100000u);
    c.memory.put(0x4f2954u, std::uint32_t(rng() & 0xfffu));
    c.memory.put(0x5020c8u, std::uint32_t(rng()));
    c.memory.put(0x505e78u, std::uint32_t(rng()));
    c.memory.put(0x56aeb0u, std::uint32_t(rng()));
    original::g_alloc_ret = (i % 4u == 0u) ? 0u : tbl;
    if (i % 20u == 19u) c.memory.drop(0x51df2cu);
    return c;
}

int main(int argc, char **argv) {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_FINAL_STARTUP_INIT_ACTOR_DATA");
    auto route = [](WorldState &s, std::uint32_t target, std::uint32_t site) {
        if (target == 0x16e450u) original::run_16e450(s);
        else if (target == 0x166a80u) original::run_166a80(s);
        else if (target == 0x140c80u) original::run_140c80(s);
        else original::dispatch(s, target, site, false);
    };
    auto native = [&](WorldState &s) { return owner::bridge(s, original::native_frame_misc_reference_1e7d90, route); };
    auto orig = [](WorldState &s) { original::run_1e7d90(s); };
    std::mt19937 rng(0x1e7d90u);
    Totals totals;
    for (unsigned i = 0; i < cases; ++i) {
        auto c = make_case(i, rng);
        if (i == 0 && !census_mode) check_refusals(c, native);
        if (!compare(i, c, native, orig, totals)) return 1;
    }
    report(cases, totals, owner::coverage().load(), owner::branch_count, mode);
    return 0;
}
