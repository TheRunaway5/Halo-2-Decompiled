// Validate native TU1.5 AI prop actor rollup and centroid update (20B620)
// against its source body in source_ai_frame. Covers AI disabled/enabled,
// orphan vs prop actor chains, unit vs swarm vs bare actors, target-prop
// hostility (1E7880/1EA090), combat status max & threshold, negative health
// clamp, centroid sum/scale with dual-NaN scalar SSE, squad flags/zone/timeout
// tail-call to 20C710, and memory faults.
#include "campaign/ai/native_tu15_ai_prop_actor_rollup.hpp"
#include "native_tu15_frame_misc_harness.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_ai_prop_actor_rollup_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }

static void run_1ea090(WorldState &s) {
    std::uint64_t ch = entry_hash(s, 0x1ea090u);
    log_call(ch);
    const std::uint32_t h = static_cast<std::uint32_t>(ch ^ (ch >> 32u));
    s.gp[0] = (h & 0xffffff00u) | (h & 1u);
    s.gp[1] = h ^ 0x11112222u;
    s.gp[2] = h ^ 0x33334444u;
    s.flags.logic(s.gp[0], 4);
    s.pop();
}

static void run_1e7880(WorldState &s) {
    std::uint64_t ch = entry_hash(s, 0x1e7880u);
    log_call(ch);
    const std::uint32_t h = static_cast<std::uint32_t>(ch ^ (ch >> 32u));
    const std::uint32_t friendly = ((s.gp[1] & 0xffffu) == (s.gp[6] & 0xffffu)) ? 1u : 0u;
    s.gp[0] = (h & 0xffffff00u) | friendly;
    s.gp[1] = h ^ 0x55556666u;
    s.gp[2] = h ^ 0x77778888u;
    s.flags.logic(s.gp[0], 4);
    s.pop();
}

static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    if (target != 0x20c710u || site != 0x20b964u || !tail) {
        throw std::logic_error("Unexpected 20B620 dispatched tail");
    }
    std::uint64_t ch = entry_hash(s, target);
    ch = mix(ch, r(s.memory, s.gp[4] + 4u, 4));
    log_call(ch);
    const std::uint32_t h = static_cast<std::uint32_t>(ch ^ (ch >> 32u));
    s.gp[0] = h;
    s.gp[1] = h ^ 0x99aabbccu;
    s.gp[2] = h ^ 0xccddee11u;
    s.flags.logic(h, 4);
    s.pop();
    s.gp[4] += 4u;
}

#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
constexpr std::uint32_t props_hdr = 0x10100000u;
constexpr std::uint32_t props_data = 0x10101000u;
constexpr std::uint32_t ai_globals = 0x10110000u;
constexpr std::uint32_t actors_hdr = 0x10120000u;
constexpr std::uint32_t actors_data = 0x10121000u;
constexpr std::uint32_t objs_hdr = 0x10130000u;
constexpr std::uint32_t objs_data = 0x10131000u;
constexpr std::uint32_t obj_datum = 0x10132000u;
constexpr std::uint32_t swarms_hdr = 0x10140000u;
constexpr std::uint32_t swarms_data = 0x10141000u;
constexpr std::uint32_t refs_hdr = 0x10150000u;
constexpr std::uint32_t refs_data = 0x10151000u;
constexpr std::uint32_t tprops_hdr = 0x10160000u;
constexpr std::uint32_t tprops_data = 0x10161000u;
constexpr std::uint32_t zero_vec = 0x10170000u;
constexpr std::uint32_t scenario = 0x10180000u;
constexpr std::uint32_t squads_data = 0x10181000u;
constexpr std::uint32_t game_time = 0x10190000u;

