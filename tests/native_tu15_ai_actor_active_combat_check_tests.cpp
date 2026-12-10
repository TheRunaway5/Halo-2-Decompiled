// Validate native TU1.5 AI actor active-combat check (1EA090) against its
// source body in source_ai_frame. Covers inactive actor, combat_status <= 2
// (including negative and exact 2), timer > 20*rate vs == 20*rate vs < 20*rate,
// 1AFBD0 returning 0xFFFF vs valid index, and memory faults.
#include "campaign/ai/native_tu15_ai_actor_active_combat_check.hpp"
#include "native_tu15_frame_misc_harness.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_ai_actor_active_combat_check_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }

static void run_1afbd0(WorldState &s) {
    std::uint64_t ch = entry_hash(s, 0x1afbd0u);
    log_call(ch);
    const std::uint32_t h = static_cast<std::uint32_t>(ch ^ (ch >> 32u));
    const std::uint32_t ret = ((policy & 1u) != 0u) ? 0xffffu : (h & 0x7fu);
    s.gp[0] = (h & 0xffff0000u) | ret;
    s.gp[1] = h ^ 0x12345678u;
    s.gp[2] = h ^ 0x87654321u;
    s.flags.logic(s.gp[0], 4);
    s.pop();
}

#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
constexpr std::uint32_t actors_hdr = 0x10100000u;
constexpr std::uint32_t actors_data = 0x10101000u;
constexpr std::uint32_t game_time = 0x10110000u;

Case author(std::mt19937 &rng, unsigned index) {
    Case c;
    auto &m = c.memory;
    const auto shape = index % 10u;
    const auto stack = 0x20030000u + std::uint32_t(rng() % 16u) * 4u;

    for (auto at = stack - 0x40u; at < stack + 0x20u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = actors_hdr; at < actors_hdr + 0x60u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = actors_data; at < actors_data + 0x888u * 4u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = game_time; at < game_time + 0x20u; at += 4u) m.put(at, std::uint32_t(rng()));

    m.put(0x5020c8u, actors_hdr);
    m.put(actors_hdr + 0x44u, actors_data);
    m.put(0x51df54u, game_time);
    m.put(game_time + 0x02u, 30u, 2); // 20 * 30 = 600

    const std::uint32_t slot = rng() % 4u;
    const std::uint32_t a = actors_data + slot * 0x888u;
    m.put(a + 0x09u, 1u, 1);
    m.put(a + 0x328u, ((index / 10u) % 2u == 0u) ? 3u : 5u, 2);
    m.put(a + 0x306u, 300u, 2);

    std::uint32_t custom_policy = 0u;
    bool override_policy = false;

    if (shape == 0u) {
        m.put(a + 0x09u, 0u, 1);
    } else if (shape == 1u) {
        m.put(a + 0x328u, ((index / 10u) % 2u == 0u) ? 2u : 0xffffu, 2);
    } else if (shape == 2u) {
        m.put(a + 0x306u, 601u, 2); // > 600
    } else if (shape == 3u) {
        m.put(a + 0x306u, 600u, 2); // == 600 -> within window!
        custom_policy = 1u;
        override_policy = true;
    } else if (shape == 4u) {
        m.put(a + 0x306u, 0xfffbu, 2); // negative int16 -> within window!
        custom_policy = 0u;
        override_policy = true;
    } else if (shape == 5u) {
        const auto drop = rng() % 4u;
        if (drop == 0u) m.drop(0x5020c8u);
        else if (drop == 1u) m.drop(actors_hdr);
        else if (drop == 2u) m.drop(actors_data);
        else m.drop(0x51df54u);
    }

    m.put(stack + 0u, 0x22223333u);
    random_abi(rng, c, stack);
    if (override_policy) c.policy = custom_policy;
    c.abi.gp[1] = (std::uint32_t(rng()) << 16u) | slot;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s,
        [](auto &v) { original::native_frame_misc_reference_1ea090(v); },
        [](auto &v) { original::run_1afbd0(v); });
}
void reference(WorldState &s) { original::run_1ea090(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_AI_ACTOR_ACTIVE_COMBAT_CHECK");
    std::mt19937 rng(0x1ea090u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        const auto c = author(rng, n);
        if (!compare(n, c, native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 3u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
