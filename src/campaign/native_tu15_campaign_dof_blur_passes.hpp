#pragma once
// Boundary adapter for campaign DOF multi-pass blur driver, 21180
// (native_tu15_campaign_dof_blur_passes_systems.hpp).
// ABI: EAX = initial_surface, 10 stack args (40 bytes) -> EAX = result_surface (RET 40).
// Direct call: 0x20F10; dispatches 0x14F40, 0x34A80, 0x35190.
// HALO2_REFERENCE_CAMPAIGN_DOF_BLUR_PASSES=1 restores the translated body.
// HALO2_VERIFY_CAMPAIGN_DOF_BLUR_PASSES=1 records the native run and replays
// the unmodified translated body against it.
#include "campaign/native_tu15_campaign_dof_blur_passes_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "physics/runtime/native_tu15_matrix_leaves.hpp"
#include "physics/runtime/native_tu15_world_leaves.hpp"
#include <bit>
#include <xmmintrin.h>

namespace halo2::native_campaign_dof_blur_passes_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
using native_tu15_leaves::ordered_mul_ss;
using native_world_leaves_detail::ordered_add_ss;
namespace logic = halo2::native_campaign_dof_blur_passes;
using Access = logic::campaign_dof_blur_passes::Access;
using Outcome = logic::campaign_dof_blur_passes::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_CAMPAIGN_DOF_BLUR_PASSES"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_CAMPAIGN_DOF_BLUR_PASSES"); return v; }
enum Branch : unsigned {
    no_passes_keep_source,
    shader_only_copy_final,
    single_fractional_pass,
    multi_pass_clamped,
    branch_count,
};
static_assert(unsigned(Outcome::multi_pass_clamped) == Branch::multi_pass_clamped);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Campaign DOF blur passes"}; return v; }

inline __m128 scalar(std::uint32_t bits) { return _mm_set_ss(std::bit_cast<float>(bits)); }
inline std::uint32_t bits(__m128 v) { return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(v)); }

inline constexpr std::uint32_t sites[]{
    0x21188u, 0x2118du, 0x21195u, 0x21199u, 0x211a1u, 0x211a7u, 0x211b5u, 0x211c4u,
    0x211ccu, 0x211d9u, 0x211e6u, 0x211f3u, 0x21207u, 0x21212u, 0x2121eu, 0x21240u,
    0x21243u, 0x2124du, 0x21252u, 0x21257u, 0x2125fu, 0x21264u, 0x21269u, 0x21273u,
    0x21278u, 0x2127du, 0x2128fu, 0x21293u, 0x21299u, 0x2129fu, 0x212adu, 0x212c1u,
    0x212ccu, 0x212d3u, 0x212dbu, 0x212e1u, 0x212e7u, 0x212ebu, 0x212f2u, 0x212f8u,
    0x212feu, 0x2130bu, 0x21319u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::final_target_read) + 1u);

