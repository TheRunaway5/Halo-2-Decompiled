// Validate native TU1.5 campaign completion session level check (64FD0).
#include "native_tu15_frame_misc_harness.hpp"
#include "campaign/native_tu15_campaign_completion_check_session_level.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_campaign_completion_check_session_level_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool) {
    log_call(mix(entry_hash(s, target), site));
    if (policy == 3u) throw std::runtime_error("Child rejected");
    s.pop();
    s.gp[4] += 8u;
    s.gp[0] = (s.gp[0] & ~0xffu) | (policy & 1u);
}
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 8u;
    const auto stack = 0x20010800u + pick(32u) * 4u;
    constexpr std::uint32_t sess = 0x20020000u;
    for (std::uint32_t at = stack - 0x40u; at < stack + 0x40u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x65100u);
    m.put(0x535f00u, shape == 0u ? 0u : 1u, 1);
    m.put(0x535f34u, sess);
    const std::uint32_t modes[]{0u, 1u, 2u, 3u, 5u, 8u, 9u, 0xffffffffu};
    const std::uint32_t mode = (shape == 1u) ? modes[pick(3u)] : (shape == 2u ? modes[6u + pick(2u)] : modes[3u + pick(3u)]);
    m.put(sess + 0x741cu, mode);
    const std::uint32_t cur = std::uint32_t(rng());
    m.put(sess + 0x50u, cur);
    m.put(sess + 0x72d8u, (shape == 3u) ? (cur ^ 1u) : cur);
    if (shape == 6u) m.drop(sess + 0x741cu);
    if (shape == 7u) m.drop(0x535f00u);
    random_abi(rng, c, stack);
    c.policy = (shape == 5u) ? 3u : pick(3u);
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_64fd0(v); },
        [](auto &v, std::uint32_t target, std::uint32_t site) { original::dispatch(v, target, site, false); });
}
void reference(WorldState &s) { original::run_64fd0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_CAMPAIGN_COMPLETION_CHECK_SESSION_LEVEL");
    std::mt19937 rng(0x64fd0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
