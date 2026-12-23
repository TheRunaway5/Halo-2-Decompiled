// Validate native TU1.5 campaign activation script global runtime reset (11E550).
#include "native_tu15_frame_misc_harness.hpp"
#include "campaign/native_tu15_campaign_activation_reset_script_global_runtime.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_campaign_activation_reset_script_global_runtime_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static void run_219f90(WorldState &s) { log_call(entry_hash(s, 0x219f90u)); s.gp[0] ^= 0x219f90u; s.pop(); }
static void route(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    if (target == 0x219f90u && tail) { run_219f90(s); return; }
    log_call(mix(entry_hash(s, target), site ^ (tail ? 1u : 0u)));
    s.pop();
}
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const std::uint32_t stack = 0x20010800u + (rng() % 16u) * 4u;
    for (std::uint32_t a = stack - 0x40u; a < stack + 0x20u; a += 4u) m.put(a, std::uint32_t(rng()));
    const bool backward = (n % 8u) == 7u;
    const std::uint32_t base = 0x505e90u;
    const std::uint32_t start = backward ? (base - (0x343u - 1u) * 4u) : base;
    for (std::uint32_t i = 0; i < 0x343u; ++i) m.put(start + i * 4u, std::uint32_t(rng()));
    m.put(stack, 0x11e570u);
    random_abi(rng, c, stack);
    if (backward) c.abi.eflags |= 0x400u;
    return c;
}
bool native(WorldState &s) {
    return owner::bridge(s,
        [](auto &v) { original::native_frame_misc_reference_11e550(v); },
        [](auto &v, std::uint32_t target, std::uint32_t site, bool tail) { original::route(v, target, site, tail); });
}
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_CAMPAIGN_ACTIVATION_RESET_SCRIPT_GLOBAL_RUNTIME");
    std::mt19937 rng(0x11e550u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, original::run_11e550, t)) return 1;
    }
    auto fc = author(rng, 0u);
    fc.memory.drop(0x505e90u + 0x40u);
    if (!compare(cases, fc, native, original::run_11e550, t)) return 1;
    if (!census_mode) check_refusals(author(rng, 0u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
