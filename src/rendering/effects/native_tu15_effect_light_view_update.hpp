#pragma once
// Boundary adapter for effect light view fade updater, C3300
// (native_tu15_effect_light_view_update_systems.hpp).
// ABI: EDX = light_datum (RET 0); calls direct run_c2a80 five times.
// HALO2_REFERENCE_EFFECT_LIGHT_VIEW_UPDATE=1 restores the translated body.
// HALO2_VERIFY_EFFECT_LIGHT_VIEW_UPDATE=1 records the native run and replays
// the unmodified translated body against it.
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "physics/runtime/native_tu15_matrix_leaves.hpp"
#include "rendering/effects/native_tu15_effect_light_view_update_systems.hpp"

namespace halo2::native_effect_light_view_update_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
using native_tu15_leaves::ordered_mul_ss;
namespace logic = halo2::native_effect_light_view_update;
namespace fp_math = halo2::physics_step_detail;
using Access = logic::effect_light_view_update::Access;
using Outcome = logic::effect_light_view_update::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_EFFECT_LIGHT_VIEW_UPDATE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_EFFECT_LIGHT_VIEW_UPDATE"); return v; }
enum Branch : unsigned { keep_both, clamp_f8_only, clamp_104_only, clamp_both, branch_count };
static_assert(unsigned(Outcome::clamp_both) == Branch::clamp_both);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Effect light view update"}; return v; }

inline constexpr std::uint32_t sites[]{
    0xc3301u, 0xc3306u, 0xc3309u, 0xc330eu, 0xc3324u, 0xc3332u,
    0xc3336u, 0xc3339u, 0xc3350u, 0xc3353u, 0xc335eu, 0xc3366u,
    0xc337au, 0xc337du, 0xc3385u, 0xc338du, 0xc33a1u, 0xc33a4u,
    0xc33acu, 0xc33b4u, 0xc33c8u, 0xc33cbu, 0xc33d0u, 0xc33e2u,
    0xc33e8u, 0xc33f9u, 0xc3404u, 0xc340cu, 0xc3411u, 0xc341au,
    0xc3420u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::fade_3_clamp_write) + 1u);

inline __m128 scalar(std::uint32_t bits) { return _mm_set_ss(fp_math::f(bits)); }
inline std::uint32_t word(__m128 v) { return fp_math::u(_mm_cvtss_f32(v)); }

