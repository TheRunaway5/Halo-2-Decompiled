#pragma once
// Boundary adapter for AI cover recent-fire scoring callback, 269940.
#include "campaign/ai/native_tu15_ai_object_callbacks_score_cover_recent_fire_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "gameplay/native_tu15_x87_helpers.hpp"
#include "physics/runtime/native_tu15_matrix_leaves.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include <bit>
#include <xmmintrin.h>

namespace halo2::native_ai_object_callbacks_score_cover_recent_fire_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
using native_tu15_leaves::ordered_mul_ss;
using native_tu15_leaves::ordered_sum_ss;
namespace logic = halo2::native_ai_object_callbacks_score_cover_recent_fire;
using Access = logic::ai_object_callbacks_score_cover_recent_fire::Access;
using Outcome = logic::ai_object_callbacks_score_cover_recent_fire::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_AI_OBJECT_CALLBACKS_SCORE_COVER_RECENT_FIRE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_AI_OBJECT_CALLBACKS_SCORE_COVER_RECENT_FIRE"); return v; }
enum Branch : unsigned { null_pos, skipped_by_ctx, inactive_after_check, scored_active, branch_count };
static_assert(unsigned(Outcome::scored_active) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"AI object callbacks score cover recent fire"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x269940u, 0x26994du, 0x269951u, 0x26995du, 0x269963u, 0x26996du, 0x269975u, 0x26997du,
    0x26998cu, 0x269996u, 0x26999bu, 0x2699a3u, 0x2699aeu, 0x2699b2u, 0x2699b9u, 0x2699bdu,
    0x2699ceu, 0x2699dbu, 0x2699e7u, 0x2699edu, 0x2699f1u, 0x2699f5u, 0x269a09u, 0x269a17u,
    0x269a20u, 0x269a38u, 0x269a44u, 0x269a4cu,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::pos_act_ret_r) + 1u);

