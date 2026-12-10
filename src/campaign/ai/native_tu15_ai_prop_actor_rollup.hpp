#pragma once
// Boundary adapter for AI prop actor rollup and centroid update, 20B620
// (native_tu15_ai_prop_actor_rollup_systems.hpp).
// Stack arg: [esp+4] prop_handle; RET 4 (or tail-call dispatch to 20C710).
// Direct children: 1EA090 (RET 0), 1E7880 (RET 0). Dispatched tail: 20C710.
// HALO2_REFERENCE_AI_PROP_ACTOR_ROLLUP=1 restores the translated body.
// HALO2_VERIFY_AI_PROP_ACTOR_ROLLUP=1 verifies native execution against it.
#include "campaign/ai/native_tu15_ai_prop_actor_rollup_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "physics/runtime/native_tu15_matrix_leaves.hpp"
#include "physics/runtime/native_tu15_world_leaves.hpp"
#include "physics/runtime/physics_solver_internal.hpp"
#include <iterator>

namespace halo2::native_ai_prop_actor_rollup_detail {

using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::run_owner;
using native_small_queries_detail::VerifySummary;
using native_tu15_leaves::ordered_mul_ss;
using native_world_leaves_detail::ordered_add_ss;
namespace logic = halo2::native_ai_prop_actor_rollup;
namespace fp_math = halo2::physics_step_detail;
using Access = logic::Access;

inline bool reference_mode() {
    static const bool value = flag("HALO2_REFERENCE_AI_PROP_ACTOR_ROLLUP");
    return value;
}
inline bool verify_mode() {
    static const bool value = flag("HALO2_VERIFY_AI_PROP_ACTOR_ROLLUP");
    return value;
}

enum Branch : unsigned {
    ai_disabled_init,
    ai_enabled_init_orphan,
    ai_enabled_init_prop,
    loop1_ai_disabled,
    loop1_list_end,
    loop1_unit_branch,
    loop1_swarm_branch,
    loop1_no_unit_or_swarm,
    loop1_no_target_ref,
    loop1_has_target_ref,
    teams_unfriendly_mark,
    teams_friendly_skip,
    combat_status_higher,
    combat_status_le,
    combat_status_ge_thresh,
    combat_status_lt_thresh,
    unfriendly_clear_bit5,
    unfriendly_skip_bit5,
    weight_positive_div,
    weight_nonpositive_skip,
    health_clamp_zero,
    health_keep_nonneg,
    pass2_ai_disabled,
    pass2_orphan,
    pass2_prop,
    loop2_ai_disabled,
    loop2_list_end,
    loop2_actor_step,
    no_squad_return,
    squad_bit4_set,
    squad_bit5_clear_return,
    squad_zone_invalid_return,
    squad_zone_valid,
    last_time_invalid_tail,
    timeout_exceeded_tail,
    timeout_not_exceeded_return,
    branch_count,
};

inline std::atomic<std::uint64_t> &coverage() {
    static std::atomic<std::uint64_t> value{0};
    return value;
}
inline VerifySummary &summary() {
    static VerifySummary value{"AI prop actor rollup"};
    return value;
}

inline constexpr std::uint32_t sites[]{
    0x20b623u, 0x20b627u, 0x20b643u, 0x20b646u, 0x20b646u, 0x20b64du, 0x20b651u, 0x20b655u,
    0x20b659u, 0x20b65cu, 0x20b662u, 0x20b667u, 0x20b66cu, 0x20b670u, 0x20b67cu, 0x20b67fu,
    0x20b685u, 0x20b688u, 0x20b68cu, 0x20b690u, 0x20b695u, 0x20b69bu, 0x20b6a6u, 0x20b6b3u,
    0x20b6b8u, 0x20b6ccu, 0x20b6d5u, 0x20b6d8u, 0x20b6dcu, 0x20b6e2u, 0x20b6e8u, 0x20b6f3u,
    0x20b6f7u, 0x20b706u, 0x20b70eu, 0x20b714u, 0x20b723u, 0x20b727u, 0x20b73cu, 0x20b73cu,
    0x20b740u, 0x20b745u, 0x20b74au, 0x20b752u, 0x20b752u, 0x20b764u, 0x20b764u, 0x20b768u,
    0x20b777u, 0x20b77du, 0x20b78au, 0x20b78du, 0x20b792u, 0x20b7a1u, 0x20b7a6u, 0x20b7b3u,
    0x20b7b8u, 0x20b7c1u, 0x20b7c6u, 0x20b7cfu, 0x20b7d5u, 0x20b7d8u, 0x20b7e0u, 0x20b7eau,
    0x20b7eau, 0x20b7f3u, 0x20b7fcu, 0x20b7fcu, 0x20b800u, 0x20b809u, 0x20b824u, 0x20b829u,
    0x20b829u, 0x20b82du, 0x20b834u, 0x20b83bu, 0x20b840u, 0x20b845u, 0x20b848u, 0x20b84eu,
    0x20b852u, 0x20b857u, 0x20b85eu, 0x20b860u, 0x20b863u, 0x20b866u, 0x20b869u, 0x20b870u,
    0x20b875u, 0x20b883u, 0x20b889u, 0x20b897u, 0x20b8a0u, 0x20b8a4u, 0x20b8aau, 0x20b8aeu,
    0x20b8b6u, 0x20b8bbu, 0x20b8c0u, 0x20b8c8u, 0x20b8cdu, 0x20b8d4u, 0x20b8d8u, 0x20b8e4u,
    0x20b8e8u, 0x20b8f1u, 0x20b8f6u, 0x20b8ffu, 0x20b904u, 0x20b90eu, 0x20b914u, 0x20b922u,
    0x20b932u, 0x20b939u, 0x20b941u, 0x20b947u, 0x20b950u, 0x20b955u,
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
inline std::uint32_t sextend8(std::uint32_t raw) {
    return std::uint32_t(std::int32_t(std::int8_t(raw & 0xffu)));
}

template<class State, class Direct, class Route>
struct Adapter : Port<State> {
    Direct &direct_child;
    Route &route_child;

    Adapter(State &state, std::uint32_t *cursor, Trace<State> *trace, Direct &direct_in, Route &route_in)
        : Port<State>(state, cursor, trace, {}), direct_child(direct_in), route_child(route_in) {}

    std::uint32_t instruction(Access access, std::uint32_t) const { return sites[unsigned(access)]; }

    void loaded(Access access, std::uint32_t, std::uint32_t value) {
        auto &gp = this->gp;
        auto &x = this->s.xmm;
        using enum Access;
        switch (access) {
        case handle_arg_init:
        case orphan_actor_init:
        case actors_ptr_loop1:
        case actor_unit_handle_load:
        case obj_datum_ptr:
        case actor_swarm_handle_load:
        case actor_target_ref_load:
        case target_props_ptr:
        case props_ptr_pass2:
        case zero_vec_ptr_load:
        case zero_vec_z_load:
        case ai_globals_loop2:
            gp[eax] = value;
            break;
        case props_ptr_init:
        case props_data_first_actor:
        case ai_globals_loop1:
        case actors_data_loop1:
        case actor_next_load:
        case obj_headers_ptr:
        case obj_headers_data:
        case swarms_ptr:
        case prop_refs_ptr:
        case target_props_data:
        case local_cur_actor_reload:
        case props_data_pass2:
        case game_time_ptr_load:
            gp[ecx] = value;
            break;
        case props_data_init:
        case prop_last_update_load:
            gp[edi] = value;
            break;
        case ai_globals_init:
        case prop_first_actor_init:
        case local_next_actor_read:
        case prop_refs_data:
        case prop_ref_target_load:
        case orphan_actor_pass2:
        case prop_first_actor_pass2:
        case local_next_actor_pass2:
        case actors_ptr_loop2:
        case actor_next_loop2:
        case scenario_ptr_load:
        case squad_flags_load:
        case game_time_tick_load:
            gp[edx] = value;
            break;
        case ai_enabled_init:
        case ai_enabled_loop2:
            set_low_byte(gp[ebx], value);
            break;
        case handle_arg_reload:
        case swarms_data:
        case zero_vec_x_load:
        case zero_vec_y_load:
        case scenario_squads_load:
            gp[ebx] = value;
            break;
        case ai_enabled_loop1:
        case actor_combat_byte_load:
        case local_unfriendly_read:
        case ai_enabled_pass2_init:
            set_low_byte(gp[eax], value);
            break;
        case obj_vitality_load:
        case prop_health_final_load:
        case actor_pos_x_load:
        case actor_pos_y_load:
        case actor_pos_z_load:
            x[0] = _mm_set_ss(fp_math::f(value));
            break;
        case swarm_alive_load:
        case actor_team_load:
            set_low_word(gp[ecx], value);
            break;
        case swarm_total_load:
        case prop_count_a_scale_load:
            gp[eax] = sextend16(value);
            break;
        case actor_weight_factor_load:
            set_low_word(gp[ecx], value & 0xffu);
            break;
        case target_prop_team_load:
            set_low_word(gp[esi], value);
            break;
        case prop_alert_read_cmp:
            set_low_word(gp[edx], sextend8(value));
            break;
        case local_prop_off_restore:
        case actors_data_loop2:
            gp[esi] = value;
            break;
        case prop_weight_final_load:
        case prop_squad_index_load:
            set_low_word(gp[eax], value);
            break;
        case centroid_x_scale_load:
        case centroid_y_scale_load:
        case centroid_z_scale_load:
            x[1] = _mm_set_ss(fp_math::f(value));
            break;
        default:
            break;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    std::uint32_t local(std::uint32_t offset) const { return this->gp[esp] + offset; }
    std::uint32_t xmm0_bits() const { return fp_math::u(_mm_cvtss_f32(this->s.xmm[0])); }
    std::uint32_t prop_off_esi() const { return this->gp[esi]; }

    void open_frame() {
        this->gp[esp] = this->flags.minus(this->gp[esp], logic::frame_size, 4);
    }

    std::uint32_t init_xmm0_save_and_scale_prop(std::uint32_t prop_handle) {
        auto &gp = this->gp;
        this->s.xmm[0] = _mm_xor_ps(this->s.xmm[0], this->s.xmm[0]);
        this->push(0x20b630u, gp[ebx]);
        this->push(0x20b631u, gp[esi]);
        gp[esi] = prop_handle;
        gp[esi] = this->flags.logic(gp[esi] & 0xffffu, 4);
        gp[esi] = this->flags.product(gp[esi], logic::prop_stride);
        gp[edx] = this->flags.logic(0u, 4);
        this->push(0x20b642u, gp[edi]);
        return gp[esi];
    }

    std::uint32_t clear_flags2_combat(std::uint32_t cur) {
        return this->flags.logic((cur & 0xffu) & logic::flags2_clear_combat_mask, 1);
    }

    std::uint32_t add_prop_base(std::uint32_t data, std::uint32_t off) {
        this->gp[edi] = this->flags.plus(data, off, 4);
        return this->gp[edi];
    }

    void test_enabled(std::uint32_t enabled) {
        this->flags.logic(enabled & 0xffu, 1);
    }

    bool is_ai_enabled_init() {
        if (this->flags.zf) {
            this->reached(Branch::ai_disabled_init);
            return false;
        }
        return true;
    }

    bool prop_handle_is_invalid(std::uint32_t handle) {
        this->flags.minus(handle, logic::invalid_handle, 4);
        if (this->flags.zf) {
            this->reached(Branch::ai_enabled_init_orphan);
            return true;
        }
        this->reached(Branch::ai_enabled_init_prop);
        return false;
    }

    void save_ebp() {
        this->push(0x20b694u, this->gp[ebp]);
    }

    bool is_ai_enabled_loop1(std::uint32_t enabled) {
        this->flags.logic(enabled & 0xffu, 1);
        if (this->flags.zf) {
            this->reached(Branch::loop1_ai_disabled);
            return false;
        }
        return true;
    }

    bool has_next_actor_loop1(std::uint32_t actor_handle) {
        this->flags.minus(actor_handle, logic::invalid_handle, 4);
        if (this->flags.zf) {
            this->reached(Branch::loop1_list_end);
            return false;
        }
        return true;
    }

    std::uint32_t zero_xmm0_and_scale_actor(std::uint32_t actor_handle) {
        auto &gp = this->gp;
        this->s.xmm[0] = _mm_xor_ps(this->s.xmm[0], this->s.xmm[0]);
        gp[ebp] = actor_handle;
        gp[ebp] = this->flags.logic(gp[ebp] & 0xffffu, 4);
        gp[ebp] = this->flags.product(gp[ebp], logic::actor_stride);
        return gp[ebp];
    }

    std::uint32_t add_actor_base_and_cmp_unit(std::uint32_t off, std::uint32_t data, std::uint32_t unit_handle) {
        this->gp[ebp] = this->flags.plus(off, data, 4);
        this->flags.minus(unit_handle, logic::invalid_handle, 4);
        return this->gp[ebp];
    }

    bool actor_has_unit() {
        if (this->flags.zf) return false;
        this->reached(Branch::loop1_unit_branch);
        return true;
    }

    std::uint32_t scale_object_header(std::uint32_t unit_handle) {
        auto &gp = this->gp;
        gp[eax] = this->flags.logic(unit_handle & 0xffffu, 4);
        gp[eax] = gp[eax] + gp[eax] * 2u;
        return gp[eax] * 4u;
    }

    void set_unit_count_one() {
        this->gp[ebx] = 1u;
    }

    bool actor_has_swarm(std::uint32_t swarm_handle) {
        this->flags.minus(swarm_handle, logic::invalid_handle, 4);
        if (this->flags.zf) {
            this->reached(Branch::loop1_no_unit_or_swarm);
            return false;
        }
        this->reached(Branch::loop1_swarm_branch);
        return true;
    }

    std::uint32_t compute_swarm_ptr(std::uint32_t swarm_handle, std::uint32_t swarms_data) {
        auto &gp = this->gp;
        gp[eax] = this->flags.logic(swarm_handle & 0xffffu, 4);
        gp[eax] = this->flags.product(gp[eax], logic::swarm_stride);
        gp[eax] = this->flags.plus(gp[eax], swarms_data, 4);
        gp[ecx] = this->flags.logic(0u, 4);
        return gp[eax];
    }

    std::uint32_t sextend_swarm_total(std::uint32_t) const { return this->gp[eax]; }

    void compute_swarm_health_ratio(std::uint32_t alive, std::uint32_t total) {
        auto &gp = this->gp;
        auto &x = this->s.xmm;
        gp[ebx] = sextend16(alive);
        x[0] = _mm_cvtsi32_ss(x[0], static_cast<std::int32_t>(gp[ebx]));
        x[1] = _mm_cvtsi32_ss(x[1], static_cast<std::int32_t>(total));
        x[0] = _mm_div_ss(x[0], x[1]);
        gp[ebx] = gp[ecx];
    }

    std::uint32_t add_actor_count_a(std::uint32_t cur) {
        return this->flags.plus(cur & 0xffffu, this->gp[ebx] & 0xffffu, 2);
    }

    std::uint32_t add_health_xmm0(std::uint32_t prev_bits) {
        this->s.xmm[0] = ordered_add_ss(this->s.xmm[0], _mm_set_ss(fp_math::f(prev_bits)));
        return fp_math::u(_mm_cvtss_f32(this->s.xmm[0]));
    }

    std::uint32_t mul_weight_factor() {
        auto &gp = this->gp;
        gp[ecx] = this->flags.product(gp[ecx], gp[ebx]);
        return gp[ecx] & 0xffffu;
    }

    std::uint32_t add_u16(std::uint32_t cur, std::uint32_t delta) {
        return this->flags.plus(cur & 0xffffu, delta & 0xffffu, 2);
    }

    std::uint32_t call_actor_active_and_mul(std::uint32_t actor_handle) {
        auto &gp = this->gp;
        gp[ecx] = actor_handle;
        this->call(0x20b758u, 0x20b75du, 0x1ea090u, [&](State &v) { direct_child(v, 0x1ea090u); });
        set_low_word(gp[edx], gp[eax] & 0xffu);
        gp[edx] = this->flags.product(gp[edx], gp[ebx]);
        return gp[edx] & 0xffffu;
    }

    bool has_target_ref(std::uint32_t ref) {
        this->flags.minus(ref, logic::invalid_handle, 4);
        if (this->flags.zf) {
            this->reached(Branch::loop1_no_target_ref);
            return false;
        }
        this->reached(Branch::loop1_has_target_ref);
        return true;
    }

    std::uint32_t compute_prop_ref_ptr(std::uint32_t ref, std::uint32_t data) {
        auto &gp = this->gp;
        gp[eax] = this->flags.logic(ref & 0xffffu, 4);
        gp[eax] = this->flags.product(gp[eax], logic::prop_ref_stride);
        gp[eax] = this->flags.plus(gp[eax], data, 4);
        return gp[eax];
    }

    std::uint32_t scale_target_prop(std::uint32_t handle) {
        auto &gp = this->gp;
        gp[edx] = this->flags.logic(handle & 0xffffu, 4);
        gp[edx] = this->flags.product(gp[edx], logic::target_prop_stride);
        return gp[edx];
    }

    bool call_teams_unfriendly() {
        this->call(0x20b7aau, 0x20b7afu, 0x1e7880u, [&](State &v) { direct_child(v, 0x1e7880u); });
        this->flags.logic(this->gp[eax] & 0xffu, 1);
        if (this->flags.zf) {
            this->reached(Branch::teams_unfriendly_mark);
            return true;
        }
        this->reached(Branch::teams_friendly_skip);
        return false;
    }

    void call_actor_active_discard(std::uint32_t) {
        this->call(0x20b7bcu, 0x20b7c1u, 0x1ea090u, [&](State &v) { direct_child(v, 0x1ea090u); });
    }

    std::uint32_t sextend_prop_alert(std::uint32_t) const { return this->gp[edx] & 0xffffu; }

    bool combat_status_higher(std::uint32_t st, std::uint32_t cur_alert) {
        this->flags.minus(st & 0xffffu, cur_alert & 0xffffu, 2);
        if (this->flags.zf || (this->flags.sf != this->flags.of)) {
            this->reached(Branch::combat_status_le);
            return false;
        }
        this->reached(Branch::combat_status_higher);
        return true;
    }

    void compare_combat_threshold(std::uint32_t st) {
        this->flags.minus(st & 0xffffu, logic::combat_status_alert_threshold, 2);
    }

    bool combat_status_at_least_threshold() {
        if (this->flags.sf != this->flags.of) {
            this->reached(Branch::combat_status_lt_thresh);
            return false;
        }
        this->reached(Branch::combat_status_ge_thresh);
        return true;
    }

    std::uint32_t set_flags2_combat(std::uint32_t cur) {
        return this->flags.logic((cur & 0xffu) | logic::flags2_set_combat_bit, 1);
    }

    bool pop_ebp_and_check_unfriendly(std::uint32_t unfriendly) {
        this->flags.logic(unfriendly & 0xffu, 1);
        this->gp[ebp] = this->pop(0x20b7f9u);
        if (this->flags.zf) {
            this->reached(Branch::unfriendly_skip_bit5);
            return false;
        }
        this->reached(Branch::unfriendly_clear_bit5);
        return true;
    }

    std::uint32_t clear_flags2_friendly(std::uint32_t cur) {
        return this->flags.logic((cur & 0xffu) & logic::flags2_clear_friendly_mask, 1);
    }

    bool weight_positive(std::uint32_t weight) {
        this->flags.logic(weight & 0xffffu, 2);
        if (this->flags.zf || (this->flags.sf != this->flags.of)) {
            this->reached(Branch::weight_nonpositive_skip);
            return false;
        }
        this->reached(Branch::weight_positive_div);
        return true;
    }

    std::uint32_t divide_and_clamp_health(std::uint32_t weight) {
        auto &gp = this->gp;
        auto &x = this->s.xmm;
        gp[edx] = sextend16(weight);
        x[1] = _mm_cvtsi32_ss(x[1], static_cast<std::int32_t>(gp[edx]));
        x[0] = _mm_div_ss(x[0], x[1]);
        x[1] = _mm_xor_ps(x[1], x[1]);
        this->flags.scalar_compare(x[1], x[0], false);
        if (!this->flags.cf && !this->flags.zf) {
            this->reached(Branch::health_clamp_zero);
            x[0] = x[1];
        } else {
            this->reached(Branch::health_keep_nonneg);
        }
        return fp_math::u(_mm_cvtss_f32(x[0]));
    }

    std::uint32_t clear_flags3_dirty(std::uint32_t cur) {
        return this->flags.logic((cur & 0xffu) & logic::flags3_clear_dirty_mask, 1);
    }

    bool is_ai_enabled_pass2_init(std::uint32_t enabled) {
        this->flags.logic(enabled & 0xffu, 1);
        if (this->flags.zf) {
            this->reached(Branch::pass2_ai_disabled);
            return false;
        }
        return true;
    }

    bool prop_handle_is_invalid_p2(std::uint32_t handle) {
        this->flags.minus(handle, logic::invalid_handle, 4);
        if (this->flags.zf) {
            this->reached(Branch::pass2_orphan);
            return true;
        }
        this->reached(Branch::pass2_prop);
        return false;
    }

    std::uint32_t init_centroid_ptrs(std::uint32_t centroid_addr) {
        this->gp[ecx] = centroid_addr;
        this->gp[esi] = centroid_addr;
        return centroid_addr;
    }

    bool is_ai_enabled_loop2(std::uint32_t enabled) {
        this->flags.logic(enabled & 0xffu, 1);
        if (this->flags.zf) {
            this->reached(Branch::loop2_ai_disabled);
            return false;
        }
        return true;
    }

    bool has_next_actor_loop2(std::uint32_t actor) {
        this->flags.minus(actor, logic::invalid_handle, 4);
        if (this->flags.zf) {
            this->reached(Branch::loop2_list_end);
            return false;
        }
        this->reached(Branch::loop2_actor_step);
        return true;
    }

    void copy_p2_actor_to_eax(std::uint32_t actor) {
        this->gp[eax] = actor;
    }

    std::uint32_t scale_actor_eax(std::uint32_t actor) {
        auto &gp = this->gp;
        gp[eax] = this->flags.logic(actor & 0xffffu, 4);
        gp[eax] = this->flags.product(gp[eax], logic::actor_stride);
        return gp[eax];
    }

    std::uint32_t add_centroid_xmm0(std::uint32_t cur_bits) {
        this->s.xmm[0] = ordered_add_ss(this->s.xmm[0], _mm_set_ss(fp_math::f(cur_bits)));
        return fp_math::u(_mm_cvtss_f32(this->s.xmm[0]));
    }

    std::uint32_t add_actor_base_eax(std::uint32_t off, std::uint32_t data) {
        this->gp[eax] = this->flags.plus(off, data, 4);
        return this->gp[eax];
    }

    std::uint32_t sextend_count_a(std::uint32_t) const { return this->gp[eax]; }

    std::uint32_t scale_centroid_first(std::uint32_t count_a_sext) {
        auto &x = this->s.xmm;
        x[0] = _mm_cvtsi32_ss(x[0], static_cast<std::int32_t>(count_a_sext));
        x[1] = ordered_mul_ss(x[1], x[0]);
        return fp_math::u(_mm_cvtss_f32(x[1]));
    }

    std::uint32_t scale_centroid_next() {
        auto &x = this->s.xmm;
        x[1] = ordered_mul_ss(x[1], x[0]);
        return fp_math::u(_mm_cvtss_f32(x[1]));
    }

    bool has_squad(std::uint32_t squad_idx) {
        this->flags.minus(squad_idx & 0xffffu, logic::invalid_index16, 2);
        if (this->flags.zf) {
            this->reached(Branch::no_squad_return);
            return false;
        }
        return true;
    }

    std::uint32_t scale_squad(std::uint32_t squad_idx) {
        auto &gp = this->gp;
        gp[eax] = sextend16(squad_idx);
        gp[ecx] = gp[eax];
        gp[ecx] = this->flags.product(gp[ecx], logic::squad_stride);
        return gp[ecx];
    }

    std::uint32_t add_squad_base(std::uint32_t off, std::uint32_t base) {
        this->gp[ecx] = this->flags.plus(off, base, 4);
        return this->gp[ecx];
    }

    bool squad_bit4_set(std::uint32_t sq_flags) {
        this->flags.logic((sq_flags & 0xffu) & logic::squad_flag_bit4, 1);
        if (!this->flags.zf) {
            this->reached(Branch::squad_bit4_set);
            return true;
        }
        return false;
    }

    bool squad_bit5_set(std::uint32_t sq_flags) {
        this->flags.logic((sq_flags & 0xffu) & logic::squad_flag_bit5, 1);
        if (this->flags.zf) {
            this->reached(Branch::squad_bit5_clear_return);
            return false;
        }
        return true;
    }

    bool squad_has_zone(std::uint32_t zone_idx) {
        this->flags.minus(zone_idx & 0xffffu, logic::invalid_index16, 2);
        if (this->flags.zf) {
            this->reached(Branch::squad_zone_invalid_return);
            return false;
        }
        this->reached(Branch::squad_zone_valid);
        return true;
    }

    bool last_time_invalid(std::uint32_t last_time) {
        this->flags.minus(last_time, logic::invalid_handle, 4);
        if (this->flags.zf) {
            this->reached(Branch::last_time_invalid_tail);
            return true;
        }
        return false;
    }

    bool elapsed_exceeds_threshold(std::uint32_t now, std::uint32_t last_time,
                                   std::uint32_t tick_len_bits, std::uint32_t thresh_bits) {
        auto &gp = this->gp;
        auto &x = this->s.xmm;
        gp[edx] = this->flags.minus(now, last_time, 4);
        x[0] = _mm_cvtsi32_ss(x[0], static_cast<std::int32_t>(gp[edx]));
        x[0] = ordered_mul_ss(x[0], _mm_set_ss(fp_math::f(tick_len_bits)));
        this->flags.scalar_compare(x[0], _mm_set_ss(fp_math::f(thresh_bits)), false);
        if (this->flags.cf || this->flags.zf) {
            this->reached(Branch::timeout_not_exceeded_return);
            return false;
        }
        this->reached(Branch::timeout_exceeded_tail);
        return true;
    }

    void finish_tail_call() {
        auto &gp = this->gp;
        gp[edi] = this->pop(0x20b95eu);
        gp[esi] = this->pop(0x20b95fu);
        gp[ebx] = this->pop(0x20b960u);
        gp[esp] = this->flags.plus(gp[esp], logic::frame_size, 4);
        if (this->cursor) *this->cursor = 0x20b964u;
        this->enter(0x20c710u, [&](State &v) { route_child(v, 0x20c710u, 0x20b964u, true); });
    }

    void finish_return() {
        auto &gp = this->gp;
        gp[edi] = this->pop(0x20b969u);
        gp[esi] = this->pop(0x20b96au);
        gp[ebx] = this->pop(0x20b96bu);
        gp[esp] = this->flags.plus(gp[esp], logic::frame_size, 4);
        this->ret(0x20b96fu, 4u);
        this->publish(0x20b96fu);
    }

    void run() {
        Memory<Adapter> memory{*this};
        logic::rollup_prop_actors(memory, *this);
    }
};

template<class State, class Reference, class Direct, class Route>
bool bridge(State &s, Reference reference, Direct direct_child, Route route_child) {
    return run_owner(s, 0x20b620u, 0x20b96fu, reference_mode(), verify_mode(), coverage(), summary(),
        reference, [&](State &v, std::uint32_t *cursor, Trace<State> *trace) {
            return Adapter<State, Direct, Route>{v, cursor, trace, direct_child, route_child};
        });
}

} // namespace halo2::native_ai_prop_actor_rollup_detail
