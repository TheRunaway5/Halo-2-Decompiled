// Validate native TU1.5 campaign activation damage effect slot reset (2282B0).
#include "native_tu15_frame_misc_harness.hpp"
#include "campaign/native_tu15_campaign_activation_reset_damage_effect_slots.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_campaign_activation_reset_damage_effect_slots_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned) {
    Case c;
    auto &m = c.memory;
    const std::uint32_t stack = 0x20010800u + (rng() % 16u) * 4u;
    const std::uint32_t slots = 0x10090000u + (rng() % 16u) * 4u;
    for (std::uint32_t a = stack - 0x20u; a < stack + 0x20u; a += 4u) m.put(a, std::uint32_t(rng()));
    m.put(0x50ebf0u, slots);
    m.put(0x50ebf4u, std::uint32_t(rng()), 1);
    for (std::uint32_t i = 0; i < 0x36u; ++i) {
        m.put(slots + i * 0x10u + 0u, std::uint32_t(rng()));
        m.put(slots + i * 0x10u + 4u, std::uint32_t(rng()));
        m.put(slots + i * 0x10u + 8u, std::uint32_t(rng()));
    }
    m.put(stack, 0x2282f0u);
    random_abi(rng, c, stack);
    return c;
}
bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_2282b0(v); });
}
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_CAMPAIGN_ACTIVATION_RESET_DAMAGE_EFFECT_SLOTS");
    std::mt19937 rng(0x2282b0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, original::run_2282b0, t)) return 1;
    }
    auto fc = author(rng, 0u);
    fc.memory.drop(0x50ebf4u);
    if (!compare(cases, fc, native, original::run_2282b0, t)) return 1;
    if (!census_mode) check_refusals(author(rng, 0u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
