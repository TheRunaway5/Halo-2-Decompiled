#pragma once
// Boundary adapter for effect light distance fade calculation, C2A80
// (native_tu15_effect_light_fade_systems.hpp).
// ABI: EAX = light_pos_ptr, ECX = table_index, XMM2 = range_scale,
// [ESP+4] = light_radius (overwritten with excess), [ESP+8] = table_ptr;
// returns fade in XMM0, RET 8.
// HALO2_REFERENCE_EFFECT_LIGHT_FADE=1 restores the translated body.
// HALO2_VERIFY_EFFECT_LIGHT_FADE=1 records the native run and replays
// the unmodified translated body against it.
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "physics/runtime/physics_solver_internal.hpp"
#include "rendering/effects/native_tu15_effect_light_fade_systems.hpp"

namespace halo2::native_effect_light_fade_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_effect_light_fade;
namespace fp_math = halo2::physics_step_detail;
using Access = logic::effect_light_fade::Access;
using Outcome = logic::effect_light_fade::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_EFFECT_LIGHT_FADE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_EFFECT_LIGHT_FADE"); return v; }
enum Branch : unsigned {
    clamped_below_gt_min,
    clamped_below_le_min,
    clamped_above_gt_min,
    clamped_above_le_min,
    interpolated_gt_min,
    interpolated_le_min,
    branch_count,
};
static_assert(unsigned(Outcome::interpolated_le_min) == Branch::interpolated_le_min);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Effect light fade"}; return v; }

inline constexpr std::uint32_t sites[]{
    0xc2a80u, 0xc2a82u, 0xc2a8du, 0xc2a93u, 0xc2a99u, 0xc2a9fu, 0xc2aa2u,
    0xc2aa6u, 0xc2ac4u, 0xc2ac8u, 0xc2acbu, 0xc2ad4u, 0xc2ae7u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::unit_one_read) + 1u);

inline __m128 scalar(std::uint32_t bits) { return _mm_set_ss(fp_math::f(bits)); }

template<class State, class Spill> struct Adapter : Port<State> {
    Spill &spill;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Spill &sp)
        : Port<State>(s, c, t, {}), spill(sp) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }

    std::uint32_t radius_arg_addr() const {
        return this->gp[esp] + offsetof(logic::LightFadeStackArgsLayout, light_radius);
    }
    std::uint32_t table_ptr_addr() const {
        return this->gp[esp] + offsetof(logic::LightFadeStackArgsLayout, table_ptr);
    }

    void push_x87_single(std::uint32_t bits) {
        auto &fp = this->s.fp;
        fp.push(fp_math::ext(fp_math::f(bits)));
        fp.status &= ~0x200u;
    }

    void sub_x87_single(std::uint32_t bits) {
        auto &fp = this->s.fp;
        fp.st(0) = fp_math::sub(fp.st(0), fp_math::ext(fp_math::f(bits)));
    }

    bool compare_range_gt_min(std::uint32_t) {
        this->flags.scalar_compare(this->s.xmm[2], this->s.xmm[4], false);
        return !this->flags.cf && !this->flags.zf;
    }

    void copy_range_to_xmm0() {
        this->s.xmm[0] = this->s.xmm[2];
    }

    void compute_distance_x87() {
        auto &fp = this->s.fp;
        this->at(0xc2aacu);
        fp.push(fp.st(0));
        fp.status &= ~0x200u;
        fp.st(0) = fp_math::mul(fp.st(0), fp.st(1));

        this->at(0xc2ab0u);
        fp.push(fp.st(3));
        fp.status &= ~0x200u;
        fp.st(0) = fp_math::mul(fp.st(0), fp.st(4));
        fp.st(1) = fp_math::add(fp.st(1), fp.st(0));
        fp.pop();

        this->at(0xc2ab6u);
        fp.push(fp.st(2));
        fp.status &= ~0x200u;
        fp.st(0) = fp_math::mul(fp.st(0), fp.st(3));
        fp.st(1) = fp_math::add(fp.st(1), fp.st(0));
        fp.pop();

        fp.st(0) = physics_solver_detail::root(fp.st(0));
        fp.st(3) = fp.st(0);
        fp.status &= ~0x200u;
        fp.pop();
        fp.st(0) = fp.st(0);
        fp.status &= ~0x200u;
        fp.pop();
        fp.st(0) = fp.st(0);
        fp.status &= ~0x200u;
        fp.pop();
    }

    std::uint32_t spill_excess_x87() {
        auto &fp = this->s.fp;
        this->at(0xc2acbu);
        return spill(fp.st(0), fp.status);
    }

    void pop_x87() {
        this->s.fp.pop();
    }

    void select_min_into_xmm0() {
        this->s.xmm[0] = this->s.xmm[4];
    }

    bool divide_and_test_below_zero(std::uint32_t) {
        auto &x = this->s.xmm;
        x[3] = _mm_xor_ps(x[3], x[3]);
        x[5] = x[1];
        x[5] = _mm_div_ss(x[5], x[0]);
        this->flags.scalar_compare(x[3], x[5], false);
        return !this->flags.cf && !this->flags.zf;
    }

    void finish_clamped_below() {
        auto &x = this->s.xmm;
        x[1] = x[3];
        x[0] = _mm_sub_ss(x[0], x[1]);
        this->ret(0xc2af8u, 8u);
        this->publish(0xc2af8u);
    }

    bool recompute_and_test_above_one() {
        auto &x = this->s.xmm;
        this->flags.scalar_compare(x[2], x[4], false);
        x[3] = x[2];
        if (this->flags.cf || this->flags.zf) {
            x[3] = x[4];
        }
        x[5] = x[1];
        x[5] = _mm_div_ss(x[5], x[3]);
        this->flags.scalar_compare(x[5], x[0], false);
        return !this->flags.cf && !this->flags.zf;
    }

    void finish_clamped_above() {
        auto &x = this->s.xmm;
        x[1] = x[0];
        x[0] = _mm_sub_ss(x[0], x[1]);
        this->ret(0xc2b19u, 8u);
        this->publish(0xc2b19u);
    }

    void finish_interpolated() {
        auto &x = this->s.xmm;
        this->flags.scalar_compare(x[2], x[4], false);
        if (this->flags.cf || this->flags.zf) {
            x[2] = x[4];
        }
        x[1] = _mm_div_ss(x[1], x[2]);
        x[0] = _mm_sub_ss(x[0], x[1]);
        this->ret(0xc2b2cu, 8u);
        this->publish(0xc2b2cu);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        using enum Access;
        switch (a) {
        case min_range_read:
            this->s.xmm[4] = scalar(v);
            break;
        case table_ptr_arg:
            this->gp[eax] = v;
            break;
        case excess_reload:
            this->s.xmm[1] = scalar(v);
            break;
        case unit_one_read:
            this->s.xmm[0] = scalar(v);
            break;
        default:
            break;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::effect_light_fade::run(memory, *this, this->gp[eax], this->gp[ecx]);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Spill>
bool bridge(State &s, Reference reference, Spill spill) {
    return run_owner(s, 0xc2a80u, 0xc2b2cu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Spill>(v, c, t, spill); });
}
} // namespace halo2::native_effect_light_fade_detail
