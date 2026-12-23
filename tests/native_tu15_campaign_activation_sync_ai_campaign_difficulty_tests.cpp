// Validate native TU1.5 campaign activation AI campaign difficulty sync (126830).
#include "native_tu15_frame_misc_harness.hpp"
#include "campaign/native_tu15_campaign_activation_sync_ai_campaign_difficulty.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_campaign_activation_sync_ai_campaign_difficulty_detail;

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
    const std::uint32_t ai = 0x10040000u + (rng() % 16u) * 4u;
    for (std::uint32_t a = stack - 0x20u; a < stack + 0x20u; a += 4u) m.put(a, std::uint32_t(rng()));
    m.put(0x4f2964u, ai);
    m.put(0x474c24u, std::uint32_t(rng()), 2);
    m.put(ai + 0x1248u, std::uint32_t(rng()), 2);
    m.put(stack, 0x126850u);
    random_abi(rng, c, stack);
    return c;
}
bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_126830(v); });
}
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_CAMPAIGN_ACTIVATION_SYNC_AI_CAMPAIGN_DIFFICULTY");
    std::mt19937 rng(0x126830u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, original::run_126830, t)) return 1;
    }
    auto fc = author(rng, 0u);
    fc.memory.drop(0x474c24u);
    if (!compare(cases, fc, native, original::run_126830, t)) return 1;
    if (!census_mode) check_refusals(author(rng, 0u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
