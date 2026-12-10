// Validate native TU1.5 AI clump order propagation and transition update
// (20ACC0) against its source body in source_ai_frame. Covers null handle,
// forced order overwrite vs keep-existing squad flag, script dispatch (211690),
// pending/timed transitions (29A9E0, 20B0F0, 213D30), self-recursive child
// clumps, sibling loops, prop propagation (20AEA0), and memory faults.
#include "campaign/ai/native_tu15_ai_clump_order_update.hpp"
#include "native_tu15_frame_misc_harness.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_ai_clump_order_update_detail;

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
    else if ((policy & 2u) != 0u) delay = 15u;
    else if ((policy & 4u) != 0u) zone = 0xffffu;
    else if ((policy & 8u) != 0u) delay = 0xfffcu; // negative int16 delay -> nonpositive, apply immediately!
    w(s.memory, s.observe, 0x29a9e1u, out_delay, 2, delay);
    w(s.memory, s.observe, 0x29a9e2u, out_zone, 2, zone);
    s.gp[0] = (h & 0xffff0000u) | ret_ord;
    s.gp[1] = h ^ 0x11223344u;
    s.gp[2] = h ^ 0x55667788u;
    s.flags.logic(s.gp[0], 4);
    s.pop();
    s.gp[4] += 16u;
}

static void run_213d30(WorldState &s) {
    std::uint64_t ch = entry_hash(s, 0x213d30u);
    for (std::uint32_t off = 4u; off <= 24u; off += 4u)
        ch = mix(ch, r(s.memory, s.gp[4] + off, 4));
    log_call(ch);
    const std::uint32_t h = static_cast<std::uint32_t>(ch ^ (ch >> 32u));
    s.gp[0] = h;
    s.gp[1] = h ^ 0x22334455u;
    s.gp[2] = h ^ 0x66778899u;
    s.flags.logic(h, 4);
    s.pop();
    s.gp[4] += 24u;
}

static void run_20aea0(WorldState &s) {
    std::uint64_t ch = entry_hash(s, 0x20aea0u);
    ch = mix(ch, r(s.memory, s.gp[4] + 4u, 4));
    log_call(ch);
    const std::uint32_t h = static_cast<std::uint32_t>(ch ^ (ch >> 32u));
    s.gp[0] = h;
    s.gp[1] = h ^ 0x33445566u;
    s.gp[2] = h ^ 0x778899aau;
    s.flags.logic(h, 4);
    s.pop();
    s.gp[4] += 4u;
}

static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    if (tail) throw std::logic_error("Unexpected tail dispatch in 20ACC0");
    if (target == 0x211690u && site == 0x20ad92u) {
        std::uint64_t ch = entry_hash(s, target);
        ch = mix(ch, r(s.memory, s.gp[4] + 4u, 4));
        ch = mix(ch, r(s.memory, s.gp[4] + 8u, 4));
        log_call(ch);
        const std::uint32_t h = static_cast<std::uint32_t>(ch ^ (ch >> 32u));
        s.gp[0] = h;
        s.gp[1] = h ^ 0xaaaabbbbu;
        s.gp[2] = h ^ 0xccccddddu;
        s.flags.logic(h, 4);
        s.pop();
        s.gp[4] += 8u;
        return;
    }
    if (target == 0x20b0f0u && site == 0x20ae77u) {
        std::uint64_t ch = entry_hash(s, target);
        ch = mix(ch, r(s.memory, s.gp[4] + 4u, 4));
        log_call(ch);
        const std::uint32_t h = static_cast<std::uint32_t>(ch ^ (ch >> 32u));
        s.gp[0] = h;
        s.gp[1] = h ^ 0x12345678u;
        s.gp[2] = h ^ 0x87654321u;
        s.flags.logic(h, 4);
        s.pop();
        s.gp[4] += 4u;
        return;
    }
    throw std::logic_error("Unexpected 20ACC0 dispatched child");
}

#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
constexpr std::uint32_t clumps_hdr = 0x10100000u;
constexpr std::uint32_t clumps_data = 0x10101000u;
constexpr std::uint32_t props_hdr = 0x10110000u;
constexpr std::uint32_t props_data = 0x10111000u;
constexpr std::uint32_t scenario = 0x10120000u;
constexpr std::uint32_t squads_data = 0x10121000u;
constexpr std::uint32_t orders_data = 0x10122000u;
constexpr std::uint32_t game_time = 0x10130000u;

