// Validate native TU1.5 AI prop order update and ending-condition evaluator
// (20AEA0) against its source body in source_ai_frame. Covers forced order
// overwrite vs keep-existing squad flag, pending/timed order evaluation
// (29A9E0, 20B150, 203B60), squad ending-condition rules (ANY/ALL, 29AB30,
// inverted flags, invalid expr, unmet loop exit), actor notification loop
// (20CFF0, 1EC820, 203B60), and memory faults.
#include "campaign/ai/native_tu15_ai_prop_order_update.hpp"
#include "native_tu15_frame_misc_harness.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_ai_prop_order_update_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }

static void run_29a9e0(WorldState &s) {
    std::uint64_t ch = entry_hash(s, 0x29a9e0u);
    const std::uint32_t out_delay = r(s.memory, s.gp[4] + 12u, 4);
    const std::uint32_t out_zone = r(s.memory, s.gp[4] + 16u, 4);
    for (std::uint32_t off = 4u; off <= 16u; off += 4u)
        ch = mix(ch, r(s.memory, s.gp[4] + off, 4));
    log_call(ch);
    const std::uint32_t h = static_cast<std::uint32_t>(ch ^ (ch >> 32u));
    std::uint32_t ret_ord = 2u;
    std::uint32_t delay = 0u;
    std::uint32_t zone = 3u;
    if ((policy & 1u) != 0u) ret_ord = 0xffffu;
    else if ((policy & 2u) != 0u) delay = 10u;
    else if ((policy & 4u) != 0u) zone = 0xffffu;
    else if ((policy & 8u) != 0u) delay = 0xfffdu; // negative int16 delay -> nonpositive, apply immediately!
    w(s.memory, s.observe, 0x29a9e1u, out_delay, 2, delay);
    w(s.memory, s.observe, 0x29a9e2u, out_zone, 2, zone);
    s.gp[0] = (h & 0xffff0000u) | ret_ord;
    s.gp[1] = h ^ 0x11223344u;
    s.gp[2] = h ^ 0x55667788u;
    s.flags.logic(s.gp[0], 4);
    s.pop();
    s.gp[4] += 16u;
}

static void run_29ab30(WorldState &s) {
    std::uint64_t ch = entry_hash(s, 0x29ab30u);
    const std::uint32_t expr = r(s.memory, s.gp[4] + 4u, 4);
    ch = mix(ch, expr);
    ch = mix(ch, r(s.memory, s.gp[4] + 8u, 4));
    log_call(ch);
    const std::uint32_t h = static_cast<std::uint32_t>(ch ^ (ch >> 32u));
    const std::uint32_t val = (expr & 1u);
    s.gp[0] = (h & 0xffffff00u) | val;
    s.gp[1] = h ^ 0x22334455u;
    s.gp[2] = h ^ 0x66778899u;
    s.flags.logic(s.gp[0], 4);
    s.pop();
    s.gp[4] += 8u;
}

static void run_20cff0(WorldState &s) {
    std::uint64_t ch = entry_hash(s, 0x20cff0u);
    log_call(ch);
    const std::uint32_t h = static_cast<std::uint32_t>(ch ^ (ch >> 32u));
    const std::uint32_t iter = s.gp[1];
    const std::uint32_t first = ((policy & 16u) != 0u) ? 0xffffffffu : 0xaa000000u;
    w(s.memory, s.observe, 0x20cff1u, iter + 0u, 4, s.gp[0]);
    w(s.memory, s.observe, 0x20cff2u, iter + 4u, 4, 0xffffffffu);
    w(s.memory, s.observe, 0x20cff3u, iter + 8u, 4, first);
    s.gp[0] = h;
    s.gp[2] = h ^ 0x33445566u;
    s.flags.logic(h, 4);
    s.pop();
}

