// Validate native TU1.5 AI prop and orphan-actor activation sweep (20A160)
// against its source body in source_ai_frame. Covers AI disabled/enabled,
// bitmask prop sweep, BSP mismatch, flag 9 / activated_tick / 20A5D0, squad
// flag 1, sleep-tick accumulation, cluster-zone bitset overlap (20D180/20D2D0),
// prop activation (20BEB0) and timer countdown/deactivation (20BF80), orphan
// actor sweep (1E96A0, 1E9560, timeout, 218B20, dual-NaN offset vector, 11E600
// cluster lookup, 1E9460), and memory faults.
#include "campaign/ai/native_tu15_ai_prop_activation_sweep.hpp"
#include "native_tu15_frame_misc_harness.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_ai_prop_activation_sweep_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }

static void run_20a5d0(WorldState &s) {
    std::uint64_t ch = entry_hash(s, 0x20a5d0u);
    ch = mix(ch, r(s.memory, s.gp[4] + 4u, 4));
    log_call(ch);
    const std::uint32_t h = static_cast<std::uint32_t>(ch ^ (ch >> 32u));
    const std::uint32_t ok = ((policy & 1u) != 0u) ? 1u : 0u;
    s.gp[0] = (h & 0xffffff00u) | ok;
    s.gp[1] = h ^ 0x11112222u;
    s.gp[2] = h ^ 0x33334444u;
    s.flags.logic(s.gp[0], 4);
    s.pop();
    s.gp[4] += 4u;
}

static void run_20d180(WorldState &s) {
    std::uint64_t ch = entry_hash(s, 0x20d180u);
    ch = mix(ch, r(s.memory, s.gp[4] + 4u, 4));
    ch = mix(ch, r(s.memory, s.gp[4] + 8u, 4));
    log_call(ch);
    const std::uint32_t h = static_cast<std::uint32_t>(ch ^ (ch >> 32u));
    const std::uint32_t iter = s.gp[6]; // ESI = &cluster_iter
    // Store counter at iter+0, zone_idx at iter+2, bsp_idx at iter+6
    const std::uint32_t rem = ((policy & 2u) != 0u) ? 0u : 2u;
    w(s.memory, s.observe, 0x20d181u, iter + 0u, 2, rem);
    w(s.memory, s.observe, 0x20d182u, iter + 2u, 2, 0u);
    w(s.memory, s.observe, 0x20d183u, iter + 6u, 2, 0u);
    s.gp[0] = h;
    s.gp[1] = h ^ 0x22223333u;
    s.gp[2] = h ^ 0x44445555u;
    s.flags.logic(h, 4);
    s.pop();
    s.gp[4] += 8u;
}

static void run_20d2d0(WorldState &s) {
    std::uint64_t ch = entry_hash(s, 0x20d2d0u);
    const std::uint32_t iter = s.gp[2]; // EDX = &cluster_iter
    const std::uint32_t rem = r(s.memory, iter + 0u, 2);
    ch = mix(ch, rem);
    log_call(ch);
    const std::uint32_t h = static_cast<std::uint32_t>(ch ^ (ch >> 32u));
    std::uint32_t ret = 0xffffu;
    if (rem > 0u) {
        w(s.memory, s.observe, 0x20d2d1u, iter + 0u, 2, rem - 1u);
        w(s.memory, s.observe, 0x20d2d2u, iter + 2u, 2, (rem == 2u) ? 0u : 1u);
        w(s.memory, s.observe, 0x20d2d3u, iter + 6u, 2, 0u);
        ret = rem;
    }
    s.gp[0] = (h & 0xffff0000u) | ret;
    s.gp[1] = h ^ 0x33334444u;
    s.gp[2] = h ^ 0x55556666u;
    s.flags.logic(s.gp[0], 4);
    s.pop();
}

