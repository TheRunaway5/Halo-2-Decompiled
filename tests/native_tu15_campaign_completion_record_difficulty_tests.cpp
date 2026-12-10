// Validate native TU1.5 campaign completion difficulty recorder (193257).
#include "native_tu15_frame_misc_harness.hpp"
#include "campaign/native_tu15_campaign_completion_record_difficulty.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_campaign_completion_record_difficulty_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static void run_192a41(WorldState &s) {
    log_call(entry_hash(s, 0x192a41u));
    if (policy == 3u) throw std::runtime_error("Child 192a41 rejected");
    s.pop();
    w(s.memory, s.observe, 0x192a62u, s.gp[3], 4, (policy == 0u) ? 0xffffffffu : 0x42u);
    w(s.memory, s.observe, 0x192a59u, s.gp[0] + 0xecu + 8u, 4, (policy == 1u) ? 3u : 1u);
}
static void run_192ac1(WorldState &s) {
    log_call(entry_hash(s, 0x192ac1u));
    s.pop();
    s.gp[4] += 12u;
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
    for (std::uint32_t at = stack - 0x280u; at < stack + 0x40u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x193300u);
    m.put(stack + 4u, pick(4u));
    m.put(stack + 8u, 2u);
    if (shape == 6u) m.drop(stack - 4u);
    random_abi(rng, c, stack);
    c.abi.gp[6] = (shape == 0u) ? 0xffffffffu : 2u;
    c.policy = (shape == 1u) ? 0u : (shape == 2u ? 1u : (shape == 5u ? 3u : 2u));
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s,
        [](auto &v) { original::native_frame_misc_reference_193257(v); },
        [](auto &v) { original::run_192a41(v); },
        [](auto &v) { original::run_192ac1(v); });
}
void reference(WorldState &s) { original::run_193257(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_CAMPAIGN_COMPLETION_RECORD_DIFFICULTY");
    std::mt19937 rng(0x193257u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
