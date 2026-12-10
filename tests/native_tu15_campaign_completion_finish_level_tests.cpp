// Validate native TU1.5 campaign/MP level completion dispatcher (13B3C0).
#include "native_tu15_frame_misc_harness.hpp"
#include "campaign/native_tu15_campaign_completion_finish_level.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_campaign_completion_finish_level_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
using frame_misc_harness::sign_extend;
static void run_193257(WorldState &s) {
    log_call(entry_hash(s, 0x193257u));
    if (policy == 3u) throw std::runtime_error("Child 193257 rejected");
    s.pop();
    s.gp[4] += 8u;
    s.gp[0] = 0x193257u;
}
static void run_12e490(WorldState &s) {
    log_call(entry_hash(s, 0x12e490u));
    s.pop();
    s.gp[0] = 0x12e490u;
}
static void run_191750(WorldState &s) {
    log_call(entry_hash(s, 0x191750u));
    s.pop();
    s.gp[0] = 0x191750u;
}
static void run_13b4a0(WorldState &s) {
    log_call(entry_hash(s, 0x13b4a0u));
    s.pop();
    s.gp[0] = 0x13b4a0u;
}
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 9u;
    const auto stack = 0x20010800u + pick(32u) * 4u;
    constexpr std::uint32_t globals = 0x20020000u;
    for (std::uint32_t at = stack - 0x40u; at < stack + 0x40u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x13b500u);
    m.put(0x4f3218u, shape == 0u ? 0u : globals);
    m.put(globals + 0x1120u, shape == 1u ? 0u : 1u, 1);
    const std::uint32_t mode = (shape == 2u) ? 3u : (shape == 3u ? 2u : 1u);
    m.put(globals + 0x8u, mode);
    m.put(globals + 0x20u, shape == 4u ? 0xffffffffu : pick(4u));
    m.put(globals + 0x132u, std::uint32_t(rng()) & 0xffffu, 2);
    if (shape == 7u) m.drop(globals + 0x1120u);
    if (shape == 8u) m.drop(globals + 0x132u);
    random_abi(rng, c, stack);
    c.policy = (shape == 6u) ? 3u : pick(3u);
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s,
        [](auto &v) { original::native_frame_misc_reference_13b3c0(v); },
        [](auto &v) { original::run_193257(v); },
        [](auto &v) { original::run_12e490(v); },
        [](auto &v) { original::run_191750(v); },
        [](auto &v) { original::run_13b4a0(v); });
}
void reference(WorldState &s) { original::run_13b3c0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_CAMPAIGN_COMPLETION_FINISH_LEVEL");
    std::mt19937 rng(0x13b3c0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 5u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
