// Validate native TU1.5 dialogue team hostility check (217310) against its
// source body in source_dialogue_admission_tu15_generated.cpp.
#include "campaign/ai/native_tu15_dialogue_team_hostile.hpp"
#include "native_tu15_frame_misc_harness.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_dialogue_team_hostile_detail;

namespace {
constexpr std::uint32_t opts_base = 0x10000000u;
constexpr std::uint32_t ai_globals_base = 0x10010000u;
constexpr std::uint32_t scratch = 0x10020000u;

void dispatch_child(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    if (tail) throw std::runtime_error("Unexpected tail dispatch in 217310");
    auto hash = mix(entry_hash(s, target), site);
    if (target == 0xc1e90u && site == 0x217347u) {
        hash = mix(hash, r(s.memory, s.gp[4] + 4u, 4));
        log_call(hash);
        w(s.memory, s.observe, site, scratch, 4, std::uint32_t(hash));
        std::mt19937_64 random(hash);
        std::uint32_t res = std::uint32_t(random());
        s.gp[0] = (policy == 1u) ? (res & 0xffffff00u) : ((res & 0xffffff00u) | 1u);
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 8u; // ret 4
    } else if (target == 0x160a60u && site == 0x217356u) {
        hash = mix(hash, r(s.memory, s.gp[4] + 4u, 4));
        hash = mix(hash, r(s.memory, s.gp[4] + 8u, 4));
        log_call(hash);
        w(s.memory, s.observe, site, scratch, 4, std::uint32_t(hash));
        std::mt19937_64 random(hash);
        std::uint32_t res = std::uint32_t(random());
        s.gp[0] = (policy == 1u) ? (res & 0xffffff00u) : ((res & 0xffffff00u) | 1u);
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 12u; // ret 8
    } else {
        throw std::runtime_error("Unexpected 217310 dispatch");
    }
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    dispatch_child(s, target, site, tail);
}
static void run_c1e90(WorldState &s) { dispatch_child(s, 0xc1e90u, 0x217347u, false); }
static void run_160a60(WorldState &s) { dispatch_child(s, 0x160a60u, 0x217356u, false); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 10u;
    const auto stack = 0x20010080u + pick(32u) * 4u;

    for (std::uint32_t at = stack - 0x40u; at < stack + 0x40u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(scratch, 0u);
    m.put(0x4f3218u, opts_base);
    m.put(opts_base + 0x8u, 1u);
    m.put(0x5020c4u, ai_globals_base);

    std::uint16_t team = static_cast<std::uint16_t>(2u + pick(14u));
    std::uint32_t custom_policy = 0u;
    switch (shape) {
    case 0u: team = 1u; break;                     // team_is_player
    case 1u: team = 0xffffu; break;                // team_none
    case 2u: team = 0xfffeu; break;                // campaign_team_negative
    case 3u: team = 0x0010u; break;                // campaign_team_oob
    case 4u: custom_policy = 0u; break;            // campaign_allied
    case 5u: custom_policy = 1u; break;            // campaign_hostile
    case 6u: m.put(opts_base + 0x8u, 2u); custom_policy = 1u; break; // mp_allied (child returns 0 -> negated to 1 -> allied)
    case 7u: m.put(opts_base + 0x8u, 2u); custom_policy = 0u; break; // mp_hostile (child returns 1 -> negated to 0 -> hostile)
    case 8u: m.put(opts_base + 0x8u, 3u); break;   // other_game_mode
    case 9u: {
        const std::uint32_t targets[]{0x4f3218u, opts_base, 0x5020c4u};
        m.drop(targets[pick(3u)]);
        break;
    }
    }

    m.put(stack + 0x0u, 0x217300u + pick(0x100u));
    random_abi(rng, c, stack);
    c.abi.gp[0] = (std::uint32_t(rng()) & 0xffff0000u) | team;
    c.policy = custom_policy;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_217310(v); }, dispatch_child);
}
void reference(WorldState &s) { original::run_217310(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_DIALOGUE_TEAM_HOSTILE");
    std::mt19937 rng(0x217310u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