Case author(std::mt19937 &rng, unsigned index) {
    Case c;
    auto &m = c.memory;
    const auto shape = index % 16u;
    const auto stack = 0x20030000u + std::uint32_t(rng() % 16u) * 4u;

    for (auto at = stack - 0x240u; at < stack + 0x40u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = clumps_hdr; at < clumps_hdr + 0x60u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = clumps_data; at < clumps_data + 0x38u * 6u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = props_hdr; at < props_hdr + 0x60u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = props_data; at < props_data + 0x98u * 6u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = scenario; at < scenario + 0x260u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = squads_data; at < squads_data + 0x7cu * 5u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = orders_data; at < orders_data + 0x28u * 5u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = game_time; at < game_time + 0x20u; at += 4u) m.put(at, std::uint32_t(rng()));

    m.put(0x52be80u, clumps_hdr);
    m.put(clumps_hdr + 0x44u, clumps_data);
    m.put(0x52be7cu, props_hdr);
    m.put(props_hdr + 0x44u, props_data);
    m.put(0x4ecc20u, scenario);
    m.put(scenario + 0x1bcu, orders_data);
    m.put(scenario + 0x244u, squads_data);
    m.put(0x51df54u, game_time);
    m.put(0x50ef04u, 0u);
    m.put(game_time + 0x08u, 1234u);

    for (std::uint32_t k = 0; k < 5u; ++k) {
        m.put(squads_data + k * 0x7cu + 0x24u, (k == 1u) ? 0x01u : 0x00u, 1);
        m.put(squads_data + k * 0x7cu + 0x4cu, (k == 3u) ? 0xffffu : k, 2);
        m.put(orders_data + k * 0x28u + 0x24u, 0x9000u + k);
    }

    for (std::uint32_t k = 0; k < 6u; ++k) {
        const std::uint32_t cl = clumps_data + k * 0x38u;
        m.put(cl + 0x04u, 0xffffffffu);
        m.put(cl + 0x08u, 0xffffffffu);
        m.put(cl + 0x0cu, 0xffffffffu);
        m.put(cl + 0x14u, 0u, 2);
        m.put(cl + 0x16u, 1u, 1);
        m.put(cl + 0x18u, 0u);
        m.put(cl + 0x1cu, 0xffffu, 2);
        m.put(cl + 0x1eu, 0u, 2);
        m.put(cl + 0x20u, 1u, 2);
    }
    for (std::uint32_t k = 0; k < 6u; ++k) {
        m.put(props_data + k * 0x98u + 0x74u, 0xffffu, 2);
    }

    std::uint32_t root = 0x11000000u;
    std::uint32_t forced = 0xffffffffu;
    std::uint32_t custom_policy = 0u;
    bool override_policy = false;

    if (shape == 0u) {
        root = 0xffffffffu;
    } else if (shape == 1u) {
        // Forced order overwrites inactive clump & calls 211690, recurses child 1, props 0->1, sibling 2
        forced = 0x00000002u;
        m.put(clumps_data + 0u * 0x38u + 0x16u, 0u, 1);
        m.put(clumps_data + 0u * 0x38u + 0x04u, 0x22000001u);
        m.put(clumps_data + 0u * 0x38u + 0x08u, 0x33000000u);
        m.put(props_data + 0u * 0x98u + 0x74u, 1u, 2);
        m.put(clumps_data + 0u * 0x38u + 0x0cu, 0x44000002u);
    } else if (shape == 2u) {
        // Forced order with cur_order == -1 -> overwrites; forced order == 3 has entry_idx == -1
        forced = 0x00000003u;
        m.put(clumps_data + 0u * 0x38u + 0x14u, 0xffffu, 2);
    } else if (shape == 3u) {
        // Forced order with low16 == 0xffff (high16 nonzero -> forced != -1, but word == -1) -> skip script
        forced = 0x1234ffffu;
        m.put(clumps_data + 0u * 0x38u + 0x16u, 0u, 1);
    } else if (shape == 4u) {
        // Forced order where cur squad keeps order (squad 1 has bit 0 set) -> falls through to eval!
        forced = 0x00000002u;
        m.put(clumps_data + 0u * 0x38u + 0x14u, 1u, 2);
    } else if (shape == 5u) {
        // Forced order where cur squad allows overwrite (squad 0 has bit 0 clear) -> overwrites & calls 211690
        forced = 0x00000002u;
        m.put(clumps_data + 0u * 0x38u + 0x14u, 0u, 2);
    } else if (shape == 6u) {
        // Eval: inactive -> skip; sibling has active=1, cur_order=-1 -> skip
        m.put(clumps_data + 0u * 0x38u + 0x16u, 0u, 1);
        m.put(clumps_data + 0u * 0x38u + 0x0cu, 0x22000001u);
        m.put(clumps_data + 1u * 0x38u + 0x14u, 0xffffu, 2);
    } else if (shape == 7u) {
        // Eval: pending == -1 -> 29a9e0 returns 0xffff (invalid)
        custom_policy = 1u;
        override_policy = true;
    } else if (shape == 8u) {
        // Eval: pending == -1 -> 29a9e0 returns valid order + delay > 0 -> schedules pending
        custom_policy = 2u;
        override_policy = true;
    } else if (shape == 9u) {
        // Eval: pending == -1 -> 29a9e0 returns valid order + delay <= 0 (0 or -4) + valid zone -> 20b0f0 + 213d30
        custom_policy = ((index / 16u) % 2u == 0u) ? 0u : 8u;
        override_policy = true;
    } else if (shape == 10u) {
        // Eval: pending == -1 -> 29a9e0 returns valid order + delay == 0 + zone == -1 -> 20b0f0 only
        custom_policy = 4u;
        override_policy = true;
    } else if (shape == 11u) {
        // Eval: pending valid + timer > 0 -> wait; sibling has pending valid + timer <= 0 -> apply!
        m.put(clumps_data + 0u * 0x38u + 0x1cu, 2u, 2);
        m.put(clumps_data + 0u * 0x38u + 0x1eu, 5u, 2);
        m.put(clumps_data + 0u * 0x38u + 0x0cu, 0x22000001u);
        m.put(clumps_data + 1u * 0x38u + 0x1cu, 2u, 2);
        m.put(clumps_data + 1u * 0x38u + 0x1eu, 0u, 2);
        m.put(clumps_data + 1u * 0x38u + 0x20u, 2u, 2);
    } else if (shape == 12u) {
        // Memory faults
        forced = (rng() % 2u) ? 2u : 0xffffffffu;
        m.put(clumps_data + 0u * 0x38u + 0x08u, 0x33000000u);
        const auto drop = rng() % 6u;
        if (drop == 0u) m.drop(0x52be80u);
        else if (drop == 1u) m.drop(clumps_data);
        else if (drop == 2u) m.drop(0x4ecc20u);
        else if (drop == 3u) m.drop(0x51df54u);
        else if (drop == 4u) m.drop(0x52be7cu);
        else m.drop(orders_data);
    } else {
        // Randomized tree + modes
        forced = (rng() % 3u == 0u) ? 0xffffffffu : (rng() % 4u);
        custom_policy = (rng() % 4u == 0u) ? 1u : ((rng() % 4u == 1u) ? 2u : ((rng() % 4u == 2u) ? 4u : 0u));
        override_policy = true;
        if (rng() % 2u) m.put(clumps_data + 0u * 0x38u + 0x04u, (std::uint32_t(rng()) << 16u) | 1u);
        if (rng() % 2u) m.put(clumps_data + 0u * 0x38u + 0x0cu, (std::uint32_t(rng()) << 16u) | 2u);
        for (std::uint32_t k = 0; k < 4u; ++k) {
            const std::uint32_t cl = clumps_data + k * 0x38u;
            m.put(cl + 0x14u, (rng() % 4u == 0u) ? 0xffffu : (rng() % 4u), 2);
            m.put(cl + 0x16u, rng() % 2u, 1);
            m.put(cl + 0x1cu, (rng() % 2u) ? 0xffffu : (rng() % 4u), 2);
            m.put(cl + 0x1eu, std::uint32_t(int(rng() % 6u) - 1) & 0xffffu, 2);
            m.put(cl + 0x20u, (rng() % 3u == 0u) ? 0xffffu : (rng() % 4u), 2);
            if (rng() % 2u) m.put(cl + 0x08u, (std::uint32_t(rng()) << 16u) | (rng() % 4u));
        }
    }

    m.put(stack + 0u, 0x22223333u);
    m.put(stack + 4u, root);
    m.put(stack + 8u, forced);
    random_abi(rng, c, stack);
    if (override_policy) c.policy = custom_policy;
    return c;
}

bool native(WorldState &s);
void chain(WorldState &s) {
    if (!native(s)) original::run_20acc0(s);
}
bool native(WorldState &s) {
    return owner::bridge(s,
        [](auto &v) { original::native_frame_misc_reference_20acc0(v); },
        [](auto &v, std::uint32_t target) {
            switch (target) {
            case 0x20acc0u: chain(v); break;
            case 0x29a9e0u: original::run_29a9e0(v); break;
            case 0x20aea0u: original::run_20aea0(v); break;
            case 0x213d30u: original::run_213d30(v); break;
            default: throw std::logic_error("Unexpected 20ACC0 direct child");
            }
        },
        [](auto &v, std::uint32_t target, std::uint32_t site) {
            original::dispatch(v, target, site, false);
        });
}
void reference(WorldState &s) { original::run_20acc0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_AI_CLUMP_ORDER_UPDATE");
    std::mt19937 rng(0x20acc0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