Case author(std::mt19937 &rng, unsigned index) {
    Case c;
    auto &m = c.memory;
    const auto shape = index % 18u;
    const auto stack = 0x20030000u + std::uint32_t(rng() % 16u) * 4u;

    for (auto at = stack - 0xc0u; at < stack + 0x40u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = props_hdr; at < props_hdr + 0x60u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = props_data; at < props_data + 0x98u * 4u; at += 4u) m.put(at, std::uint32_t(rng()));
    // Also map slot 0xffff if prop_handle == -1 is used! Note: -1 & 0xffff = 0xffff!
    // Wait: in 20b620, prop_handle == 0xffffffff accesses props_data + 0xffff * 0x98!
    // So map props_data + 0xffff * 0x98 (just 0x98 bytes) for orphan prop_handle == -1 cases!
    const std::uint32_t orphan_prop = props_data + 0xffffu * 0x98u;
    for (auto at = orphan_prop; at < orphan_prop + 0x98u; at += 4u) m.put(at, std::uint32_t(rng()));

    for (auto at = ai_globals; at < ai_globals + 0x30u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = actors_hdr; at < actors_hdr + 0x60u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = actors_data; at < actors_data + 0x888u * 4u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = objs_hdr; at < objs_hdr + 0x60u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = objs_data; at < objs_data + 12u * 4u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = obj_datum; at < obj_datum + 0x100u * 4u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = swarms_hdr; at < swarms_hdr + 0x60u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = swarms_data; at < swarms_data + 0x34u * 4u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = refs_hdr; at < refs_hdr + 0x60u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = refs_data; at < refs_data + 0x3cu * 4u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = tprops_hdr; at < tprops_hdr + 0x60u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = tprops_data; at < tprops_data + 0xc4u * 4u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = zero_vec; at < zero_vec + 0x10u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = scenario; at < scenario + 0x260u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = squads_data; at < squads_data + 0x7cu * 4u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = game_time; at < game_time + 0x20u; at += 4u) m.put(at, std::uint32_t(rng()));

    m.put(0x52be7cu, props_hdr);
    m.put(props_hdr + 0x44u, props_data);
    m.put(0x5020a8u, ai_globals);
    m.put(0x5020c8u, actors_hdr);
    m.put(actors_hdr + 0x44u, actors_data);
    m.put(0x4ecbd0u, objs_hdr);
    m.put(objs_hdr + 0x44u, objs_data);
    m.put(0x510fa8u, swarms_hdr);
    m.put(swarms_hdr + 0x44u, swarms_data);
    m.put(0x50eef0u, refs_hdr);
    m.put(refs_hdr + 0x44u, refs_data);
    m.put(0x50eef4u, tprops_hdr);
    m.put(tprops_hdr + 0x44u, tprops_data);
    m.put(0x474ce8u, zero_vec);
    m.put(0x4ecc20u, scenario);
    m.put(scenario + 0x244u, squads_data);
    m.put(0x51df54u, game_time);
    m.put(0x46a11cu, u(5.0f));

    m.put(zero_vec + 0x00u, u(0.0f));
    m.put(zero_vec + 0x04u, u(0.0f));
    m.put(zero_vec + 0x08u, u(0.0f));
    m.put(ai_globals + 0x01u, 1u, 1);
    m.put(ai_globals + 0x14u, 0x11110000u);
    m.put(game_time + 0x04u, u(1.0f / 30.0f));
    m.put(game_time + 0x08u, 1000u);

    for (std::uint32_t k = 0; k < 4u; ++k) {
        m.put(objs_data + k * 12u + 0x08u, obj_datum + k * 0x100u);
        m.put(obj_datum + k * 0x100u + 0xecu, u(0.75f + float(k) * 0.25f));
        m.put(swarms_data + k * 0x34u + 0x14u, 3u + k, 2);
        m.put(swarms_data + k * 0x34u + 0x16u, 5u + k, 2);
        m.put(refs_data + k * 0x3cu + 0x08u, 0xaa000000u | k);
        m.put(tprops_data + k * 0xc4u + 0x20u, k % 2u, 2);
        m.put(squads_data + k * 0x7cu + 0x24u, 0x10u);
        m.put(squads_data + k * 0x7cu + 0x4eu, 2u, 2);
    }

    // 3-actor chain: 0 (unit + target ref friendly) -> 1 (swarm + target ref hostile + status 8) -> 2 (bare actor)
    for (std::uint32_t k = 0; k < 3u; ++k) {
        const std::uint32_t a = actors_data + k * 0x888u;
        m.put(a + 0x07u, 2u + k, 1);
        m.put(a + 0x18u, (k == 0u) ? 0x22220001u : 0xffffffffu);
        m.put(a + 0x1cu, (k == 1u) ? 0x33330002u : 0xffffffffu);
        m.put(a + 0x20u, (k + 1u < 3u) ? ((0x4400u + k) << 16u | (k + 1u)) : 0xffffffffu);
        m.put(a + 0x24u, 0u, 2); // actor 0 friendly (tprop 0 team=0), actor 1 unfriendly (tprop 1 team=1)
        m.put(a + 0x86u, (k == 1u) ? 8u : 3u, 2);
        m.put(a + 0x238u, u(1.0f + float(k)));
        m.put(a + 0x23cu, u(-2.0f + float(k)));
        m.put(a + 0x240u, u(0.5f * float(k)));
        m.put(a + 0x338u, (k < 2u) ? (0x55000000u | k) : 0xffffffffu);
    }

    std::uint32_t prop_handle = 0x12340001u;
    std::uint32_t prop = props_data + 1u * 0x98u;
    auto init_prop = [&](std::uint32_t p) {
        m.put(p + 0x02u, 0x3fu, 1);
        m.put(p + 0x03u, 0x03u, 1);
        m.put(p + 0x08u, 4u, 2);
        m.put(p + 0x2au, 1u, 2);
        m.put(p + 0x5cu, 500u);
        m.put(p + 0x68u, 0x66660000u);
    };
    init_prop(prop);
    init_prop(orphan_prop);

    if (shape == 0u) {
        // AI disabled
        m.put(ai_globals + 0x01u, 0u, 1);
    } else if (shape == 1u) {
        // Orphan prop_handle == -1 -> uses ai_globals+0x14
        prop_handle = 0xffffffffu;
        prop = orphan_prop;
        m.put(prop + 0x5cu, 0xffffffffu); // last_time == -1 -> tail call
    } else if (shape == 2u) {
        // Negative avg_health -> clamped to 0.0f; squad_idx == -1 -> return
        m.put(obj_datum + 1u * 0x100u + 0xecu, u(-5.0f));
        m.put(actors_data + 0u * 0x888u + 0x20u, 0xffffffffu);
        m.put(prop + 0x2au, 0xffffu, 2);
    } else if (shape == 3u) {
        // Weight <= 0 -> skip health division; squad bit4 clear, bit5 clear -> return
        m.put(prop + 0x08u, 0u, 2);
        m.put(squads_data + 1u * 0x7cu + 0x24u, 0x00u);
    } else if (shape == 4u) {
        // Squad bit4 clear, bit5 set, zone == -1 -> return
        m.put(squads_data + 1u * 0x7cu + 0x24u, 0x20u);
        m.put(squads_data + 1u * 0x7cu + 0x4eu, 0xffffu, 2);
    } else if (shape == 5u) {
        // Squad bit4 clear, bit5 set, zone valid, elapsed <= thresh -> return (exact tie too)
        m.put(squads_data + 1u * 0x7cu + 0x24u, 0x20u);
        m.put(squads_data + 1u * 0x7cu + 0x4eu, 3u, 2);
        m.put(prop + 0x5cu, 850u); // 150 * (1/30) == 5.0 == thresh -> cf=0, zf=1 -> return!
    } else if (shape == 6u) {
        // Elapsed > thresh -> tail call 20C710; all actors friendly -> skip clear bit5
        m.put(actors_data + 1u * 0x888u + 0x24u, 1u, 2);
        m.put(tprops_data + 1u * 0xc4u + 0x20u, 1u, 2);
        m.put(actors_data + 0u * 0x888u + 0x24u, 0u, 2);
        m.put(tprops_data + 0u * 0xc4u + 0x20u, 0u, 2);
        m.put(prop + 0x5cu, 100u);
    } else if (shape == 7u) {
        // Exact tie on health clamp: -0.0f vs +0.0f; combat_status == 7 (exact threshold)
        m.put(obj_datum + 1u * 0x100u + 0xecu, 0x80000000u); // -0.0f
        m.put(actors_data + 0u * 0x888u + 0x20u, 0xffffffffu);
        m.put(actors_data + 0u * 0x888u + 0x86u, 7u, 2);
    } else if (shape == 8u || shape == 9u) {
        // Dual-NaN scalar SSE across health (actor 0 unit NaN A + actor 1 unit NaN B), centroid, and timeout mul
        m.put(obj_datum + 1u * 0x100u + 0xecu, 0x7fc00101u);
        m.put(actors_data + 1u * 0x888u + 0x18u, 0x22220002u); // actor 1 also a unit
        m.put(obj_datum + 2u * 0x100u + 0xecu, 0x7fc00201u);   // distinct NaN B -> tests add_health_xmm0 order
        m.put(actors_data + 0u * 0x888u + 0x238u, 0x7fc00102u);
        m.put(actors_data + 0u * 0x888u + 0x23cu, 0x7fc00103u);
        m.put(actors_data + 0u * 0x888u + 0x240u, 0x7fc00104u);
        m.put(actors_data + 1u * 0x888u + 0x238u, 0x7fc00202u);
        m.put(actors_data + 1u * 0x888u + 0x23cu, 0x7fc00203u);
        m.put(actors_data + 1u * 0x888u + 0x240u, 0x7fc00204u);
        m.put(zero_vec + 0x00u, 0x7fc00301u);
        m.put(zero_vec + 0x04u, 0x7fc00302u);
        m.put(zero_vec + 0x08u, 0x7fc00303u);
        if (shape == 9u) m.put(game_time + 0x04u, 0x7fc00401u);
    } else if (shape == 10u) {
        // AI disabled mid-loop? No, test empty first_actor list
        m.put(prop + 0x68u, 0xffffffffu);
    } else if (shape == 11u) {
        // Memory faults across multiple regions
        const auto drop = rng() % 7u;
        if (drop == 0u) m.drop(0x52be7cu);
        else if (drop == 1u) m.drop(0x5020a8u);
        else if (drop == 2u) m.drop(actors_data);
        else if (drop == 3u) m.drop(objs_hdr);
        else if (drop == 4u) m.drop(zero_vec);
        else if (drop == 5u) m.drop(scenario);
        else m.drop(game_time);
    } else {
        // Randomized fields
        m.put(prop + 0x08u, std::uint32_t(int(rng() % 7u) - 1) & 0xffffu, 2);
        m.put(prop + 0x2au, (rng() % 4u == 0u) ? 0xffffu : (rng() % 4u), 2);
        m.put(prop + 0x5cu, (rng() % 4u == 0u) ? 0xffffffffu : (700u + rng() % 300u));
        m.put(squads_data + (rng() % 4u) * 0x7cu + 0x24u, std::uint32_t(rng() & 0x30u));
        m.put(actors_data + 1u * 0x888u + 0x86u, rng() % 10u, 2);
    }

    m.put(stack + 0u, 0x22223333u);
    m.put(stack + 4u, prop_handle);
    random_abi(rng, c, stack);
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s,
        [](auto &v) { original::native_frame_misc_reference_20b620(v); },
        [](auto &v, std::uint32_t target) {
            if (target == 0x1ea090u) original::run_1ea090(v);
            else if (target == 0x1e7880u) original::run_1e7880(v);
            else throw std::logic_error("Unexpected 20B620 direct child");
        },
        [](auto &v, std::uint32_t target, std::uint32_t site, bool tail) {
            original::dispatch(v, target, site, tail);
        });
}
void reference(WorldState &s) { original::run_20b620(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_AI_PROP_ACTOR_ROLLUP");
    std::mt19937 rng(0x20b620u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        const auto c = author(rng, n);
        if (!compare(n, c, native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 2u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
