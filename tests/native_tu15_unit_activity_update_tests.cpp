// Validate native TU1.5 unit animation & activity update (DF880) against its
// source body in physics_live_support. Covers missing animation early exit,
// seated vehicle (mode4 flags, flip timer, seat eject threshold, x87 integer
// spill, 1494F0, E8E10), seated biped, parent-other, unseated facing/aim
// normalization (including NaN & dual-NaN scalar SSE), saturated timers,
// activity modes 1/3/other, power active/inactive + child wake, and faults.
#include "native_tu15_frame_misc_harness.hpp"
#include "gameplay/units/native_tu15_unit_activity_update.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_unit_activity_update_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;

static std::uint32_t ret_bytes_for(std::uint32_t target) {
    switch (target) {
    case 0xe52d0u: case 0xe58d0u: case 0x1494f0u: case 0xe8e10u:
    case 0x1edda0u: case 0xe3440u: case 0xe8d80u:
        return 4u;
    case 0xe2720u: case 0xdeae0u: case 0xe61e0u: case 0xe6620u:
    case 0xe69a0u: case 0xb7e50u: case 0x113d30u:
        return 8u;
    case 0xe4a40u:
        return 12u;
    default:
        return 0u;
    }
}

static thread_local std::uint32_t g_bcf70_parent = 0xffffffffu;
static thread_local std::uint32_t g_30bd0_len_bits = 0x3f800000u;
static thread_local std::uint32_t g_e65a0_ret = 0u;
static thread_local std::uint32_t g_116520_ret = 0u;
static thread_local std::uint32_t g_1494f0_ret = 5u;

static void stub(WorldState &s, std::uint32_t target) {
    const auto args_bytes = ret_bytes_for(target);
    std::uint64_t ch = entry_hash(s, target);
    for (std::uint32_t off = 4u; off <= args_bytes; off += 4u)
        ch = mix(ch, r(s.memory, s.gp[4] + off, 4));
    if (target == 0xe52d0u) {
        // Observe initialized control block [ESP+0x1c..+0x24] (relative to pre-call ESP, i.e., +8..+10 past ret+arg)
        ch = mix(ch, r(s.memory, s.gp[4] + 0x20u, 4));
        ch = mix(ch, r(s.memory, s.gp[4] + 0x24u, 4));
        ch = mix(ch, r(s.memory, s.gp[4] + 0x28u, 4));
    } else if (target == 0xe2720u) {
        // Observe local 0x84/0x86 initialized to 0xffff (at SP + 4 + 0x84 = SP + 0x88)
        ch = mix(ch, r(s.memory, s.gp[4] + 0x88u, 4));
    }
    log_call(ch);

    std::uint32_t h = static_cast<std::uint32_t>(ch ^ (ch >> 32u));
    s.gp[0] = h;
    s.gp[1] = h ^ 0x13579bdfu;
    s.gp[2] = h ^ 0x2468ace0u;
    if (target == 0xbcf70u) s.gp[0] = g_bcf70_parent;
    else if (target == 0x30bd0u) s.xmm[0] = _mm_set_ss(f(g_30bd0_len_bits));
    else if (target == 0xe65a0u) s.gp[0] = (h & 0xffffff00u) | (g_e65a0_ret & 0xffu);
    else if (target == 0x116520u) s.gp[0] = (h & 0xffffff00u) | (g_116520_ret & 0xffu);
    else if (target == 0x1494f0u) s.gp[0] = g_1494f0_ret;
    else if (target == 0xe52d0u || target == 0xe2720u || target == 0xe4a40u ||
             target == 0xe3440u || target == 0xe61e0u || target == 0xe8d80u ||
             target == 0x113d30u || target == 0xdf820u) {
        s.gp[0] = (h & 0xffffff00u) | (h & 1u);
    }
    s.flags.logic(h, 4);
    s.pop();
    s.gp[4] += args_bytes;
}

