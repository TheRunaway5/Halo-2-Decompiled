// Validate native TU1.5 profile display name refresher (193CD1).
#include "native_tu15_frame_misc_harness.hpp"
#include "input/native_tu15_profile_binding_refresh_display_name.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_profile_binding_refresh_display_name_detail;

namespace {
void stub_child(WorldState &s, std::uint32_t id, std::uint32_t fault_pol) {
    const auto hash = entry_hash(s, id);
    log_call(hash);
    if (fault_pol && policy == fault_pol) throw std::runtime_error("child fault");
    std::mt19937_64 random(hash);
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 4u;
}
void stub_23cbf2(WorldState &s) { stub_child(s, 0x23cbf2u, 2u); }
void stub_142650(WorldState &s) { stub_child(s, 0x142650u, 3u); }
void stub_dispatch(WorldState &s, std::uint32_t target, std::uint32_t, bool) {
    stub_child(s, target, (target == 0x192cb7u) ? 4u : 0u);
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
static void run_23cbf2(WorldState &s) { stub_23cbf2(s); }
static void run_142650(WorldState &s) { stub_142650(s); }
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t pc, bool b) {
    stub_dispatch(s, target, pc, b);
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
    const std::uint32_t user = pick(4u);
    const std::uint32_t prof = 0x55d770u + user * 0xc74u;

    for (std::uint32_t at = stack - 0x260u; at < stack + 0x20u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x1929c1u);
    m.put(stack + 4u, user);

    std::uint32_t flags = 0u;
    if (shape == 0u || shape == 4u || shape == 5u) flags = 0x20u; // bit 5 + guest
    else if (shape == 1u) flags = 0x20u;                          // bit 5 plain
    else if (shape == 2u) flags = 0x10u;                          // bit 4
    else flags = 0u;                                              // neither

    m.put(prof + 0u, flags);
    m.put(prof + 0x478u, (shape == 1u) ? 0u : 2u);
    m.put(prof + 0xc1cu, 0x12345678u);
    if (shape == 7u) m.drop(prof + 0u);

    random_abi(rng, c, stack);
    if (shape == 4u) c.policy = 2u;
    else if (shape == 5u) c.policy = 3u;
    else if (shape == 6u) c.policy = 4u;
    else c.policy = 0u;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_193cd1(v); },
        [](auto &v) { stub_23cbf2(v); },
        [](auto &v) { stub_142650(v); },
        [](auto &v, std::uint32_t target, std::uint32_t pc) { stub_dispatch(v, target, pc, false); });
}
void reference(WorldState &s) { original::run_193cd1(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_PROFILE_BINDING_REFRESH_DISPLAY_NAME");
    std::mt19937 rng(0x193cd1u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 0u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