static void run_20beb0(WorldState &s) {
    std::uint64_t ch = entry_hash(s, 0x20beb0u);
    ch = mix(ch, r(s.memory, s.gp[4] + 4u, 4));
    log_call(ch);
    const std::uint32_t h = static_cast<std::uint32_t>(ch ^ (ch >> 32u));
    s.gp[0] = h;
    s.gp[1] = h ^ 0x44445555u;
    s.gp[2] = h ^ 0x66667777u;
    s.flags.logic(h, 4);
    s.pop();
    s.gp[4] += 4u;
}

static void run_1e96a0(WorldState &s) {
    std::uint64_t ch = entry_hash(s, 0x1e96a0u);
    log_call(ch);
    const std::uint32_t h = static_cast<std::uint32_t>(ch ^ (ch >> 32u));
    const std::uint32_t ok = ((policy & 4u) != 0u) ? 0u : 1u;
    s.gp[0] = (h & 0xffffff00u) | ok;
    s.gp[1] = h ^ 0x55556666u;
    s.gp[2] = h ^ 0x77778888u;
    s.flags.logic(s.gp[0], 4);
    s.pop();
}

static void run_1e9560(WorldState &s) {
    std::uint64_t ch = entry_hash(s, 0x1e9560u);
    ch = mix(ch, r(s.memory, s.gp[4] + 4u, 4));
    log_call(ch);
    const std::uint32_t h = static_cast<std::uint32_t>(ch ^ (ch >> 32u));
    const std::uint32_t ok = ((policy & 8u) != 0u) ? 1u : 0u;
    s.gp[0] = (h & 0xffffff00u) | ok;
    s.gp[1] = h ^ 0x66667777u;
    s.gp[2] = h ^ 0x88889999u;
    s.flags.logic(s.gp[0], 4);
    s.pop();
    s.gp[4] += 4u;
}

static void run_218b20(WorldState &s) {
    std::uint64_t ch = entry_hash(s, 0x218b20u);
    const std::uint32_t out = s.gp[0];
    const std::uint32_t src = s.gp[6];
    const std::uint32_t x0 = r(s.memory, src + 0u, 4);
    const std::uint32_t y0 = r(s.memory, src + 4u, 4);
    const std::uint32_t z0 = r(s.memory, src + 8u, 4);
    ch = mix(mix(mix(ch, x0), y0), z0);
    log_call(ch);
    w(s.memory, s.observe, 0x218b21u, out + 0u, 4, x0);
    w(s.memory, s.observe, 0x218b22u, out + 4u, 4, y0);
    w(s.memory, s.observe, 0x218b23u, out + 8u, 4, z0);
    const std::uint32_t h = static_cast<std::uint32_t>(ch ^ (ch >> 32u));
    s.gp[0] = h;
    s.gp[1] = h ^ 0x77778888u;
    s.gp[2] = h ^ 0x9999aaaau;
    s.flags.logic(h, 4);
    s.pop();
}

static void run_1e9460(WorldState &s) {
    std::uint64_t ch = entry_hash(s, 0x1e9460u);
    log_call(ch);
    const std::uint32_t h = static_cast<std::uint32_t>(ch ^ (ch >> 32u));
    s.gp[0] = (h & 0xffffff00u) | 1u;
    s.gp[1] = h ^ 0x88889999u;
    s.gp[2] = h ^ 0xaaaabbbbu;
    s.flags.logic(s.gp[0], 4);
    s.pop();
}

