// Validate native TU1.5 campaign completion profile loader (192A41).
#include "native_tu15_frame_misc_harness.hpp"
#include "campaign/native_tu15_campaign_completion_load_profile.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_campaign_completion_load_profile_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool) {
    log_call(mix(entry_hash(s, target), site));
    if (policy == 3u) throw std::runtime_error("Child rejected");
    s.pop();
    s.gp[0] = (policy == 0u) ? 0u : 0x20022000u;
}
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 7u;
    const auto stack = 0x20010800u + pick(32u) * 4u;
    constexpr std::uint32_t dest = 0x20020800u;
    constexpr std::uint32_t out_hdl = 0x20021000u;
    constexpr std::uint32_t prof = 0x20022000u;
    for (std::uint32_t at = stack - 0x40u; at < stack + 0x20u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x192b00u);
    for (std::uint32_t at = dest - 0x200u; at < dest + 0x400u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (std::uint32_t at = prof - 0x200u; at < prof + 0x300u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(out_hdl, std::uint32_t(rng()));
    m.put(prof, (shape == 1u) ? 0x00u : 0x10u, 1);
    if (shape == 5u) m.drop(prof);
    if (shape == 6u) m.denied_write = out_hdl;
    random_abi(rng, c, stack);
    c.abi.gp[0] = dest;
    c.abi.gp[3] = out_hdl;
    c.policy = (shape == 0u) ? 0u : (shape == 4u ? 3u : 1u);
    if (shape == 3u) c.abi.eflags |= 0x400u;
    else c.abi.eflags &= ~0x400u;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_192a41(v); },
        [](auto &v, std::uint32_t target, std::uint32_t site) { original::dispatch(v, target, site, false); });
}
void reference(WorldState &s) { original::run_192a41(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_CAMPAIGN_COMPLETION_LOAD_PROFILE");
    std::mt19937 rng(0x192a41u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 2u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
