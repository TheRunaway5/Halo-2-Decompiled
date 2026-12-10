// Validate native TU1.5 user profile binder (192931).
#include "native_tu15_frame_misc_harness.hpp"
#include "input/native_tu15_profile_binding_bind_user_profile.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_profile_binding_bind_user_profile_detail;

namespace {
void stub_child(WorldState &s, std::uint32_t id, std::uint32_t ret_pop, std::uint32_t fault_pol) {
    const auto hash = entry_hash(s, id);
    log_call(hash);
    if (fault_pol && policy == fault_pol) throw std::runtime_error("child fault");
    std::mt19937_64 random(hash);
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += ret_pop;
}
void stub_14df40(WorldState &s) { stub_child(s, 0x14df40u, 8u, 2u); }
void stub_65690(WorldState &s) { stub_child(s, 0x65690u, 8u, 3u); }
void stub_21dcb0(WorldState &s) { stub_child(s, 0x21dcb0u, 4u, 4u); }
void stub_193cd1(WorldState &s) { stub_child(s, 0x193cd1u, 8u, 5u); }
void stub_53840(WorldState &s) { stub_child(s, 0x53840u, 8u, 0u); }
void stub_54fb0(WorldState &s) { stub_child(s, 0x54fb0u, 8u, 6u); }
void stub_dispatch(WorldState &s, std::uint32_t target, std::uint32_t, bool) {
    stub_child(s, target, 4u, 0u);
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
static void run_14df40(WorldState &s) { stub_14df40(s); }
static void run_65690(WorldState &s) { stub_65690(s); }
static void run_21dcb0(WorldState &s) { stub_21dcb0(s); }
static void run_193cd1(WorldState &s) { stub_193cd1(s); }
static void run_53840(WorldState &s) { stub_53840(s); }
static void run_54fb0(WorldState &s) { stub_54fb0(s); }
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
    const unsigned shape = n % 11u;
    const auto stack = 0x20010800u + pick(32u) * 4u;
    constexpr std::uint32_t src = 0x20020400u;
    const std::uint32_t user = 1u + pick(2u); // leave room below for DF=1 reverse movsd
    const std::uint32_t prof = 0x55d770u + user * 0xc74u;

    for (std::uint32_t at = stack - 0x60u; at < stack + 0x30u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x192a40u);
    m.put(stack + 4u, user);
    m.put(stack + 8u, src);

    const std::uint32_t new_id = (shape == 2u) ? 0xffffffffu : 0x202u;
    m.put(stack + 12u, new_id);

    for (std::uint32_t at = prof - 0x200u; at < prof + 0x240u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (std::uint32_t at = src - 0x200u; at < src + 0x200u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(0x56b000u, 1u);
    for (std::uint32_t at = 0x56b004u; at < 0x56b200u; at += 4u) m.put(at, 0u);

    if (shape == 0u) {
        // unchanged_existing
        m.put(prof + 0u, 0x10u);
        m.put(prof + 0x1f8u, new_id);
    } else if (shape == 1u || shape == 6u) {
        // rebound_existing_removed_old
        m.put(prof + 0u, 0x10u);
        m.put(prof + 0x1f8u, 0x101u);
    } else {
        // fresh_bind_invalid_id (shape==2) or fresh_bind_appended
        m.put(prof + 0u, 0u);
        m.put(prof + 0x1f8u, 0x101u);
    }

    if (shape == 10u) m.drop(prof + 0u);

    random_abi(rng, c, stack);
    if (shape == 4u) c.policy = 2u;
    else if (shape == 5u) c.policy = 3u;
    else if (shape == 6u) c.policy = 4u;
    else if (shape == 7u) c.policy = 5u;
    else if (shape == 8u) c.policy = 6u;
    else c.policy = 0u;
    if (shape == 9u) c.abi.eflags |= 0x400u; // DF=1
    else c.abi.eflags &= ~0x400u;
    return c;
}

bool run_adapter(WorldState &s, bool full_observation) {
    const auto invoke = [&](auto... children) {
        if (full_observation) {
            owner::run_native(s, children...);
            return true;
        }
        return owner::bridge(s, original::native_frame_misc_reference_192931, children...);
    };
    return invoke(stub_14df40, stub_65690, stub_21dcb0, stub_193cd1, stub_53840, stub_54fb0,
        [](WorldState &v, std::uint32_t target, std::uint32_t pc) { stub_dispatch(v, target, pc, false); });
}
bool native(WorldState &s) { return run_adapter(s, false); }
bool observe_native(WorldState &s) { return run_adapter(s, true); }
void reference(WorldState &s) { original::run_192931(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    const bool full_observation = mode == "full-observation";
    set_mode(mode, "HALO2_VERIFY_PROFILE_BINDING_BIND_USER_PROFILE");
    std::mt19937 rng(0x192931u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        auto c = author(rng, n);
        c.full_observation = full_observation;
        if (full_observation && n % 17u == 0u)
            c.reject_instruction = 0x1929a4u;
        if (!compare(n, c, full_observation ? observe_native : native, reference, t,
                     false, {}, full_observation)) return 1;
    }
    if (!census_mode && !full_observation) check_refusals(author(rng, 3u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
