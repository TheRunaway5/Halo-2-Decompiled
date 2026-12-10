// Validate native TU1.5 unit damage-ping state update (E69A0) against its
// source body in physics_live_support. Covers signed 8-bit ping timer &
// duration arithmetic, signed half-duration cancellation for all four action
// string_ids, event emission on first/final tick with null/non-null game state,
// alt-ping animation query (111A20) and heavy/light/other action output paths,
// partial-register preservation, and memory faults.
#include "native_tu15_frame_misc_harness.hpp"
#include "gameplay/units/native_tu15_unit_ping_state_update.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_unit_ping_state_update_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }

static bool alt_anim_result{};

static void run_e72e0(WorldState &s) {
    std::uint64_t ch = entry_hash(s, 0xe72e0u);
    ch = mix(ch, r(s.memory, s.gp[4] + 4u, 4));
    ch = mix(ch, r(s.memory, s.gp[4] + 8u, 4));
    ch = mix(ch, r(s.memory, s.gp[4] + 12u, 4));
    log_call(ch);
    const std::uint32_t h = static_cast<std::uint32_t>(ch ^ (ch >> 32u));
    s.gp[0] = h;
    s.gp[1] = h ^ 0x13579bdfu;
    s.gp[2] = h ^ 0x2468ace0u;
    s.flags.logic(h, 4);
    s.pop();
    s.gp[4] += 12u;
}

static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    if (target != 0x111a20u || tail) throw std::logic_error("unexpected E69A0 dispatch target");
    std::uint64_t ch = entry_hash(s, target);
    ch = mix(ch, site);
    ch = mix(ch, r(s.memory, s.gp[4] + 4u, 4));
    ch = mix(ch, r(s.memory, s.gp[4] + 8u, 4));
    log_call(ch);
    s.gp[0] = (s.gp[0] & 0xffffff00u) | (alt_anim_result ? 1u : 0u);
    s.gp[1] ^= 0x33445566u;
    s.gp[2] ^= 0x778899aau;
    s.flags.logic(s.gp[0], 4);
    s.pop();
    s.gp[4] += 8u;
}

#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
constexpr std::uint32_t obj_hdr_mem = 0x10200000u;
constexpr std::uint32_t obj_data_mem = 0x10210000u;
constexpr std::uint32_t unit_mem = 0x10220000u;
constexpr std::uint32_t anim_mem = 0x10220800u;
constexpr std::uint32_t out_state_mem = 0x10230000u;
constexpr std::uint32_t gs_mem = 0x10240000u;

