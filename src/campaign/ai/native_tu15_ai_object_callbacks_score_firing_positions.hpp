#pragma once
// Boundary adapter for AI firing-position visibility and direction scoring, 268510.
#include "campaign/ai/native_tu15_ai_object_callbacks_score_firing_positions_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "gameplay/native_tu15_x87_helpers.hpp"
#include "physics/runtime/native_tu15_matrix_leaves.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include <bit>
#include <xmmintrin.h>

namespace halo2::native_ai_object_callbacks_score_firing_positions_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
using native_tu15_leaves::ordered_sum_ss;
using native_tu15_leaves::ordered_difference_ss;
using native_tu15_leaves::ordered_mul_ss;
namespace logic = halo2::native_ai_object_callbacks_score_firing_positions;
using Access = logic::ai_object_callbacks_score_firing_positions::Access;
using Outcome = logic::ai_object_callbacks_score_firing_positions::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_AI_OBJECT_CALLBACKS_SCORE_FIRING_POSITIONS"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_AI_OBJECT_CALLBACKS_SCORE_FIRING_POSITIONS"); return v; }
enum Branch : unsigned { empty_count, scored_positions, branch_count };
static_assert(unsigned(Outcome::scored_positions) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"AI object callbacks score firing positions"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x268518u, 0x26851cu,
    0x268527u, 0x26852bu, 0x26852fu, 0x268533u, 0x268538u, 0x26853du,
    0x268544u, 0x26854cu, 0x268554u,
    0x26857eu, 0x268581u, 0x268584u, 0x268588u,
    0x26858cu, 0x268593u, 0x268596u,
    0x26859au,
    0x2685a8u, 0x2685b0u, 0x2685b8u, 0x2685c0u,
    0x2685cau, 0x2685d4u,
    0x2685e0u, 0x2685e6u, 0x2685eeu, 0x2685fdu,
    0x268601u, 0x268608u,
    0x26860fu, 0x268613u, 0x268619u, 0x268625u,
    0x268630u, 0x268634u, 0x268638u,
    0x26863cu,
    0x268644u, 0x268648u, 0x26864fu,
    0x268658u,
    0x268663u, 0x268668u,
    0x268675u, 0x26867eu,
    0x268684u, 0x268689u,
    0x26869au, 0x26869fu,
    0x2686b4u, 0x2686bdu,
    0x2686c2u,
    0x2686d0u, 0x2686d8u, 0x2686deu, 0x2686e3u, 0x2686efu,
    0x26874au, 0x268751u, 0x268755u, 0x26875cu,
    0x2686f4u,
    0x268700u, 0x268705u, 0x26870du, 0x268712u, 0x26871eu, 0x268726u,
    0x268736u, 0x26873au, 0x268741u,
    0x268778u, 0x268781u,
    0x268786u,
    0x26878eu, 0x268793u, 0x26879bu, 0x2687a0u, 0x2687acu, 0x2687b1u,
    0x2687c2u, 0x2687c6u, 0x2687cdu,
    0x2687e3u, 0x2687e8u,
    0x2687edu, 0x2687f5u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::loop_cnt_w) + 1u);

