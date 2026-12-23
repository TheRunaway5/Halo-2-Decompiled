#pragma once
// Boundary adapter for cosine ease-in-out curve, 137730.
#include "campaign/native_tu15_campaign_environment_cosine_ease_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "gameplay/native_tu15_x87_helpers.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include <bit>
#include <utility>
#include <xmmintrin.h>

namespace halo2::native_campaign_environment_cosine_ease_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_campaign_environment_cosine_ease;
using Access = logic::campaign_environment_cosine_ease::Access;
using Outcome = logic::campaign_environment_cosine_ease::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_CAMPAIGN_ENVIRONMENT_COSINE_EASE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_CAMPAIGN_ENVIRONMENT_COSINE_EASE"); return v; }
enum Branch : unsigned { clamped_zero, clamped_one, eased_interior, branch_count };
static_assert(unsigned(Outcome::eased_interior) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Campaign environment cosine ease"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x137737u,
    0x137741u, 0x13774bu, 0x137752u, 0x137757u, 0x13775au, 0x137762u, 0x137768u, 0x13776eu,
    0x137784u, 0x13778eu, 0x137795u, 0x13779au, 0x13779du, 0x1377a5u, 0x1377abu, 0x1377b1u,
    0x1377c9u, 0x1377d3u, 0x1377dau, 0x1377dfu, 0x1377e2u, 0x1377eau, 0x1377f0u, 0x1377f6u, 0x1377f9u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::s3_result_r) + 1u);

template<class State>
struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}
    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    static __m128 from_bits(std::uint32_t bits) { return _mm_set_ss(std::bit_cast<float>(bits)); }
    std::uint32_t xmm0_bits() const { return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(this->s.xmm[0])); }
    std::uint32_t xmm1_bits() const { return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(this->s.xmm[1])); }
    std::uint32_t xmm2_bits() const { return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(this->s.xmm[2])); }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::s3_result_r) this->s.xmm[0] = from_bits(v);
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    std::uint32_t enter_and_cmp_zero() {
        this->push(0x137730u, this->gp[ecx]);
        this->s.xmm[1] = _mm_xor_ps(this->s.xmm[1], this->s.xmm[1]);
        this->flags.scalar_compare(this->s.xmm[1], this->s.xmm[0], false);
        return this->gp[Register::esp];
    }
    void load_one(std::uint32_t one) { this->s.xmm[2] = from_bits(one); }
    bool s1_below_zero() const { return !this->flags.cf && !this->flags.zf; }
    bool cmp_zero_vs_input() {
        this->flags.scalar_compare(this->s.xmm[1], this->s.xmm[0], false);
        return !this->flags.cf && !this->flags.zf;
    }
    bool cmp_input_vs_one() {
        this->flags.scalar_compare(this->s.xmm[0], this->s.xmm[2], false);
        return this->flags.cf || this->flags.zf;
    }
    void fp_eval_cosine(std::uint32_t x, std::uint32_t pi, std::uint32_t h1, std::uint32_t h2) {
        this->s.fp.push(physics_world_runtime_detail::ext(std::bit_cast<float>(x)));
        this->s.fp.status &= ~0x200u;
        this->s.fp.st(0) = physics_world_runtime_detail::mul(this->s.fp.st(0), physics_world_runtime_detail::ext(std::bit_cast<float>(pi)));
        std::uint16_t st{};
        this->s.fp.st(0) = native_tu15_x87::fcos(this->s.fp.st(0), st);
        this->s.fp.status = std::uint16_t((this->s.fp.status & ~0x600u) | (st & 0x600u));
        this->s.fp.st(0) = physics_world_runtime_detail::mul(this->s.fp.st(0), physics_world_runtime_detail::ext(std::bit_cast<float>(h1)));
        this->s.fp.st(0) = physics_world_runtime_detail::sub(physics_world_runtime_detail::ext(std::bit_cast<float>(h2)), this->s.fp.st(0));
    }
    bool fp_lt_const_pop(std::uint32_t cbits) {
        this->s.fp.push(physics_world_runtime_detail::ext(std::bit_cast<float>(cbits)));
        this->s.fp.status &= ~0x200u;
        this->s.flags = this->flags;
        this->s.compare_and_pop(this->s.fp.st(1));
        this->flags = this->s.flags;
        this->s.fp.status &= ~0x200u;
        this->s.fp.pop();
        return !this->flags.cf && !this->flags.zf;
    }
    bool fp_gt_const_swap_pop(std::uint32_t cbits) {
        this->s.fp.push(physics_world_runtime_detail::ext(std::bit_cast<float>(cbits)));
        this->s.fp.status &= ~0x200u;
        std::swap(this->s.fp.st(0), this->s.fp.st(1));
        this->s.fp.status &= ~0x200u;
        this->s.flags = this->flags;
        this->s.compare_and_pop(this->s.fp.st(1));
        this->flags = this->s.flags;
        this->s.fp.status &= ~0x200u;
        this->s.fp.pop();
        return !this->flags.cf && !this->flags.zf;
    }
    std::uint32_t fp_spill_pop() {
        const auto res = native_tu15_x87::single_spill(this->s.fp.st(0), this->s.fp.status);
        this->s.fp.pop();
        return res;
    }
    void finish_zero() {
        this->s.xmm[0] = this->s.xmm[1];
        this->gp[ecx] = this->pop(0x13777du);
        this->ret(0x13777eu, 0u);
        this->publish(0x13777eu);
    }
    void finish_one() {
        this->s.xmm[0] = this->s.xmm[2];
        this->gp[ecx] = this->pop(0x1377c2u);
        this->ret(0x1377c3u, 0u);
        this->publish(0x1377c3u);
    }
    void finish_interior() {
        this->gp[ecx] = this->pop(0x1377feu);
        this->ret(0x1377ffu, 0u);
        this->publish(0x1377ffu);
    }
    void run() {
        Memory<Adapter> memory{*this};
        this->reached(unsigned(logic::campaign_environment_cosine_ease::run(memory, *this)));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x137730u, 0x1377ffu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_campaign_environment_cosine_ease_detail