Case author(std::mt19937 &rng, unsigned index) {
    Case c;
    auto &m = c.memory;
    const auto shape = index % 20u;
    const auto stack = 0x20040000u + std::uint32_t(rng() % 16u) * 4u;

    for (auto at = stack - 0x80u; at < stack + 0x40u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = obj_hdr_mem; at < obj_hdr_mem + 0x60u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = obj_data_mem; at < obj_data_mem + 0x100u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = unit_mem; at < unit_mem + 0x900u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = out_state_mem; at < out_state_mem + 0x40u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = gs_mem; at < gs_mem + 0x40u; at += 4u) m.put(at, std::uint32_t(rng()));

    const std::uint32_t slot = 1u + (rng() % 5u);
    const std::uint32_t handle = (0xabcd0000u) | slot;
    m.put(0x4ecbd0u, obj_hdr_mem);
    m.put(obj_hdr_mem + 0x44u, obj_data_mem);
    m.put(obj_data_mem + slot * 12u + 0x08u, unit_mem);
    m.put(0x51df50u, gs_mem);
    m.put(gs_mem + 0x05u, 0u, 1);

    // Default: active light ping mid-flight
    std::uint16_t ping_type = 0u;
    std::uint8_t timer = 1u;
    std::uint8_t dur = 10u;
    std::uint32_t cur_action = 0x12345678u;
    std::uint32_t anim_action = 0x11111111u;
    std::int16_t anim_off = static_cast<std::int16_t>(anim_mem - unit_mem);
    original::alt_anim_result = false;

    if (shape == 0u) {
        // timer < dur (inc 0 -> 1 < 6), first tick fires e72e0, ping_type=0 -> light out
        timer = 0u; dur = 6u; ping_type = 0u;
    } else if (shape == 1u) {
        // timer >= dur, timer > 1 -> ping expires -> ping_type becomes -1 -> inactive exit
        timer = 5u; dur = 6u; ping_type = 0u;
    } else if (shape == 2u) {
        // timer >= dur, timer <= 1 (e.g. timer = -2 -> inc -1 >= dur=-3) -> timer_le_one + signed compare!
        timer = 0xfeu; dur = 0xfdu; ping_type = 1u;
    } else if (shape == 3u) {
        // timer = 0 -> inc 1 >= dur=1 -> timer_le_one (cl == 1 -> zf=1 -> does NOT jump to Le69ed!)
        timer = 0u; dur = 1u; ping_type = 0u;
    } else if (shape == 4u) {
        // Cancellable action 0xa000014, timer >= dur/2 -> cancels ping!
        timer = 4u; dur = 10u; ping_type = 0u; cur_action = 0xa000014u;
    } else if (shape == 5u) {
        // Cancellable action 0x9000015, timer < dur/2 -> does NOT cancel!
        timer = 2u; dur = 10u; ping_type = 0u; cur_action = 0x9000015u;
    } else if (shape == 6u) {
        // Cancellable action 0x9000016, negative signed dur (-4 -> sar 1 = -2 vs shr = 0x7e)
        // timer = -6 -> inc -5 < -4 (stays active!), then alt anim call observes DL directly!
        timer = 0xfau; dur = 0xfcu; ping_type = 0u; cur_action = 0x9000016u;
        anim_action = 0xd00003fu; original::alt_anim_result = true;
    } else if (shape == 7u) {
        // Cancellable action 0xa000017, timer >= dur/2 -> cancels!
        timer = 5u; dur = 10u; ping_type = 0u; cur_action = 0xa000017u;
    } else if (shape == 8u) {
        // game_state == nullptr -> allows event!
        m.put(0x51df50u, 0u);
        timer = 0u; dur = 5u; ping_type = 0u;
    } else if (shape == 9u) {
        // game_state != nullptr, flag != 0 -> suppresses event!
        m.put(gs_mem + 0x05u, 1u, 1);
        timer = 0u; dur = 5u; ping_type = 1u;
    } else if (shape == 10u) {
        // not_first_ping_tick & not_at_limit (timer=2 -> 3, dur=8)
        timer = 2u; dur = 8u; ping_type = 1u;
    } else if (shape == 11u) {
        // not_first_ping_tick & at_limit (timer=5 -> 6, dur=6 -> reached_limit=1, fires e72e0!)
        timer = 5u; dur = 6u; ping_type = 1u;
    } else if (shape == 12u) {
        // anim_action == 0xd00003f, alt_anim_result = true -> stores 0x90006b2 and early exits!
        timer = 1u; dur = 8u; ping_type = 0u;
        anim_action = 0xd00003fu;
        original::alt_anim_result = true;
    } else if (shape == 13u) {
        // anim_action == 0x90006b2, alt_anim_result = false -> falls through to ping_type heavy/light!
        timer = 1u; dur = 8u; ping_type = 1u;
        anim_action = 0x90006b2u;
        original::alt_anim_result = false;
    } else if (shape == 14u) {
        // anim_action == 0x90006b2, alt_anim_result = true -> early exits!
        timer = 1u; dur = 8u; ping_type = 1u;
        anim_action = 0x90006b2u;
        original::alt_anim_result = true;
    } else if (shape == 15u) {
        // ping_type = 1 (heavy) -> stores 0x9000020!
        timer = 1u; dur = 8u; ping_type = 1u;
    } else if (shape == 16u) {
        // ping_type = 2 (other active) -> ping_type_other_out!
        timer = 1u; dur = 8u; ping_type = 2u;
    } else if (shape == 17u) {
        // Negative anim_mgr_offset -> tests sign_extend16!
        anim_off = -0x20;
        m.put(unit_mem - 0x20u + 0x7cu, 0xd00003fu);
        timer = 1u; dur = 8u; ping_type = 0u;
        original::alt_anim_result = true;
    } else if (shape == 18u) {
        // Memory faults at diverse points (including alt/heavy store after inner pops!)
        timer = 1u; dur = 8u; ping_type = (rng() % 2u) ? 1u : 0u;
        anim_action = 0xd00003fu;
        original::alt_anim_result = (rng() % 2u) != 0u;
        const auto pick = rng() % 5u;
        if (pick == 0u) m.drop(obj_hdr_mem);
        else if (pick == 1u) m.drop(unit_mem);
        else if (pick == 2u) m.drop(gs_mem);
        else if (pick == 3u) m.drop(out_state_mem);
        else m.denied_write = out_state_mem + 0x04u;
    } else {
        timer = static_cast<std::uint8_t>(rng() & 0xffu);
        dur = static_cast<std::uint8_t>(rng() & 0xffu);
        ping_type = static_cast<std::uint16_t>((rng() % 5u) - 1u);
        original::alt_anim_result = (rng() % 2u) != 0u;
    }

    m.put(unit_mem + 0x34cu, ping_type, 2);
    m.put(unit_mem + 0x34eu, timer, 1);
    m.put(unit_mem + 0x34fu, dur, 1);
    m.put(unit_mem + 0x12au, static_cast<std::uint16_t>(anim_off), 2);
    if (anim_off > 0) m.put(unit_mem + static_cast<std::uint32_t>(anim_off) + 0x7cu, anim_action);
    m.put(out_state_mem + 0x04u, cur_action);

    random_abi(rng, c, stack);
    m.put(stack + 0x00u, 0xfeedfaceu);
    m.put(stack + 0x04u, handle);
    m.put(stack + 0x08u, out_state_mem);
    return c;
}

void reference(WorldState &s) { original::run_e69a0(s); }

bool native(WorldState &s) {
    return owner::bridge(
        s,
        [](auto &v) { original::native_frame_misc_reference_e69a0(v); },
        [](auto &v, std::uint32_t target, std::uint32_t site) { original::dispatch(v, target, site, false); },
        [](auto &v, std::uint32_t target) {
            if (target == 0xe72e0u) original::run_e72e0(v);
            else throw std::logic_error("unexpected E69A0 direct child");
        });
}
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_UNIT_PING_STATE_UPDATE");
    std::mt19937 rng(0xe69a0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
