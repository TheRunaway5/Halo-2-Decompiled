#pragma once
// Boundary adapter for shader conveyor UV velocity evaluator, 355D0
// (native_tu15_shader_conveyor_uv_velocity_systems.hpp).
// ABI: EAX = shader_datum, [ESP+4]=prop_idx, [ESP+8]=out_u, [ESP+12]=out_v -> AL=bool (RET 12).
// HALO2_REFERENCE_SHADER_CONVEYOR_UV_VELOCITY=1 restores the translated body.
// HALO2_VERIFY_SHADER_CONVEYOR_UV_VELOCITY=1 records the native run and replays
// the unmodified translated body against it.
#include "rendering/world/native_tu15_shader_conveyor_uv_velocity_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <bit>
#include <cstddef>
#include <cstdint>
#include <xmmintrin.h>

namespace halo2::native_shader_conveyor_uv_velocity_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_shader_conveyor_uv_velocity;
using Access = logic::shader_conveyor_uv_velocity::Access;
using Outcome = logic::shader_conveyor_uv_velocity::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SHADER_CONVEYOR_UV_VELOCITY"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SHADER_CONVEYOR_UV_VELOCITY"); return v; }
enum Branch : unsigned {
    no_anim_block,
    empty_entries,
    no_matching_type,
    computed_u_ranged,
    computed_v_direct,
    computed_both_u_and_v,
    branch_count,
};
static_assert(unsigned(Outcome::computed_both_u_and_v) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Shader conveyor UV velocity"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x355d3u, // tag_instances_read
    0x355e4u, // shader_def_ptr_read
    0x355e8u, // arg_out_u_init_read
    0x355ecu, // arg_out_v_init_read
    0x355f2u, // postprocess_ptr_read
    0x355f5u, // out_u_zero_write
    0x355f9u, // arg_prop_idx_read
    0x355fdu, // out_v_zero_write
    0x35601u, // prop_to_anim_ptr_read
    0x35604u, // anim_block_index_read
    0x3560eu, // local_found_init_write
    0x35618u, // anim_packed_ptr_read
    0x3561eu, // packed_word_init_read
    0x35624u, // anim_entries_ptr_read
    0x35632u, // local_packed_ptr_write
    0x35640u, // entry_type_read
    0x35654u, // entry_func_idx_read
    0x35657u, // functions_ptr_read
    0x3565au, // const_one_period_read
    0x35668u, // local_period_default_write
    0x3566eu, // func_period_read
    0x3567fu, // local_period_override_write
    0x35691u, // t0_data_ptr_read
    0x35694u, // t0_flags_read
    0x356a0u, // t0_range_min_read
    0x356a5u, // t0_range_max_read
    0x356acu, // t0_const_one_read
    0x356c8u, // local_v0_ranged_write
    0x356d0u, // local_v0_direct_write
    0x356e2u, // t1_data_ptr_read
    0x356e5u, // t1_flags_read
    0x356f1u, // t1_range_min_read
    0x356f6u, // t1_range_max_read
    0x356fdu, // t1_const_one_read
    0x3571cu, // entry_type_store_read
    0x35723u, // local_v0_sub_read
    0x35729u, // local_period_div_read
    0x35734u, // arg_out_v_write_read
    0x35738u, // out_v_vel_write
    0x3573eu, // arg_out_u_write_read
    0x35742u, // out_u_vel_write
    0x35746u, // local_found_inc_read
    0x3574du, // local_packed_ptr_reload_read
    0x35752u, // local_found_inc_write
    0x35756u, // packed_word_loop_read
    0x3576au, // local_found_final_read
};

