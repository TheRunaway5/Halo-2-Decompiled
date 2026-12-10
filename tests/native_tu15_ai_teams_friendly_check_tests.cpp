// Validate native TU1.5 AI team friendliness check (1E7880) against its source
// body in source_ai_frame. Covers invalid team_a/team_b, campaign bounds checks
// (<0 and >=16 for both teams), campaign C1E90 bitset query, multiplayer 160A60
// negated query (both 0 and nonzero returns), other-mode equality, and faults.
#include "campaign/ai/native_tu15_ai_teams_friendly_check.hpp"
#include "native_tu15_frame_misc_harness.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_ai_teams_friendly_check_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }

static void run_c1e90(WorldState &s) {
    std::uint64_t ch = entry_hash(s, 0xc1e90u);
    ch = mix(ch, r(s.memory, s.gp[4] + 4u, 4));
    log_call(ch);
    const std::uint32_t h = static_cast<std::uint32_t>(ch ^ (ch >> 32u));
    s.gp[0] = (h & 0xffffff00u) | (h & 1u);
    s.gp[1] = h ^ 0x11112222u;
    s.gp[2] = h ^ 0x33334444u;
    s.flags.logic(s.gp[0], 4);
    s.pop();
    s.gp[4] += 4u;
}

static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    if (target != 0x160a60u || site != 0x1e78d7u || tail) {
        throw std::logic_error("Unexpected 1E7880 dispatched child");
    }
    std::uint64_t ch = entry_hash(s, target);
    ch = mix(ch, r(s.memory, s.gp[4] + 4u, 4));
    ch = mix(ch, r(s.memory, s.gp[4] + 8u, 4));
    log_call(ch);
    const std::uint32_t h = static_cast<std::uint32_t>(ch ^ (ch >> 32u));
    const std::uint32_t ret = ((policy & 1u) != 0u) ? (1u + (h & 0xfeu)) : 0u;
    s.gp[0] = (h & 0xffffff00u) | (ret & 0xffu);
    s.gp[1] = h ^ 0x55556666u;
    s.gp[2] = h ^ 0x77778888u;
    s.flags.logic(s.gp[0], 4);
    s.pop();
    s.gp[4] += 8u;
}

#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
constexpr std::uint32_t game_globals = 0x10100000u;
constexpr std::uint32_t team_relations = 0x10110000u;

Case author(std::mt19937 &rng, unsigned index) {
    Case c;
    auto &m = c.memory;
    const auto shape = index % 12u;
    const auto stack = 0x20030000u + std::uint32_t(rng() % 16u) * 4u;

    for (auto at = stack - 0x40u; at < stack + 0x20u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = game_globals; at < game_globals + 0x20u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = team_relations; at < team_relations + 0x100u; at += 4u) m.put(at, std::uint32_t(rng()));

    m.put(0x4f3218u, game_globals);
    m.put(0x5020c4u, team_relations);
    m.put(game_globals + 0x08u, 1u);

    std::uint32_t team_a = rng() % 16u;
    std::uint32_t team_b = rng() % 16u;

    if (shape == 0u) {
        team_a = 0xffffu;
    } else if (shape == 1u) {
        team_b = 0xffffu;
    } else if (shape == 2u) {
        team_a = 0xfffeu; // negative != -1
    } else if (shape == 3u) {
        team_a = ((index / 12u) % 2u == 0u) ? 16u : 17u; // >= 16
    } else if (shape == 4u) {
        team_b = 0xfffdu; // negative != -1
    } else if (shape == 5u) {
        team_b = ((index / 12u) % 2u == 0u) ? 16u : 17u; // >= 16
    } else if (shape == 6u) {
        m.put(game_globals + 0x08u, 2u); // multiplayer
    } else if (shape == 7u) {
        m.put(game_globals + 0x08u, 3u); // other mode: equal vs unequal
        if ((index / 12u) % 2u == 0u) team_b = team_a;
        else team_b = (team_a + 1u) % 16u;
    } else if (shape == 8u) {
        const auto drop = rng() % 3u;
        if (drop == 0u) m.drop(0x4f3218u);
        else if (drop == 1u) m.drop(game_globals);
        else m.drop(0x5020c4u);
    }

    m.put(stack + 0u, 0x22223333u);
    random_abi(rng, c, stack);
    c.abi.gp[1] = (std::uint32_t(rng()) << 16u) | (team_a & 0xffffu);
    c.abi.gp[6] = (std::uint32_t(rng()) << 16u) | (team_b & 0xffffu);
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s,
        [](auto &v) { original::native_frame_misc_reference_1e7880(v); },
        [](auto &v) { original::run_c1e90(v); },
        [](auto &v, std::uint32_t target, std::uint32_t site) {
            original::dispatch(v, target, site, false);
        });
}
void reference(WorldState &s) { original::run_1e7880(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_AI_TEAMS_FRIENDLY_CHECK");
    std::mt19937 rng(0x1e7880u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        const auto c = author(rng, n);
        if (!compare(n, c, native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 9u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
