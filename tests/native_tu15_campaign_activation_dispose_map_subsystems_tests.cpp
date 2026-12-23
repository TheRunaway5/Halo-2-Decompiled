// Validate native TU1.5 campaign activation map subsystem disposal table walk (13A880).
#include "native_tu15_frame_misc_harness.hpp"
#include "campaign/native_tu15_campaign_activation_dispose_map_subsystems.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_campaign_activation_dispose_map_subsystems_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool) {
    log_call(mix(entry_hash(s, target), site));
    (void)s.pop();
    s.gp[0] ^= target;
    s.gp[1] += 0x13u;
    s.gp[2] ^= site;
}
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const std::uint32_t stack = 0x20010800u + (rng() % 16u) * 4u;
    const std::uint32_t state = 0x10070000u + (rng() % 16u) * 4u;
    for (std::uint32_t a = stack - 0x40u; a < stack + 0x20u; a += 4u) m.put(a, std::uint32_t(rng()));
    const bool all_null = (n % 4u) == 0u;
    for (std::uint32_t slot = 0x44aee4u; slot <= 0x44b850u; slot += 0x24u) {
        std::uint32_t fn = 0u;
        if (!all_null && ((rng() % 5u) == 0u || slot == 0x44b850u)) {
            fn = 0x00100000u + (rng() % 0x10000u);
        }
        m.put(slot, fn);
    }
    m.put(0x4f3218u, state);
    m.put(state + 2u, std::uint32_t(rng()), 2);
    m.put(stack, 0x13a8b0u);
    random_abi(rng, c, stack);
    return c;
}
bool native(WorldState &s) {
    return owner::bridge(s,
        [](auto &v) { original::native_frame_misc_reference_13a880(v); },
        [](auto &v, std::uint32_t target, std::uint32_t site) { original::dispatch(v, target, site, false); });
}
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_CAMPAIGN_ACTIVATION_DISPOSE_MAP_SUBSYSTEMS");
    std::mt19937 rng(0x13a880u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, original::run_13a880, t)) return 1;
    }
    auto fc = author(rng, 1u);
    fc.memory.drop(0x4f3218u);
    if (!compare(cases, fc, native, original::run_13a880, t)) return 1;
    if (!census_mode) check_refusals(author(rng, 1u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
