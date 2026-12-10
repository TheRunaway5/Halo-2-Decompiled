#pragma once
// Boundary adapter for AI actor object prop evaluator, 26EFA0
// (native_tu15_ai_actor_evaluate_object_prop_systems.hpp).
// ABI: AL = adopted_bool ([ESP+4] = actor_handle, [ESP+8] = prop_ref_handle) -> RET 8.
// HALO2_REFERENCE_AI_ACTOR_EVALUATE_OBJECT_PROP=1 restores the translated body.
// HALO2_VERIFY_AI_ACTOR_EVALUATE_OBJECT_PROP=1 records the native run and replays
// the unmodified translated body against it.
#include "campaign/ai/native_tu15_ai_actor_evaluate_object_prop_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <bit>
#include <cstddef>
#include <cstdint>
#include <xmmintrin.h>

namespace halo2::native_ai_actor_evaluate_object_prop_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_ai_actor_evaluate_object_prop;
using Access = logic::ai_actor_evaluate_object_prop::Access;
using Outcome = logic::ai_actor_evaluate_object_prop::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_AI_ACTOR_EVALUATE_OBJECT_PROP"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_AI_ACTOR_EVALUATE_OBJECT_PROP"); return v; }
enum Branch : unsigned {
    adopted_kind4,
    rejected_kind3,
    adopted_kind3_unparented,
    adopted_kind3_parented_friendly,
    adopted_kind3_parented_hostile,
    branch_count,
};
static_assert(unsigned(Outcome::adopted_kind3_parented_hostile) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"AI actor evaluate object prop"}; return v; }

inline __m128 scalar(std::uint32_t bits) { return _mm_set_ss(std::bit_cast<float>(bits)); }

inline constexpr std::uint32_t sites[]{
    0x26efa3u, // actors_table_read
    0x26efa8u, // actors_data_read
    0x26efadu, // arg_actor_handle_read
    0x26efb2u, // arg_prop_ref_handle_read
    0x26efcdu, // prop_refs_table_read
    0x26efd4u, // prop_refs_data_read
    0x26efd7u, // prop_ref_target_read
    0x26efddu, // tag_instances_read
    0x26efeeu, // objects_table_read
    0x26eff4u, // objects_data_read
    0x26eff7u, // target_object_ptr_read
    0x26effbu, // target_tag_datum_read
    0x26f006u, // target_tag_def_read
    0x26f00au, // target_parent_check_read
    0x26f011u, // local_tag_def_write
    0x26f015u, // local_result_init_clear
    0x26f020u, // kind4_max_dist_read
    0x26f028u, // prop_ref_dist_kind4_read
    0x26f032u, // actor_kind_kind4_read
    0x26f045u, // actor_prop_obj_kind4_read
    0x26f051u, // actor_cur_dist_kind4_read
    0x26f059u, // prop_ref_dist_kind4_cur_read
    0x26f068u, // local_result_kind4_write
    0x26f06eu, // kind4_default_param_read
    0x26f085u, // arg_prop_ref_kind4_read
    0x26f089u, // actor_kind4_write
    0x26f092u, // prop_ref_target_kind4_read
    0x26f095u, // actor_obj_kind4_write
    0x26f09bu, // arg_actor_kind4_read
    0x26f09fu, // actor_radius_kind4_write
    0x26f0a7u, // actor_substate_kind4_clear
    0x26f0b0u, // actor_ref_kind4_write
    0x26f0b6u, // actor_parent_kind4_reset
    0x26f0c5u, // local_result_kind4_ret_read
    0x26f0d3u, // local_tag_def_reload_read
    0x26f0d7u, // actor_held_obj_read
    0x26f0eau, // objects_table_held_read
    0x26f0efu, // objects_data_held_read
    0x26f0f2u, // held_obj_ptr_read
    0x26f0f6u, // held_tag_datum_read
    0x26f100u, // held_tag_def_read
    0x26f104u, // held_danger_read
    0x26f10bu, // target_danger_read
    0x26f11du, // target_flags_read
    0x26f12fu, // target_vel_x_read
    0x26f137u, // target_vel_y_read
    0x26f13fu, // target_vel_z_read
    0x26f164u, // min_speed_sq_read
    0x26f171u, // target_radius_read
    0x26f176u, // extra_radius_read
    0x26f17eu, // prop_ref_dist_kind3_read
    0x26f188u, // actor_kind_kind3_read
    0x26f1a1u, // actor_prop_obj_kind3_read
    0x26f1a7u, // prop_ref_target_kind3_cmp_read
    0x26f1b0u, // actor_cur_dist_kind3_read
    0x26f1b8u, // prop_ref_dist_kind3_cur_read
    0x26f1cdu, // local_tag_def_kind3_read
    0x26f1d1u, // arg_prop_ref_kind3_read
    0x26f1d5u, // actor_kind3_write
    0x26f1dau, // prop_ref_target_kind3_read
    0x26f1ddu, // actor_obj_kind3_write
    0x26f1e3u, // target_parent_kind3_read
    0x26f1e9u, // actor_parent_kind3_write
    0x26f1efu, // target_radius_kind3_read
    0x26f1f7u, // actor_radius_kind3_write
    0x26f1fdu, // actor_substate_kind3_clear
    0x26f206u, // actor_ref_kind3_write
    0x26f216u, // objects_table_parent_read
    0x26f21bu, // objects_data_parent_read
    0x26f21eu, // parent_obj_ptr_read
    0x26f222u, // parent_team_read
    0x26f229u, // actor_team_read
    0x26f236u, // actor_substate_hostile_write
    0x26f23fu, // arg_actor_kind3_read
    0x26f24au, // local_result_kind3_set
    0x26f24fu, // local_result_final_read
};

