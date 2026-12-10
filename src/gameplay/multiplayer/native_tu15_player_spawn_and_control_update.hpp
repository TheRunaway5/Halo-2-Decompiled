#pragma once
// Boundary adapter for player spawn and control update, 14FEC0
// (native_tu15_player_spawn_and_control_update_systems.hpp).
// Stack argument: [esp+4] player_control_inputs pointer (RET 4).
// Calls 22 direct children (no dispatched children).
// HALO2_REFERENCE_PLAYER_SPAWN_AND_CONTROL_UPDATE=1 restores the translated body.
// HALO2_VERIFY_PLAYER_SPAWN_AND_CONTROL_UPDATE=1 verifies native execution against it.
#include "gameplay/multiplayer/native_tu15_player_spawn_and_control_update_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "physics/runtime/native_tu15_matrix_leaves.hpp"
#include "physics/runtime/physics_contact_runtime_internal.hpp"
#include <iterator>
#include <tuple>
#include <utility>

namespace halo2::native_player_spawn_and_control_update_detail {

using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::run_owner;
using native_small_queries_detail::VerifySummary;
using native_tu15_leaves::ordered_mul_ss;
namespace logic = halo2::native_player_spawn_and_control_update;
namespace fp_math = halo2::physics_step_detail;
using Access = logic::Access;

inline bool reference_mode() {
    static const bool value = flag("HALO2_REFERENCE_PLAYER_SPAWN_AND_CONTROL_UPDATE");
    return value;
}
inline bool verify_mode() {
    static const bool value = flag("HALO2_VERIFY_PLAYER_SPAWN_AND_CONTROL_UPDATE");
    return value;
}

enum Branch : unsigned {
    p1_ge_limit,
    p1_lt_limit,
    p1_bit_set,
    p1_bit_clear,
    p1_scan_cont,
    p1_scan_done,
    p1_flag_bit1_set,
    p1_flag_bit0_clear,
    p1_has_unit,
    p1_mp_submode4,
    p1_mp_ready,
    p1_mp_not_ready,
    p1_sp_submode4,
    p1_sp_bit3_set,
    p1_sp_13b300_fail,
    p1_sp_13b380_fail,
    p1_sp_spawned,
    p1_other_mode,
    p2_empty,
    p2_single,
    p2_multi_rand,
    p2_ready_spawn,
    p2_not_ready_no_bit3,
    p2_not_ready_timer,
    p2_swap_last,
    p2_no_swap_last,
    p2_loop_cont,
    p2_loop_done,
    p3_ge_limit,
    p3_null_datum,
    p3_unit_alive,
    p3_unit_dead,
    p3_no_unit,
    p3_parent_walk,
    p3_marker_valid,
    p3_marker_none,
    p4_ge_limit,
    p4_not_in_mask,
    p4_14fbc0_fail,
    p4_input_null,
    p4_living_unit,
    p4_unit_flag134_clear,
    p4_dead_no_unit,
    p4_inp_1d_clear,
    p4_gs6_zero,
    p4_gs22_zero,
    p4_gs22_nonzero_set,
    p4_gs22_nonzero_clear,
    p4_ctrl6_zero,
    p4_ctrl7_clear,
    p4_ctrl7_28_none,
    p4_ctrl7_call_14fb60,
    p4_ctrl6_nonzero_no12c,
    p4_ctrl6_nonzero_12c,
    p4_spect_28_none,
    p4_spect_1656d0_fail,
    p4_spect_22c3f0_fail,
    p4_spect_btn_clear,
    p4_spect_bit9_set,
    p4_spect_bit10_clear,
    p4_spect_submode4,
    p4_spect_submode_other,
    branch_count,
};
static_assert(branch_count <= 64u);

inline std::atomic<std::uint64_t> &coverage() {
    static std::atomic<std::uint64_t> value{0};
    return value;
}
inline VerifySummary &summary() {
    static VerifySummary value{"Player spawn and control update"};
    return value;
}

inline constexpr std::uint32_t sites[]{
    // Phase 1
    0x14feccu, 0x14fedeu, 0x14fee5u, 0x14ff01u, 0x14ff72u,
    0x14ff75u, 0x14ff7du, 0x14ff87u, 0x14ff9bu, 0x14ffa5u,
    0x14ffabu, 0x14ffb3u, 0x14ffc4u, 0x14ffe3u, 0x14ffe9u,
    // Phase 2
    0x14ff1au, 0x14ff1eu, 0x14ff29u, 0x14ff2fu, 0x14ff3cu,
    0x14ff46u, 0x150026u, 0x15002cu, 0x15003bu, 0x150045u,
    0x15004bu, 0x15004fu, 0x150054u, 0x150064u, 0x15006au,
    0x15006eu, 0x150072u, 0x150076u, 0x15007cu, 0x150082u,
    0x150086u, 0x150088u, 0x15008au, 0x15008eu, 0x150099u,
    0x15009du,
    // Phase 3
    0x1500acu, 0x1500b2u, 0x1500c7u, 0x1500ceu, 0x1500e2u,
    0x15013eu, 0x150141u, 0x15014du, 0x150155u, 0x150169u,
    0x15017au, 0x15017eu, 0x150186u, 0x150192u, 0x150196u,
    0x1501a4u,
    // Phase 4
    0x1500ecu, 0x1500f0u, 0x1500f8u, 0x1500ffu, 0x150103u,
    0x15010au, 0x150121u, 0x1501b6u, 0x1501b9u, 0x1501bfu,
    0x1501d8u, 0x1501dcu, 0x1501e3u, 0x1501e8u, 0x150214u,
    0x150220u, 0x150226u, 0x150231u, 0x150235u, 0x150242u,
    0x150248u, 0x15024eu, 0x150255u, 0x15026bu, 0x150272u,
    0x150279u, 0x150280u, 0x150285u, 0x15029du, 0x1502a4u,
    0x1502a8u, 0x1502b4u, 0x1502b7u, 0x1502bfu, 0x1502c3u,
    0x1502d0u, 0x1502d4u, 0x1502edu, 0x1502fcu, 0x150311u,
    0x15031eu, 0x15032bu, 0x150359u, 0x150361u, 0x150374u,
    0x15037fu, 0x150385u, 0x15038bu, 0x150396u, 0x150396u,
    0x15039fu, 0x1503a8u, 0x1503a8u, 0x1503b3u, 0x1503c1u,
};
static_assert(std::size(sites) == unsigned(Access::count));

inline void set_low_byte(std::uint32_t &reg, std::uint32_t value) {
    reg = (reg & 0xffffff00u) | (value & 0xffu);
}
inline void set_low_word(std::uint32_t &reg, std::uint32_t value) {
    reg = (reg & 0xffff0000u) | (value & 0xffffu);
}
inline std::uint32_t sextend16(std::uint32_t raw) {
    return std::uint32_t(std::int32_t(std::int16_t(raw & 0xffffu)));
}

template<class State, class Direct>
struct Adapter : Port<State> {
    Direct &direct_child;

