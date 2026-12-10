#pragma once
// Boundary adapter for campaign DOF pixel-shader combiner builder, 20F10
// (native_tu15_campaign_dof_shader_apply_systems.hpp).
// ABI: XMM0 = focus_bias, XMM3 = blur_weight -> void (RET 0).
// Dispatches 0x1349E0 (cdecl) and 0x4044B0.
// HALO2_REFERENCE_CAMPAIGN_DOF_SHADER_APPLY=1 restores the translated body.
// HALO2_VERIFY_CAMPAIGN_DOF_SHADER_APPLY=1 records the native run and replays
// the unmodified translated body against it.
#include "campaign/native_tu15_campaign_dof_shader_apply_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "physics/runtime/native_tu15_matrix_leaves.hpp"
#include "physics/runtime/native_tu15_world_leaves.hpp"
#include "physics/runtime/physics_contact_runtime_internal.hpp"
#include <bit>
#include <xmmintrin.h>

namespace halo2::native_campaign_dof_shader_apply_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
using native_tu15_leaves::ordered_mul_ss;
using native_world_leaves_detail::ordered_add_ss;
namespace logic = halo2::native_campaign_dof_shader_apply;
using Access = logic::campaign_dof_shader_apply::Access;
using Outcome = logic::campaign_dof_shader_apply::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_CAMPAIGN_DOF_SHADER_APPLY"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_CAMPAIGN_DOF_SHADER_APPLY"); return v; }
enum Branch : unsigned {
    focus_pos_with_blur,
    focus_pos_no_blur,
    focus_nonpos_with_blur,
    focus_nonpos_no_blur,
    backward_zero_fill,
    branch_count,
};
static_assert(unsigned(Outcome::backward_zero_fill) == Branch::backward_zero_fill);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Campaign DOF shader apply"}; return v; }

inline __m128 scalar(std::uint32_t bits) { return _mm_set_ss(std::bit_cast<float>(bits)); }
inline std::uint32_t bits(__m128 v) { return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(v)); }

inline constexpr std::uint32_t sites[]{
    0x20f13u, 0x20f2eu, 0x20f30u, 0x20f6au, 0x20f77u, 0x20f82u, 0x20f8au, 0x20f90u,
    0x20f98u, 0x20f9eu, 0x20fa6u, 0x20faau, 0x20fb0u, 0x20fb4u, 0x20fb4u, 0x20fb9u,
    0x20fbdu, 0x20fc7u, 0x20fd1u, 0x20fdeu, 0x20fe8u, 0x20ff1u, 0x20ffbu, 0x21001u,
    0x2100bu, 0x21015u, 0x2102fu, 0x21035u, 0x2103bu, 0x21046u, 0x2104bu, 0x21050u,
    0u,       0u,       0x2113fu, 0x2114au, 0x21155u, 0x2115bu, 0x21165u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::dev_def_ptr_92c_write) + 1u);