template<class State, class Route, class FindPropFlag, class ConsiderActivate> struct Adapter : Port<State> {
    Route &route;
    FindPropFlag &find_prop_flag;
    ConsiderActivate &consider_activate;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r, FindPropFlag &ff, ConsiderActivate &ca)
        : Port<State>(s, c, t, {}), route(r), find_prop_flag(ff), consider_activate(ca) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void sub_esp_local() { this->gp[esp] = this->flags.minus(this->gp[esp], 8u, 4); }
    void save_ebx_ebp() {
        this->push(0x26efabu, this->gp[ebx]);
        this->push(0x26efacu, this->gp[ebp]);
    }
    void save_esi() { this->push(0x26efb1u, this->gp[esi]); }
    void save_edi() { this->push(0x26efd3u, this->gp[edi]); }
    std::uint32_t current_esp() const { return this->gp[esp]; }
    std::uint8_t al_byte() const { return static_cast<std::uint8_t>(this->gp[eax] & 0xffu); }
    std::uint32_t xmm0_scalar_bits() const { return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(this->s.xmm[0])); }

    struct ActorAndRef {
        std::uint32_t actor_ptr;
        std::uint32_t prop_ref_offset;
    };

    ActorAndRef compute_actor_and_ref_offset(std::uint32_t actor_h, std::uint32_t ref_h,
                                             std::uint32_t actors_data, std::uint32_t mask,
                                             std::uint32_t actor_stride, std::uint32_t ref_stride) {
        this->gp[ebp] = this->flags.logic(actor_h & mask, 4);
        this->gp[ebp] = this->flags.product(this->gp[ebp], actor_stride);
        this->gp[esi] = this->flags.logic(ref_h & mask, 4);
        this->gp[esi] = this->flags.product(this->gp[esi], ref_stride);
        this->gp[ebp] = this->flags.plus(this->gp[ebp], actors_data, 4);
        return {this->gp[ebp], this->gp[esi]};
    }

    std::uint32_t add_prop_ref_base(std::uint32_t ref_off, std::uint32_t refs_data) {
        this->gp[esi] = this->flags.plus(ref_off, refs_data, 4);
        return this->gp[esi];
    }

    std::uint32_t compute_object_slot_offset(std::uint32_t handle, std::uint32_t mask) {
        this->gp[ecx] = handle;
        this->gp[ecx] = this->flags.logic(this->gp[ecx] & mask, 4);
        this->gp[edx] = this->gp[ecx] + this->gp[ecx] * 2u;
        return this->gp[edx] * 4u;
    }

    std::uint32_t scale_tag_index(std::uint32_t tag_datum, std::uint32_t mask) {
        this->gp[edx] = this->flags.logic(tag_datum & mask, 4);
        this->gp[edx] = this->flags.shift(this->gp[edx], 4u, 4);
        return this->gp[edx];
    }

    bool compare_invalid(std::uint32_t val, std::uint32_t invalid_val) {
        this->flags.minus(val, invalid_val, 4);
        return this->flags.zf;
    }

    bool compare_xmm0_gt(std::uint32_t rhs_bits) {
        this->flags.scalar_compare(this->s.xmm[0], scalar(rhs_bits), false);
        return !this->flags.cf && !this->flags.zf;
    }

    bool compare_word_lt(std::uint32_t word, std::uint32_t rhs) {
        this->flags.minus(word & 0xffffu, rhs, 2);
        return this->flags.sf != this->flags.of;
    }

    bool last_flags_equal() const { return this->flags.zf; }

    bool compare_equal(std::uint32_t a, std::uint32_t b) {
        this->flags.minus(a, b, 4);
        return this->flags.zf;
    }

    void call_find_active_prop_flag() {
        this->push(0x26f05fu, 0u);
        this->call(0x26f061u, 0x26f066u, 0x26eef0u, find_prop_flag);
    }

    bool test_al_nonzero() {
        const std::uint8_t al = static_cast<std::uint8_t>(this->gp[eax] & 0xffu);
        this->flags.logic(al & al, 1);
        return !this->flags.zf;
    }

    bool test_al_zero() {
        const std::uint8_t al = static_cast<std::uint8_t>(this->gp[eax] & 0xffu);
        this->flags.logic(al & al, 1);
        return this->flags.zf;
    }

    void rep_stosd(std::uint32_t site) {
        const std::uint32_t delta = (this->s.other_flags & 1024u) ? 0xfffffffcu : 4u;
        while (this->gp[ecx] != 0u) {
            this->store(site, this->gp[edi], 4, this->gp[eax]);
            this->gp[edi] += delta;
            --this->gp[ecx];
        }
    }

    void zero_actor_prop_block(std::uint32_t start, std::uint32_t count) {
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
        this->gp[ecx] = count;
        this->gp[edi] = start;
        rep_stosd(0x26f083u);
    }

    void call_consider_activate_kind4() {
        this->call(0x26f0c0u, 0x26f0c5u, 0x265620u, consider_activate);
    }

    void finish_kind4() {
        this->gp[edi] = this->pop(0x26f0c9u);
        this->gp[esi] = this->pop(0x26f0cau);
        this->gp[ebp] = this->pop(0x26f0cbu);
        this->gp[ebx] = this->pop(0x26f0ccu);
        this->gp[esp] = this->flags.plus(this->gp[esp], 8u, 4);
        this->ret(0x26f0d0u, 8u);
        this->publish(0x26f0d0u);
    }

    std::uint32_t compute_held_slot_offset(std::uint32_t held_h, std::uint32_t mask) {
        this->gp[eax] = this->flags.logic(held_h & mask, 4);
        this->gp[edx] = this->gp[eax] + this->gp[eax] * 2u;
        return this->gp[edx] * 4u;
    }

    std::uint32_t scale_held_tag_index(std::uint32_t tag_datum, std::uint32_t mask) {
        this->gp[eax] = this->flags.logic(tag_datum & mask, 4);
        this->gp[eax] = this->flags.shift(this->gp[eax], 4u, 4);
        return this->gp[eax];
    }

    bool compare_held_danger_lt(std::uint32_t held_danger, std::uint32_t target_danger) {
        this->flags.minus(held_danger & 0xffffu, target_danger & 0xffffu, 2);
        const std::uint8_t lt = (this->flags.sf != this->flags.of) ? 1u : 0u;
        this->gp[eax] = (this->gp[eax] & 0xffffff00u) | lt;
        this->flags.logic(lt & lt, 1);
        return !this->flags.zf;
    }

    bool test_bit7(std::uint32_t tag_flags) {
        this->gp[edx] = this->flags.right(tag_flags, 7u, 4, false);
        this->flags.logic((this->gp[edx] & 0xffu) & 1u, 1);
        return !this->flags.zf;
    }

    bool compute_speed_sq_and_compare_gt(std::uint32_t min_speed_sq_bits) {
        this->s.xmm[3] = this->s.xmm[2];
        this->s.xmm[3] = _mm_mul_ss(this->s.xmm[3], this->s.xmm[2]);
        this->s.xmm[2] = this->s.xmm[1];
        this->s.xmm[2] = _mm_mul_ss(this->s.xmm[2], this->s.xmm[1]);
        this->s.xmm[1] = this->s.xmm[0];
        this->s.xmm[3] = _mm_add_ss(this->s.xmm[3], this->s.xmm[2]);
        this->s.xmm[1] = _mm_mul_ss(this->s.xmm[1], this->s.xmm[0]);
        this->s.xmm[3] = _mm_add_ss(this->s.xmm[3], this->s.xmm[1]);
        this->flags.scalar_compare(this->s.xmm[3], scalar(min_speed_sq_bits), false);
        return !this->flags.cf && !this->flags.zf;
    }

    void add_extra_radius(std::uint32_t extra_bits) {
        this->s.xmm[0] = _mm_add_ss(this->s.xmm[0], scalar(extra_bits));
    }

    bool compare_kind3_and_set_edx(std::uint32_t cur_kind, std::uint32_t block_addr) {
        this->flags.minus(cur_kind & 0xffffu, 3u, 2);
        this->gp[edx] = block_addr;
        return this->flags.sf != this->flags.of;
    }

    void zero_actor_prop_block_kind3(std::uint32_t count) {
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
        this->gp[edi] = this->gp[edx];
        this->gp[ecx] = count;
        rep_stosd(0x26f1cbu);
    }

    bool copy_parent_and_compare_invalid(std::uint32_t parent_h, std::uint32_t invalid_val) {
        this->gp[eax] = parent_h;
        this->flags.minus(this->gp[eax], invalid_val, 4);
        return this->flags.zf;
    }

    std::uint32_t compute_parent_slot_offset(std::uint32_t mask) {
        this->gp[eax] = this->flags.logic(this->gp[eax] & mask, 4);
        this->gp[edx] = this->gp[eax] + this->gp[eax] * 2u;
        return this->gp[edx] * 4u;
    }

    void call_team_hostile(std::uint32_t target) {
        this->call_routed(route, 0x26f22du, 0x26f232u, target);
    }

    void call_consider_activate_kind3() {
        this->gp[ecx] = this->gp[edi];
        this->call(0x26f245u, 0x26f24au, 0x265620u, consider_activate);
    }

    void finish_common() {
        this->gp[edi] = this->pop(0x26f253u);
        this->gp[esi] = this->pop(0x26f254u);
        this->gp[ebp] = this->pop(0x26f255u);
        this->gp[ebx] = this->pop(0x26f256u);
        this->gp[esp] = this->flags.plus(this->gp[esp], 8u, 4);
        this->ret(0x26f25au, 8u);
        this->publish(0x26f25au);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t value) {
        using enum Access;
        if (a == actors_table_read || a == prop_ref_target_read || a == prop_ref_target_kind4_read ||
            a == arg_actor_kind4_read || a == actor_held_obj_read || a == objects_table_held_read ||
            a == objects_data_held_read || a == held_tag_datum_read || a == actor_prop_obj_kind3_read ||
            a == local_tag_def_kind3_read || a == objects_table_parent_read || a == parent_obj_ptr_read ||
            a == arg_actor_kind3_read) {
            this->gp[eax] = value;
        } else if (a == actors_data_read || a == prop_refs_table_read || a == objects_table_read ||
                   a == objects_data_read || a == target_tag_def_read || a == arg_prop_ref_kind4_read ||
                   a == local_tag_def_reload_read || a == prop_ref_target_kind3_read ||
                   a == target_radius_kind3_read || a == objects_data_parent_read) {
            this->gp[ecx] = value;
        } else if (a == arg_actor_handle_read) {
            this->gp[ebp] = value;
        } else if (a == arg_prop_ref_handle_read) {
            this->gp[esi] = value;
        } else if (a == prop_refs_data_read || a == tag_instances_read || a == arg_prop_ref_kind3_read) {
            this->gp[edi] = value;
        } else if (a == target_object_ptr_read) {
            this->gp[ebx] = value;
        } else if (a == target_tag_datum_read || a == held_obj_ptr_read || a == held_tag_def_read ||
                   a == target_flags_read || a == target_parent_kind3_read) {
            this->gp[edx] = value;
        } else if (a == actor_kind_kind4_read) {
            this->gp[edx] = (this->gp[edx] & 0xffff0000u) | (value & 0xffffu);
        } else if (a == held_danger_read || a == actor_kind_kind3_read) {
            this->gp[eax] = (this->gp[eax] & 0xffff0000u) | (value & 0xffffu);
        } else if (a == parent_team_read) {
            this->gp[esi] = (this->gp[esi] & 0xffff0000u) | (value & 0xffffu);
        } else if (a == actor_team_read) {
            this->gp[ecx] = (this->gp[ecx] & 0xffff0000u) | (value & 0xffffu);
        } else if (a == local_result_kind4_ret_read || a == local_result_final_read) {
            this->gp[eax] = (this->gp[eax] & 0xffffff00u) | (value & 0xffu);
        } else if (a == kind4_max_dist_read || a == actor_cur_dist_kind4_read ||
                   a == kind4_default_param_read || a == target_vel_z_read ||
                   a == target_radius_read || a == actor_cur_dist_kind3_read) {
            this->s.xmm[0] = scalar(value);
        } else if (a == target_vel_x_read) {
            this->s.xmm[2] = scalar(value);
        } else if (a == target_vel_y_read) {
            this->s.xmm[1] = scalar(value);
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::ai_actor_evaluate_object_prop::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route, class FindPropFlag, class ConsiderActivate>
bool bridge(State &s, Reference reference, Route route, FindPropFlag find_prop_flag, ConsiderActivate consider_activate) {
    return run_owner(s, 0x26efa0u, 0x26f25au, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, Route, FindPropFlag, ConsiderActivate>(v, c, t, route, find_prop_flag, consider_activate);
        });
}
} // namespace halo2::native_ai_actor_evaluate_object_prop_detail