template<class State, class Route> struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r)
        : Port<State>(s, c, t, {}), route(r) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_off(std::uint32_t d) const { return this->gp[esp] + d; }
    std::uint32_t eax_reg() const { return this->gp[eax]; }
    std::uint32_t ecx_reg() const { return this->gp[ecx]; }
    std::uint32_t esi_reg() const { return this->gp[esi]; }
    static float as_f(std::uint32_t bits) { return std::bit_cast<float>(bits); }
    static std::uint32_t as_u(float v) { return std::bit_cast<std::uint32_t>(v); }
    std::uint32_t xmm0_bits() const { return as_u(_mm_cvtss_f32(this->s.xmm[0])); }
    std::uint32_t xmm1_bits() const { return as_u(_mm_cvtss_f32(this->s.xmm[1])); }

    void reserve_stack() {
        this->gp[esp] = this->flags.minus(this->gp[esp], logic::stack_frame_bytes, 4);
    }

    std::uint32_t zero_xmm0_and_tag_offset() {
        this->s.xmm[0] = _mm_xor_ps(this->s.xmm[0], this->s.xmm[0]);
        this->gp[eax] = this->flags.logic(this->gp[eax] & logic::datum_index_mask, 4);
        this->gp[eax] = this->flags.shift(this->gp[eax], logic::tag_entry_shift, 4);
        return this->gp[eax];
    }

    void push_ebx_ebp() {
        this->push(0x355f0u, this->gp[ebx]);
        this->push(0x355f1u, this->gp[ebp]);
    }

    bool check_anim_block(std::uint16_t raw_blk) {
        this->gp[eax] = std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(raw_blk)));
        this->gp[ebx] = this->flags.logic(this->gp[ebx] ^ this->gp[ebx], 4);
        this->flags.minus(this->gp[eax], logic::invalid_anim_block, 4);
        return !this->flags.zf;
    }

    std::uint32_t set_packed_ptr(std::uint32_t packed_base, std::uint32_t blk_idx) {
        this->gp[ecx] = packed_base + blk_idx * 2u;
        return this->gp[ecx];
    }

    void prepare_packed_and_push_esi(std::uint16_t pw) {
        this->gp[edx] = std::uint32_t(pw);
        this->push(0x35623u, this->gp[esi]);
    }

    bool split_packed_and_check_count(std::uint16_t) {
        this->gp[edx] = this->flags.logic(this->gp[edx] & logic::start_index_mask, 4);
        this->gp[eax] = this->flags.right(this->gp[eax], logic::entry_count_shift, 4, false);
        this->flags.logic(this->gp[eax] & this->gp[eax], 4);
        return !this->flags.zf && (this->flags.sf == this->flags.of);
    }

    void advance_entries_base(std::uint32_t entries_base) {
        this->gp[esi] = entries_base + this->gp[edx] * 4u;
    }

    void push_edi() { this->push(0x3563fu, this->gp[edi]); }
    void pop_esi() { this->gp[esi] = this->pop(0x35769u); }

    bool is_uv_translation_type(std::uint16_t etype) {
        this->flags.minus(etype, logic::anim_type_u_translation, 2);
        if (this->flags.zf) return true;
        this->flags.minus(etype, logic::anim_type_v_translation, 2);
        return this->flags.zf;
    }

    std::uint32_t resolve_func_and_set_xmm1(std::uint16_t raw_fidx, std::uint32_t funcs_base, std::uint32_t one_bits) {
        this->s.xmm[1] = _mm_set_ss(as_f(one_bits));
        this->gp[eax] = std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(raw_fidx)));
        this->gp[eax] = this->gp[eax] + this->gp[eax] * 4u;
        this->gp[ecx] = funcs_base + this->gp[eax] * 4u;
        return this->gp[ecx];
    }

    bool is_nonzero_period(std::uint32_t fperiod) {
        this->s.xmm[1] = _mm_set_ss(as_f(fperiod));
        this->flags.scalar_compare(this->s.xmm[1], this->s.xmm[0], true);
        const std::uint32_t ah = (this->flags.bits() | 2u) & 0xffu;
        this->gp[eax] = (this->gp[eax] & ~0xff00u) | (ah << 8u);
        this->flags.logic(ah & 0x44u, 1);
        return this->flags.pf;
    }

    void set_xmm0_from_xmm1() { this->s.xmm[0] = this->s.xmm[1]; }

    std::uint32_t call_eval_t0(std::uint32_t func_ptr, std::uint32_t target) {
        this->push(0x35685u, 0u);
        this->gp[edi] = func_ptr + std::uint32_t(offsetof(logic::AnimFunction, mapping_header));
        this->push(0x3568au, 0u);
        this->call_routed(route, 0x3568cu, 0x35691u, target);
        return this->gp[edi];
    }

    void call_eval_t1(std::uint32_t one_bits, std::uint32_t target) {
        this->push(0x356d6u, 0u);
        this->push(0x356d8u, one_bits);
        this->call_routed(route, 0x356ddu, 0x356e2u, target);
    }

    bool is_ranged_mapping(std::uint8_t flags_byte) {
        this->flags.logic(std::uint32_t(flags_byte) & std::uint32_t(logic::unranged_flag_mask), 1);
        return this->flags.zf;
    }

    bool compare_zero_gt_xmm0() {
        this->s.xmm[3] = _mm_xor_ps(this->s.xmm[3], this->s.xmm[3]);
        this->flags.scalar_compare(this->s.xmm[3], this->s.xmm[0], false);
        return !this->flags.cf && !this->flags.zf;
    }

    void load_range_xmm2_xmm1(std::uint32_t rmin, std::uint32_t rmax) {
        this->s.xmm[2] = _mm_set_ss(as_f(rmin));
        this->s.xmm[1] = _mm_set_ss(as_f(rmax));
    }

    bool compare_xmm0_gt_one(std::uint32_t one_bits) {
        this->s.xmm[3] = _mm_set_ss(as_f(one_bits));
        this->flags.scalar_compare(this->s.xmm[0], this->s.xmm[3], false);
        return !this->flags.cf && !this->flags.zf;
    }

    void assign_xmm0_from_xmm3() { this->s.xmm[0] = this->s.xmm[3]; }

    void lerp_xmm1() {
        auto &x = this->s.xmm;
        x[1] = _mm_sub_ss(x[1], x[2]);
        x[1] = _mm_mul_ss(x[1], x[0]);
        x[1] = _mm_add_ss(x[1], x[2]);
    }

    void lerp_xmm1_to_xmm0() {
        lerp_xmm1();
        this->s.xmm[0] = this->s.xmm[1];
    }

    bool sub_four_from_type(std::uint16_t raw_type) {
        this->gp[eax] = std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(raw_type)));
        this->gp[eax] = this->flags.minus(this->gp[eax], logic::anim_type_u_translation, 4);
        return this->flags.zf;
    }

    void compute_velocity(std::uint32_t v0_bits, std::uint32_t per_bits) {
        this->s.xmm[0] = _mm_sub_ss(this->s.xmm[0], _mm_set_ss(as_f(v0_bits)));
        this->s.xmm[0] = _mm_div_ss(this->s.xmm[0], _mm_set_ss(as_f(per_bits)));
    }

    bool dec_is_v() {
        this->gp[eax] = this->flags.increment(this->gp[eax], 4, true);
        return this->flags.zf;
    }

    void zero_xmm0() {
        this->s.xmm[0] = _mm_xor_ps(this->s.xmm[0], this->s.xmm[0]);
    }

    std::uint32_t inc_found(std::uint32_t cur) {
        this->gp[eax] = this->flags.increment(cur, 4, false);
        return this->gp[eax];
    }

    bool advance_loop(std::uint16_t pw) {
        this->gp[edx] = std::uint32_t(pw);
        this->gp[esi] = this->flags.plus(this->gp[esi], 4u, 4);
        this->gp[ebx] = this->flags.increment(this->gp[ebx], 4, false);
        this->gp[edx] = this->flags.right(this->gp[edx], logic::entry_count_shift, 4, false);
        this->flags.minus(this->gp[ebx], this->gp[edx], 4);
        return this->flags.sf != this->flags.of;
    }

    void pop_edi_esi() {
        this->gp[edi] = this->pop(0x35768u);
        this->gp[esi] = this->pop(0x35769u);
    }

    void finish(std::uint32_t fc) {
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
        this->flags.logic(fc & fc, 4);
        this->gp[ebp] = this->pop(0x35772u);
        const std::uint32_t al = (!this->flags.zf && (this->flags.sf == this->flags.of)) ? 1u : 0u;
        this->gp[eax] = (this->gp[eax] & ~0xffu) | al;
        this->gp[ebx] = this->pop(0x35776u);
        this->gp[esp] = this->flags.plus(this->gp[esp], logic::stack_frame_bytes, 4);
        this->ret(0x3577au, logic::ret_pop_bytes);
        this->publish(0x3577au);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t value) {
        using enum Access;
        if (a == tag_instances_read || a == arg_out_v_init_read || a == anim_packed_ptr_read
            || a == functions_ptr_read || a == local_packed_ptr_reload_read || a == local_found_final_read)
            this->gp[ecx] = value;
        else if (a == shader_def_ptr_read || a == prop_to_anim_ptr_read || a == arg_out_v_write_read)
            this->gp[edx] = value;
        else if (a == arg_out_u_init_read || a == arg_prop_idx_read || a == packed_word_init_read
                 || a == t0_data_ptr_read || a == arg_out_u_write_read || a == local_found_inc_read)
            this->gp[eax] = value;
        else if (a == postprocess_ptr_read) this->gp[ebp] = value;
        else if (a == anim_entries_ptr_read) this->gp[esi] = value;
        else if (a == entry_type_read) this->gp[eax] = (this->gp[eax] & ~0xffffu) | (value & 0xffffu);
        else if (a == t1_data_ptr_read) this->gp[edi] = value;
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::shader_conveyor_uv_velocity::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x355d0u, 0x3577au, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_shader_conveyor_uv_velocity_detail
