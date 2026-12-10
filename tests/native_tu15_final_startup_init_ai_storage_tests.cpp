#include "native_tu15_frame_misc_harness.hpp"
#include "platform/native_tu15_final_startup_init_ai_storage.hpp"
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

using namespace frame_misc_harness;
namespace owner = halo2::native_final_startup_init_ai_storage_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
static std::uint32_t g_mask = 0xfu;
static std::uint32_t g_alloc_idx = 0u;
static void run_166a80(WorldState &s) { log_call(mix(entry_hash(s, 0x166a80u), 0u)); s.pop(); s.gp[4] += 4u; s.gp[0] ^= 0x11u; }
static void run_16e450(WorldState &s) { log_call(mix(entry_hash(s, 0x16e450u), 0u)); s.pop(); s.gp[4] += 12u; s.gp[0] ^= 0x22u; }
static void run_1d0250(WorldState &s) { log_call(mix(entry_hash(s, 0x1d0250u), 0u)); s.pop(); s.gp[0] ^= 0x31u; }
static void run_1e7d90(WorldState &s) { log_call(mix(entry_hash(s, 0x1e7d90u), 0u)); s.pop(); s.gp[0] ^= 0x32u; }
static void run_297640(WorldState &s) { log_call(mix(entry_hash(s, 0x297640u), 0u)); s.pop(); s.gp[0] ^= 0x33u; }
static void run_265e80(WorldState &s) { log_call(mix(entry_hash(s, 0x265e80u), 0u)); s.pop(); s.gp[0] ^= 0x34u; }
static void run_208bf0(WorldState &s) { log_call(mix(entry_hash(s, 0x208bf0u), 0u)); s.pop(); s.gp[0] ^= 0x35u; }
static void run_261a10(WorldState &s) { log_call(mix(entry_hash(s, 0x261a10u), 0u)); s.pop(); s.gp[0] ^= 0x36u; }
static void run_213c00(WorldState &s) { log_call(mix(entry_hash(s, 0x213c00u), 0u)); s.pop(); s.gp[0] ^= 0x37u; }
static void run_29be40(WorldState &s) { log_call(mix(entry_hash(s, 0x29be40u), 0u)); s.pop(); s.gp[0] ^= 0x38u; }
static void run_1af970(WorldState &s) { log_call(mix(entry_hash(s, 0x1af970u), 0u)); s.pop(); s.gp[0] ^= 0x39u; }
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool) {
    if (target == 0x166a80u) { run_166a80(s); return; }
    if (target == 0x16e450u) { run_16e450(s); return; }
    if (target == 0x1d0250u) { run_1d0250(s); return; }
    if (target == 0x1e7d90u) { run_1e7d90(s); return; }
    log_call(mix(entry_hash(s, target), site));
    s.pop();
    if (target == 0x700001u) {
        s.gp[4] += 4u;
        const std::uint32_t idx = g_alloc_idx++;
        s.gp[0] = ((g_mask >> (idx & 3u)) & 1u) ? (0x12000000u + (idx & 3u) * 0x100u) : 0u;
    }
}
#include "body.inc"
#include "reference.inc"
} // namespace original

static Case make_case(unsigned i, std::mt19937 &rng) {
    Case c;
    const std::uint32_t stack = 0x20002000u + (std::uint32_t(rng() % 32u) * 4u);
    random_abi(rng, c, stack);
    for (std::uint32_t a = stack - 0x60u; a < stack + 0x40u; a += 4u) c.memory.put(a, std::uint32_t(rng()));
    c.memory.put(0x4f2950u, 0x11000000u);
    c.memory.put(0x4f2954u, std::uint32_t(rng() & 0xfffu));
    const std::uint32_t alloc = 0x11100000u;
    const std::uint32_t vtbl = 0x11100100u;
    c.memory.put(0x51df2cu, alloc);
    c.memory.put(alloc, vtbl);
    c.memory.put(vtbl, 0x700001u);
    for (std::uint32_t k = 0; k < 4u; ++k) c.memory.put(0x12000000u + k * 0x100u + 0x2au, std::uint32_t(rng()), 2);
    for (std::uint32_t addr : {0x5020a8u, 0x5020a4u, 0x510facu, 0x50eef8u, 0x50eefcu, 0x502240u, 0x52d87cu, 0x510fb0u, 0x52d88cu, 0x5112d4u})
        c.memory.put(addr, std::uint32_t(rng()));
    original::g_mask = i & 0xfu;
    if (i % 32u == 31u) c.memory.drop(0x51df2cu);
    return c;
}

int main(int argc, char **argv) {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_FINAL_STARTUP_INIT_AI_STORAGE");
    auto route = [](WorldState &s, std::uint32_t target, std::uint32_t site) {
        switch (target) {
        case 0x166a80u: original::run_166a80(s); break;
        case 0x16e450u: original::run_16e450(s); break;
        case 0x1d0250u: original::run_1d0250(s); break;
        case 0x1e7d90u: original::run_1e7d90(s); break;
        case 0x297640u: original::run_297640(s); break;
        case 0x265e80u: original::run_265e80(s); break;
        case 0x208bf0u: original::run_208bf0(s); break;
        case 0x261a10u: original::run_261a10(s); break;
        case 0x213c00u: original::run_213c00(s); break;
        case 0x29be40u: original::run_29be40(s); break;
        case 0x1af970u: original::run_1af970(s); break;
        default: original::dispatch(s, target, site, false); break;
        }
    };
    auto native = [&](WorldState &s) {
        original::g_alloc_idx = 0u;
        return owner::bridge(s, original::native_frame_misc_reference_1cfa40, route);
    };
    auto orig = [](WorldState &s) { original::g_alloc_idx = 0u; original::run_1cfa40(s); };
    std::mt19937 rng(0x1cfa40u);
    Totals totals;
    for (unsigned i = 0; i < cases; ++i) {
        auto c = make_case(i, rng);
        if (i == 0 && !census_mode) check_refusals(c, native);
        if (!compare(i, c, native, orig, totals)) return 1;
    }
    report(cases, totals, owner::coverage().load(), owner::branch_count, mode);
    return 0;
}
