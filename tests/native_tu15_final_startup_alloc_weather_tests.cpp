#include "native_tu15_frame_misc_harness.hpp"
#include "platform/native_tu15_final_startup_alloc_weather.hpp"
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

using namespace frame_misc_harness;
namespace owner = halo2::native_final_startup_alloc_weather_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
static void run_166a80(WorldState &s) {
    log_call(mix(entry_hash(s, 0x166a80u), 0x1378a1u));
    s.pop();
    s.gp[4] += 4u;
    s.gp[0] ^= (0x166a80u + policy);
}
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool) {
    log_call(mix(entry_hash(s, target), site));
    s.pop();
    if (target == 0x166a80u) { s.gp[4] += 4u; s.gp[0] ^= (0x166a80u + policy); }
}
#include "body.inc"
#include "reference.inc"
} // namespace original

static Case make_case(unsigned i, std::mt19937 &rng) {
    Case c;
    const std::uint32_t stack = 0x20002000u + (std::uint32_t(rng() % 32u) * 4u);
    random_abi(rng, c, stack);
    for (std::uint32_t a = stack - 0x40u; a < stack + 0x40u; a += 4u) c.memory.put(a, std::uint32_t(rng()));
    c.memory.put(0x4f2950u, 0x11000000u);
    c.memory.put(0x4f2954u, std::uint32_t(rng() & 0xffffu));
    c.memory.put(0x4f3010u, std::uint32_t(rng()));
    if (i % 20u == 19u) c.memory.drop(0x4f2954u);
    return c;
}

int main(int argc, char **argv) {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_FINAL_STARTUP_ALLOC_WEATHER");
    auto route = [](WorldState &s, std::uint32_t target, std::uint32_t site) {
        if (target == 0x166a80u) original::run_166a80(s);
        else original::dispatch(s, target, site, false);
    };
    auto native = [&](WorldState &s) { return owner::bridge(s, original::native_frame_misc_reference_137870, route); };
    auto orig = [](WorldState &s) { original::run_137870(s); };
    std::mt19937 rng(0x137870u);
    Totals totals;
    for (unsigned i = 0; i < cases; ++i) {
        auto c = make_case(i, rng);
        if (i == 0 && !census_mode) check_refusals(c, native);
        if (!compare(i, c, native, orig, totals)) return 1;
    }
    report(cases, totals, owner::coverage().load(), owner::branch_count, mode);
    return 0;
}