static void run_bcf70(WorldState &s) { stub(s, 0xbcf70u); }
static void run_e52d0(WorldState &s) { stub(s, 0xe52d0u); }
static void run_e7e80(WorldState &s) { stub(s, 0xe7e80u); }
static void run_e58d0(WorldState &s) { stub(s, 0xe58d0u); }
static void run_e5c50(WorldState &s) { stub(s, 0xe5c50u); }
static void run_1494f0(WorldState &s) { stub(s, 0x1494f0u); }
static void run_e8e10(WorldState &s) { stub(s, 0xe8e10u); }
static void run_30bd0(WorldState &s) { stub(s, 0x30bd0u); }
static void run_df820(WorldState &s) { stub(s, 0xdf820u); }
static void run_e2720(WorldState &s) { stub(s, 0xe2720u); }
static void run_deae0(WorldState &s) { stub(s, 0xdeae0u); }
static void run_1edda0(WorldState &s) { stub(s, 0x1edda0u); }
static void run_e4a40(WorldState &s) { stub(s, 0xe4a40u); }
static void run_e3440(WorldState &s) { stub(s, 0xe3440u); }
static void run_e61e0(WorldState &s) { stub(s, 0xe61e0u); }
static void run_e65a0(WorldState &s) { stub(s, 0xe65a0u); }
static void run_e6620(WorldState &s) { stub(s, 0xe6620u); }
static void run_e69a0(WorldState &s) { stub(s, 0xe69a0u); }
static void run_e6b30(WorldState &s) { stub(s, 0xe6b30u); }
static void run_e71a0(WorldState &s) { stub(s, 0xe71a0u); }
static void run_e06e0(WorldState &s) { stub(s, 0xe06e0u); }
static void run_b7e50(WorldState &s) { stub(s, 0xb7e50u); }
static void run_113d30(WorldState &s) { stub(s, 0x113d30u); }

static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t, bool) {
    if (target != 0x116520u && target != 0xbda50u && target != 0xe8d80u)
        throw std::logic_error("unexpected dispatched target in DF880 test");
    stub(s, target);
}

#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
constexpr std::uint32_t obj_hdr_mem = 0x10200000u;
constexpr std::uint32_t obj_dat_mem = 0x10201000u;
constexpr std::uint32_t tag_inst_mem = 0x10210000u;
constexpr std::uint32_t unit_mem = 0x10220000u;
constexpr std::uint32_t parent_mem = 0x10222000u;
constexpr std::uint32_t tag_def_mem = 0x10230000u;
constexpr std::uint32_t parent_tag_def_mem = 0x10232000u;
constexpr std::uint32_t seats_mem = 0x10234000u;
constexpr std::uint32_t game_state_mem = 0x10240000u;
constexpr std::uint32_t game_time_mem = 0x10241000u;
constexpr std::uint32_t def_aim_mem = 0x10242000u;
constexpr std::uint32_t def_facing_mem = 0x10243000u;

