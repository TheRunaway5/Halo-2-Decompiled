// Validate native TU1.5 AI squad order-transition evaluator (29A9E0) against
// its source body in source_ai_frame. Covers empty transition list, matched
// vs unmatched transitions (29AAA0), null vs valid out_zone/out_delay pointers,
// zone_flag 0 vs nonzero, FISTP delay conversion, and memory faults.
#include "campaign/ai/native_tu15_ai_order_transition_eval.hpp"
#include "native_tu15_frame_misc_harness.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_ai_order_transition_eval_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }

static void run_29aaa0(WorldState &s) {
    std::uint64_t ch = entry_hash(s, 0x29aaa0u);
    ch = mix(ch, r(s.memory, s.gp[4] + 4u, 4));
    log_call(ch);
    const std::uint32_t h = static_cast<std::uint32_t>(ch ^ (ch >> 32u));
    const std::uint32_t match = ((policy & 1u) != 0u) ? 0u : ((s.gp[3] & 1u) == 0u ? 1u : 0u);
    s.gp[0] = (h & 0xffffff00u) | match;
    s.gp[1] = h ^ 0x11223344u;
    s.gp[2] = h ^ 0x55667788u;
    s.flags.logic(s.gp[0], 4);
    s.pop();
    s.gp[4] += 4u;
}

#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
constexpr std::uint32_t scenario = 0x10100000u;
constexpr std::uint32_t squads_data = 0x10101000u;
constexpr std::uint32_t trans_data = 0x10110000u;
constexpr std::uint32_t game_time = 0x10120000u;
constexpr std::uint32_t out_buf = 0x10130000u;

Case author(std::mt19937 &rng, unsigned index) {
    Case c;
    auto &m = c.memory;
    const auto shape = index % 10u;
    const auto stack = 0x20030000u + std::uint32_t(rng() % 16u) * 4u;

    for (auto at = stack - 0x40u; at < stack + 0x30u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = scenario; at < scenario + 0x260u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = squads_data; at < squads_data + 0x7cu * 4u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = trans_data; at < trans_data + 0x14u * 4u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = game_time; at < game_time + 0x20u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = out_buf; at < out_buf + 0x20u; at += 4u) m.put(at, std::uint32_t(rng()));

    m.put(0x4ecc20u, scenario);
    m.put(scenario + 0x244u, squads_data);
    m.put(0x51df54u, game_time);
    m.put(game_time + 0x02u, 30u, 2);

    const std::uint32_t sq_idx = rng() % 4u;
    const std::uint32_t sq = squads_data + sq_idx * 0x7cu;
    m.put(sq + 0x74u, 3u);
    m.put(sq + 0x78u, trans_data);

    // 3 transitions: 0 (zone_flag=0, delay=1.5), 1 (unmatched by stub), 2 (zone_flag=5, delay=2.25)
    m.put(trans_data + 0u * 0x14u + 0x00u, 1u, 2);
    m.put(trans_data + 0u * 0x14u + 0x04u, u(1.5f));
    m.put(trans_data + 0u * 0x14u + 0x08u, 0u, 2);
    m.put(trans_data + 1u * 0x14u + 0x00u, 2u, 2);
    m.put(trans_data + 1u * 0x14u + 0x04u, u(0.0f));
    m.put(trans_data + 1u * 0x14u + 0x08u, 2u, 2);
    m.put(trans_data + 2u * 0x14u + 0x00u, 3u, 2);
    m.put(trans_data + 2u * 0x14u + 0x04u, u(2.25f));
    m.put(trans_data + 2u * 0x14u + 0x08u, 5u, 2);

    std::uint32_t out_delay = out_buf + 0u;
    std::uint32_t out_zone = out_buf + 8u;
    std::uint32_t custom_policy = 0u;
    bool override_policy = false;

    if (shape == 0u) {
        m.put(sq + 0x74u, 0u); // empty
    } else if (shape == 1u) {
        m.put(sq + 0x74u, 0xffffffffu); // negative count
    } else if (shape == 2u) {
        out_zone = 0u; // null out_zone
        custom_policy = 0u;
        override_policy = true;
    } else if (shape == 3u) {
        out_delay = 0u; // null out_delay
        custom_policy = 0u;
        override_policy = true;
    } else if (shape == 4u) {
        custom_policy = 1u; // all unmatched
        override_policy = true;
    } else if (shape == 5u) {
        // Both outputs valid + 3 transitions
        custom_policy = 0u;
        override_policy = true;
    } else if (shape == 6u) {
        const auto drop = rng() % 4u;
        if (drop == 0u) m.drop(0x4ecc20u);
        else if (drop == 1u) m.drop(squads_data);
        else if (drop == 2u) m.drop(trans_data);
        else m.drop(0x51df54u);
    }

    m.put(stack + 0u, 0x22223333u);
    m.put(stack + 4u, 0xaa000001u);
    m.put(stack + 8u, 0xbb000002u);
    m.put(stack + 12u, out_delay);
    m.put(stack + 16u, out_zone);
    random_abi(rng, c, stack);
    if (override_policy) c.policy = custom_policy;
    c.abi.gp[0] = (std::uint32_t(rng()) << 16u) | sq_idx;
    if (c.abi.x87_depth > 6u) c.abi.x87_depth = 6u;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s,
        [](auto &v) { original::native_frame_misc_reference_29a9e0(v); },
        [](auto &v) { original::run_29aaa0(v); });
}
void reference(WorldState &s) { original::run_29a9e0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_AI_ORDER_TRANSITION_EVAL");
    std::mt19937 rng(0x29a9e0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        const auto c = author(rng, n);
        if (!compare(n, c, native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 5u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
