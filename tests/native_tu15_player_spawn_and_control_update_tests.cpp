// Validate native TU1.5 player spawn and control update (14FEC0) against its
// source body in physics_live_support. Covers all 4 phases: SP/MP spawn scans,
// Fisher-Yates LCG shuffle & x87 integer_spill respawn timers, root-object
// ancestry walk & null-datum guard, living-unit rep movsd (DF=0/1) control
// dispatch, spectator respawn button state machine, and memory faults.
#include "native_tu15_frame_misc_harness.hpp"
#include "gameplay/multiplayer/native_tu15_player_spawn_and_control_update.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_player_spawn_and_control_update_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }

struct StubConfig {
    bool p1_160780_ret{true};
    bool p2_160780_ret{true};
    unsigned c160780_phase1_limit{16};
    unsigned c160780_calls{0};
    bool r13b300{true};
    bool r13b380{true};
    bool r14fbc0{true};
    bool r166a40{false};
    bool r1656d0{true};
    bool r22c3f0{true};
    bool zero_players_data_in_14f8f0{false};
    std::uint32_t players_arr_addr{0};
} stub_cfg;

static void ret_stub(WorldState &s, std::uint32_t target, std::uint32_t ret_bytes, std::uint32_t ret_al_mask, bool use_al, std::uint8_t al_val) {
    std::uint64_t ch = entry_hash(s, target);
    for (std::uint32_t off = 4u; off <= ret_bytes; off += 4u)
        ch = mix(ch, r(s.memory, s.gp[4] + off, 4));
    log_call(ch);
    const std::uint32_t h = static_cast<std::uint32_t>(ch ^ (ch >> 32u));
    s.gp[0] = use_al ? ((h & ~ret_al_mask) | al_val) : h;
    s.gp[1] ^= 0x11223344u;
    s.gp[2] ^= 0x55667788u;
    s.flags.logic(s.gp[0], 4);
    s.pop();
    s.gp[4] += ret_bytes;
}

static void run_14fdc0(WorldState &s) { ret_stub(s, 0x14fdc0u, 0u, 0u, false, 0u); }
static void run_160780(WorldState &s) {
    const bool ready = (stub_cfg.c160780_calls++ < stub_cfg.c160780_phase1_limit) ? stub_cfg.p1_160780_ret : stub_cfg.p2_160780_ret;
    ret_stub(s, 0x160780u, 0u, 0xffu, true, ready ? 1u : 0u);
}
static void run_151bf0(WorldState &s) { ret_stub(s, 0x151bf0u, 0u, 0u, false, 0u); }
static void run_151da0(WorldState &s) { ret_stub(s, 0x151da0u, 4u, 0u, false, 0u); }
static void run_1617a0(WorldState &s) { ret_stub(s, 0x1617a0u, 0u, 0u, false, 0u); }
static void run_13b300(WorldState &s) { ret_stub(s, 0x13b300u, 0u, 0xffu, true, stub_cfg.r13b300 ? 1u : 0u); }
static void run_13b380(WorldState &s) { ret_stub(s, 0x13b380u, 0u, 0xffu, true, stub_cfg.r13b380 ? 1u : 0u); }
static void run_14f8a0(WorldState &s) { ret_stub(s, 0x14f8a0u, 0u, 0u, false, 0u); }
static void run_14f8f0(WorldState &s) {
    if (stub_cfg.zero_players_data_in_14f8f0)
        w(s.memory, s.observe, 0x14f8f1u, stub_cfg.players_arr_addr + 0x44u, 4, 0u);
    ret_stub(s, 0x14f8f0u, 0u, 0u, false, 0u);
}
static void run_14fbc0(WorldState &s) { ret_stub(s, 0x14fbc0u, 0u, 0xffu, true, stub_cfg.r14fbc0 ? 1u : 0u); }
static void run_166a40(WorldState &s) { ret_stub(s, 0x166a40u, 0u, 0xffu, true, stub_cfg.r166a40 ? 1u : 0u); }
static void run_14fb60(WorldState &s) { ret_stub(s, 0x14fb60u, 0u, 0u, false, 0u); }
static void run_1521b0(WorldState &s) { ret_stub(s, 0x1521b0u, 0u, 0u, false, 0u); }
static void run_1eedb0(WorldState &s) { ret_stub(s, 0x1eedb0u, 4u, 0u, false, 0u); }
static void run_1522e0(WorldState &s) { ret_stub(s, 0x1522e0u, 12u, 0u, false, 0u); }
static void run_153070(WorldState &s) { ret_stub(s, 0x153070u, 8u, 0u, false, 0u); }
static void run_153210(WorldState &s) { ret_stub(s, 0x153210u, 0u, 0u, false, 0u); }
static void run_1656d0(WorldState &s) {
    const std::uint32_t out = r(s.memory, s.gp[4] + 4u, 4);
    w(s.memory, s.observe, 0x1656d1u, out, 4, 0x77665544u);
    ret_stub(s, 0x1656d0u, 4u, 0xffu, true, stub_cfg.r1656d0 ? 1u : 0u);
}
static void run_22c3f0(WorldState &s) { ret_stub(s, 0x22c3f0u, 0u, 0xffu, true, stub_cfg.r22c3f0 ? 1u : 0u); }
static void run_22c3a0(WorldState &s) { ret_stub(s, 0x22c3a0u, 0u, 0u, false, 0u); }
static void run_b3630(WorldState &s) { ret_stub(s, 0xb3630u, 0u, 0u, false, 0u); }
static void run_165780(WorldState &s) { ret_stub(s, 0x165780u, 0u, 0u, false, 0u); }

