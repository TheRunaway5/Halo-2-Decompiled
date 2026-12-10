// Validate native TU1.5 AI trigger condition evaluator (29AB30) against its
// source body in source_ai_frame. Covers latch-once already set / unset / set
// on match (across bitmask words), ANY vs ALL rules, vacuous ALL on 0 count,
// clump eval (29AFD0), prop eval (29AC70), fallback eval when both -1, unmet
// exit, and memory faults.
#include "campaign/ai/native_tu15_ai_trigger_condition_eval.hpp"
#include "native_tu15_frame_misc_harness.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_ai_trigger_condition_eval_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }

static void run_29ac70(WorldState &s) {
    std::uint64_t ch = entry_hash(s, 0x29ac70u);
    log_call(ch);
    const std::uint32_t h = static_cast<std::uint32_t>(ch ^ (ch >> 32u));
    const std::uint32_t ok = ((policy & 1u) != 0u) ? 1u : 0u;
    s.gp[0] = (h & 0xffffff00u) | ok;
    s.gp[1] = h ^ 0x11112222u;
    s.gp[2] = h ^ 0x33334444u;
    s.flags.logic(s.gp[0], 4);
    s.pop();
}

static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    if (target != 0x29afd0u || site != 0x29abc6u || tail) {
        throw std::logic_error("Unexpected 29AB30 dispatched child");
    }
    std::uint64_t ch = entry_hash(s, target);
    for (std::uint32_t off = 4u; off <= 12u; off += 4u)
        ch = mix(ch, r(s.memory, s.gp[4] + off, 4));
    log_call(ch);
    const std::uint32_t h = static_cast<std::uint32_t>(ch ^ (ch >> 32u));
    const std::uint32_t ok = ((policy & 2u) != 0u) ? 1u : 0u;
    s.gp[0] = (h & 0xffffff00u) | ok;
    s.gp[1] = h ^ 0x55556666u;
    s.gp[2] = h ^ 0x77778888u;
    s.flags.logic(s.gp[0], 4);
    s.pop();
    s.gp[4] += 12u;
}

#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
constexpr std::uint32_t scenario = 0x10100000u;
constexpr std::uint32_t triggers_data = 0x10110000u;
constexpr std::uint32_t conds_data = 0x10120000u;
constexpr std::uint32_t latched_bits = 0x10130000u;

Case author(std::mt19937 &rng, unsigned index) {
    Case c;
    auto &m = c.memory;
    const auto shape = index % 14u;
    const auto stack = 0x20030000u + std::uint32_t(rng() % 16u) * 4u;

    for (auto at = stack - 0x40u; at < stack + 0x30u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = scenario; at < scenario + 0x260u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = triggers_data; at < triggers_data + 0x30u * 36u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = conds_data; at < conds_data + 0x38u * 4u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = latched_bits; at < latched_bits + 0x20u; at += 4u) m.put(at, 0u);

    m.put(0x4ecc20u, scenario);
    m.put(scenario + 0x24cu, triggers_data);
    m.put(0x510facu, latched_bits);

    // Use trigger index 33 (word 1, bit 1) to cover non-zero word shift + bit mask!
    const std::uint32_t trig_idx = (rng() % 2u) ? 33u : 2u;
    const std::uint32_t tr = triggers_data + trig_idx * 0x30u;
    m.put(tr + 0x20u, 0x01u, 1); // latch-once enabled
    m.put(tr + 0x24u, 1u, 2);    // rule = ALL
    m.put(tr + 0x28u, 2u);       // 2 conditions
    m.put(tr + 0x2cu, conds_data);

    std::uint32_t clump_h = 0xaa000001u;
    std::uint32_t prop_h = 0xbb000002u;
    std::uint32_t custom_policy = 0u;
    bool override_policy = false;

    if (shape == 0u) {
        // Already latched -> returns true immediately!
        m.put(latched_bits + (trig_idx >> 5u) * 4u, 1u << (trig_idx & 31u));
    } else if (shape == 1u) {
        // rule=ALL, count=0 -> vacuous post-loop true + latches bit!
        m.put(tr + 0x28u, 0u);
    } else if (shape == 2u) {
        // rule=ANY, count<=0 (0 or -1) -> post-loop unmet false!
        m.put(tr + 0x24u, 0u, 2);
        m.put(tr + 0x28u, ((index / 14u) % 2u == 0u) ? 0u : 0xffffffffu);
    } else if (shape == 3u) {
        // Clump matches (29afd0=1), rule=ALL(2) -> matched_need_more then threshold_met_early + latches!
        custom_policy = 2u;
        override_policy = true;
    } else if (shape == 4u) {
        // Clump unmatched (29afd0=0), prop matches (29ac70=1), not latchable!
        m.put(tr + 0x20u, 0x00u, 1);
        custom_policy = 1u;
        override_policy = true;
    } else if (shape == 5u) {
        // Clump unmatched (29afd0=0), prop unmatched (29ac70=0) -> post-loop unmet false
        custom_policy = 0u;
        override_policy = true;
    } else if (shape == 6u) {
        // Clump valid (unmatched), prop == -1 -> prop_invalid_clump_valid_skip
        prop_h = 0xffffffffu;
        custom_policy = 0u;
        override_policy = true;
    } else if (shape == 7u) {
        // Both clump == -1 and prop == -1 -> fallback 29ac70 matches!
        clump_h = 0xffffffffu;
        prop_h = 0xffffffffu;
        m.put(tr + 0x24u, 0u, 2); // ANY
        custom_policy = 1u;
        override_policy = true;
    } else if (shape == 8u) {
        // Both clump == -1 and prop == -1 -> fallback 29ac70 unmatched!
        clump_h = 0xffffffffu;
        prop_h = 0xffffffffu;
        custom_policy = 0u;
        override_policy = true;
    } else if (shape == 9u) {
        // Memory faults
        const auto drop = rng() % 4u;
        if (drop == 0u) m.drop(0x4ecc20u);
        else if (drop == 1u) m.drop(triggers_data);
        else if (drop == 2u) m.drop(0x510facu);
        else m.drop(latched_bits);
    }

    m.put(stack + 0u, 0x22223333u);
    m.put(stack + 4u, trig_idx);
    m.put(stack + 8u, prop_h);
    random_abi(rng, c, stack);
    if (override_policy) c.policy = custom_policy;
    c.abi.gp[3] = clump_h;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s,
        [](auto &v) { original::native_frame_misc_reference_29ab30(v); },
        [](auto &v) { original::run_29ac70(v); },
        [](auto &v, std::uint32_t target, std::uint32_t site) {
            original::dispatch(v, target, site, false);
        });
}
void reference(WorldState &s) { original::run_29ab30(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_AI_TRIGGER_CONDITION_EVAL");
    std::mt19937 rng(0x29ab30u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
