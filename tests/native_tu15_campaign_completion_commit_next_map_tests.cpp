// Validate native TU1.5 campaign completion next-map commit handler (191580).
#include "native_tu15_frame_misc_harness.hpp"
#include "campaign/native_tu15_campaign_completion_commit_next_map.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_campaign_completion_commit_next_map_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    log_call(mix(mix(entry_hash(s, target), site), tail ? 1u : 0u));
    if (policy == 3u) throw std::runtime_error("Child rejected");
    s.pop();
    s.gp[0] = target ^ 0xabcdef01u;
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
    const auto stack = 0x20010800u + pick(32u) * 4u;
    constexpr std::uint32_t opts = 0x20020000u;
    for (std::uint32_t at = stack - 0x40u; at < stack + 0x20u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x191700u);
    for (std::uint32_t at = opts - 0x1200u; at < opts + 0x1200u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (std::uint32_t at = 0x4f9c6cu - 0x1200u; at < 0x4f9c78u + 0x1200u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(0x535f00u, shape == 0u ? 0u : 1u, 1);
    m.put(0x535f04u, shape == 1u ? 2u : ((shape & 1u) ? 8u : 3u));
    m.put(opts + 5u, shape == 2u ? 1u : 0u, 1);
    m.put(opts + 0u, (shape == 3u || shape == 4u || shape == 5u) ? 3u : 1u);
    m.put(opts + 0x264u, shape == 3u ? 1u : (shape == 4u ? 4u : 7u));
    if (shape == 8u) m.drop(0x535f00u);
    if (shape == 9u) m.denied_write = 0x4f9c70u;
    random_abi(rng, c, stack);
    c.abi.gp[0] = (shape == 6u) ? 0u : opts;
    c.policy = (shape == 7u) ? 3u : pick(3u);
    if (shape == 5u) c.abi.eflags |= 0x400u;
    else c.abi.eflags &= ~0x400u;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_191580(v); },
        [](auto &v, std::uint32_t target, std::uint32_t site, bool tail) { original::dispatch(v, target, site, tail); });
}
void reference(WorldState &s) { original::run_191580(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_CAMPAIGN_COMPLETION_COMMIT_NEXT_MAP");
    std::mt19937 rng(0x191580u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
