// Validate native TU1.5 campaign completion credits trigger (12E490).
#include "native_tu15_frame_misc_harness.hpp"
#include "campaign/native_tu15_campaign_completion_show_credits.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_campaign_completion_show_credits_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool) {
    log_call(mix(entry_hash(s, target), site));
    if (policy == 3u && target == 0x25aaf1u) throw std::runtime_error("Child rejected");
    s.pop();
    if (target == 0x1a9d90u || target == 0x25aaf1u) s.gp[4] += 4u;
    s.gp[0] = target ^ 0x13579u;
}
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 10u;
    const auto stack = 0x20010a00u + pick(32u) * 4u;
    constexpr std::uint32_t globals = 0x20020000u;
    constexpr std::uint32_t players = 0x20023000u;
    constexpr std::uint32_t ui = 0x20024000u;
    for (std::uint32_t at = stack - 0x280u; at < stack + 0x40u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x12e600u);
    m.put(0x556e06u, shape == 0u ? 1u : 0u, 1);
    m.put(0x4f3218u, shape == 1u ? 0u : globals);
    m.put(globals + 0x1120u, shape == 2u ? 0u : 1u, 1);
    m.put(globals + 0x8u, shape == 3u ? 2u : 1u);
    m.put(0x4f54f0u, players);
    for (unsigned i = 0; i < 4u; ++i) {
        m.put(players + 0xcu + i * 4u, (shape == 4u || i < (shape % 4u)) ? 0xffffffffu : (0x10u + i));
    }
    m.put(0x51df94u, shape == 5u ? 0u : ui);
    m.put(ui + 0x3fcu, shape == 6u ? 0xffffffffu : 0x12345u);
    if (shape == 8u) m.drop(globals + 0x1120u);
    if (shape == 9u) m.drop(ui + 0x3fcu);
    random_abi(rng, c, stack);
    c.policy = (shape == 7u) ? 3u : pick(3u);
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_12e490(v); },
        [](auto &v, std::uint32_t target, std::uint32_t site) { original::dispatch(v, target, site, false); });
}
void reference(WorldState &s) { original::run_12e490(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_CAMPAIGN_COMPLETION_SHOW_CREDITS");
    std::mt19937 rng(0x12e490u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