#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
constexpr std::uint32_t players_arr_mem = 0x10200000u;
constexpr std::uint32_t players_bits_mem = 0x10201000u;
constexpr std::uint32_t players_data_mem = 0x10210000u;
constexpr std::uint32_t obj_hdr_mem = 0x10220000u;
constexpr std::uint32_t obj_data_mem = 0x10221000u;
constexpr std::uint32_t obj0_mem = 0x10230000u;
constexpr std::uint32_t obj1_mem = 0x10231000u;
constexpr std::uint32_t opts_mem = 0x10240000u;
constexpr std::uint32_t rng_mem = 0x10241000u;
constexpr std::uint32_t gt_mem = 0x10242000u;
constexpr std::uint32_t gs_mem = 0x10243000u;
constexpr std::uint32_t pcg_mem = 0x10244000u;
constexpr std::uint32_t inputs_mem = 0x10250000u;

Case author(std::mt19937 &rng, unsigned index) {
    Case c;
    auto &m = c.memory;
    const auto shape = index % 30u;
    const auto stack = 0x20070000u + std::uint32_t(rng() % 16u) * 4u;

    for (auto at = stack - 0x140u; at < stack + 0x40u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = players_arr_mem; at < players_arr_mem + 0x60u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = players_bits_mem; at < players_bits_mem + 0x20u; at += 4u) m.put(at, 0u);
    for (auto at = players_data_mem; at < players_data_mem + 0x21cu * 5u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = obj_hdr_mem; at < obj_hdr_mem + 0x60u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = obj_data_mem; at < obj_data_mem + 0x100u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = obj0_mem; at < obj0_mem + 0x160u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = obj1_mem; at < obj1_mem + 0x160u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = opts_mem; at < opts_mem + 0x200u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = rng_mem; at < rng_mem + 0x20u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = gt_mem; at < gt_mem + 0x20u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = gs_mem; at < gs_mem + 0x40u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = pcg_mem; at < pcg_mem + 0x20u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = inputs_mem - 0x80u; at < inputs_mem + 0x240u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = 0x556e00u; at < 0x556e10u; at += 4u) m.put(at, std::uint32_t(rng()));

    // Globals
    m.put(0x4f54f4u, players_arr_mem);
    m.put(0x4ecbd0u, obj_hdr_mem);
    m.put(0x4f3218u, opts_mem);
    m.put(0x4f3cd8u, rng_mem);
    m.put(0x51df54u, gt_mem);
    m.put(0x51df50u, gs_mem);
    m.put(0x4f54f0u, pcg_mem);

    m.put(players_arr_mem + 0x24u, 0x21cu);
    m.put(players_arr_mem + 0x38u, 3u); // count
    m.put(players_arr_mem + 0x44u, players_data_mem);
    m.put(players_arr_mem + 0x48u, players_bits_mem);
    m.put(players_bits_mem, 0b101u); // slots 0 and 2 active (slot 1 clear -> exercises scan!)

    m.put(obj_hdr_mem + 0x44u, obj_data_mem);
    m.put(obj_data_mem + 1u * 12u + 0x08u, obj0_mem);
    m.put(obj_data_mem + 2u * 12u + 0x08u, obj1_mem);
    m.put(obj0_mem + 0x14u, 0xffffffffu); // no parent
    m.put(obj0_mem + 0x2cu, 0x1234u, 2); // valid marker
    m.put(obj0_mem + 0x12cu, 0xffffffffu);
    m.put(obj0_mem + 0x134u, 1u, 1); // controllable
    m.put(obj1_mem + 0x14u, 0xffffffffu);
    m.put(obj1_mem + 0x2cu, 0xffffu, 2); // invalid marker
    m.put(obj1_mem + 0x134u, 0u, 1); // not controllable

    m.put(opts_mem + 0x08u, 2u); // multiplayer
    m.put(opts_mem + 0x0cu, 1u, 1); // submode != 4
    m.put(opts_mem + 0x1bcu, 5u); // 5 sec respawn
    m.put(gt_mem + 0x02u, 30u, 2); // 30 ticks/s
    m.put(gs_mem + 0x06u, 1u, 1);
    m.put(gs_mem + 0x22u, 0u, 1);
    m.put(pcg_mem + 0x06u, 0u, 1);
    m.put(pcg_mem + 0x07u, 0u, 1);

    std::uint32_t arg_inputs = inputs_mem;
    m.put(inputs_mem + 0x08u, 0b111u); // slots 0,1,2 active in input mask
    for (std::uint32_t k = 0; k < 4u; ++k) {
        const std::uint32_t p = players_data_mem + k * 0x21cu;
        m.put(p + 0x00u, static_cast<std::uint16_t>(0x100u + k), 2);
        m.put(p + 0x02u, 0x0001u, 2); // bit 0 set, bit 1 clear
        m.put(p + 0x28u, 0x0001u, 2); // valid word
        m.put(p + 0x2cu, 0xffffffffu); // no live unit
        m.put(p + 0x30u, 0xffffffffu); // no dead unit
        const std::uint32_t inp = inputs_mem + 0x0cu + k * 0x5cu;
        m.put(inp + 0x1cu, 0u, 1);
        m.put(inp + 0x1du, 0u, 1);
    }

    original::stub_cfg = {};
    original::stub_cfg.players_arr_addr = players_arr_mem;

    if (shape == 0u) {
        // Multi-player queue of 3 -> Fisher-Yates shuffle + swap + ready spawn!
        m.put(players_arr_mem + 0x38u, 4u);
        m.put(players_bits_mem, 0b1101u); // slots 0, 2, 3
        original::stub_cfg.c160780_phase1_limit = 3u;
        original::stub_cfg.p1_160780_ret = true;
        original::stub_cfg.p2_160780_ret = true;
    } else if (shape == 1u) {
        // Phase 2 not ready -> respawn timer with x87 integer_spill (slot 0 has bit 3 set, slot 2 has bit 3 clear)!
        m.put(players_data_mem + 0u * 0x21cu + 0x02u, 0x0009u, 2); // bits 0 and 3
        m.put(players_data_mem + 2u * 0x21cu + 0x02u, 0x0001u, 2); // bit 0 only
        original::stub_cfg.c160780_phase1_limit = 2u;
        original::stub_cfg.p1_160780_ret = true;
        original::stub_cfg.p2_160780_ret = false;
    } else if (shape == 2u) {
        // Phase 1 MP submode==4 and MP not_ready -> 151bf0!
        m.put(opts_mem + 0x0cu, 4u, 1);
    } else if (shape == 3u) {
        // Phase 1 MP 160780 returns false -> 151bf0!
        original::stub_cfg.p1_160780_ret = false;
    } else if (shape == 4u) {
        // Phase 1 flag rejections: slot 0 bit1 set, slot 1 bit0 clear, slot 2 has live unit!
        m.put(players_bits_mem, 0b111u);
        m.put(players_data_mem + 0u * 0x21cu + 0x02u, 0x0003u, 2);
        m.put(players_data_mem + 1u * 0x21cu + 0x02u, 0x0000u, 2);
        m.put(players_data_mem + 2u * 0x21cu + 0x2cu, 0x00010001u); // live obj0
    } else if (shape == 5u) {
        // Phase 1 SP mode==1, submode!=4, bit3 set (slot 0) and bit3 clear -> 13b300+13b380+14f8a0 (slot 2)!
        m.put(opts_mem + 0x08u, 1u);
        m.put(players_data_mem + 0u * 0x21cu + 0x02u, 0x0009u, 2);
        m.put(players_data_mem + 2u * 0x21cu + 0x02u, 0x0001u, 2);
    } else if (shape == 6u) {
        // Phase 1 SP submode==4 -> skips SP spawn!
        m.put(opts_mem + 0x08u, 1u);
        m.put(opts_mem + 0x0cu, 4u, 1);
    } else if (shape == 7u) {
        // Phase 1 SP 13b300 fails!
        m.put(opts_mem + 0x08u, 1u);
        original::stub_cfg.r13b300 = false;
    } else if (shape == 8u) {
        // Phase 1 SP 13b380 fails!
        m.put(opts_mem + 0x08u, 1u);
        original::stub_cfg.r13b380 = false;
    } else if (shape == 9u) {
        // Phase 1 other mode (mode == 3) + empty queue!
        m.put(opts_mem + 0x08u, 3u);
    } else if (shape == 10u) {
        // Phase 3: parent chain walk (obj0 -> parent obj1), alive unit, dead unit, marker valid & invalid!
        m.put(players_bits_mem, 0b111u);
        m.put(players_data_mem + 0u * 0x21cu + 0x2cu, 0x00010001u); // alive obj0 -> parent obj1 (marker=0xffff)
        m.put(obj0_mem + 0x14u, 0x00020002u);
        m.put(players_data_mem + 1u * 0x21cu + 0x30u, 0x00010001u); // dead unit -> obj0 -> obj1
        m.put(players_data_mem + 2u * 0x21cu + 0x2cu, 0x00010001u);
    } else if (shape == 11u) {
        // Phase 3 null datum (14f8f0 zeroes players->data, slot 0 active)!
        // Provide salt at 0x0 and mask=0 so Phase 4 finishes cleanly without faulting.
        m.put(players_arr_mem + 0x38u, 2u);
        m.put(players_bits_mem, 1u); // slot 0 active, slot 1 clear -> also hits p1_scan_done!
        m.put(players_data_mem + 0x02u, 0u, 2); // skip phase 1 spawn
        m.put(0x0u, 0x0100u, 2);
        m.put(inputs_mem + 0x08u, 0u);
        original::stub_cfg.zero_players_data_in_14f8f0 = true;
    } else if (shape == 12u) {
        // Phase 4 living unit: inp_1d=1, gs6=1, gs22=0 -> writes ui_flags; ctrl6=0, ctrl7=1, f28 valid -> 14fb60 + DF=0!
        m.put(players_data_mem + 0x2cu, 0x00010001u);
        m.put(inputs_mem + 0x0cu + 0x1du, 1u, 1);
        m.put(pcg_mem + 0x07u, 1u, 1);
    } else if (shape == 13u) {
        // Phase 4 living unit: inp_1d=1, gs6=1, gs22=1, 166a40 returns false -> inverted to 1 -> writes ui_flags!
        // Also tests DF=1 on rep movsd!
        m.put(players_data_mem + 0x2cu, 0x00010001u);
        m.put(inputs_mem + 0x0cu + 0x1du, 1u, 1);
        m.put(gs_mem + 0x22u, 1u, 1);
        original::stub_cfg.r166a40 = false;
    } else if (shape == 14u) {
        // Phase 4 living unit: inp_1d=1, gs6=1, gs22=1, 166a40 returns true -> inverted to 0 -> skips ui_flags!
        // Also ctrl7=1 with player+0x28 == 0xffff -> p4_ctrl7_28_none!
        m.put(players_data_mem + 0x2cu, 0x00010001u);
        m.put(players_data_mem + 0x28u, 0xffffu, 2);
        m.put(inputs_mem + 0x0cu + 0x1du, 1u, 1);
        m.put(gs_mem + 0x22u, 1u, 1);
        original::stub_cfg.r166a40 = true;
        m.put(pcg_mem + 0x07u, 1u, 1);
    } else if (shape == 15u) {
        // Phase 4 living unit: inp_1d=1, gs6=0 -> p4_gs6_zero!
        m.put(players_data_mem + 0x2cu, 0x00010001u);
        m.put(inputs_mem + 0x0cu + 0x1du, 1u, 1);
        m.put(gs_mem + 0x06u, 0u, 1);
    } else if (shape == 16u) {
        // Phase 4 living unit: ctrl6 != 0, unit+0x12c == -1 -> calls 153210!
        m.put(players_data_mem + 0x2cu, 0x00010001u);
        m.put(pcg_mem + 0x06u, 1u, 1);
        m.put(obj0_mem + 0x12cu, 0xffffffffu);
    } else if (shape == 17u) {
        // Phase 4 living unit: ctrl6 != 0, unit+0x12c != -1 -> skips 153210!
        m.put(players_data_mem + 0x2cu, 0x00010001u);
        m.put(pcg_mem + 0x06u, 1u, 1);
        m.put(obj0_mem + 0x12cu, 0x12345678u);
    } else if (shape == 18u) {
        // Phase 4 unit flag 134 bit 0 clear -> falls through to spectator path!
        // Spectator: btn pressed (1c & 2), bit9=0, bit10=1, submode=4 -> b3630!
        m.put(players_data_mem + 0x2cu, 0x00020002u); // obj1 (134 bit 0 = 0)
        m.put(players_data_mem + 0x02u, 0x0401u, 2); // bit 10 set, bit 9 clear
        m.put(inputs_mem + 0x0cu + 0x1cu, 2u, 1);
        m.put(opts_mem + 0x0cu, 4u, 1);
    } else if (shape == 19u) {
        // Spectator: btn pressed, bit9=0, bit10=1, submode!=4 -> 165780!
        m.put(players_data_mem + 0x02u, 0x0401u, 2);
        m.put(inputs_mem + 0x0cu + 0x1cu, 2u, 1);
        m.put(opts_mem + 0x0cu, 1u, 1);
    } else if (shape == 20u) {
        // Spectator: btn pressed, bit9=1 (slot 0) and bit10=0 (slot 2)!
        m.put(players_data_mem + 0u * 0x21cu + 0x02u, 0x0601u, 2); // bit9=1
        m.put(players_data_mem + 2u * 0x21cu + 0x02u, 0x0001u, 2); // bit10=0
        m.put(inputs_mem + 0x0cu + 0u * 0x5cu + 0x1cu, 2u, 1);
        m.put(inputs_mem + 0x0cu + 2u * 0x5cu + 0x1cu, 2u, 1);
    } else if (shape == 21u) {
        // Spectator: btn clear -> clears bit 9, sets bit 10!
        m.put(players_data_mem + 0x02u, 0x0201u, 2);
        m.put(inputs_mem + 0x0cu + 0x1cu, 0u, 1);
    } else if (shape == 22u) {
        // Spectator guards: f28 == 0xffff, 1656d0 fail, 22c3f0 fail!
        m.put(players_data_mem + 0x28u, 0xffffu, 2);
        original::stub_cfg.r1656d0 = (rng() % 2u) != 0u;
        original::stub_cfg.r22c3f0 = false;
    } else if (shape == 23u) {
        // Spectator: 1656d0 fail!
        original::stub_cfg.r1656d0 = false;
    } else if (shape == 24u) {
        // Phase 4: not_in_mask (mask=0) & 14fbc0_fail!
        m.put(inputs_mem + 0x08u, 0b001u); // slot 2 not in mask
        original::stub_cfg.r14fbc0 = false;
    } else if (shape == 25u) {
        // Phase 4: input == 0 (wraparound arg_inputs = 0xfffffff4u, slot 0 -> 0xfffffff4 + 0xc == 0)!
        arg_inputs = 0xfffffff4u;
        m.put(0xfffffffcu, 1u); // active_mask at arg_inputs + 8!
        m.put(players_arr_mem + 0x38u, 1u);
        m.put(players_bits_mem, 1u);
    } else if (shape == 26u) {
        // Empty players DataArray (count == 0)!
        m.put(players_arr_mem + 0x38u, 0u);
    } else if (shape == 27u) {
        // Memory faults at diverse points!
        m.put(players_data_mem + 0x2cu, 0x00010001u);
        const auto pick = rng() % 6u;
        if (pick == 0u) m.drop(players_arr_mem);
        else if (pick == 1u) m.drop(players_data_mem);
        else if (pick == 2u) m.drop(obj_hdr_mem);
        else if (pick == 3u) m.drop(opts_mem);
        else if (pick == 4u) m.drop(inputs_mem);
        else m.drop(pcg_mem);
    } else {
        m.put(players_data_mem + 0x2cu, (rng() % 2u) ? 0x00010001u : 0xffffffffu);
        m.put(opts_mem + 0x08u, 1u + (rng() % 3u));
        original::stub_cfg.p1_160780_ret = (rng() % 2u) != 0u;
        original::stub_cfg.p2_160780_ret = (rng() % 2u) != 0u;
        original::stub_cfg.r1656d0 = (rng() % 2u) != 0u;
        original::stub_cfg.r22c3f0 = (rng() % 2u) != 0u;
    }

    random_abi(rng, c, stack);
    if (shape == 13u) c.abi.eflags |= 0x400u; // force DF=1 on rep movsd!
    if (shape == 12u) c.abi.eflags &= ~0x400u; // force DF=0 on rep movsd!
    m.put(stack + 0x00u, 0xfeedfaceu);
    m.put(stack + 0x04u, arg_inputs);
    return c;
}