template<class State>
struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}
    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_off(std::uint32_t off) const { return this->gp[Register::esp] + off; }
    static __m128 from_bits(std::uint32_t bits) { return _mm_set_ss(std::bit_cast<float>(bits)); }
    std::uint32_t xmm0_bits() const { return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(this->s.xmm[0])); }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        switch (a) {
        case Access::arg_pos_r: this->gp[ecx] = v; break;
        case Access::arg_ctx_r: this->gp[ebp] = v; break;
        case Access::ctx_skip_flag_r: case Access::pos_act_ret_r:
            this->gp[eax] = (this->gp[eax] & ~0xffu) | (v & 0xffu); break;
        case Access::tglob_ptr_r: this->gp[ebx] = v; break;
        case Access::cur_tick_r: this->gp[eax] = v; break;
        case Access::ctx_flag14_r: case Access::pos_act_check_r:
            this->gp[edx] = (this->gp[edx] & ~0xffu) | (v & 0xffu); break;
        case Access::spill_i_r: this->gp[edx] = v; break;
        default: break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    bool is_nz_ecx(std::uint32_t v) { this->flags.logic(v & v, 4); return !this->flags.zf; }
    bool is_nz_al(std::uint8_t v) { this->flags.logic(v & v, 1); return !this->flags.zf; }
    bool is_nz_dl(std::uint8_t v) { this->flags.logic(v & v, 1); return !this->flags.zf; }
    bool cmp_nz_u8(std::uint8_t v) { this->flags.minus(v, 0u, 1); return !this->flags.zf; }
    bool test_dl_zero() {
        const std::uint8_t dl = static_cast<std::uint8_t>(this->gp[edx] & 0xffu);
        this->flags.logic(dl & dl, 1);
        return this->flags.zf;
    }
    void push_ebp() { this->push(0x26994cu, this->gp[ebp]); }
    void push_ebx() { this->push(0x26995cu, this->gp[ebx]); }
    void push_esi_edi_init() {
        this->push(0x269966u, this->gp[esi]);
        this->push(0x269967u, this->gp[edi]);
        this->gp[edi] = this->flags.logic(this->gp[edi] ^ this->gp[edi], 4);
        this->gp[esi] = this->flags.logic(this->gp[esi] | 0xffffffffu, 4);
    }
    bool ptype_is_zero_and_dl1(std::uint16_t ptype) {
        this->flags.minus(ptype, this->gp[edi] & 0xffffu, 2);
        this->gp[edx] = (this->gp[edx] & ~0xffu) | 1u;
        return this->flags.zf;
    }
    bool thresh_gt_dist(std::uint32_t th, std::uint32_t dist) {
        this->s.xmm[0] = from_bits(th);
        this->flags.scalar_compare(this->s.xmm[0], from_bits(dist), false);
        return !this->flags.cf && !this->flags.zf;
    }
    void set_recent_fire_state(std::uint32_t now_tick) {
        this->gp[esi] = now_tick;
        this->gp[edi] = 7u;
        this->gp[edx] = (this->gp[edx] & ~0xffu) | this->flags.logic(0u, 1);
    }
    std::uint32_t add_f32(std::uint32_t a, std::uint32_t b) {
        this->s.xmm[0] = ordered_sum_ss(from_bits(a), from_bits(b));
        return xmm0_bits();
    }
    bool has_fire_tick_and_init(std::uint32_t ft, std::uint32_t md) {
        this->flags.minus(ft, 0xffffffffu, 4);
        this->s.xmm[2] = _mm_xor_ps(this->s.xmm[2], this->s.xmm[2]);
        this->s.xmm[0] = from_bits(md);
        this->s.xmm[1] = this->s.xmm[2];
        return !this->flags.zf;
    }
    std::uint32_t scale_tick_rate(std::uint16_t tr) {
        this->gp[edx] = static_cast<std::uint32_t>(static_cast<std::int32_t>(static_cast<std::int16_t>(tr)));
        this->s.xmm[3] = _mm_cvtsi32_ss(this->s.xmm[3], static_cast<std::int32_t>(this->gp[edx]));
        this->s.xmm[3] = ordered_mul_ss(this->s.xmm[3], this->s.xmm[0]);
        return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(this->s.xmm[3]));
    }
    std::uint32_t fp_round_int(std::uint32_t sf) {
        this->s.fp.push(physics_world_runtime_detail::ext(std::bit_cast<float>(sf)));
        this->s.fp.status &= ~0x200u;
        const std::uint32_t out = native_tu15_x87::integer_spill(this->s.fp.st(0), this->s.fp.status);
        this->s.fp.pop();
        return out;
    }
    int check_elapsed_ticks(std::uint32_t max_ticks, std::uint32_t fire_tick, std::uint32_t now_tick) {
        this->gp[edx] = this->flags.plus(max_ticks, fire_tick, 4);
        this->flags.minus(this->gp[edx], now_tick, 4);
        if (this->flags.sf != this->flags.of) return 0; // set max_dur
        this->flags.minus(fire_tick, now_tick, 4);
        if (this->flags.sf == this->flags.of) return 2; // keep 0
        return 1; // compute elapsed
    }
    void compute_elapsed_sec(std::uint32_t now_tick, std::uint32_t fire_tick, std::uint32_t dt) {
        this->gp[eax] = this->flags.minus(now_tick, fire_tick, 4);
        this->s.xmm[1] = _mm_cvtsi32_ss(this->s.xmm[1], static_cast<std::int32_t>(this->gp[eax]));
        this->s.xmm[1] = ordered_mul_ss(this->s.xmm[1], from_bits(dt));
    }
    void set_xmm1_max_dur() { this->s.xmm[1] = this->s.xmm[0]; }
    bool cmp_tier_lt4(std::uint32_t tier) {
        this->flags.minus(tier & 0xffffu, 4u, 2);
        return this->flags.sf != this->flags.of;
    }
    std::uint32_t add_xmm1_to_sc(std::uint32_t sc) {
        this->s.xmm[0] = ordered_sum_ss(from_bits(sc), this->s.xmm[1]);
        return xmm0_bits();
    }
    void set_xmm1_zero() { this->s.xmm[1] = this->s.xmm[2]; }
    void compute_tier_bonus(std::uint32_t tier, std::uint32_t tw) {
        this->gp[eax] = static_cast<std::uint32_t>(static_cast<std::int32_t>(static_cast<std::int16_t>(tier & 0xffffu)));
        this->gp[edx] = this->flags.minus(4u, this->gp[eax], 4);
        this->s.xmm[1] = _mm_cvtsi32_ss(this->s.xmm[1], static_cast<std::int32_t>(this->gp[edx]));
        this->s.xmm[1] = ordered_mul_ss(this->s.xmm[1], from_bits(tw));
    }
    std::uint32_t add_xmm1_final() {
        this->s.xmm[0] = ordered_sum_ss(this->s.xmm[0], this->s.xmm[1]);
        return xmm0_bits();
    }
    void pop_saved3() {
        this->gp[edi] = this->pop(0x269a49u);
        this->gp[esi] = this->pop(0x269a4au);
        this->gp[ebx] = this->pop(0x269a4bu);
    }
    void finish_ret_ebp() {
        this->gp[ebp] = this->pop(0x269a4fu);
        this->ret(0x269a50u, 12u);
        this->publish(0x269a50u);
    }
    void finish_null() {
        this->gp[eax] = (this->gp[eax] & ~0xffu) | this->flags.logic(0u, 1);
        this->ret(0x269a55u, 12u);
        this->publish(0x269a55u);
    }
    void run() {
        Memory<Adapter> memory{*this};
        this->reached(unsigned(logic::ai_object_callbacks_score_cover_recent_fire::run(memory, *this)));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x269940u, 0x269a55u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_ai_object_callbacks_score_cover_recent_fire_detail