static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    if (tail) throw std::logic_error("Unexpected tail dispatch in 20A160");
    if (target == 0x20bf80u && site == 0x20a42bu) {
        std::uint64_t ch = entry_hash(s, target);
        log_call(ch);
        const std::uint32_t h = static_cast<std::uint32_t>(ch ^ (ch >> 32u));
        s.gp[0] = h;
        s.gp[1] = h ^ 0x12345678u;
        s.gp[2] = h ^ 0x87654321u;
        s.flags.logic(h, 4);
        s.pop();
        return;
    }
    if (target == 0x11e600u && site == 0x20a57du) {
        std::uint64_t ch = entry_hash(s, target);
        const std::uint32_t qpos = s.gp[2];
        const std::uint32_t out_cl = s.gp[6]; // ESI = esp+0x28 -> cluster at +4 (esp+0x2c)
        ch = mix(mix(mix(ch, r(s.memory, qpos + 0u, 4)), r(s.memory, qpos + 4u, 4)), r(s.memory, qpos + 8u, 4));
        log_call(ch);
        const std::uint32_t cl = ((policy & 16u) != 0u) ? 0xffffu : 33u; // bit 1 of word 1!
        w(s.memory, s.observe, 0x11e601u, out_cl + 4u, 4, (0x12340000u | cl));
        const std::uint32_t h = static_cast<std::uint32_t>(ch ^ (ch >> 32u));
        s.gp[0] = h;
        s.gp[1] = h ^ 0x23456789u;
        s.gp[2] = h ^ 0x98765432u;
        s.flags.logic(h, 4);
        s.pop();
        return;
    }
    throw std::logic_error("Unexpected 20A160 dispatched child");
}

#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
constexpr std::uint32_t game_time = 0x10100000u;
constexpr std::uint32_t game_globals = 0x10110000u;
constexpr std::uint32_t ai_globals = 0x10120000u;
constexpr std::uint32_t bsp_global = 0x10130000u;
constexpr std::uint32_t props_hdr = 0x10140000u;
constexpr std::uint32_t props_data = 0x10141000u;
constexpr std::uint32_t props_bits = 0x10145000u;
constexpr std::uint32_t scenario = 0x10150000u;
constexpr std::uint32_t squads_data = 0x10151000u;
constexpr std::uint32_t bsps_data = 0x10152000u;
constexpr std::uint32_t zones_data = 0x10153000u;
constexpr std::uint32_t actors_hdr = 0x10160000u;
constexpr std::uint32_t actors_data = 0x10161000u;
constexpr std::uint32_t up_vec = 0x10170000u;