static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    if (tail) throw std::logic_error("Unexpected tail dispatch in 20AEA0");
    if (target == 0x20b150u && (site == 0x20aef4u || site == 0x20af78u)) {
        std::uint64_t ch = entry_hash(s, target);
        ch = mix(ch, r(s.memory, s.gp[4] + 4u, 4));
        ch = mix(ch, r(s.memory, s.gp[4] + 8u, 4));
        log_call(ch);
        const std::uint32_t h = static_cast<std::uint32_t>(ch ^ (ch >> 32u));
        s.gp[0] = h;
        s.gp[1] = h ^ 0x44556677u;
        s.gp[2] = h ^ 0x8899aabbu;
        s.flags.logic(h, 4);
        s.pop();
        s.gp[4] += 8u;
        return;
    }
    if (target == 0x203b60u && (site == 0x20af85u || site == 0x20b0d3u)) {
        std::uint64_t ch = entry_hash(s, target);
        log_call(ch);
        const std::uint32_t h = static_cast<std::uint32_t>(ch ^ (ch >> 32u));
        s.gp[0] = h;
        s.gp[1] = h ^ 0x55667788u;
        s.gp[2] = h ^ 0x99aabbccu;
        s.flags.logic(h, 4);
        s.pop();
        return;
    }
    if (target == 0x1ec820u && site == 0x20b0c4u) {
        std::uint64_t ch = entry_hash(s, target);
        ch = mix(ch, r(s.memory, s.gp[4] + 4u, 4));
        log_call(ch);
        const std::uint32_t h = static_cast<std::uint32_t>(ch ^ (ch >> 32u));
        s.gp[0] = h;
        s.gp[1] = h ^ 0x66778899u;
        s.gp[2] = h ^ 0xaabbccddu;
        s.flags.logic(h, 4);
        s.pop();
        s.gp[4] += 4u;
        return;
    }
    throw std::logic_error("Unexpected 20AEA0 dispatched child");
}

#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
constexpr std::uint32_t props_hdr = 0x10100000u;
constexpr std::uint32_t props_data = 0x10101000u;
constexpr std::uint32_t scenario = 0x10110000u;
constexpr std::uint32_t squads_data = 0x10111000u;
constexpr std::uint32_t cond_sets = 0x10120000u;
constexpr std::uint32_t cond_entries = 0x10121000u;
constexpr std::uint32_t ai_globals = 0x10130000u;
constexpr std::uint32_t actors_hdr = 0x10140000u;
constexpr std::uint32_t actors_data = 0x10141000u;