    Adapter(State &state, std::uint32_t *cursor, Trace<State> *trace, Direct &direct_in)
        : Port<State>(state, cursor, trace, {}), direct_child(direct_in) {}

    std::uint32_t instruction(Access access, std::uint32_t) const { return sites[unsigned(access)]; }

    void loaded(Access access, std::uint32_t, std::uint32_t value) {
        auto &gp = this->gp;
        using enum Access;
        switch (access) {
        case p1_players_ptr:
        case p3_players_ptr:
            gp[ebx] = value;
            break;
        case p4_salt:
            gp[ebx] = sextend16(value);
            break;
        case p1_limit:
        case p1_data_ptr:
        case p2_pick_handle:
        case p3_limit:
        case p3_object_data_walk:
        case p4_limit:
        case p4_data_ptr:
        case p4_unit_obj_ptr:
        case p4_saved_local_38_load:
        case p4_unit_handle_153210:
            gp[edi] = value;
            break;
        case p1_salt:
            gp[edi] = sextend16(value);
            break;
        case p1_bits_ptr:
        case p1_game_options_mp:
        case p1_game_options_sp:
        case p2_players_ptr_timer:
        case p2_last_handle_load:
        case p2_last_idx_dec_load:
        case p3_bits_ptr:
        case p3_datum_size:
        case p4_bits_ptr:
        case p4_object_data_live:
        case p4_players_ptr_ctrl:
        case p4_game_options_spect:
            gp[edx] = value;
            break;
        case p2_ticks_per_sec:
            gp[edx] = sextend16(value);
            break;
        case p4_game_state_22:
            set_low_byte(gp[edx], value);
            break;
        case p1_datum_size:
        case p1_game_mode:
        case p2_rng_ptr:
        case p2_players_data_timer:
        case p2_game_time_ptr:
        case p2_last_ptr_swap_load:
        case p2_last_ptr_dec_load:
        case p3_data_ptr:
        case p4_object_headers_live:
        case p4_game_state_ptr:
        case p4_players_data_ctrl:
        case p4_unit_handle_1522e0:
        case p4_local_14_b3630:
            gp[ecx] = value;
            break;
        case p4_ctrl_globals_6:
            set_low_byte(gp[ecx], value);
            break;
        case p2_rng_load:
        case p2_game_options_timer:
        case p2_int_reload:
        case p3_unit_handle:
        case p3_dead_unit_handle:
        case p3_parent_obj_ptr:
        case p3_parent_handle:
        case p3_object_data_root:
        case p3_root_obj_ptr:
        case p4_iter_index_load:
        case p4_inputs_arg:
        case p4_unit_handle_check:
        case p4_ctrl_globals_ptr:
        case p4_slot_reload:
        case p4_unit_handle_153070:
        case p4_local_14_165780:
            gp[eax] = value;
            break;
        case p1_flags:
        case p3_root_marker_word:
        case p4_player_flags_btn:
        case p4_player_flags_nobtn:
            set_low_word(gp[eax], value);
            break;
        case p2_player_flags_timer:
        case p4_game_state_6:
        case p4_ctrl_globals_7:
            set_low_byte(gp[eax], value);
            break;
        case p3_object_headers_ptr:
        case p4_datum_size:
            gp[ebp] = value;
            break;
        case p4_players_reload:
        case p4_active_mask:
        case p4_saved_local_34_load:
            gp[esi] = value;
            break;
        default:
            break;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    std::uint32_t local(std::uint32_t offset) const { return this->gp[esp] + offset; }

    void call_direct(std::uint32_t pc, std::uint32_t next, std::uint32_t target) {
        this->call(pc, next, target, [&](State &v) { direct_child(v, target); });
    }

    void open_frame_and_call_14fdc0() {
        auto &gp = this->gp;
        gp[esp] = this->flags.minus(gp[esp], logic::frame_size, 4);
        this->push(0x14fec3u, gp[ebx]);
        this->push(0x14fec4u, gp[ebp]);
        this->push(0x14fec5u, gp[esi]);
        this->push(0x14fec6u, gp[edi]);
        call_direct(0x14fec7u, 0x14feccu, 0x14fdc0u);
    }

    // --- Phase 1 ---
    std::uint32_t p1_init_loop() {
        auto &gp = this->gp;
        gp[esi] = this->flags.logic(0u, 4);
        return gp[ebp] = this->flags.logic(gp[ebp] | logic::none_handle, 4);
    }

    std::uint32_t p1_next_candidate(std::uint32_t) {
        auto &gp = this->gp;
        gp[eax] = gp[ebp] + 1u;
        this->flags.logic(gp[eax], 4);
        return gp[eax];
    }

    bool p1_within_limit(std::uint32_t idx, std::uint32_t limit) {
        this->flags.minus(idx, limit, 4);
        if (this->flags.sf == this->flags.of) {
            this->reached(Branch::p1_ge_limit);
            return false;
        }
        this->reached(Branch::p1_lt_limit);
        return true;
    }

    std::uint32_t p1_prepare_bit_mask(std::uint32_t idx) {
        auto &gp = this->gp;
        gp[ecx] = this->flags.logic(idx & 0x1fu, 4);
        gp[ebp] = this->flags.shift(1u, gp[ecx] & 0xffu, 4);
        return gp[ecx] = this->flags.right(idx, 5u, 4, true);
    }

    bool p1_bit_is_set(std::uint32_t word) {
        this->flags.logic(word & this->gp[ebp], 4);
        if (!this->flags.zf) {
            this->reached(Branch::p1_bit_set);
            return true;
        }
        this->reached(Branch::p1_bit_clear);
        return false;
    }

    std::uint32_t p1_advance_scan(std::uint32_t, std::uint32_t limit) {
        auto &gp = this->gp;
        gp[eax] = this->flags.increment(gp[eax], 4, false);
        this->flags.minus(gp[eax], limit, 4);
        return gp[eax];
    }

    bool p1_scan_more() {
        if (this->flags.sf != this->flags.of) {
            this->reached(Branch::p1_scan_cont);
            return true;
        }
        this->reached(Branch::p1_scan_done);
        return false;
    }

    bool p1_idx_is_none(std::uint32_t idx) {
        this->flags.minus(idx, logic::none_handle, 4);
        return this->flags.zf;
    }

    std::uint32_t p1_compute_player_ptr(std::uint32_t dsize, std::uint32_t idx, std::uint32_t dptr) {
        auto &gp = this->gp;
        gp[ecx] = this->flags.product(dsize, idx);
        return gp[ecx] = this->flags.plus(gp[ecx], dptr, 4);
    }

    std::uint32_t p1_make_handle_and_save_iter(std::uint32_t, std::uint32_t idx) {
        auto &gp = this->gp;
        gp[edi] = this->flags.shift(gp[edi], 16u, 4);
        gp[edi] = this->flags.logic(gp[edi] | idx, 4);
        gp[ebp] = idx;
        return gp[edi];
    }

    bool p1_eligible_flags(std::uint32_t) {
        auto &gp = this->gp;
        this->flags.logic(gp[eax] & 2u, 1);
        if (!this->flags.zf) {
            this->reached(Branch::p1_flag_bit1_set);
            return false;
        }
        this->flags.logic(gp[eax] & 1u, 1);
        if (this->flags.zf) {
            this->reached(Branch::p1_flag_bit0_clear);
            return false;
        }
        return true;
    }

    bool p1_lacks_unit(std::uint32_t uhandle) {
        this->flags.minus(uhandle, logic::none_handle, 4);
        if (!this->flags.zf) {
            this->reached(Branch::p1_has_unit);
            return false;
        }
        return true;
    }

    bool p1_is_multiplayer(std::uint32_t mode) {
        this->flags.minus(mode, 2u, 4);
        return this->flags.zf;
    }

    bool p1_mp_not_submode4(std::uint32_t sub) {
        this->flags.minus(sub & 0xffu, 4u, 1);
        if (this->flags.zf) {
            this->reached(Branch::p1_mp_submode4);
            return false;
        }
        return true;
    }

    bool p1_mp_ready_for_spawn() {
        this->gp[eax] = this->gp[edi];
        call_direct(0x14ffbbu, 0x14ffc0u, 0x160780u);
        this->flags.logic(this->gp[eax] & 0xffu, 1);
        if (this->flags.zf) {
            this->reached(Branch::p1_mp_not_ready);
            return false;
        }
        this->reached(Branch::p1_mp_ready);
        return true;
    }

    std::uint32_t p1_increment_queue() {
        return this->gp[esi] = this->flags.increment(this->gp[esi], 4, false);
    }

    void p1_call_151bf0() {
        this->gp[eax] = this->gp[edi];
        call_direct(0x14ffd0u, 0x14ffd5u, 0x151bf0u);
    }

    bool p1_is_campaign(std::uint32_t mode) {
        this->flags.minus(mode, 1u, 4);
        if (!this->flags.zf) {
            this->reached(Branch::p1_other_mode);
            return false;
        }
        return true;
    }

    bool p1_sp_not_submode4(std::uint32_t sub) {
        this->flags.minus(sub & 0xffu, 4u, 1);
        if (this->flags.zf) {
            this->reached(Branch::p1_sp_submode4);
            return false;
        }
        return true;
    }

    bool p1_sp_has_bit3(std::uint32_t) {
        this->flags.logic(this->gp[eax] & 8u, 1);
        if (!this->flags.zf) {
            this->reached(Branch::p1_sp_bit3_set);
            return true;
        }
        return false;
    }

    void p1_sp_call_151da0() {
        this->push(0x14fff7u, this->gp[edi]);
        call_direct(0x14fff8u, 0x14fffdu, 0x151da0u);
    }

    bool p1_sp_call_13b300() {
        call_direct(0x150002u, 0x150007u, 0x13b300u);
        this->flags.logic(this->gp[eax] & 0xffu, 1);
        if (this->flags.zf) {
            this->reached(Branch::p1_sp_13b300_fail);
            return false;
        }
        return true;
    }

    bool p1_sp_call_13b380() {
        call_direct(0x15000fu, 0x150014u, 0x13b380u);
        this->flags.logic(this->gp[eax] & 0xffu, 1);
        if (this->flags.zf) {
            this->reached(Branch::p1_sp_13b380_fail);
            return false;
        }
        return true;
    }

    void p1_sp_call_14f8a0() {
        this->reached(Branch::p1_sp_spawned);
        call_direct(0x15001cu, 0x150021u, 0x14f8a0u);
    }

    // --- Phase 2 ---
    bool p2_has_queued(std::uint32_t q) {
        this->flags.logic(q, 4);
        if (this->flags.zf || (this->flags.sf != this->flags.of)) {
            this->reached(Branch::p2_empty);
            return false;
        }
        return true;
    }

    std::pair<std::uint32_t, std::uint32_t> p2_init_tail(std::uint32_t q) {
        auto &gp = this->gp;
        gp[eax] = q - 1u;
        gp[ecx] = gp[esp] + 0x2cu + q * 4u;
        return {gp[eax], gp[ecx]};
    }

    std::uint32_t p2_zero_pick() {
        return this->gp[ebp] = this->flags.logic(0u, 4);
    }

    bool p2_multiple_remaining() {
        this->flags.minus(this->gp[esi], 1u, 4);
        if (this->flags.zf || (this->flags.sf != this->flags.of)) {
            this->reached(Branch::p2_single);
            return false;
        }
        this->reached(Branch::p2_multi_rand);
        return true;
    }

    std::uint32_t p2_advance_lcg(std::uint32_t seed) {
        auto &gp = this->gp;
        gp[eax] = this->flags.product(seed, logic::lcg_multiplier);
        return gp[eax] = this->flags.plus(gp[eax], logic::lcg_increment, 4);
    }

    std::uint32_t p2_random_index(std::uint32_t seed) {
        auto &gp = this->gp;
        gp[eax] = this->flags.right(seed, 16u, 4, false);
        gp[edx] = (static_cast<std::int32_t>(gp[eax]) < 0) ? 0xffffffffu : 0u;
        this->at(0x14ff42u);
        this->s.gp = gp;
        this->s.quotient(gp[esi], true);
        gp = this->s.gp;
        return gp[ebp] = gp[edx];
    }

    std::uint32_t p2_pick_slot_addr(std::uint32_t pick) {
        return this->gp[ebx] = this->gp[esp] + 0x30u + pick * 4u;
    }

    bool p2_ready_to_spawn() {
        this->gp[eax] = this->gp[edi];
        call_direct(0x14ff50u, 0x14ff55u, 0x160780u);
        this->flags.logic(this->gp[eax] & 0xffu, 1);
        if (this->flags.zf) return false;
        this->reached(Branch::p2_ready_spawn);
        return true;
    }

    void p2_spawn_player() {
        this->push(0x14ff5du, this->gp[edi]);
        call_direct(0x14ff5eu, 0x14ff63u, 0x151da0u);
        call_direct(0x14ff63u, 0x14ff68u, 0x1617a0u);
    }

    std::uint32_t p2_player_offset(std::uint32_t) {
        auto &gp = this->gp;
        gp[edi] = this->flags.logic(gp[edi] & 0xffffu, 4);
        return gp[edi] = this->flags.product(gp[edi], logic::player_stride);
    }

    std::uint32_t p2_player_ptr(std::uint32_t poff, std::uint32_t pdata) {
        return this->gp[edi] = this->flags.plus(poff, pdata, 4);
    }

    bool p2_wants_respawn_timer(std::uint32_t) {
        this->flags.logic(this->gp[eax] & 8u, 1);
        if (this->flags.zf) {
            this->reached(Branch::p2_not_ready_no_bit3);
            return false;
        }
        this->reached(Branch::p2_not_ready_timer);
        return true;
    }

    std::uint32_t p2_compute_respawn_float(std::uint32_t sec, std::uint32_t) {
        auto &x = this->s.xmm;
        x[0] = _mm_cvtsi32_ss(x[0], static_cast<std::int32_t>(sec));
        x[1] = _mm_cvtsi32_ss(x[1], static_cast<std::int32_t>(this->gp[edx]));
        x[0] = ordered_mul_ss(x[0], x[1]);
        return fp_math::u(_mm_cvtss_f32(x[0]));
    }

    void p2_x87_push_and_int_spill(std::uint32_t float_bits, Access store_access, std::uint32_t addr) {
        this->s.fp.push(fp_math::ext(fp_math::f(float_bits)));
        const auto pc = sites[unsigned(store_access)];
        this->at(pc);
        const auto bits = physics_contact_runtime_detail::integer_spill(this->s.fp.st(0), this->s.fp.status);
        this->store(pc, addr, 4, bits);
        this->s.fp.pop();
    }

    bool p2_need_swap_with_last(std::uint32_t pick, std::uint32_t last_idx) {
        this->flags.minus(pick, last_idx, 4);
        if (this->flags.zf) {
            this->reached(Branch::p2_no_swap_last);
            return false;
        }
        this->reached(Branch::p2_swap_last);
        return true;
    }

    std::tuple<std::uint32_t, std::uint32_t, bool> p2_step_tail(std::uint32_t, std::uint32_t) {
        auto &gp = this->gp;
        gp[esi] = this->flags.increment(gp[esi], 4, true);
        gp[edx] = this->flags.increment(gp[edx], 4, true);
        gp[ecx] = this->flags.minus(gp[ecx], 4u, 4);
        this->flags.logic(gp[esi], 4);
        const bool cont = !this->flags.zf && (this->flags.sf == this->flags.of);
        this->reached(cont ? Branch::p2_loop_cont : Branch::p2_loop_done);
        return {gp[edx], gp[ecx], cont};
    }

    // --- Phase 3 ---
    void p3_call_14f8f0() { call_direct(0x1500a7u, 0x1500acu, 0x14f8f0u); }

    std::uint32_t p3_init_loop() {
        return this->gp[esi] = this->flags.logic(this->gp[esi] | logic::none_handle, 4);
    }

    std::uint32_t p3_next_candidate(std::uint32_t) {
        auto &gp = this->gp;
        gp[eax] = gp[esi] + 1u;
        this->flags.logic(gp[eax], 4);
        return gp[eax];
    }

    bool p3_within_limit(std::uint32_t idx, std::uint32_t limit) {
        this->flags.minus(idx, limit, 4);
        if (this->flags.sf == this->flags.of) {
            this->reached(Branch::p3_ge_limit);
            return false;
        }
        return true;
    }

    std::uint32_t p3_prepare_bit_mask(std::uint32_t idx) {
        auto &gp = this->gp;
        gp[ecx] = this->flags.logic(idx & 0x1fu, 4);
        gp[esi] = this->flags.shift(1u, gp[ecx] & 0xffu, 4);
        return gp[ecx] = this->flags.right(idx, 5u, 4, true);
    }

    bool p3_bit_is_set(std::uint32_t word) {
        this->flags.logic(word & this->gp[esi], 4);
        return !this->flags.zf;
    }

    std::uint32_t p3_advance_scan(std::uint32_t, std::uint32_t limit) {
        auto &gp = this->gp;
        gp[eax] = this->flags.increment(gp[eax], 4, false);
        this->flags.minus(gp[eax], limit, 4);
        return gp[eax];
    }

    bool p3_scan_more() { return this->flags.sf != this->flags.of; }

    bool p3_idx_is_none(std::uint32_t idx) {
        this->flags.minus(idx, logic::none_handle, 4);
        return this->flags.zf;
    }

    std::uint32_t p3_compute_player_ptr(std::uint32_t dsize, std::uint32_t idx, std::uint32_t dptr) {
        auto &gp = this->gp;
        gp[edx] = this->flags.product(dsize, idx);
        gp[edx] = this->flags.plus(gp[edx], dptr, 4);
        gp[esi] = idx;
        return gp[edx];
    }

    bool p3_is_null_datum(std::uint32_t) {
        if (this->flags.zf) {
            this->reached(Branch::p3_null_datum);
            return true;
        }
        return false;
    }

    bool p3_unit_is_none(std::uint32_t uh) {
        this->flags.minus(uh, logic::none_handle, 4);
        if (!this->flags.zf) {
            this->reached(Branch::p3_unit_alive);
            return false;
        }
        return true;
    }

    bool p3_dead_unit_is_none(std::uint32_t dh) {
        this->flags.minus(dh, logic::none_handle, 4);
        if (this->flags.zf) {
            this->reached(Branch::p3_no_unit);
            return true;
        }
        this->reached(Branch::p3_unit_dead);
        return false;
    }

    std::uint32_t p3_init_root_sentinel() {
        return this->gp[ecx] = this->flags.logic(this->gp[ecx] | logic::none_handle, 4);
    }

    bool p3_walk_needed(std::uint32_t obj_h) {
        this->flags.minus(obj_h, logic::none_handle, 4);
        return !this->flags.zf;
    }

    std::uint32_t p3_walk_slot(std::uint32_t obj_h) {
        auto &gp = this->gp;
        gp[ecx] = obj_h;
        gp[eax] = this->flags.logic(obj_h & 0xffffu, 4);
        return gp[eax] = gp[eax] + gp[eax] * 2u;
    }

    bool p3_has_parent(std::uint32_t next_h) {
        this->flags.minus(next_h, logic::none_handle, 4);
        if (!this->flags.zf) {
            this->reached(Branch::p3_parent_walk);
            return true;
        }
        return false;
    }

    std::uint32_t p3_root_slot(std::uint32_t root_h) {
        auto &gp = this->gp;
        gp[ecx] = this->flags.logic(root_h & 0xffffu, 4);
        return gp[ecx] = gp[ecx] + gp[ecx] * 2u;
    }

    bool p3_marker_valid(std::uint32_t marker) {
        this->flags.minus(marker & 0xffffu, 0xffffu, 2);
        if (this->flags.zf) {
            this->reached(Branch::p3_marker_none);
            return false;
        }
        this->reached(Branch::p3_marker_valid);
        return true;
    }

    // --- Phase 4 ---
    std::uint32_t p4_inc_index(std::uint32_t prev) {
        return this->gp[eax] = this->flags.increment(prev, 4, false);
    }

    bool p4_within_limit(std::uint32_t idx, std::uint32_t limit) {
        this->flags.minus(idx, limit, 4);
        if (this->flags.sf == this->flags.of) {
            this->reached(Branch::p4_ge_limit);
            return false;
        }
        return true;
    }

    std::uint32_t p4_prepare_bit_mask(std::uint32_t idx) {
        auto &gp = this->gp;
        gp[ecx] = this->flags.logic(idx & 0x1fu, 4);
        gp[ebx] = this->flags.shift(1u, gp[ecx] & 0xffu, 4);
        return gp[ecx] = this->flags.right(idx, 5u, 4, true);
    }

    bool p4_bit_is_set(std::uint32_t word) {
        this->flags.logic(word & this->gp[ebx], 4);
        return !this->flags.zf;
    }

    std::uint32_t p4_advance_scan(std::uint32_t, std::uint32_t limit) {
        auto &gp = this->gp;
        gp[eax] = this->flags.increment(gp[eax], 4, false);
        this->flags.minus(gp[eax], limit, 4);
        return gp[eax];
    }

    bool p4_scan_more() { return this->flags.sf != this->flags.of; }

    bool p4_idx_is_none(std::uint32_t idx) {
        this->flags.minus(idx, logic::none_handle, 4);
        return this->flags.zf;
    }

    std::uint32_t p4_datum_offset(std::uint32_t dsize, std::uint32_t idx) {
        return this->gp[ebp] = this->flags.product(dsize, idx);
    }

    std::uint32_t p4_finish_player_ptr(std::uint32_t d_off, std::uint32_t dptr) {
        return this->gp[ebp] = this->flags.plus(d_off, dptr, 4);
    }

    std::uint32_t p4_make_handle_and_slot(std::uint32_t, std::uint32_t idx) {
        auto &gp = this->gp;
        gp[ebx] = this->flags.shift(gp[ebx], 16u, 4);
        gp[ebx] = this->flags.logic(gp[ebx] | idx, 4);
        gp[ecx] = this->flags.logic(gp[ebx] & 0xffffu, 4);
        gp[edx] = 1u;
        return gp[ecx];
    }

    std::uint32_t p4_shift_slot_bit(std::uint32_t) {
        return this->gp[edx] = this->flags.shift(this->gp[edx], this->gp[ecx] & 0xffu, 4);
    }

    bool p4_slot_is_active(std::uint32_t mask, std::uint32_t bit) {
        this->flags.logic(mask & bit, 4);
        if (this->flags.zf) {
            this->reached(Branch::p4_not_in_mask);
            return false;
        }
        return true;
    }

    std::uint32_t p4_compute_input_ptr(std::uint32_t base, std::uint32_t slot) {
        auto &gp = this->gp;
        gp[ecx] = this->flags.product(slot, logic::input_stride);
        gp[edx] = base;
        gp[esi] = gp[ecx] + gp[edx] + 0x0cu;
        gp[ecx] = gp[esi];
        return gp[esi];
    }

    bool p4_call_14fbc0() {
        call_direct(0x1501ffu, 0x150204u, 0x14fbc0u);
        this->flags.logic(this->gp[eax] & 0xffu, 1);
        if (this->flags.zf) {
            this->reached(Branch::p4_14fbc0_fail);
            return false;
        }
        return true;
    }

    bool p4_input_nonnull(std::uint32_t input) {
        this->flags.logic(input, 4);
        if (this->flags.zf) {
            this->reached(Branch::p4_input_null);
            return false;
        }
        return true;
    }

    bool p4_has_unit_handle(std::uint32_t uhandle) {
        this->flags.minus(uhandle, logic::none_handle, 4);
        if (this->flags.zf) {
            this->reached(Branch::p4_dead_no_unit);
            return false;
        }
        return true;
    }

    std::uint32_t p4_unit_slot(std::uint32_t uhandle) {
        auto &gp = this->gp;
        gp[eax] = this->flags.logic(uhandle & 0xffffu, 4);
        return gp[eax] = gp[eax] + gp[eax] * 2u;
    }

    bool p4_unit_is_controllable(std::uint32_t f134) {
        this->flags.logic(f134 & 1u, 1);
        if (this->flags.zf) {
            this->reached(Branch::p4_unit_flag134_clear);
            return false;
        }
        this->reached(Branch::p4_living_unit);
        return true;
    }

    bool p4_input_has_1d(std::uint32_t f1d) {
        this->flags.logic(f1d & 1u, 1);
        if (this->flags.zf) {
            this->reached(Branch::p4_inp_1d_clear);
            return false;
        }
        return true;
    }

    bool p4_gs6_nonzero(std::uint32_t) {
        this->flags.logic(this->gp[eax] & 0xffu, 1);
        if (this->flags.zf) {
            this->reached(Branch::p4_gs6_zero);
            return false;
        }
        return true;
    }

    bool p4_gs22_nonzero(std::uint32_t) {
        this->flags.logic(this->gp[edx] & 0xffu, 1);
        if (this->flags.zf) {
            this->reached(Branch::p4_gs22_zero);
            return false;
        }
        return true;
    }

    void p4_call_166a40_and_invert() {
        auto &gp = this->gp;
        call_direct(0x15025cu, 0x150261u, 0x166a40u);
        set_low_byte(gp[eax], this->flags.minus(0u, gp[eax] & 0xffu, 1));
        set_low_byte(gp[eax], this->flags.borrow(gp[eax] & 0xffu, gp[eax] & 0xffu, 1));
        set_low_byte(gp[eax], this->flags.increment(gp[eax] & 0xffu, 1, false));
    }

    bool p4_should_write_ui_flags() {
        this->flags.logic(this->gp[eax] & 0xffu, 1);
        if (this->flags.zf) {
            this->reached(Branch::p4_gs22_nonzero_clear);
            return false;
        }
        this->reached(Branch::p4_gs22_nonzero_set);
        return true;
    }

    bool p4_ctrl6_is_zero(std::uint32_t) {
        this->flags.logic(this->gp[ecx] & 0xffu, 1);
        if (!this->flags.zf) return false;
        this->reached(Branch::p4_ctrl6_zero);
        return true;
    }

    void p4_copy_input_block() {
        auto &gp = this->gp;
        gp[ecx] = logic::input_dwords;
        gp[edi] = gp[esp] + 0x30u;
        const std::uint32_t delta = (this->s.other_flags & 0x400u) ? 0xfffffffcu : 4u;
        while (gp[ecx]) {
            const auto word = this->read(0x150299u, gp[esi], 4);
            this->store(0x150299u, gp[edi], 4, word);
            gp[esi] += delta;
            gp[edi] += delta;
            --gp[ecx];
        }
        gp[ecx] = gp[eax];
    }

    bool p4_ctrl7_nonzero(std::uint32_t) {
        this->flags.logic(this->gp[eax] & 0xffu, 1);
        if (this->flags.zf) {
            this->reached(Branch::p4_ctrl7_clear);
            return false;
        }
        return true;
    }

    std::uint32_t p4_mul_player_stride(std::uint32_t pslot) {
        return this->gp[eax] = this->flags.product(pslot, logic::player_stride);
    }

    bool p4_player_28_ctrl_valid(std::uint32_t f28) {
        this->flags.minus(f28 & 0xffffu, 0xffffu, 2);
        if (this->flags.zf) {
            this->reached(Branch::p4_ctrl7_28_none);
            return false;
        }
        this->reached(Branch::p4_ctrl7_call_14fb60);
        return true;
    }

    void p4_call_14fb60() {
        this->gp[edx] = this->gp[esp] + 0x30u;
        call_direct(0x1502cbu, 0x1502d0u, 0x14fb60u);
    }

    void p4_call_1521b0_and_1eedb0() {
        auto &gp = this->gp;
        gp[ecx] = gp[esp] + 0x30u;
        gp[eax] = gp[ebx];
        call_direct(0x1502deu, 0x1502e3u, 0x1521b0u);
        gp[edx] = gp[ecx];
        this->push(0x1502e5u, gp[edx]);
        gp[eax] = gp[ebx];
        call_direct(0x1502e8u, 0x1502edu, 0x1eedb0u);
    }

    void p4_call_1522e0(std::uint32_t) {
        auto &gp = this->gp;
        gp[eax] = gp[esp] + 0x30u;
        this->push(0x1502f4u, gp[eax]);
        this->push(0x1502f5u, gp[ecx]);
        this->push(0x1502f6u, gp[ebx]);
        call_direct(0x1502f7u, 0x1502fcu, 0x1522e0u);
    }

    void p4_call_153070(std::uint32_t) {
        auto &gp = this->gp;
        gp[edx] = gp[esp] + 0x30u;
        this->push(0x150303u, gp[edx]);
        this->push(0x150304u, gp[eax]);
        gp[eax] = gp[ebx];
        call_direct(0x150307u, 0x15030cu, 0x153070u);
    }

    bool p4_unit_12c_is_none(std::uint32_t f12c) {
        this->flags.minus(f12c, logic::none_handle, 4);
        if (!this->flags.zf) {
            this->reached(Branch::p4_ctrl6_nonzero_12c);
            return false;
        }
        this->reached(Branch::p4_ctrl6_nonzero_no12c);
        return true;
    }

    void p4_call_153210() { call_direct(0x150321u, 0x150326u, 0x153210u); }

    bool p4_spect_28_valid(std::uint32_t f28) {
        this->flags.minus(f28 & 0xffffu, 0xffffu, 2);
        if (this->flags.zf) {
            this->reached(Branch::p4_spect_28_none);
            return false;
        }
        return true;
    }

    bool p4_call_1656d0() {
        auto &gp = this->gp;
        gp[ecx] = gp[esp] + 0x14u;
        this->push(0x15033au, gp[ecx]);
        gp[eax] = gp[ebx];
        call_direct(0x15033du, 0x150342u, 0x1656d0u);
        this->flags.logic(gp[eax] & 0xffu, 1);
        if (this->flags.zf) {
            this->reached(Branch::p4_spect_1656d0_fail);
            return false;
        }
        return true;
    }

    bool p4_call_22c3f0() {
        auto &gp = this->gp;
        gp[eax] = gp[ebx];
        call_direct(0x15034cu, 0x150351u, 0x22c3f0u);
        this->flags.logic(gp[eax] & 0xffu, 1);
        if (this->flags.zf) {
            this->reached(Branch::p4_spect_22c3f0_fail);
            return false;
        }
        return true;
    }

    bool p4_spect_btn_pressed(std::uint32_t f1c) {
        this->flags.logic(f1c & 2u, 1);
        if (this->flags.zf) {
            this->reached(Branch::p4_spect_btn_clear);
            return false;
        }
        return true;
    }

    void p4_clear_eax() { this->gp[eax] = this->flags.logic(0u, 4); }

    bool p4_spect_can_trigger(std::uint32_t) {
        const std::uint32_t ah = (this->gp[eax] >> 8u) & 0xffu;
        this->flags.logic(ah & 2u, 1);
        if (!this->flags.zf) {
            this->reached(Branch::p4_spect_bit9_set);
            return false;
        }
        this->flags.logic(ah & 4u, 1);
        if (this->flags.zf) {
            this->reached(Branch::p4_spect_bit10_clear);
            return false;
        }
        return true;
    }

    std::uint32_t p4_set_player_bit9(std::uint32_t) {
        return this->gp[eax] = this->flags.logic(this->gp[eax] | 0x200u, 4);
    }

    void p4_call_22c3a0() {
        this->gp[eax] = this->gp[ebx];
        call_direct(0x15037au, 0x15037fu, 0x22c3a0u);
    }

    bool p4_spect_is_submode4(std::uint32_t sub) {
        this->flags.minus(sub & 0xffu, 4u, 1);
        if (this->flags.zf) {
            this->reached(Branch::p4_spect_submode4);
            return true;
        }
        this->reached(Branch::p4_spect_submode_other);
        return false;
    }

    void p4_call_b3630() {
        this->gp[eax] = this->gp[ebx];
        call_direct(0x150391u, 0x150396u, 0xb3630u);
    }

    void p4_call_165780() { call_direct(0x1503a3u, 0x1503a8u, 0x165780u); }

    std::uint32_t p4_clear_flag3_bit2(std::uint32_t b3) {
        return this->flags.logic((b3 & 0xffu) & 0xfbu, 1);
    }

    std::uint32_t p4_update_player_nobtn_flags(std::uint32_t) {
        auto &gp = this->gp;
        gp[eax] = this->flags.logic(gp[eax] & 0xfdffu, 4);
        return gp[eax] = this->flags.logic(gp[eax] | 0x400u, 4);
    }

    void finish() {
        auto &gp = this->gp;
        gp[edi] = this->pop(0x15012fu);
        gp[esi] = this->pop(0x150130u);
        gp[ebp] = this->pop(0x150131u);
        gp[ebx] = this->pop(0x150132u);
        gp[esp] = this->flags.plus(gp[esp], logic::frame_size, 4);
        this->ret(0x150136u, 4u);
        this->publish(0x150136u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        logic::run(memory, *this);
    }
};

template<class State, class Reference, class Direct>
bool bridge(State &s, Reference reference, Direct direct_child) {
    return run_owner(s, 0x14fec0u, 0x150136u, reference_mode(), verify_mode(), coverage(), summary(),
                     reference, [&](State &v, std::uint32_t *cursor, Trace<State> *trace) {
                         return Adapter<State, Direct>{v, cursor, trace, direct_child};
                     });
}

} // namespace halo2::native_player_spawn_and_control_update_detail
