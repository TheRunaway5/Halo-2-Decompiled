// Validate native TU1.5 campaign completion return-to-UI handler (191FB0).
#include "native_tu15_frame_misc_harness.hpp"
#include "campaign/native_tu15_campaign_completion_return_to_ui.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_campaign_completion_return_to_ui_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool) {
    log_call(mix(entry_hash(s, target), site));
    if (policy == 3u && target == 0x13b120u) throw std::runtime_error("Child rejected");
    s.pop();
    if (target == 0x32a660u) {
        s.gp[4] -= s.gp[0];
    } else if (target == 0x14af00u) {
        s.gp[4] += 4u;
    } else if (target == 0x13b120u) {
        s.gp[4] += 8u;
    }
}
static void run_191580(WorldState &s) { log_call(entry_hash(s, 0x191580u)); s.pop(); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 8u;
    const auto stack = 0x20014000u + pick(16u) * 4u;
    constexpr std::uint32_t globals = 0x20020000u;
    for (std::uint32_t at = stack - 0x2000u; at < stack + 0x100u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x192100u);
    m.put(stack + 4u, 7u);
    m.put(0x4f3218u, shape == 0u ? 0u : globals);
    m.put(globals + 0x1120u, shape == 1u ? 0u : 1u, 1);
    m.put(globals + 0x8u, (shape == 2u || shape == 3u) ? 3u : 1u);
    if (shape == 6u) m.drop(globals + 0x1120u);
    if (shape == 7u) m.drop(0x4f3218u);
    random_abi(rng, c, stack);
    c.policy = (shape == 5u) ? 3u : pick(3u);
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s,
        [](auto &v) { original::native_frame_misc_reference_191fb0(v); },
        [](auto &v, std::uint32_t target, std::uint32_t site) { original::dispatch(v, target, site, false); },
        [](auto &v) { original::run_191580(v); });
}
void reference(WorldState &s) { original::run_191fb0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_CAMPAIGN_COMPLETION_RETURN_TO_UI");
    std::mt19937 rng(0x191fb0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 4u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