void reference(WorldState &s) {
    original::stub_cfg.c160780_calls = 0u;
    original::run_14fec0(s);
}

bool native(WorldState &s) {
    original::stub_cfg.c160780_calls = 0u;
    return owner::bridge(
        s,
        [](auto &v) {
            original::stub_cfg.c160780_calls = 0u;
            original::native_frame_misc_reference_14fec0(v);
        },
        [](auto &v, std::uint32_t target) {
            switch (target) {
            case 0x14fdc0u: original::run_14fdc0(v); break;
            case 0x160780u: original::run_160780(v); break;
            case 0x151bf0u: original::run_151bf0(v); break;
            case 0x151da0u: original::run_151da0(v); break;
            case 0x1617a0u: original::run_1617a0(v); break;
            case 0x13b300u: original::run_13b300(v); break;
            case 0x13b380u: original::run_13b380(v); break;
            case 0x14f8a0u: original::run_14f8a0(v); break;
            case 0x14f8f0u: original::run_14f8f0(v); break;
            case 0x14fbc0u: original::run_14fbc0(v); break;
            case 0x166a40u: original::run_166a40(v); break;
            case 0x14fb60u: original::run_14fb60(v); break;
            case 0x1521b0u: original::run_1521b0(v); break;
            case 0x1eedb0u: original::run_1eedb0(v); break;
            case 0x1522e0u: original::run_1522e0(v); break;
            case 0x153070u: original::run_153070(v); break;
            case 0x153210u: original::run_153210(v); break;
            case 0x1656d0u: original::run_1656d0(v); break;
            case 0x22c3f0u: original::run_22c3f0(v); break;
            case 0x22c3a0u: original::run_22c3a0(v); break;
            case 0xb3630u: original::run_b3630(v); break;
            case 0x165780u: original::run_165780(v); break;
            default: throw std::logic_error("unexpected 14FEC0 direct child");
            }
        });
}
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_PLAYER_SPAWN_AND_CONTROL_UPDATE");
    std::mt19937 rng(0x14fec0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        const auto c = author(rng, n);
        if (!compare(n, c, native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 0u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
