#include "native_tu15_frame_misc_harness.hpp"
#include "platform/native_tu15_final_startup_init_core_storage.hpp"
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

using namespace frame_misc_harness;
namespace owner = halo2::native_final_startup_init_core_storage_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
static void run_166a80(WorldState &s) { log_call(mix(entry_hash(s, 0x166a80u), 0x1cb15au)); s.pop(); s.gp[4] += 4u; s.gp[0] ^= 0x11u; }
static void run_1f5ea0(WorldState &s) { log_call(mix(entry_hash(s, 0x1f5ea0u), 0x1cb16bu)); s.pop(); s.gp[0] ^= 0x22u; }
static void run_22cdc0(WorldState &s) { log_call(mix(entry_hash(s, 0x22cdc0u), 0x1cb170u)); s.pop(); s.gp[0] ^= 0x33u; }
static void run_1d6ee0(WorldState &s) { log_call(mix(entry_hash(s, 0x1d6ee0u), 0x1cb175u)); s.pop(); s.gp[0] ^= 0x44u; }
static void run_149630(WorldState &s) { log_call(mix(entry_hash(s, 0x149630u), 0x1cb17au)); s.pop(); s.gp[0] ^= 0x55u; }
static void run_149680(WorldState &s) { log_call(mix(entry_hash(s, 0x149680u), 0x1cb17fu)); s.pop(); s.gp[0] ^= 0x66u; }
#include "body.inc"
#include "reference.inc"
} // namespace original

static Case make_case(unsigned i, std::mt19937 &rng) {
    Case c;
    const std::uint32_t stack = 0x20002000u + (std::uint32_t(rng() % 32u) * 4u);
    random_abi(rng, c, stack);
    for (std::uint32_t a = stack - 0x40u; a < stack + 0x40u; a += 4u) c.memory.put(a, std::uint32_t(rng()));
    const std::uint32_t base = 0x11000000u;
    const std::uint32_t cur = std::uint32_t(rng() % 64u) * 4u;
    c.memory.put(0x4f2950u, base);
    c.memory.put(0x4f2954u, cur);
    c.memory.put(0x52be44u, std::uint32_t(rng()));
    c.memory.put(base + cur, std::uint32_t(rng()));
    if (i % 20u == 19u) c.memory.drop(base + cur);
    return c;
}

int main(int argc, char **argv) {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_FINAL_STARTUP_INIT_CORE_STORAGE");
    auto route = [](WorldState &s, std::uint32_t target, std::uint32_t) {
        switch (target) {
        case 0x166a80u: original::run_166a80(s); break;
        case 0x1f5ea0u: original::run_1f5ea0(s); break;
        case 0x22cdc0u: original::run_22cdc0(s); break;
        case 0x1d6ee0u: original::run_1d6ee0(s); break;
        case 0x149630u: original::run_149630(s); break;
        case 0x149680u: original::run_149680(s); break;
        default: break;
        }
    };
    auto native = [&](WorldState &s) { return owner::bridge(s, original::native_frame_misc_reference_1cb130, route); };
    auto orig = [](WorldState &s) { original::run_1cb130(s); };
    std::mt19937 rng(0x1cb130u);
    Totals totals;
    for (unsigned i = 0; i < cases; ++i) {
        auto c = make_case(i, rng);
        if (i == 0 && !census_mode) check_refusals(c, native);
        if (!compare(i, c, native, orig, totals)) return 1;
    }
    report(cases, totals, owner::coverage().load(), owner::branch_count, mode);
    return 0;
}