template<class State, class Dispatch, class CallShader> struct Adapter : Port<State> {
    Dispatch dispatch_child;
    CallShader call_shader;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Dispatch dc, CallShader cs)
        : Port<State>(s, c, t, {}), dispatch_child(dc), call_shader(cs) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_off(std::uint32_t off) const { return this->gp[esp] + off; }
    std::uint32_t xmm0_bits() const { return bits(this->s.xmm[0]); }
    std::uint32_t xmm3_bits() const { return bits(this->s.xmm[3]); }
    std::uint32_t xmm4_bits() const { return bits(this->s.xmm[4]); }

    std::uint32_t prologue_push_and_save_edi() {
        auto &gp = this->gp;
        this->push(0x21180u, gp[ecx]);
        this->s.xmm[4] = _mm_xor_ps(this->s.xmm[4], this->s.xmm[4]);
        this->push(0x21184u, gp[esi]);
        this->push(0x21185u, gp[edi]);
        gp[edi] = gp[eax];
        return gp[edi];
    }

    bool cmp_invalid_surface(std::uint32_t v) {
        this->flags.minus(v, logic::invalid_surface, 4);
        return this->flags.zf;
    }

    bool test_nonzero_byte(std::uint32_t v) {
        this->flags.logic((v & 0xffu) & (v & 0xffu), 1);
        return !this->flags.zf;
    }

    void call_shader_apply_and_zero_xmm4() {
        this->push(0x211adu, 0x211b2u);
        this->enter(0x20f10u, [&](State &st) { call_shader(st); });
        this->s.xmm[4] = _mm_xor_ps(this->s.xmm[4], this->s.xmm[4]);
    }

    bool cmp_pass_count_positive() {
        this->flags.scalar_compare(this->s.xmm[1], this->s.xmm[4], false);
        return !this->flags.cf && !this->flags.zf;
    }

    void sub_one_minus_decay_t() {
        this->s.xmm[2] = this->s.xmm[3];
        this->s.xmm[2] = _mm_sub_ss(this->s.xmm[2], this->s.xmm[0]);
    }

    std::uint32_t finish_step_decay_and_push_ebx(std::uint32_t decay_sc) {
        this->s.xmm[0] = ordered_mul_ss(this->s.xmm[0], scalar(decay_sc));
        this->push(0x211e1u, this->gp[ebx]);
        this->s.xmm[2] = ordered_add_ss(this->s.xmm[2], this->s.xmm[0]);
        return bits(this->s.xmm[2]);
    }

    void push_ebp_loop_entry() {
        this->push(0x211ecu, this->gp[ebp]);
    }

    int sub_remaining_and_classify(std::uint32_t cur_pass) {
        auto &x = this->s.xmm;
        x[0] = x[1];
        x[0] = _mm_sub_ss(x[0], scalar(cur_pass));
        this->flags.scalar_compare(x[4], x[0], false);
        if (!this->flags.cf && !this->flags.zf) return -1;
        this->flags.scalar_compare(x[0], x[3], false);
        return (!this->flags.cf && !this->flags.zf) ? 1 : 0;
    }

    bool cmp_rem_positive() {
        this->flags.scalar_compare(this->s.xmm[0], this->s.xmm[4], false);
        return !this->flags.cf && !this->flags.zf;
    }

    std::uint32_t init_sampler_loop() {
        this->gp[ebx] = this->flags.logic(this->gp[ebx] ^ this->gp[ebx], 4);
        this->gp[esi] = logic::sampler_stage_base;
        return logic::sampler_stage_base;
    }

    void call_sampler_bind() {
        this->push(0x21230u, 0x21235u);
        this->enter(logic::sampler_bind_target, [&](State &st) {
            dispatch_child(st, logic::sampler_bind_target, 0x21230u, false);
        });
    }

    std::uint32_t compute_stage_bit_and_zero_ecx(std::uint32_t) {
        auto &gp = this->gp;
        gp[ecx] = gp[ebx];
        gp[eax] = 1u;
        gp[eax] = this->flags.shift(gp[eax], gp[ecx] & 0xffu, 4);
        gp[ecx] = this->flags.logic(gp[ecx] ^ gp[ecx], 4);
        return gp[eax];
    }

    std::uint32_t or_dirty_mask(std::uint32_t dirty, std::uint32_t bit) {
        this->gp[ebp] = this->flags.logic(dirty | bit, 4);
        return this->gp[ebp];
    }

    void set_edx_const(std::uint32_t v) { this->gp[edx] = v; }

    std::uint32_t advance_sampler_stage(std::uint32_t stage_ptr, std::uint32_t) {
        this->gp[esi] = this->flags.plus(stage_ptr, logic::sampler_stage_stride, 4);
        this->gp[ebx] = this->flags.increment(this->gp[ebx], 4, false);
        return this->gp[esi];
    }

    bool more_sampler_stages(std::uint32_t stage_ptr) {
        this->flags.minus(stage_ptr, logic::sampler_stage_end, 4);
        return this->flags.sf != this->flags.of;
    }

    std::uint32_t mul_clamped_by_weight(std::uint32_t weight_bits) {
        this->s.xmm[0] = ordered_mul_ss(this->s.xmm[0], scalar(weight_bits));
        return bits(this->s.xmm[0]);
    }

    void push_draw_args_before_weight(std::uint32_t blend_mode) {
        const std::uint32_t z = this->gp[ecx];
        this->push(0x212a3u, z);
        this->push(0x212a4u, blend_mode);
        this->push(0x212a5u, logic::draw_quad_stage_count);
        this->push(0x212a7u, logic::float_one_bits);
        this->push(0x212acu, z);
    }

    void push_draw_args_after_weight(std::uint32_t src_surf) {
        const std::uint32_t z = this->gp[ecx];
        this->push(0x212b2u, logic::float_one_bits);
        this->push(0x212b7u, z);
        this->push(0x212b8u, z);
        this->push(0x212b9u, logic::draw_quad_blend_flags);
        this->push(0x212beu, logic::draw_quad_mode);
        this->push(0x212c0u, src_surf);
    }

    void call_draw_blur_quad() {
        this->push(0x212c7u, 0x212ccu);
        this->enter(logic::draw_blur_quad_target, [&](State &st) {
            dispatch_child(st, logic::draw_blur_quad_target, 0x212c7u, false);
        });
    }

    void zero_xmm4() { this->s.xmm[4] = _mm_xor_ps(this->s.xmm[4], this->s.xmm[4]); }

    std::uint32_t decay_weight(std::uint32_t prev_w) {
        this->s.xmm[0] = this->s.xmm[2];
        this->s.xmm[0] = ordered_mul_ss(this->s.xmm[0], scalar(prev_w));
        return bits(this->s.xmm[0]);
    }

    std::uint32_t increment_pass_index(std::uint32_t prev_p) {
        this->s.xmm[0] = scalar(prev_p);
        this->s.xmm[0] = ordered_add_ss(this->s.xmm[0], this->s.xmm[3]);
        return bits(this->s.xmm[0]);
    }

    bool cmp_more_passes() {
        this->flags.scalar_compare(this->s.xmm[1], this->s.xmm[0], false);
        return !this->flags.cf && !this->flags.zf;
    }

    void pop_ebp_ebx() {
        this->gp[ebp] = this->pop(0x21317u);
        this->gp[ebx] = this->pop(0x21318u);
    }

    bool check_need_resolve(std::uint32_t final_target) {
        this->flags.minus(final_target, logic::invalid_surface, 4);
        if (this->flags.zf) return false;
        this->flags.minus(final_target, this->gp[edi], 4);
        return !this->flags.zf;
    }

    void call_resolve_and_finish(std::uint32_t final_target) {
        this->push(0x21326u, final_target);
        this->push(0x21327u, this->gp[edi]);
        this->push(0x21328u, 0x2132du);
        this->enter(logic::resolve_surface_target, [&](State &st) {
            dispatch_child(st, logic::resolve_surface_target, 0x21328u, false);
        });
        this->gp[edi] = this->pop(0x2132du);
        this->gp[eax] = final_target;
        this->gp[esi] = this->pop(0x21330u);
        this->gp[ecx] = this->pop(0x21331u);
        this->ret(0x21332u, logic::stack_cleanup_bytes);
        this->publish(0x21332u);
    }

    void finish_keep_edi() {
        this->gp[eax] = this->gp[edi];
        this->gp[edi] = this->pop(0x21337u);
        this->gp[esi] = this->pop(0x21338u);
        this->gp[ecx] = this->pop(0x21339u);
        this->ret(0x2133au, logic::stack_cleanup_bytes);
        this->publish(0x2133au);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        using enum Access;
        if (a == apply_shader_flag_read) this->gp[eax] = (this->gp[eax] & ~0xffu) | (v & 0xffu);
        else if (a == shader_focus_bias_read) this->s.xmm[0] = scalar(v);
        else if (a == shader_blur_weight_read) this->s.xmm[3] = scalar(v);
        else if (a == pass_count_entry_read) this->s.xmm[1] = scalar(v);
        else if (a == unit_one_setup_read) this->s.xmm[3] = scalar(v);
        else if (a == decay_t_read) this->s.xmm[0] = scalar(v);
        else if (a == dirty_mask_read) this->gp[ebp] = v;
        else if (a == blend_mode_read) this->gp[eax] = v;
        else if (a == clamped_step_draw_read) this->s.xmm[0] = scalar(v);
        else if (a == surface_src_read) this->gp[edi] = v;
        else if (a == surface_dst_reload) this->gp[ecx] = v;
        else if (a == unit_one_reload) this->s.xmm[3] = scalar(v);
        else if (a == pass_count_reload) this->s.xmm[1] = scalar(v);
        else if (a == step_decay_reload) this->s.xmm[2] = scalar(v);
        else if (a == final_target_read) this->gp[esi] = v;
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::campaign_dof_blur_passes::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Dispatch, class CallShader>
bool bridge(State &s, Reference reference, Dispatch dispatch_child, CallShader call_shader) {
    return run_owner(s, 0x21180u, 0x2133au, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, Dispatch, CallShader>(v, c, t, dispatch_child, call_shader);
        });
}
} // namespace halo2::native_campaign_dof_blur_passes_detail