Case author(std::mt19937 &rng, unsigned index) {
    Case c;
    auto &m = c.memory;
    const auto shape = index % 24u;
    const auto stack = 0x20030000u + std::uint32_t(rng() % 16u) * 4u;

    for (auto at = stack - 0xc0u; at < stack + 0x40u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = game_time; at < game_time + 0x20u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = game_globals; at < game_globals + 0x1180u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = ai_globals; at < ai_globals + 0x30u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = bsp_global; at < bsp_global + 0xb0u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = props_hdr; at < props_hdr + 0x60u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = props_data; at < props_data + 0x98u * 36u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = props_bits; at < props_bits + 0x20u; at += 4u) m.put(at, 0u);
    for (auto at = scenario; at < scenario + 0x260u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = squads_data; at < squads_data + 0x7cu * 4u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = bsps_data; at < bsps_data + 0x38u * 2u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = zones_data; at < zones_data + 0x88u * 3u; at += 4u) m.put(at, 0u);
    for (auto at = actors_hdr; at < actors_hdr + 0x60u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = actors_data; at < actors_data + 0x888u * 3u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = up_vec; at < up_vec + 0x10u; at += 4u) m.put(at, std::uint32_t(rng()));

    m.put(0x51df54u, game_time);
    m.put(0x4f3218u, game_globals);
    m.put(0x5020a8u, ai_globals);
    m.put(0x4ecc18u, bsp_global);
    m.put(0x52be7cu, props_hdr);
    m.put(0x474c24u, 2u, 2);
    m.put(0x4ecc20u, scenario);
    m.put(0x46a100u, u(5.0f));
    m.put(0x5020c8u, actors_hdr);
    m.put(0x46a108u, u(10.0f));
    m.put(0x474d10u, up_vec);
    m.put(0x46a178u, u(0.5f));

    m.put(game_time + 0x02u, 30u, 2);
    m.put(game_time + 0x08u, 1000u);
    m.put(ai_globals + 0x01u, 1u, 1);
    m.put(ai_globals + 0x14u, 0xaa000000u); // 1 orphan actor by default
    m.put(bsp_global + 0x9cu, 64u);         // 2 cluster words
    m.put(game_globals + 0x1138u, 0x00000005u);
    m.put(game_globals + 0x113cu, 0x00000002u); // bit 33 set!

    m.put(props_hdr + 0x20u, 36u);
    m.put(props_hdr + 0x24u, 0x98u);
    m.put(props_hdr + 0x38u, 35u);
    m.put(props_hdr + 0x44u, props_data);
    m.put(props_hdr + 0x48u, props_bits);

    m.put(scenario + 0x16cu, bsps_data);
    m.put(scenario + 0x244u, squads_data);
    m.put(bsps_data + 0x34u, zones_data);
    m.put(zones_data + 0u * 0x88u + 0x3cu, 0x00000001u); // zone 0 overlaps vis mask word 0!
    m.put(zones_data + 1u * 0x88u + 0x3cu, 0x00000000u); // zone 1 does not overlap

    m.put(actors_hdr + 0x44u, actors_data);
    m.put(up_vec + 0x00u, u(0.0f));
    m.put(up_vec + 0x04u, u(0.0f));
    m.put(up_vec + 0x08u, u(1.0f));

    for (std::uint32_t k = 0; k < 4u; ++k) {
        m.put(squads_data + k * 0x7cu + 0x24u, (k == 1u) ? 0x02u : 0x00u);
    }

    // Populate props at bit 1 and bit 33 (spans two bitmask words!)
    m.put(props_bits + 0u, (1u << 1u));
    m.put(props_bits + 4u, (1u << 1u));
    for (std::uint32_t idx : {1u, 33u}) {
        const std::uint32_t p = props_data + idx * 0x98u;
        m.put(p + 0x00u, 0x1100u + idx, 2);
        m.put(p + 0x02u, 0x0000u, 2);
        m.put(p + 0x28u, 50u, 2);
        m.put(p + 0x2au, 0u, 2);
        m.put(p + 0x78u, 500u);
        m.put(p + 0x7cu, 10u, 2);
        m.put(p + 0x7eu, 2u, 2);
    }

    // Default orphan actor 0 -> -1
    const std::uint32_t a0 = actors_data + 0u * 0x888u;
    m.put(a0 + 0x09u, 1u, 1);
    m.put(a0 + 0x14u, 900u);
    m.put(a0 + 0x20u, 0xffffffffu);
    m.put(a0 + 0x4ecu, u(1.0f));
    m.put(a0 + 0x4f0u, u(2.0f));
    m.put(a0 + 0x4f4u, u(3.0f));
    m.put(a0 + 0x504u, 1u, 2);
    m.put(a0 + 0x50cu, 1u, 1);

    std::uint32_t custom_policy = 0u;
    bool override_policy = false;
    const std::uint32_t p1 = props_data + 1u * 0x98u;
    const std::uint32_t p33 = props_data + 33u * 0x98u;

    if (shape == 0u) {
        // AI disabled + no orphan actors
        m.put(ai_globals + 0x01u, 0u, 1);
        m.put(ai_globals + 0x14u, 0xffffffffu);
    } else if (shape == 1u) {
        // BSP mismatch: prop 1 active with timer > step (decrement); prop 33 active with timer <= step (deactivate 20bf80)
        m.put(p1 + 0x7eu, 9u, 2);
        m.put(p1 + 0x02u, 0x0080u, 2);
        m.put(p1 + 0x28u, 100u, 2);
        m.put(p33 + 0x7eu, 9u, 2);
        m.put(p33 + 0x02u, 0x0080u, 2);
        m.put(p33 + 0x28u, 20u, 2);
    } else if (shape == 2u) {
        // BSP mismatch + inactive prop -> skip deactivate
        m.put(p1 + 0x7eu, 9u, 2);
        m.put(p1 + 0x02u, 0x0000u, 2);
        m.put(props_bits + 4u, 0u);
    } else if (shape == 3u) {
        // Flag 9 set + valid tick -> skip 20a5d0, keep=1 -> activate (prop 1 calls 20beb0; prop 33 already active!)
        m.put(p1 + 0x02u, 0x0200u, 2);
        m.put(p33 + 0x02u, 0x0280u, 2);
    } else if (shape == 4u) {
        // Flag 9 set + tick == -1 -> calls 20a5d0!
        m.put(p1 + 0x02u, 0x0200u, 2);
        m.put(p1 + 0x78u, 0xffffffffu);
        custom_policy = 1u;
        override_policy = true;
    } else if (shape == 5u) {
        // Flag 9 clear, 20a5d0=0, squad 1 has flag1 set -> keep active!
        m.put(p1 + 0x2au, 1u, 2);
        m.put(props_bits + 4u, 0u);
    } else if (shape == 6u) {
        // Flag 9 clear, 20a5d0=0, prop 1 squad=-1 -> sleep_inc + sleep_no_squad_deact; prop 33 squad=0 with squads_data=0
        m.put(p1 + 0x2au, 0xffffu, 2);
        m.put(props_bits + 4u, 0u);
    } else if (shape == 7u) {
        // Null squad ptr (scenario squads == 0) + sleep_ticks >= 20 * rate
        m.put(scenario + 0x244u, 0u);
        m.put(p1 + 0x7cu, 600u, 2);
        m.put(props_bits + 4u, 0u);
    } else if (shape == 8u) {
        // Cluster visibility: zone 0 hits overlap -> second iteration sees keep=1 -> activates!
        m.put(props_bits + 4u, 0u);
    } else if (shape == 9u) {
        // Cluster visibility: zone 0 no overlap, zone 1 hits overlap on last iter -> after_citer_keep!
        m.put(zones_data + 0u * 0x88u + 0x3cu, 0u);
        m.put(zones_data + 1u * 0x88u + 0x3cu, 0x00000001u);
        m.put(props_bits + 4u, 0u);
    } else if (shape == 10u) {
        // Cluster visibility: neither zone overlaps -> after_citer_miss!
        m.put(zones_data + 0u * 0x88u + 0x3cu, 0u);
        m.put(zones_data + 1u * 0x88u + 0x3cu, 0u);
        m.put(props_bits + 4u, 0u);
    } else if (shape == 11u) {
        // Cluster visibility: cluster_count == 0 -> cluster_word_count_zero!
        m.put(bsp_global + 0x9cu, 0u);
        m.put(props_bits + 4u, 0u);
    } else if (shape == 12u) {
        // Cluster visibility: 20d2d0 immediately returns 0xffff -> cluster_iter_empty!
        custom_policy = 2u;
        override_policy = true;
        m.put(props_bits + 4u, 0u);
    } else if (shape == 13u) {
        // Orphan: 1e96a0 rejects!
        m.put(props_bits + 0u, 0u);
        m.put(props_bits + 4u, 0u);
        custom_policy = 4u;
        override_policy = true;
    } else if (shape == 14u) {
        // Orphan: 1e9560 returns 1 -> refreshes last_seen_tick!
        m.put(props_bits + 0u, 0u);
        m.put(props_bits + 4u, 0u);
        custom_policy = 8u;
        override_policy = true;
    } else if (shape == 15u) {
        // Orphan: inactive + 1e9560=0 -> orphan_inactive_skip
        m.put(props_bits + 0u, 0u);
        m.put(props_bits + 4u, 0u);
        m.put(a0 + 0x09u, 0u, 1);
    } else if (shape == 16u) {
        // Orphan: active + timeout expired (1000 - 500 >= 300)
        m.put(props_bits + 0u, 0u);
        m.put(props_bits + 4u, 0u);
        m.put(a0 + 0x14u, 500u);
    } else if (shape == 17u) {
        // Orphan: active + within timeout + has_location == 0
        m.put(props_bits + 0u, 0u);
        m.put(props_bits + 4u, 0u);
        m.put(a0 + 0x50cu, 0u, 1);
    } else if (shape == 18u) {
        // Orphan: active + within timeout + has_location == 1 + wrong location_type
        m.put(props_bits + 0u, 0u);
        m.put(props_bits + 4u, 0u);
        m.put(a0 + 0x504u, 2u, 2);
    } else if (shape == 19u) {
        // Orphan: active + 11e600 returns invalid cluster 0xffff
        m.put(props_bits + 0u, 0u);
        m.put(props_bits + 4u, 0u);
        custom_policy = 16u;
        override_policy = true;
    } else if (shape == 20u) {
        // Orphan: Dual-NaN scalar SSE payloads on up_vec * half + pos (x/y/z) and valid cluster 33!
        m.put(props_bits + 0u, 0u);
        m.put(props_bits + 4u, 0u);
        m.put(0x46a178u, 0x7fc00101u); // half = NaN A
        m.put(up_vec + 0x00u, 0x7fc00201u);
        m.put(up_vec + 0x04u, 0x7fc00202u);
        m.put(up_vec + 0x08u, 0x7fc00203u);
        m.put(a0 + 0x4ecu, 0x7fc00301u);
        m.put(a0 + 0x4f0u, 0x7fc00302u);
        m.put(a0 + 0x4f4u, 0x7fc00303u);
        // Second orphan in chain to test multi-orphan loop
        m.put(a0 + 0x20u, 0xbb000001u);
        const std::uint32_t a1 = actors_data + 1u * 0x888u;
        m.put(a1 + 0x09u, 0u, 1);
        m.put(a1 + 0x20u, 0xffffffffu);
    } else if (shape == 21u) {
        // Memory faults across multiple regions
        const auto drop = rng() % 7u;
        if (drop == 0u) m.drop(0x51df54u);
        else if (drop == 1u) m.drop(0x4f3218u);
        else if (drop == 2u) m.drop(0x5020a8u);
        else if (drop == 3u) m.drop(props_hdr);
        else if (drop == 4u) m.drop(props_bits);
        else if (drop == 5u) m.drop(0x4ecc20u);
        else m.drop(actors_data);
    } else {
        // Randomized active props + orphan fields
        m.put(p1 + 0x02u, std::uint32_t(rng() & 0x0280u), 2);
        m.put(p1 + 0x28u, rng() % 80u, 2);
        m.put(p1 + 0x7cu, rng() % 700u, 2);
        m.put(a0 + 0x09u, rng() % 2u, 1);
        m.put(a0 + 0x14u, 600u + rng() % 400u);
    }

    m.put(stack + 0u, 0x22223333u);
    random_abi(rng, c, stack);
    if (override_policy) c.policy = custom_policy;
    if (c.abi.x87_depth > 6u) c.abi.x87_depth = 6u;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s,
        [](auto &v) { original::native_frame_misc_reference_20a160(v); },
        [](auto &v, std::uint32_t target) {
            switch (target) {
            case 0x20a5d0u: original::run_20a5d0(v); break;
            case 0x20d180u: original::run_20d180(v); break;
            case 0x20d2d0u: original::run_20d2d0(v); break;
            case 0x20beb0u: original::run_20beb0(v); break;
            case 0x1e96a0u: original::run_1e96a0(v); break;
            case 0x1e9560u: original::run_1e9560(v); break;
            case 0x218b20u: original::run_218b20(v); break;
            case 0x1e9460u: original::run_1e9460(v); break;
            default: throw std::logic_error("Unexpected 20A160 direct child");
            }
        },
        [](auto &v, std::uint32_t target, std::uint32_t site) {
            original::dispatch(v, target, site, false);
        });
}
void reference(WorldState &s) { original::run_20a160(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_AI_PROP_ACTIVATION_SWEEP");
    std::mt19937 rng(0x20a160u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        const auto c = author(rng, n);
        if (!compare(n, c, native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 8u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
