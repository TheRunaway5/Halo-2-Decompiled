// Validate native TU1.5 campaign activation HS globals reset and lock wrapper (D7370).
#include "native_tu15_frame_misc_harness.hpp"
#include "campaign/native_tu15_campaign_activation_reset_hs_globals_and_lock.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_campaign_activation_reset_hs_globals_and_lock_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static void run_d7b80(WorldState &s) {
    log_call(entry_hash(s, 0xd7b80u));
    (void)s.pop();
    s.gp[0] ^= 0xd7b80u;
}
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    log_call(mix(entry_hash(s, target), site ^ (tail ? 1u : 0u)));
    (void)s.pop();
    if (target == 0x1f1880u) s.gp[4] += 4u;
    s.gp[0] ^= target;
}
static void route(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    if (target == 0xd7b80u && !tail) { run_d7b80(s); return; }
    dispatch(s, target, site, tail);
}
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const std::uint32_t stack = 0x20010800u + (rng() % 16u) * 4u;
    const std::uint32_t state = 0x10080000u + (rng() % 16u) * 4u;
    for (std::uint32_t a = stack - 0x40u; a < stack + 0x20u; a += 4u) m.put(a, std::uint32_t(rng()));
    const unsigned sc = n % 4u;
    m.put(0x51df50u, sc == 0u ? 0u : state);
    m.put(state + 5u, sc == 1u ? 0u : ((rng() % 255u) + 1u), 1);
    m.put(state + 7u, sc == 2u ? 0u : ((rng() % 255u) + 1u), 1);
    m.put(stack, 0xd73a0u);
    random_abi(rng, c, stack);
    return c;
}
bool native(WorldState &s) {
    return owner::bridge(s,
        [](auto &v) { original::native_frame_misc_reference_d7370(v); },
        [](auto &v, std::uint32_t target, std::uint32_t site, bool tail) { original::route(v, target, site, tail); });
}
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_CAMPAIGN_ACTIVATION_RESET_HS_GLOBALS_AND_LOCK");
    std::mt19937 rng(0xd7370u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, original::run_d7370, t)) return 1;
    }
    auto fc = author(rng, 3u);
    fc.memory.drop(0x51df50u);
    if (!compare(cases, fc, native, original::run_d7370, t)) return 1;
    if (!census_mode) check_refusals(author(rng, 3u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