Case author(std::mt19937 &rng, unsigned index) {
    Case c;
    auto &m = c.memory;
    const auto shape = index % 24u;
    const auto stack = 0x20030000u + std::uint32_t(rng() % 16u) * 4u;

    for (auto at = stack - 0xa0u; at < stack + 0x40u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = props_hdr; at < props_hdr + 0x60u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = props_data; at < props_data + 0x98u * 4u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = scenario; at < scenario + 0x260u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = squads_data; at < squads_data + 0x7cu * 4u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = cond_sets; at < cond_sets + 0x40u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = cond_entries; at < cond_entries + 0x40u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = ai_globals; at < ai_globals + 0x20u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = actors_hdr; at < actors_hdr + 0x60u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = actors_data; at < actors_data + 0x888u * 3u; at += 4u) m.put(at, std::uint32_t(rng()));

    m.put(0x52be7cu, props_hdr);
    m.put(props_hdr + 0x44u, props_data);
    m.put(0x4ecc20u, scenario);
    m.put(scenario + 0x244u, squads_data);
    m.put(0x5020a8u, ai_globals);
    m.put(0x5020c8u, actors_hdr);
    m.put(actors_hdr + 0x44u, actors_data);

    m.put(ai_globals + 0x01u, 1u, 1);
    m.put(actors_data + 0u * 0x888u + 0x20u, 0xbb000001u);
    m.put(actors_data + 1u * 0x888u + 0x20u, 0xffffffffu);

    for (std::uint32_t k = 0; k < 4u; ++k) {
        const std::uint32_t sq = squads_data + k * 0x7cu;
        m.put(sq + 0x24u, (k == 1u) ? 0x01u : 0x00u, 1);
        m.put(sq + 0x5cu, 1u);
        m.put(sq + 0x64u, 1u);
        m.put(sq + 0x68u, cond_sets);
    }

    // Default ConditionSet: rule=ALL(1), zone_flag=1, 3 entries: [invalid expr, expr=0 (not satisfied), expr=1 (satisfied)]
    m.put(cond_sets + 0x00u, 1u, 2); // rule_type = ALL
    m.put(cond_sets + 0x02u, 1u, 2); // zone_flag != 0
    m.put(cond_sets + 0x04u, 3u);    // condition_count = 3
    m.put(cond_sets + 0x08u, cond_entries);
    // Entry 0: expr=1, flags=0 -> 29ab30 returns 1 != 0 -> satisfied (count=1 < 3 -> need more!)
    m.put(cond_entries + 0x00u, 0u);
    m.put(cond_entries + 0x04u, 1u, 2);
    // Entry 1: expr=0xffff -> invalid skip!
    m.put(cond_entries + 0x08u, 0u);
    m.put(cond_entries + 0x0cu, 0xffffu, 2);
    // Entry 2: expr=0, flags=0 -> 29ab30 returns 0 == 0 -> not satisfied!
    m.put(cond_entries + 0x10u, 0u);
    m.put(cond_entries + 0x14u, 0u, 2);

    const std::uint32_t slot = rng() % 4u;
    const std::uint32_t p = props_data + slot * 0x98u;
    m.put(p + 0x02u, 0x40u, 1); // active order bit set
    m.put(p + 0x2au, 0u, 2);    // current_order = 0
    m.put(p + 0x60u, 0u, 1);    // not triggered
    m.put(p + 0x62u, 0xffffu, 2); // no pending order
    m.put(p + 0x64u, 0u, 2);
    m.put(p + 0x66u, 2u, 2);

    std::uint32_t forced = 0xffffffffu;
    std::uint32_t custom_policy = 0u;
    bool override_policy = false;

    if (shape == 0u) {
        // Forced order on inactive prop -> overwrite
        forced = 2u;
        m.put(p + 0x02u, 0x00u, 1);
    } else if (shape == 1u) {
        // Forced order with cur_order == -1 -> overwrite; also stage2_no_order_exit
        forced = 2u;
        m.put(p + 0x2au, 0xffffu, 2);
    } else if (shape == 2u) {
        // Forced order, squad 1 keeps order -> falls into eval!
        forced = 2u;
        m.put(p + 0x2au, 1u, 2);
        custom_policy = 1u; // 29a9e0 returns invalid
        override_policy = true;
    } else if (shape == 3u) {
        // Forced order, squad 0 allows overwrite
        forced = 2u;
    } else if (shape == 4u) {
        // Eval: prop inactive; stage2: already triggered
        m.put(p + 0x02u, 0x00u, 1);
        m.put(p + 0x60u, 1u, 1);
    } else if (shape == 5u) {
        // Eval: cur_order == -1 -> skip
        m.put(p + 0x2au, 0xffffu, 2);
    } else if (shape == 6u) {
        // Eval: pending valid + timer > 0 -> wait; stage2 has_pending_exit
        m.put(p + 0x62u, 2u, 2);
        m.put(p + 0x64u, 5u, 2);
    } else if (shape == 7u) {
        // Eval: pending valid + timer <= 0 -> apply (zone valid -> 203b60)
        m.put(p + 0x62u, 2u, 2);
        m.put(p + 0x64u, 0u, 2);
        m.put(p + 0x66u, 3u, 2);
    } else if (shape == 8u) {
        // Eval: 29a9e0 returns delay > 0 -> schedule pending
        custom_policy = 2u;
        override_policy = true;
    } else if (shape == 9u) {
        // Eval: 29a9e0 returns delay <= 0 (0 or -3) + valid zone -> apply + 203b60
        custom_policy = ((index / 24u) % 2u == 0u) ? 0u : 8u;
        override_policy = true;
    } else if (shape == 10u) {
        // Eval: 29a9e0 returns delay == 0 + zone == -1 -> skip 203b60
        custom_policy = 4u;
        override_policy = true;
    } else if (shape == 11u) {
        // Stage 2: squad_ptr == 0 (scenario squads == 0, cur_order == 0)
        m.put(p + 0x02u, 0x00u, 1);
        m.put(scenario + 0x244u, 0u);
    } else if (shape == 12u) {
        // Stage 2: group_a <= 0
        m.put(p + 0x02u, 0x00u, 1);
        m.put(squads_data + 0u * 0x7cu + 0x5cu, 0u);
    } else if (shape == 13u) {
        // Stage 2: group_b <= 0
        m.put(p + 0x02u, 0x00u, 1);
        m.put(squads_data + 0u * 0x7cu + 0x64u, 0u);
    } else if (shape == 14u) {
        // Stage 2: cond_count <= 0
        m.put(p + 0x02u, 0x00u, 1);
        m.put(cond_sets + 0x04u, 0u);
    } else if (shape == 15u) {
        // Stage 2: rule=ANY(0), zone_flag=0 -> triggers immediately on entry 0, no zone (edi=-1), notifies 2 actors!
        m.put(p + 0x02u, 0x00u, 1);
        m.put(cond_sets + 0x00u, 0u, 2);
        m.put(cond_sets + 0x02u, 0u, 2);
    } else if (shape == 16u) {
        // Stage 2: rule=ANY(0), zone_flag=1 -> triggers with zone (calls 203b60), AI disabled during notify!
        m.put(p + 0x02u, 0x00u, 1);
        m.put(cond_sets + 0x00u, 0u, 2);
        m.put(cond_sets + 0x02u, 1u, 2);
        m.put(ai_globals + 0x01u, 0u, 1);
    } else if (shape == 17u) {
        // Stage 2: rule=ALL(1), count=2, both satisfied -> triggers with zone + empty actor list!
        m.put(p + 0x02u, 0x00u, 1);
        m.put(cond_sets + 0x00u, 1u, 2);
        m.put(cond_sets + 0x02u, 2u, 2);
        m.put(cond_sets + 0x04u, 2u);
        m.put(cond_entries + 0x08u, 1u); // inverted flag on expr=0 -> 0 != 1 -> satisfied!
        m.put(cond_entries + 0x0cu, 0u, 2);
        custom_policy = 16u;
        override_policy = true;
    } else if (shape == 18u) {
        // Stage 2: rule=ALL(1), count=3, unmet loop exit (exercises invalid expr, satisfied-need-more, not-satisfied, exit!)
        m.put(p + 0x02u, 0x00u, 1);
    } else if (shape == 19u) {
        // Memory faults
        forced = (rng() % 2u) ? 2u : 0xffffffffu;
        const auto drop = rng() % 6u;
        if (drop == 0u) m.drop(0x52be7cu);
        else if (drop == 1u) m.drop(props_data);
        else if (drop == 2u) m.drop(0x4ecc20u);
        else if (drop == 3u) m.drop(cond_sets);
        else if (drop == 4u) m.drop(0x5020a8u);
        else m.drop(actors_data);
    } else {
        // Randomized mix
        forced = (rng() % 3u == 0u) ? 0xffffffffu : (rng() % 4u);
        m.put(p + 0x02u, (rng() % 2u) ? 0x40u : 0x00u, 1);
        m.put(p + 0x2au, (rng() % 4u == 0u) ? 0xffffu : (rng() % 4u), 2);
        m.put(p + 0x62u, (rng() % 3u == 0u) ? (rng() % 4u) : 0xffffu, 2);
        m.put(p + 0x64u, std::uint32_t(int(rng() % 5u) - 1) & 0xffffu, 2);
        m.put(cond_sets + 0x00u, rng() % 2u, 2);
        m.put(cond_sets + 0x02u, rng() % 2u, 2);
        m.put(cond_sets + 0x04u, rng() % 4u);
    }

    m.put(stack + 0u, 0x22223333u);
    m.put(stack + 4u, (std::uint32_t(rng()) << 16u) | slot);
    random_abi(rng, c, stack);
    if (override_policy) c.policy = custom_policy;
    c.abi.gp[0] = forced;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s,
        [](auto &v) { original::native_frame_misc_reference_20aea0(v); },
        [](auto &v, std::uint32_t target) {
            if (target == 0x20cff0u) original::run_20cff0(v);
            else if (target == 0x29a9e0u) original::run_29a9e0(v);
            else if (target == 0x29ab30u) original::run_29ab30(v);
            else throw std::logic_error("Unexpected 20AEA0 direct child");
        },
        [](auto &v, std::uint32_t target, std::uint32_t site) {
            original::dispatch(v, target, site, false);
        });
}
void reference(WorldState &s) { original::run_20aea0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_AI_PROP_ORDER_UPDATE");
    std::mt19937 rng(0x20aea0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        const auto c = author(rng, n);
        if (!compare(n, c, native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 15u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