template<class State, class Dispatch> struct Adapter : Port<State> {
    Dispatch &dispatch_child;
    std::uint32_t dynamic_pc = 0u;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Dispatch &dc)
        : Port<State>(s, c, t, {}), dispatch_child(dc) {}

    std::uint32_t instruction(Access a, std::uint32_t) const {
        if (a == Access::blur_comb_write || a == Access::plain_comb_write) return dynamic_pc;
        return sites[unsigned(a)];
    }

    void set_dynamic_pc(std::uint32_t pc) { dynamic_pc = pc; }
    std::uint32_t esp_off(std::uint32_t off) const { return this->gp[esp] + off; }
    std::uint32_t ecx_val() const { return this->gp[ecx]; }
    std::uint32_t edi_val() const { return this->gp[edi]; }
    bool direction_backward() const { return (this->s.other_flags & 1024u) != 0u; }
    std::uint32_t xmm0_bits() const { return bits(this->s.xmm[0]); }
    std::uint32_t xmm1_bits() const { return bits(this->s.xmm[1]); }
    std::uint32_t xmm2_bits() const { return bits(this->s.xmm[2]); }
    std::uint32_t xmm3_bits() const { return bits(this->s.xmm[3]); }

    void zero_xmm2() { this->s.xmm[2] = _mm_xor_ps(this->s.xmm[2], this->s.xmm[2]); }

    void prologue_and_cmp_blur_zero() {
        auto &gp = this->gp;
        gp[esp] = this->flags.minus(gp[esp], logic::stack_frame_bytes, 4);
        this->push(0x20f1eu, gp[edi]);
        gp[eax] = this->flags.logic(gp[eax] ^ gp[eax], 4);
        this->flags.scalar_compare(this->s.xmm[2], this->s.xmm[3], false);
    }

    std::uint32_t begin_shader_zero() {
        this->gp[ecx] = logic::shader_def_dwords;
        this->gp[edi] = logic::shader_def_base;
        return logic::shader_def_base;
    }

    void step_stosd(std::uint32_t next_edi, std::uint32_t rem) {
        this->gp[edi] = next_edi;
        this->gp[ecx] = rem;
    }

    void clamp_blur_weight() {
        auto &x = this->s.xmm;
        if (!this->flags.cf && !this->flags.zf) {
            x[3] = x[2];
        } else {
            this->flags.scalar_compare(x[3], x[1], false);
            if (!this->flags.cf && !this->flags.zf) {
                x[3] = x[1];
            }
        }
    }

    bool check_focus_positive() {
        auto &x = this->s.xmm;
        this->flags.scalar_compare(x[2], x[0], false);
        this->gp[edi] = 0xc00u;
        if (!this->flags.cf && !this->flags.zf) return false;
        this->flags.scalar_compare(x[0], x[1], false);
        if (!this->flags.cf && !this->flags.zf) {
            x[0] = x[1];
            return true;
        }
        this->flags.scalar_compare(x[0], x[2], false);
        return !this->flags.cf && !this->flags.zf;
    }

    int scale_focus_and_classify(std::uint32_t half_sc) {
        auto &x = this->s.xmm;
        x[0] = ordered_add_ss(x[0], x[1]);
        x[0] = ordered_mul_ss(x[0], scalar(half_sc));
        this->flags.scalar_compare(x[2], x[0], false);
        if (!this->flags.cf && !this->flags.zf) return -1;
        this->flags.scalar_compare(x[0], x[1], false);
        return (!this->flags.cf && !this->flags.zf) ? 1 : 0;
    }

    void x87_push(std::uint32_t b) {
        this->s.fp.push(physics_step_detail::ext(physics_step_detail::f(b)));
        this->s.fp.status &= ~0x200u;
    }

    std::uint32_t x87_mul_spill(std::uint32_t s_bits) {
        this->s.fp.push(physics_step_detail::ext(physics_step_detail::f(s_bits)));
        this->s.fp.status &= ~0x200u;
        this->s.fp.st(1) = physics_step_detail::mul(this->s.fp.st(1), this->s.fp.st(0));
        this->s.fp.pop();
        const std::uint32_t v = physics_contact_runtime_detail::integer_spill(this->s.fp.st(0), this->s.fp.status);
        this->s.fp.pop();
        return v;
    }

    std::uint32_t shift_alpha24(std::uint32_t v) {
        return this->flags.shift(v, 0x18u, 4);
    }

    void set_ecx_30c00() { this->gp[ecx] = 0x30c00u; }

    bool cmp_blur_positive() {
        this->flags.scalar_compare(this->s.xmm[3], this->s.xmm[2], false);
        return !this->flags.cf && !this->flags.zf;
    }

    void set_eax_3() { this->gp[eax] = 3u; }
    void set_eax_8() { this->gp[eax] = 8u; }

    void push_rgb_ptr() {
        this->gp[edx] = this->gp[esp] + 0x10u;
        this->push(0x2102eu, this->gp[edx]);
    }

    std::uint32_t call_pack_rgb() {
        this->push(0x21041u, 0x21046u);
        this->enter(logic::pack_rgb_target, [&](State &st) {
            dispatch_child(st, logic::pack_rgb_target, 0x21041u, false);
        });
        return this->gp[eax];
    }

    void clean_pack_rgb_arg() {
        this->gp[esp] = this->flags.plus(this->gp[esp], 4u, 4);
    }

    std::uint32_t or_stage_flags() {
        this->gp[eax] = this->flags.logic(this->gp[eax] | logic::shader_stage_flags_or, 4);
        return this->gp[eax];
    }

    std::uint32_t set_eax_dev_slot(std::uint32_t dev) {
        this->gp[eax] = dev + 0x924u;
        return this->gp[eax];
    }

    void call_set_pixel_shader_and_finish() {
        this->push(0x2116fu, 0x21174u);
        this->enter(logic::set_pixel_shader_target, [&](State &st) {
            dispatch_child(st, logic::set_pixel_shader_target, 0x2116fu, false);
        });
        this->gp[edi] = this->pop(0x21174u);
        this->gp[esp] = this->flags.plus(this->gp[esp], logic::stack_frame_bytes, 4);
        this->ret(0x21178u, 0u);
        this->publish(0x21178u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        using enum Access;
        if (a == unit_one_read) this->s.xmm[1] = scalar(v);
        else if (a == alpha_scale_read) this->s.xmm[0] = scalar(v);
        else if (a == local_alpha_read) this->gp[eax] = v;
        else if (a == d3d_device_read) this->gp[ecx] = v;
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::campaign_dof_shader_apply::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Dispatch>
bool bridge(State &s, Reference reference, Dispatch dispatch_child) {
    return run_owner(s, 0x20f10u, 0x21178u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, Dispatch>(v, c, t, dispatch_child);
        });
}
} // namespace halo2::native_campaign_dof_shader_apply_detail