template<class State, class FadeChild> struct Adapter : Port<State> {
    FadeChild &fade_child;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, FadeChild &fc)
        : Port<State>(s, c, t, {}), fade_child(fc) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }

    void push_local_slot() { this->push(0xc3300u, this->gp[ecx]); }

    std::uint32_t compute_light_ptr(std::uint32_t datum, std::uint32_t lights_data) {
        auto &gp = this->gp;
        gp[edx] = this->flags.logic(datum & 0xffffu, 4);
        gp[edx] = this->flags.product(gp[edx], sizeof(logic::LightRecordLayout));
        gp[edx] = this->flags.plus(gp[edx], lights_data, 4);
        return gp[edx];
    }

    void push_esi() { this->push(0xc3327u, this->gp[esi]); }

    std::uint32_t compute_tag_offset_and_push_edi(std::uint32_t def_datum) {
        auto &gp = this->gp;
        gp[ecx] = this->flags.logic(def_datum & 0xffffu, 4);
        this->push(0xc332eu, gp[edi]);
        gp[ecx] = this->flags.shift(gp[ecx], 4u, 4);
        return gp[ecx];
    }

    void call_fade_0(std::uint32_t pos, std::uint32_t rad) {
        this->push(0xc3340u, logic::fade_table_0_addr);
        this->gp[esi] = pos;
        this->push(0xc3348u, rad);
        this->gp[eax] = pos;
        this->call(0xc334bu, 0xc3350u, logic::fade_eval_target, fade_child);
    }

    std::uint32_t capture_fade_0() {
        this->s.xmm[6] = this->s.xmm[0];
        return word(this->s.xmm[6]);
    }

    void call_fade_1(std::uint32_t pos, std::uint32_t rad) {
        this->push(0xc336du, logic::fade_table_1_addr);
        this->push(0xc3372u, rad);
        this->gp[eax] = pos;
        this->call(0xc3375u, 0xc337au, logic::fade_eval_target, fade_child);
    }

    std::uint32_t capture_fade_1() {
        this->s.xmm[7] = this->s.xmm[0];
        return word(this->s.xmm[7]);
    }

    void call_fade_2(std::uint32_t pos, std::uint32_t rad) {
        this->push(0xc3394u, logic::fade_table_2_addr);
        this->push(0xc3399u, rad);
        this->gp[eax] = pos;
        this->call(0xc339cu, 0xc33a1u, logic::fade_eval_target, fade_child);
    }

    std::uint32_t current_xmm0_bits() const { return word(this->s.xmm[0]); }
    std::uint32_t fade_0_bits() const { return word(this->s.xmm[6]); }

    void call_fade_3(std::uint32_t pos, std::uint32_t rad) {
        this->push(0xc33bbu, logic::fade_table_3_addr);
        this->push(0xc33c0u, rad);
        this->gp[eax] = pos;
        this->call(0xc33c3u, 0xc33c8u, logic::fade_eval_target, fade_child);
    }

    void prepare_fade_4(std::uint32_t pos, std::uint32_t rad, std::uint32_t mul_bits) {
        this->s.xmm[2] = ordered_mul_ss(this->s.xmm[2], scalar(mul_bits));
        this->push(0xc33d8u, logic::fade_table_4_addr);
        this->push(0xc33ddu, rad);
        this->gp[ecx] = this->flags.logic(this->gp[ecx] ^ this->gp[ecx], 4);
        this->gp[eax] = pos;
    }

    std::uint32_t local_slot_addr_in_call4() const { return this->gp[esp] + 0x10u; }

    void call_fade_4() {
        this->call(0xc33f0u, 0xc33f5u, logic::fade_eval_target, fade_child);
    }

    bool compare_fade1_gt_fade0_and_pop_edi() {
        this->flags.scalar_compare(this->s.xmm[7], this->s.xmm[6], false);
        this->gp[edi] = this->pop(0xc33f8u);
        return !this->flags.cf && !this->flags.zf;
    }

    void pop_esi() { this->gp[esi] = this->pop(0xc3401u); }

    std::uint32_t local_slot_addr_post_pop() const { return this->gp[esp]; }

    bool compare_fade3_gt_f8(std::uint32_t f8_bits) {
        this->flags.scalar_compare(this->s.xmm[0], scalar(f8_bits), false);
        return !this->flags.cf && !this->flags.zf;
    }

    void finish() {
        this->gp[ecx] = this->pop(0xc3426u);
        this->ret(0xc3427u, 0u);
        this->publish(0xc3427u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        auto &gp = this->gp;
        using enum Access;
        switch (a) {
        case lights_array_ptr:
        case tag_instances_ptr:
        case radius_read_0:
        case radius_read_1:
        case radius_read_2:
        case radius_read_3:
        case fade_1_copy_read:
            gp[eax] = v;
            break;
        case lights_data_ptr:
        case light_def_datum_read:
        case radius_read_4:
            gp[ecx] = v;
            break;
        case light_def_ptr_read:
            gp[edi] = v;
            break;
        case fade_idx_0_read:
        case fade_idx_1_read:
        case fade_idx_2_read:
        case fade_idx_3_read:
            gp[ecx] = logic::widen16(v);
            break;
        case range_scale_0_read:
        case range_scale_1_read:
        case range_scale_2_read:
        case range_scale_3_read:
        case range_base_4_read:
            this->s.xmm[2] = scalar(v);
            break;
        case local_fade_3_read:
            this->s.xmm[0] = scalar(v);
            break;
        default:
            break;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::effect_light_view_update::run(memory, *this, this->gp[edx]);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class FadeChild>
bool bridge(State &s, Reference reference, FadeChild fade_child) {
    return run_owner(s, 0xc3300u, 0xc3427u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, FadeChild>(v, c, t, fade_child); });
}
} // namespace halo2::native_effect_light_view_update_detail
