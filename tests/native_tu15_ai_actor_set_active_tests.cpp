// Validate native TU1.5 AI actor active-state setter (1E9460) against its
// source bodies in source_ai_frame, source_ai_actor (direct 272520), and
// physics_live_support (dispatched 272520). Covers already-matching state,
// activation rejection (1E96A0=0), activation without group, with active group,
// with inactive group (272520), deactivation with tick store, and memory faults.
#include "campaign/ai/native_tu15_ai_actor_set_active.hpp"
#include "native_tu15_frame_misc_harness.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_ai_actor_set_active_detail;

namespace {
void stub_272520(WorldState &s) {
    std::uint64_t ch = entry_hash(s, 0x272520u);
    log_call(ch);
    const std::uint32_t h = static_cast<std::uint32_t>(ch ^ (ch >> 32u));
    s.gp[0] = h;
    s.gp[1] = h ^ 0x11223344u;
    s.gp[2] = h ^ 0x55667788u;
    s.flags.logic(h, 4);
    s.pop();
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }

static void run_1e96a0(WorldState &s) {
    std::uint64_t ch = entry_hash(s, 0x1e96a0u);
    log_call(ch);
    const std::uint32_t h = static_cast<std::uint32_t>(ch ^ (ch >> 32u));
    const std::uint32_t ok = ((policy & 1u) != 0u) ? 0u : 1u;
    s.gp[0] = (h & 0xffffff00u) | ok;
    s.gp[1] = h ^ 0xaaaabbbbu;
    s.gp[2] = h ^ 0xccccddddu;
    s.flags.logic(s.gp[0], 4);
    s.pop();
}

[[maybe_unused]] static void run_272520(WorldState &s) { stub_272520(s); }
[[maybe_unused]] static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    if (target != 0x272520u || site != 0x1e94b8u || tail) {
        throw std::logic_error("Unexpected 1E9460 dispatched child");
    }
    stub_272520(s);
}

#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
constexpr std::uint32_t actors_hdr = 0x10100000u;
constexpr std::uint32_t actors_data = 0x10101000u;
constexpr std::uint32_t groups_hdr = 0x10110000u;
constexpr std::uint32_t groups_data = 0x10111000u;
constexpr std::uint32_t ai_globals = 0x10120000u;
constexpr std::uint32_t game_time = 0x10130000u;

Case author(std::mt19937 &rng, unsigned index) {
    Case c;
    auto &m = c.memory;
    const auto shape = index % 10u;
    const auto stack = 0x20030000u + std::uint32_t(rng() % 16u) * 4u;

    for (auto at = stack - 0x40u; at < stack + 0x20u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = actors_hdr; at < actors_hdr + 0x60u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = actors_data; at < actors_data + 0x888u * 4u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = groups_hdr; at < groups_hdr + 0x60u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = groups_data; at < groups_data + 0x50u * 4u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = ai_globals; at < ai_globals + 0x380u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = game_time; at < game_time + 0x20u; at += 4u) m.put(at, std::uint32_t(rng()));

    m.put(0x5020c8u, actors_hdr);
    m.put(actors_hdr + 0x44u, actors_data);
    m.put(0x50eef8u, groups_hdr);
    m.put(groups_hdr + 0x44u, groups_data);
    m.put(0x5020a8u, ai_globals);
    m.put(0x51df54u, game_time);
    m.put(ai_globals + 0x36au, 12u, 2);
    m.put(game_time + 0x08u, 7777u);

    const std::uint32_t slot = rng() % 4u;
    const std::uint32_t a = actors_data + slot * 0x888u;
    m.put(a + 0x09u, 0u, 1);
    m.put(a + 0x7cu, 0xaa000001u);
    m.put(groups_data + 1u * 0x50u + 0x1cu, 0u, 1);

    std::uint32_t want = 1u;
    std::uint32_t custom_policy = 0u;
    bool override_policy = false;

    if (shape == 0u) {
        m.put(a + 0x09u, 1u, 1);
        want = 1u;
    } else if (shape == 1u) {
        want = 1u;
        custom_policy = 1u; // 1e96a0 rejects
        override_policy = true;
    } else if (shape == 2u) {
        m.put(a + 0x7cu, 0xffffffffu); // no group
        want = 1u;
        custom_policy = 0u;
        override_policy = true;
    } else if (shape == 3u) {
        m.put(groups_data + 1u * 0x50u + 0x1cu, 1u, 1); // group already active
        want = 1u;
        custom_policy = 0u;
        override_policy = true;
    } else if (shape == 4u) {
        // group inactive -> wakes 272520
        want = 1u;
        custom_policy = 0u;
        override_policy = true;
    } else if (shape == 5u) {
        m.put(a + 0x09u, 1u, 1);
        want = 0u; // deactivate
    } else if (shape == 6u) {
        want = (rng() % 2u);
        m.put(a + 0x09u, want ^ 1u, 1);
        const auto drop = rng() % 5u;
        if (drop == 0u) m.drop(0x5020c8u);
        else if (drop == 1u) m.drop(actors_data);
        else if (drop == 2u) m.drop(0x50eef8u);
        else if (drop == 3u) m.drop(0x5020a8u);
        else m.drop(0x51df54u);
    }

    m.put(stack + 0u, 0x22223333u);
    random_abi(rng, c, stack);
    if (override_policy) c.policy = custom_policy;
    c.abi.gp[0] = (std::uint32_t(rng()) << 16u) | slot;
    c.abi.gp[1] = (c.abi.gp[1] & 0xffffff00u) | want;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s,
        [](auto &v) { original::native_frame_misc_reference_1e9460(v); },
        [](auto &v) { original::run_1e96a0(v); },
        [](auto &v) { stub_272520(v); });
}
void reference(WorldState &s) { original::run_1e9460(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_AI_ACTOR_SET_ACTIVE");
    std::mt19937 rng(0x1e9460u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        const auto c = author(rng, n);
        if (!compare(n, c, native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 4u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
