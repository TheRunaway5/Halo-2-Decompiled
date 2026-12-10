// Validate native TU1.5 campaign completion next-level advancer (191750).
#include "native_tu15_frame_misc_harness.hpp"
#include "campaign/native_tu15_campaign_completion_advance_level.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_campaign_completion_advance_level_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool) {
    log_call(mix(entry_hash(s, target), site));
    if (policy == 3u && target == 0x1a5ab0u) throw std::runtime_error("Child rejected");
    s.pop();
    if (target == 0x32a660u) {
        s.gp[4] -= s.gp[0];
    } else if (target == 0x55640u) {
        s.gp[0] = (policy & 1u) ? 1u : 2u;
    } else if (target == 0x1acde0u) {
        s.gp[4] += 4u;
    } else if (target == 0x9b820u) {
        s.gp[4] += 12u;
    } else if (target == 0x1a5c80u) {
        s.gp[4] += 8u;
        s.gp[0] = (policy == 0u) ? 0xffffffffu : 5u;
    } else if (target == 0x1a5ab0u) {
        s.gp[4] += 8u;
        s.gp[0] = (policy == 1u) ? 0u : 0x20029000u;
    } else if (target == 0x32a4e0u) {
        s.gp[0] = 0x123u;
    } else if (target == 0x32bbaeu || target == 0x32c075u || target == 0x33b590u) {
        s.gp[0] = target ^ 0x5a5a5a5au;
    }
}
static void run_154f80(WorldState &s) { log_call(entry_hash(s, 0x154f80u)); s.pop(); }
static void run_155190(WorldState &s) { log_call(entry_hash(s, 0x155190u)); s.pop(); s.gp[4] += 4u; }
static void run_64fd0(WorldState &s) {
    log_call(entry_hash(s, 0x64fd0u));
    s.pop(); s.gp[4] += 12u;
    s.gp[0] = (s.gp[0] & ~0xffu) | ((policy == 4u) ? 1u : 0u);
}
static void run_191580(WorldState &s) { log_call(entry_hash(s, 0x191580u)); s.pop(); }
static void run_191fb0(WorldState &s) { log_call(entry_hash(s, 0x191fb0u)); s.pop(); s.gp[4] += 4u; }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 9u;
    const auto stack = 0x20014000u + pick(16u) * 4u;
    constexpr std::uint32_t globals = 0x20020000u;
    for (std::uint32_t at = stack - 0x2800u; at < stack + 0x1400u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x191900u);
    for (std::uint32_t at = globals - 0x1200u; at < globals + 0x1400u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(0x4f3218u, globals);
    m.put(0x4736a0u, (shape == 0u || shape == 5u) ? 0xffffffffu : 1u);
    m.put(globals + 8u + 0x14u, shape == 0u ? 0xffffffffu : 2u);
    m.put(globals + 8u + 0x18u, 3u);
    if (shape == 8u) m.drop(0x4f3218u);
    random_abi(rng, c, stack);
    c.policy = (shape == 1u) ? 0u : (shape == 2u ? 1u : (shape == 3u || shape == 5u ? 2u : (shape == 4u ? 4u : (shape == 7u ? 3u : pick(3u)))));
    c.abi.eflags &= ~0x400u;
    if (shape == 6u) c.abi.eflags |= 0x400u;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s,
        [](auto &v) { original::native_frame_misc_reference_191750(v); },
        [](auto &v, std::uint32_t target, std::uint32_t site) { original::dispatch(v, target, site, false); },
        [](auto &v) { original::run_154f80(v); },
        [](auto &v) { original::run_155190(v); },
        [](auto &v) { original::run_64fd0(v); },
        [](auto &v) { original::run_191580(v); },
        [](auto &v) { original::run_191fb0(v); });
}
void reference(WorldState &s) { original::run_191750(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_CAMPAIGN_COMPLETION_ADVANCE_LEVEL");
    std::mt19937 rng(0x191750u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 3u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