Case author(std::mt19937 &rng, unsigned index) {
    Case c;
    auto &m = c.memory;
    const auto shape = index % 26u;
    const auto stack = 0x20030000u + std::uint32_t(rng() % 16u) * 4u;

    for (auto at = stack - 0x200u; at < stack + 0x40u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = obj_hdr_mem; at < obj_hdr_mem + 0x60u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = obj_dat_mem; at < obj_dat_mem + 0x200u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = tag_inst_mem; at < tag_inst_mem + 0x200u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = unit_mem; at < unit_mem + 0x500u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = parent_mem; at < parent_mem + 0x500u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = tag_def_mem; at < tag_def_mem + 0x300u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = parent_tag_def_mem; at < parent_tag_def_mem + 0x300u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = seats_mem; at < seats_mem + 0x400u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = game_state_mem; at < game_state_mem + 0x40u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = game_time_mem; at < game_time_mem + 0x40u; at += 4u) m.put(at, std::uint32_t(rng()));

    // Global pointers & float constants
    m.put(0x4ecbd0u, obj_hdr_mem);
    m.put(obj_hdr_mem + 0x44u, obj_dat_mem);
    m.put(0x4f0414u, tag_inst_mem);
    m.put(0x4f3218u, game_state_mem);
    m.put(0x51df54u, game_time_mem);
    m.put(0x46a0e8u, 0u);
    m.put(0x46a234u, u(0.5f));
    m.put(0x46a560u, u(0.01f));
    m.put(0x474d04u, def_aim_mem);
    m.put(0x474d08u, def_facing_mem);
    m.put(def_aim_mem + 0u, u(1.0f));
    m.put(def_aim_mem + 4u, u(0.0f));
    m.put(def_aim_mem + 8u, u(0.0f));
    m.put(def_facing_mem + 0u, u(0.0f));
    m.put(def_facing_mem + 4u, u(1.0f));
    m.put(def_facing_mem + 8u, u(0.0f));

    const std::uint32_t unit_idx = 1u + (rng() % 3u);
    const std::uint32_t unit_handle = 0x12340000u | unit_idx;
    const std::uint32_t parent_idx = 5u + (rng() % 3u);
    const std::uint32_t parent_handle = 0x56780000u | parent_idx;
    const std::uint32_t unit_tag_idx = 1u + (rng() % 3u);
    const std::uint32_t parent_tag_idx = 5u + (rng() % 3u);

    m.put(obj_dat_mem + unit_idx * 12u + 8u, unit_mem);
    m.put(obj_dat_mem + parent_idx * 12u + 8u, parent_mem);
    m.put(tag_inst_mem + unit_tag_idx * 16u + 8u, tag_def_mem);
    m.put(tag_inst_mem + parent_tag_idx * 16u + 8u, parent_tag_def_mem);

    m.put(unit_mem + 0x00u, 0xaaaa0000u | unit_tag_idx);
    m.put(unit_mem + 0x14u, parent_handle);
    m.put(unit_mem + 0xb4u, 0x00010002u); // valid anim handle
    m.put(unit_mem + 0xc1u, 1u, 1);
    m.put(unit_mem + 0xd4u, 0x00020003u);
    m.put(unit_mem + 0x10au, 0x04u, 1);
    m.put(unit_mem + 0x12au, 0x0040u, 2); // motor offset = +0x40 inside unit
    m.put(unit_mem + 0x1b0u, u(0.5f));
    m.put(unit_mem + 0x1b4u, u(0.5f));
    m.put(unit_mem + 0x1b8u, u(0.5f));
    m.put(unit_mem + 0x1fcu, 1u, 2); // seat 1
    m.put(unit_mem + 0x348u, 3u, 1);
    m.put(unit_mem + 0x34cu, 0u, 2);
    m.put(unit_mem + 0x399u, 10u, 1);
    m.put(unit_mem + 0x39au, 20u, 1);
    m.put(unit_mem + 0x3dcu, 0u, 1);

    m.put(parent_mem + 0x00u, 0xbbbb0000u | parent_tag_idx);
    m.put(parent_mem + 0x10au, 0x04u, 1);
    m.put(parent_mem + 0x34bu, 20u, 1);
    m.put(parent_tag_def_mem + 0x1ccu, seats_mem);
    m.put(seats_mem + 1u * 0xb0u + 0x20u, u(2.5f));

    m.put(tag_def_mem + 0x264u, 0u);
    m.put(game_state_mem + 0x0cu, 1u, 1);
    m.put(game_time_mem + 0x02u, 30u, 2);
    m.put(game_time_mem + 0x08u, 12345u);

    // Defaults for stub behavior
    original::g_bcf70_parent = 0xffffffffu;
    original::g_30bd0_len_bits = u(1.0f);
    original::g_e65a0_ret = 0u;
    original::g_116520_ret = 1u;
    original::g_1494f0_ret = 5u;

    // Shape dispatch covering ALL 50 branches + special floats + aliasing + faults
    if (shape == 0u) {
        m.put(unit_mem + 0xb4u, 0xffffffffu); // anim_missing
    } else if (shape == 1u) {
        // Vehicle parent, act == 6, mode4_a skip (mode == 4), mode4_b skip
        original::g_bcf70_parent = parent_handle;
        m.put(obj_dat_mem + parent_idx * 12u + 3u, 1u, 1);
        m.put(unit_mem + 0x3dcu, 6u, 1);
        m.put(game_state_mem + 0x0cu, 4u, 1);
    } else if (shape == 2u) {
        // Vehicle parent, act != 6, mode != 4, flip == 0
        original::g_bcf70_parent = parent_handle;
        m.put(obj_dat_mem + parent_idx * 12u + 3u, 1u, 1);
        m.put(parent_mem + 0x34bu, 0u, 1);
    } else if (shape == 3u) {
        // Vehicle parent, flip > 0, seat == -1, flip <= thresh
        original::g_bcf70_parent = parent_handle;
        m.put(obj_dat_mem + parent_idx * 12u + 3u, 1u, 1);
        m.put(unit_mem + 0x1fcu, 0xffffu, 2);
        m.put(parent_mem + 0x34bu, 10u, 1); // thresh = int(30 * 0.5) = 15 >= 10
    } else if (shape == 4u) {
        // Vehicle parent, flip > 0, valid seat, eject_time > 0, flip > thresh -> E8E10
        original::g_bcf70_parent = parent_handle;
        m.put(obj_dat_mem + parent_idx * 12u + 3u, 1u, 1);
        m.put(parent_mem + 0x34bu, 25u, 1);
        original::g_1494f0_ret = 10u;
    } else if (shape == 5u) {
        // Vehicle parent, valid seat, eject_time <= 0 (or NaN), flip > thresh
        original::g_bcf70_parent = parent_handle;
        m.put(obj_dat_mem + parent_idx * 12u + 3u, 1u, 1);
        m.put(seats_mem + 1u * 0xb0u + 0x20u, (rng() % 2u) ? u(-1.0f) : 0x7fc00001u);
        m.put(parent_mem + 0x34bu, 40u, 1);
    } else if (shape == 6u) {
        // Biped parent (type == 0), both bit2=1 and bit2=0 on parent
        original::g_bcf70_parent = parent_handle;
        m.put(obj_dat_mem + parent_idx * 12u + 3u, 0u, 1);
        m.put(parent_mem + 0x10au, (rng() % 2u) ? 0x04u : 0x00u, 1);
    } else if (shape == 7u) {
        // Other parent (type == 2)
        original::g_bcf70_parent = parent_handle;
        m.put(obj_dat_mem + parent_idx * 12u + 3u, 2u, 1);
    } else if (shape == 8u) {
        // Free unit: bit2=1 -> facing reset -> facing_degenerate (0.0f), aim below min, timers saturated (0x7f)
        m.put(unit_mem + 0x10au, 0x04u, 1);
        original::g_30bd0_len_bits = (rng() % 2u) ? 0u : 0x80000000u; // +0.0 / -0.0
        m.put(unit_mem + 0x1b0u, u(0.01f));
        m.put(unit_mem + 0x1b4u, u(0.01f));
        m.put(unit_mem + 0x1b8u, u(0.01f));
        m.put(unit_mem + 0x399u, 0x7fu, 1);
        m.put(unit_mem + 0x39au, 0x7fu, 1);
        m.put(unit_mem + 0x3dcu, 1u, 1);
        original::g_e65a0_ret = 1u; // mode1_e65a0_nz
    } else if (shape == 9u) {
        // Free unit: bit2=0, act == 2 (skip facing reset), triggers released, mode == 1 -> crouch valid
        m.put(unit_mem + 0x10au, 0x00u, 1);
        m.put(unit_mem + 0x3dcu, 2u, 1);
        m.put(unit_mem + 0x348u, 0u, 1);
    } else if (shape == 10u) {
        // Free unit: bit2=0, act != 2, tag_def bit3=1 (skip facing reset), mode == 1 -> crouch valid
        m.put(unit_mem + 0x10au, 0x00u, 1);
        m.put(unit_mem + 0x3dcu, 1u, 1);
        m.put(tag_def_mem + 0x264u, 0x08u);
        m.put(unit_mem + 0x34cu, 5u, 2); // mode1_crouch_valid
    } else if (shape == 11u) {
        // Free unit: bit2=0, act != 2, tag_def bit3=0 -> facing reset -> facing_valid (NaN or positive), mode == 1 -> crouch=-1, bit1=1 -> e6b30
        m.put(unit_mem + 0x10au, 0x00u, 1);
        m.put(unit_mem + 0x3dcu, 1u, 1);
        original::g_30bd0_len_bits = (rng() % 2u) ? u(2.0f) : 0x7fc00007u;
        m.put(unit_mem + 0x34cu, 0xffffu, 2);
        m.put(unit_mem + 0x348u, 0x02u, 1); // mode1_bit1_set
    } else if (shape == 12u) {
        // Free unit: mode == 1, crouch == -1, bit1 == 0 (mode1_bit1_clear)
        m.put(unit_mem + 0x3dcu, 1u, 1);
        m.put(unit_mem + 0x34cu, 0xffffu, 2);
        m.put(unit_mem + 0x348u, 0x00u, 1);
    } else if (shape == 13u) {
        // Free unit: mode == 3 (e3440 + e61e0); test t0=0x7e (126 -> increments to 127) and 0x80 (-128 -> -127)
        m.put(unit_mem + 0x3dcu, 3u, 1);
        m.put(unit_mem + 0x399u, (rng() % 2u) ? 0x7eu : 0x80u, 1);
        m.put(unit_mem + 0x39au, (rng() % 2u) ? 0x7eu : 0x80u, 1);
    } else if (shape == 14u) {
        // Free unit: mode == 4 (mode_other)
        m.put(unit_mem + 0x3dcu, 4u, 1);
    } else if (shape == 15u) {
        // Power tail: bit2=1, c1 bit0=1, 116520 returns 0 -> clears control_bits &= 0xfc
        m.put(unit_mem + 0x10au, 0x04u, 1);
        m.put(unit_mem + 0xc1u, 0x01u, 1);
        original::g_116520_ret = 0u;
    } else if (shape == 16u) {
        // Power tail: bit2=1, c1 bit0=0 -> inactive power, child_d4 == -1
        m.put(unit_mem + 0x10au, 0x04u, 1);
        m.put(unit_mem + 0xc1u, 0x00u, 1);
        m.put(unit_mem + 0xd4u, 0xffffffffu);
    } else if (shape == 17u) {
        // Power tail: bit2=0 -> inactive power, child_d4 valid -> calls b7e50
        m.put(unit_mem + 0x10au, 0x00u, 1);
        m.put(unit_mem + 0xd4u, 0x00120034u);
    } else if (shape == 18u || shape == 19u) {
        // Dual-NaN payloads & special floats on aim vector + seat scale!
        std::mt19937_64 fp_rng(rng());
        m.put(unit_mem + 0x1b0u, (shape == 18u) ? 0x7fc00101u : special_float(fp_rng));
        m.put(unit_mem + 0x1b4u, (shape == 18u) ? 0x7fc00202u : special_float(fp_rng));
        m.put(unit_mem + 0x1b8u, (shape == 18u) ? 0x7fc00303u : special_float(fp_rng));
        m.put(0x46a234u, (shape == 18u) ? 0x7fc00404u : special_float(fp_rng));
        if (shape == 19u) {
            original::g_bcf70_parent = parent_handle;
            m.put(obj_dat_mem + parent_idx * 12u + 3u, 1u, 1);
        }
    } else if (shape == 20u) {
        // Large seat scale -> x87 integer_spill overflow sets status IE flag!
        original::g_bcf70_parent = parent_handle;
        m.put(obj_dat_mem + parent_idx * 12u + 3u, 1u, 1);
        m.put(0x46a234u, u(1e20f));
        m.put(game_time_mem + 0x02u, 0x7fffu, 2);
    } else if (shape == 21u) {
        // Negative tick_rate (tests sign-extend of 16-bit tick rate)
        original::g_bcf70_parent = parent_handle;
        m.put(obj_dat_mem + parent_idx * 12u + 3u, 1u, 1);
        m.put(game_time_mem + 0x02u, 0xfffeu, 2);
    } else if (shape == 22u) {
        // Non-empty initial x87 stack (depths 1..7) on vehicle path
        original::g_bcf70_parent = parent_handle;
        m.put(obj_dat_mem + parent_idx * 12u + 3u, 1u, 1);
        c.abi.x87_depth = 1u + (rng() % 7u);
        for (unsigned k = 0; k < c.abi.x87_depth; ++k)
            c.abi.x87[k] = static_cast<long double>(k + 1u) * 0.5L;
    } else if (shape == 23u) {
        // Memory faults at diverse sites
        const auto pick = rng() % 5u;
        if (pick == 0u) m.drop(0x4ecbd0u);
        else if (pick == 1u) m.drop(unit_mem + 0xb4u);
        else if (pick == 2u) m.drop(0x46a560u);
        else if (pick == 3u) m.drop(game_time_mem);
        else m.drop(tag_def_mem + 0x264u);
    } else {
        // Randomized combinations
        if (rng() % 2u) {
            original::g_bcf70_parent = parent_handle;
            m.put(obj_dat_mem + parent_idx * 12u + 3u, rng() % 3u, 1);
        }
        m.put(unit_mem + 0x10au, std::uint32_t(rng() & 0xffu), 1);
        m.put(unit_mem + 0xc1u, std::uint32_t(rng() & 0xffu), 1);
        m.put(unit_mem + 0x348u, std::uint32_t(rng() & 0xffu), 1);
        m.put(unit_mem + 0x3dcu, rng() % 7u, 1);
        original::g_e65a0_ret = rng() % 2u;
        original::g_116520_ret = rng() % 2u;
    }

    const auto saved_depth = c.abi.x87_depth;
    const auto saved_x87 = c.abi.x87;
    random_abi(rng, c, stack);
    if (saved_depth != 0u) {
        c.abi.x87_depth = saved_depth;
        c.abi.x87 = saved_x87;
    }
    m.put(stack + 0x00u, 0xcafebabeu);
    m.put(stack + 0x04u, unit_handle);
    return c;
}