template<class State, class Child>
struct Adapter : Port<State> {
    Child child;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Child ch)
        : Port<State>(s, c, t, {}), child(ch) {}
    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_off(std::uint32_t off) const { return off + this->gp[esp]; }
    std::uint32_t esi_val() const { return this->gp[esi]; }
    std::uint32_t ebx_val() const { return this->gp[ebx]; }
    std::uint32_t ebp_val() const { return this->gp[ebp]; }
    static __m128 from_bits(std::uint32_t b) { return _mm_set_ss(std::bit_cast<float>(b)); }
    std::uint32_t xmm0_bits() const { return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(this->s.xmm[0])); }
    std::uint32_t xmm1_bits() const { return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(this->s.xmm[1])); }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        switch (a) {
        case Access::arg_ctx_r: this->gp[edi] = v; break;
        case Access::has_facing_r: case Access::ctx_dir1_r: case Access::has_tgt_area_r:
        case Access::vis_reload_r: case Access::keep_area_r: case Access::item_active_r:
        case Access::ctx_pref_range_r: case Access::use_extra_r: case Access::alt_pref_range_r:
        case Access::keep_range_r: case Access::local_dir0_r: case Access::keep_d0_r:
        case Access::local_dir1_r: case Access::keep_d1_r:
            this->gp[eax] = (this->gp[eax] & ~0xffu) | (v & 0xffu); break;
        case Access::ctx_dir0_r:
            this->gp[ecx] = (this->gp[ecx] & ~0xffu) | (v & 0xffu); break;
        case Access::tgt_area_r: case Access::areas_tbl_r: this->gp[edx] = v; break;
        case Access::arg_count_r:
            this->gp[eax] = (this->gp[eax] & ~0xffffu) | (v & 0xffffu); break;
        case Access::arg_arr_r: this->gp[esi] = v; break;
        case Access::item_area_idx_r:
            this->gp[ebx] = (this->gp[ebx] & ~0xffffu) | (v & 0xffffu); break;
        case Access::item_zone_arg_r: case Access::areas_data_r: case Access::loop_cnt_r:
            this->gp[eax] = v; break;
        case Access::zone_area_id_r:
            this->gp[ebp] = (this->gp[ebp] & ~0xffffu) | (v & 0xffffu); break;
        case Access::area_handle_r: case Access::area_flags_r: this->gp[ecx] = v; break;
        default: break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void enter_prologue() {
        this->gp[esp] = this->flags.minus(this->gp[esp], 0x10u, 4);
        this->s.xmm[2] = _mm_xor_ps(this->s.xmm[2], this->s.xmm[2]);
        this->push(0x268516u, this->gp[ebp]);
        this->push(0x268517u, this->gp[edi]);
    }
    bool init_neg1_and_test(std::uint8_t hf) {
        this->gp[ebp] = this->flags.logic(this->gp[ebp] | 0xffffffffu, 4);
        this->flags.logic(hf & hf, 1);
        return !this->flags.zf;
    }
    bool facing_len2_gt_zero(std::uint32_t fx, std::uint32_t fy, std::uint32_t fz) {
        this->s.xmm[3] = from_bits(fx);
        this->s.xmm[1] = from_bits(fy);
        this->s.xmm[0] = from_bits(fz);
        this->s.xmm[4] = ordered_mul_ss(this->s.xmm[3], this->s.xmm[3]);
        this->s.xmm[3] = ordered_mul_ss(this->s.xmm[1], this->s.xmm[1]);
        this->s.xmm[1] = this->s.xmm[0];
        this->s.xmm[4] = ordered_sum_ss(this->s.xmm[4], this->s.xmm[3]);
        this->s.xmm[1] = ordered_mul_ss(this->s.xmm[1], this->s.xmm[0]);
        this->s.xmm[4] = ordered_sum_ss(this->s.xmm[4], this->s.xmm[1]);
        this->flags.scalar_compare(this->s.xmm[4], this->s.xmm[2], false);
        return !this->flags.cf && !this->flags.zf;
    }
    bool test_u8_nz(std::uint8_t v) {
        this->flags.logic(v & v, 1);
        return !this->flags.zf;
    }
    bool count_le_zero(std::uint16_t cnt) {
        this->flags.logic(cnt & cnt, 2);
        return this->flags.zf || (this->flags.sf != this->flags.of);
    }
    void load_consts_and_push_loop_regs(std::uint32_t c1, std::uint32_t ch, std::uint32_t cs, std::uint32_t cw) {
        this->s.xmm[4] = from_bits(c1);
        this->s.xmm[6] = from_bits(ch);
        this->s.xmm[3] = from_bits(cs);
        this->s.xmm[5] = from_bits(cw);
        this->push(0x2685c8u, this->gp[ebx]);
        this->push(0x2685c9u, this->gp[esi]);
    }
    std::uint32_t init_loop_state(std::uint32_t arr, std::uint16_t cnt) {
        this->gp[eax] = std::uint32_t(cnt);
        this->gp[esi] = this->flags.plus(arr, 0x38u, 4);
        return this->gp[esi];
    }
    void reset_ebp_neg1() { this->gp[ebp] = this->flags.logic(this->gp[ebp] | 0xffffffffu, 4); }
    bool cmp_neq_ebp(std::uint32_t ah) {
        this->flags.minus(ah, this->gp[ebp], 4);
        return !this->flags.zf;
    }
    bool test_bh_sign(std::uint16_t aidx) {
        const std::uint8_t bh = static_cast<std::uint8_t>(aidx >> 8u);
        this->flags.logic(bh & bh, 1);
        return this->flags.sf;
    }
    std::uint32_t call_lookup_zone(std::uint32_t zarg) {
        this->push(0x2685f1u, zarg);
        this->call_routed(child, 0x2685f2u, 0x2685f7u, logic::kLookupZoneTarget);
        return this->gp[eax];
    }
    bool test_eax_nz(std::uint32_t v) {
        this->flags.logic(v & v, 4);
        return !this->flags.zf;
    }
    void clear_ebp() { this->gp[ebp] = this->flags.logic(this->gp[ebp] ^ this->gp[ebp], 4); }
    bool cmp_bx_eq(std::uint16_t c1) {
        this->flags.minus(this->gp[ebx] & 0xffffu, c1, 2);
        return this->flags.zf;
    }
    bool cmp_bp_eq(std::uint16_t c2) {
        this->flags.minus(this->gp[ebp] & 0xffffu, c2, 2);
        return this->flags.zf;
    }
    std::uint32_t area_off(std::uint32_t ah) {
        this->gp[ecx] = this->flags.logic(ah & 0xffffu, 4);
        this->gp[ecx] = this->flags.product(this->gp[ecx], 0x3cu);
        return this->gp[ecx];
    }
    std::uint8_t call_check_area_vis(std::uint32_t) {
        this->push(0x268629u, this->gp[ebp]);
        this->push(0x26862au, this->gp[ebx]);
        this->call_routed(child, 0x26862bu, 0x268630u, logic::kCheckAreaVisTarget);
        return static_cast<std::uint8_t>(this->gp[eax]);
    }
    void select_base_score(std::uint8_t pr, std::uint32_t blow) {
        this->flags.logic(pr & pr, 1);
        this->s.xmm[1] = from_bits(blow);
        if (!this->flags.zf) this->s.xmm[1] = this->s.xmm[4];
    }
    bool half_ideal_gt_dist(std::uint32_t id, std::uint32_t dist) {
        this->s.xmm[0] = ordered_mul_ss(from_bits(id), this->s.xmm[6]);
        this->flags.scalar_compare(this->s.xmm[0], from_bits(dist), false);
        return !this->flags.cf && !this->flags.zf;
    }
    bool ideal_gt_dist(std::uint32_t id, std::uint32_t dist) {
        this->s.xmm[0] = from_bits(id);
        this->flags.scalar_compare(this->s.xmm[0], from_bits(dist), false);
        return !this->flags.cf && !this->flags.zf;
    }
    void lerp_dist_score(std::uint32_t id, std::uint32_t dist) {
        this->s.xmm[0] = ordered_mul_ss(this->s.xmm[0], this->s.xmm[6]);
        this->s.xmm[7] = _mm_div_ss(this->s.xmm[4], this->s.xmm[0]);
        this->s.xmm[0] = ordered_difference_ss(from_bits(id), from_bits(dist));
        this->s.xmm[7] = ordered_mul_ss(ordered_mul_ss(this->s.xmm[7], this->s.xmm[0]), this->s.xmm[1]);
        this->s.xmm[1] = this->s.xmm[7];
    }
    void zero_xmm1() { this->s.xmm[1] = this->s.xmm[2]; }
    std::uint32_t add_xmm1_to(std::uint32_t cur) {
        this->s.xmm[0] = ordered_sum_ss(from_bits(cur), this->s.xmm[1]);
        return xmm0_bits();
    }
    bool gt_f32_load_xmm1(std::uint32_t rmax, std::uint32_t ir) {
        this->s.xmm[1] = from_bits(rmax);
        this->flags.scalar_compare(this->s.xmm[1], from_bits(ir), false);
        return !this->flags.cf && !this->flags.zf;
    }
    std::uint32_t add_range_bonus(std::uint32_t ir, std::uint32_t rsc) {
        this->s.xmm[1] = ordered_sum_ss(ordered_mul_ss(ordered_difference_ss(this->s.xmm[1], from_bits(ir)), from_bits(rsc)), this->s.xmm[0]);
        return xmm1_bits();
    }
    bool dot_d0_neg(std::uint32_t iz, std::uint32_t fz, std::uint32_t ix, std::uint32_t fx, std::uint32_t fy, std::uint32_t iy) {
        this->s.xmm[0] = ordered_mul_ss(from_bits(iz), from_bits(fz));
        this->s.xmm[1] = ordered_mul_ss(from_bits(ix), from_bits(fx));
        this->s.xmm[0] = ordered_sum_ss(this->s.xmm[0], this->s.xmm[1]);
        this->s.xmm[1] = ordered_mul_ss(from_bits(fy), from_bits(iy));
        this->s.xmm[0] = ordered_sum_ss(this->s.xmm[0], this->s.xmm[1]);
        this->flags.scalar_compare(this->s.xmm[2], this->s.xmm[0], false);
        this->s.xmm[1] = this->s.xmm[2];
        return !this->flags.cf && !this->flags.zf;
    }
    void scale_d0_bonus() {
        this->s.xmm[0] = ordered_mul_ss(this->s.xmm[0], this->s.xmm[3]);
        this->flags.scalar_compare(this->s.xmm[2], this->s.xmm[0], false);
        if (!this->flags.cf && !this->flags.zf) this->s.xmm[0] = this->s.xmm[2];
        this->s.xmm[0] = ordered_mul_ss(this->s.xmm[0], this->s.xmm[5]);
        this->s.xmm[1] = this->s.xmm[0];
    }
    bool dot_d1_neg(std::uint32_t iz, std::uint32_t fz, std::uint32_t iy, std::uint32_t fy, std::uint32_t ix, std::uint32_t fx) {
        this->s.xmm[0] = ordered_mul_ss(from_bits(iz), from_bits(fz));
        this->s.xmm[1] = ordered_mul_ss(from_bits(iy), from_bits(fy));
        this->s.xmm[0] = ordered_sum_ss(this->s.xmm[0], this->s.xmm[1]);
        this->s.xmm[1] = ordered_mul_ss(from_bits(ix), from_bits(fx));
        this->s.xmm[0] = ordered_sum_ss(this->s.xmm[0], this->s.xmm[1]);
        this->flags.scalar_compare(this->s.xmm[2], this->s.xmm[0], false);
        return !this->flags.cf && !this->flags.zf;
    }
    void scale_d1_bonus() {
        this->s.xmm[0] = ordered_mul_ss(this->s.xmm[0], this->s.xmm[3]);
        this->flags.scalar_compare(this->s.xmm[2], this->s.xmm[0], false);
        if (!this->flags.cf && !this->flags.zf) this->s.xmm[0] = this->s.xmm[2];
        this->s.xmm[0] = ordered_mul_ss(this->s.xmm[0], this->s.xmm[5]);
    }
    std::uint32_t add_xmm0_to(std::uint32_t cur) {
        this->s.xmm[0] = ordered_sum_ss(this->s.xmm[0], from_bits(cur));
        return xmm0_bits();
    }
    std::uint32_t advance_loop(std::uint32_t lc) {
        this->gp[esi] = this->flags.plus(this->gp[esi], 0x78u, 4);
        this->gp[eax] = this->flags.increment(lc, 4, true);
        return this->gp[eax];
    }
    bool loop_done() const { return this->flags.zf; }
    void finish_loop() {
        this->gp[esi] = this->pop(0x2687ffu);
        this->gp[ebx] = this->pop(0x268800u);
        finish_empty();
    }
    void finish_empty() {
        this->gp[edi] = this->pop(0x268801u);
        this->gp[ebp] = this->pop(0x268802u);
        this->gp[esp] = this->flags.plus(this->gp[esp], 0x10u, 4);
        this->ret(0x268806u, 16u);
        this->publish(0x268806u);
    }
    void run() {
        Memory<Adapter> memory{*this};
        this->reached(unsigned(logic::ai_object_callbacks_score_firing_positions::run(memory, *this)));
    }
};

template<class State, class Reference, class Child>
bool bridge(State &s, Reference reference, Child child) {
    return run_owner(s, 0x268510u, 0x268806u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Child>(v, c, t, child); });
}
} // namespace halo2::native_ai_object_callbacks_score_firing_positions_detail
