// Validate native TU1.5 campaign activation structure BSP activation reset (22680).
#include "native_tu15_frame_misc_harness.hpp"
#include "campaign/native_tu15_campaign_activation_reset_structure_bsp_activation.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_campaign_activation_reset_structure_bsp_activation_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static void run_15b50(WorldState &s) { log_call(entry_hash(s, 0x15b50u)); s.gp[0] ^= 0x15b50u; s.pop(); }
static void run_1e1a0(WorldState &s) { log_call(entry_hash(s, 0x1e1a0u)); s.gp[1] ^= 0x1e1a0u; s.pop(); }
static void run_36aa0(WorldState &s) { log_call(entry_hash(s, 0x36aa0u)); s.gp[2] ^= 0x36aa0u; s.pop(); }
static void route(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    if (target == 0x15b50u && !tail) { run_15b50(s); return; }
    if (target == 0x1e1a0u && !tail) { run_1e1a0(s); return; }
    if (target == 0x36aa0u && tail) { run_36aa0(s); return; }
    log_call(mix(entry_hash(s, target), site ^ (tail ? 1u : 0u)));
    s.pop();
}
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned) {
    Case c;
    auto &m = c.memory;
    const std::uint32_t stack = 0x20010800u + (rng() % 16u) * 4u;
    for (std::uint32_t a = stack - 0x40u; a < stack + 0x20u; a += 4u) m.put(a, std::uint32_t(rng()));
    m.put(stack, 0x22690u);
    random_abi(rng, c, stack);
    return c;
}
bool native(WorldState &s) {
    return owner::bridge(s,
        [](auto &v) { original::native_frame_misc_reference_22680(v); },
        [](auto &v, std::uint32_t target, std::uint32_t site, bool tail) { original::route(v, target, site, tail); });
}
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_CAMPAIGN_ACTIVATION_RESET_STRUCTURE_BSP_ACTIVATION");
    std::mt19937 rng(0x22680u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, original::run_22680, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 0u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