void reference(WorldState &s) { original::run_df880(s); }

bool native(WorldState &s) {
    return owner::bridge(
        s,
        [](auto &v) { original::native_frame_misc_reference_df880(v); },
        [](auto &v, std::uint32_t target, std::uint32_t site) {
            original::dispatch(v, target, site, false);
        },
        [](auto &v, std::uint32_t target) {
            switch (target) {
            case 0xbcf70u: original::run_bcf70(v); break;
            case 0xe52d0u: original::run_e52d0(v); break;
            case 0xe7e80u: original::run_e7e80(v); break;
            case 0xe58d0u: original::run_e58d0(v); break;
            case 0xe5c50u: original::run_e5c50(v); break;
            case 0x1494f0u: original::run_1494f0(v); break;
            case 0xe8e10u: original::run_e8e10(v); break;
            case 0x30bd0u: original::run_30bd0(v); break;
            case 0xdf820u: original::run_df820(v); break;
            case 0xe2720u: original::run_e2720(v); break;
            case 0xdeae0u: original::run_deae0(v); break;
            case 0x1edda0u: original::run_1edda0(v); break;
            case 0xe4a40u: original::run_e4a40(v); break;
            case 0xe3440u: original::run_e3440(v); break;
            case 0xe61e0u: original::run_e61e0(v); break;
            case 0xe65a0u: original::run_e65a0(v); break;
            case 0xe6620u: original::run_e6620(v); break;
            case 0xe69a0u: original::run_e69a0(v); break;
            case 0xe6b30u: original::run_e6b30(v); break;
            case 0xe71a0u: original::run_e71a0(v); break;
            case 0xe06e0u: original::run_e06e0(v); break;
            case 0xb7e50u: original::run_b7e50(v); break;
            case 0x113d30u: original::run_113d30(v); break;
            default: throw std::logic_error("unexpected DF880 direct child");
            }
        });
}
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_UNIT_ACTIVITY_UPDATE");
    std::mt19937 rng(0xdf880u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
