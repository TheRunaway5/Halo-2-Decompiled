#pragma once
// Boundary adapter for AI cover crouch-bonus scoring callback, 269CA0.
#include "campaign/ai/native_tu15_ai_object_callbacks_score_cover_crouch_bonus_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "physics/runtime/native_tu15_matrix_leaves.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include <bit>
#include <xmmintrin.h>

namespace halo2::native_ai_object_callbacks_score_cover_crouch_bonus_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
using native_tu15_leaves::ordered_sum_ss;
namespace logic = halo2::native_ai_object_callbacks_score_cover_crouch_bonus;
using Access = logic::ai_object_callbacks_score_cover_crouch_bonus::Access;
using Outcome = logic::ai_object_callbacks_score_cover_crouch_bonus::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_AI_OBJECT_CALLBACKS_SCORE_COVER_CROUCH_BONUS"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_AI_OBJECT_CALLBACKS_SCORE_COVER_CROUCH_BONUS"); return v; }
enum Branch : unsigned { inactive_ctx, null_pos_bonus, scored_pos, branch_count };
static_assert(unsigned(Outcome::scored_pos) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"AI object callbacks score cover crouch bonus"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x269ca0u, 0x269ca4u, 0x269cacu, 0x269cbau, 0x269cc2u, 0x269cccu, 0x269cd4u, 0x269ce0u,
    0x269cedu, 0x269cfau, 0x269d06u, 0x269d0au, 0x269d11u, 0x269d1bu, 0x269d25u, 0x269d2fu,
    0x269d37u, 0x269d41u, 0x269d49u, 0x269d52u, 0x269d60u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::pos_act_ret_r) + 1u);

template<class State>
struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}
    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_off(std::uint32_t off) const { return this->gp[Register::esp] + off; }
    static __m128 from_bits(std::uint32_t bits) { return _mm_set_ss(std::bit_cast<float>(bits)); }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        switch (a) {
        case Access::arg_ctx_r: this->gp[eax] = v; break;
        case Access::ctx_flag618_r: case Access::ctx_crouch_null_r:
            this->gp[ecx] = (this->gp[ecx] & ~0xffu) | (v & 0xffu); break;
        case Access::arg_pos_r: this->gp[ecx] = v; break;
        case Access::ctx_crouch_12_r: case Access::ctx_flag14_r: case Access::ctx_crouch_0_r:
            this->gp[edx] = (this->gp[edx] & ~0xffu) | (v & 0xffu); break;
        case Access::pos_act_ret_r:
            this->gp[eax] = (this->gp[eax] & ~0xffu) | (v & 0xffu); break;
        default: break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    bool is_nz_cl(std::uint8_t v) { this->flags.logic(v & v, 1); return !this->flags.zf; }
    bool is_nz_dl(std::uint8_t v) { this->flags.logic(v & v, 1); return !this->flags.zf; }
    bool is_nz_ecx(std::uint32_t v) { this->flags.logic(v & v, 4); return !this->flags.zf; }
    void set_xmm0(std::uint32_t v) { this->s.xmm[0] = from_bits(v); }
    bool type_is_zero_init_xmm0(std::uint16_t pt) {
        this->gp[edx] = static_cast<std::uint32_t>(static_cast<std::int32_t>(static_cast<std::int16_t>(pt)));
        this->gp[edx] = this->flags.minus(this->gp[edx], 0u, 4);
        this->s.xmm[0] = _mm_xor_ps(this->s.xmm[0], this->s.xmm[0]);
        return this->flags.zf;
    }
    bool dec_edx_is_zero() {
        this->gp[edx] = this->flags.increment(this->gp[edx], 4, true);
        return this->flags.zf;
    }
    std::uint32_t add_xmm0_to_xmm1(std::uint32_t sc) {
        this->s.xmm[1] = ordered_sum_ss(from_bits(sc), this->s.xmm[0]);
        return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(this->s.xmm[1]));
    }
    void finish_ret_one_early() { this->gp[eax] = (this->gp[eax] & ~0xffu) | 1u; this->ret(0x269ceau, 12u); this->publish(0x269ceau); }
    void finish_ret_one() { this->gp[eax] = (this->gp[eax] & ~0xffu) | 1u; this->ret(0x269d5du, 12u); this->publish(0x269d5du); }
    void finish_ret_pos() { this->ret(0x269d63u, 12u); this->publish(0x269d63u); }
    void run() {
        Memory<Adapter> memory{*this};
        this->reached(unsigned(logic::ai_object_callbacks_score_cover_crouch_bonus::run(memory, *this)));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x269ca0u, 0x269d63u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_ai_object_callbacks_score_cover_crouch_bonus_detail
