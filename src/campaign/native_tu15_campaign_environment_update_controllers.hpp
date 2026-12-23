#pragma once
// Boundary adapter for ticking all campaign environment controllers, 1378E0.
#include "campaign/native_tu15_campaign_environment_update_controllers_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "physics/runtime/native_tu15_matrix_leaves.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include <bit>
#include <xmmintrin.h>

namespace halo2::native_campaign_environment_update_controllers_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
using native_tu15_leaves::ordered_difference_ss;
using native_tu15_leaves::ordered_mul_ss;
using native_tu15_leaves::ordered_sum_ss;
namespace logic = halo2::native_campaign_environment_update_controllers;
using Access = logic::campaign_environment_update_controllers::Access;
using Outcome = logic::campaign_environment_update_controllers::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_CAMPAIGN_ENVIRONMENT_UPDATE_CONTROLLERS"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_CAMPAIGN_ENVIRONMENT_UPDATE_CONTROLLERS"); return v; }
enum Branch : unsigned { null_bank, null_or_empty_scenario, updated_controllers, branch_count };
static_assert(unsigned(Outcome::updated_controllers) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Campaign environment update controllers"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x1378e1u, 0x1378f0u, 0x1378feu, 0x13790cu, 0x137919u, 0x13791eu, 0x137923u, 0x13793au,
    0x137950u, 0x137956u, 0x13795fu, 0x137964u, 0x13796cu, 0x137971u, 0x137978u, 0x1379a5u,
    0x1379b1u, 0x1379beu, 0x1379c3u, 0x1379c8u, 0x1379cbu, 0x1379d6u, 0x1379d9u, 0x1379eeu,
    0x1379f4u, 0x1379feu, 0x137a08u, 0x137a11u, 0x137a15u, 0x137a1du, 0x137a3cu, 0x137a4au,
    0x137a50u, 0x137a56u, 0x137a5fu, 0x137a69u, 0x137a6du, 0x137a71u, 0x137a75u, 0x137a84u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::p2_idx_w) + 1u);

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r) : Port<State>(s, c, t, {}), route(r) {}
    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_off(std::uint32_t off) const { return this->gp[Register::esp] + off; }
    static __m128 from_bits(std::uint32_t bits) { return _mm_set_ss(std::bit_cast<float>(bits)); }
    std::uint32_t xmm1_bits() const { return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(this->s.xmm[1])); }
    std::uint32_t xmm5_bits() const { return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(this->s.xmm[5])); }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        switch (a) {
        case Access::bank_ptr_r: case Access::p1_bank_reload_r: case Access::p2_bank_reload_r: this->gp[edx] = v; break;
        case Access::scenario_ptr_r: this->gp[ebx] = v; break;
        case Access::ctrl_count_init_r: case Access::p1_count_r: case Access::p2_count_init_r: case Access::p2_count_r: this->gp[eax] = v; break;
        case Access::time_globals_ptr_r: case Access::p1_func_ptr_r: case Access::p2_idx_r: this->gp[ecx] = v; break;
        case Access::p1_entries_r: case Access::p2_entries_r: this->gp[esi] = v; break;
        case Access::p1_flags_r: this->gp[eax] = (this->gp[eax] & ~0xffu) | (v & 0xffu); break;
        case Access::p2_parent_idx_r: this->gp[ecx] = (this->gp[ecx] & ~0xffffu) | (v & 0xffffu); break;
        case Access::p2_parent_idx_reload_r: this->gp[eax] = std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(v)))); break;
        default: break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void push_ecx() { this->push(0x1378e0u, this->gp[ecx]); }
    void push_ebx() { this->push(0x1378efu, this->gp[ebx]); }
    bool is_zero32(std::uint32_t v) { this->flags.logic(v & v, 4); return this->flags.zf; }
    bool is_le_zero32(std::uint32_t v) { this->flags.logic(v & v, 4); return this->flags.zf || (this->flags.sf != this->flags.of); }
    bool test_tglob_and_zero_xmm3(std::uint32_t v) {
        this->flags.logic(v & v, 4);
        this->s.xmm[3] = _mm_xor_ps(this->s.xmm[3], this->s.xmm[3]);
        return this->flags.zf;
    }
    bool is_zero8_cmp(std::uint8_t v) { this->flags.minus(v, 0u, 1); return this->flags.zf; }
    void compute_time_xmm5(std::uint32_t ticks, std::uint32_t tlen) {
        this->s.xmm[5] = _mm_cvtsi32_ss(this->s.xmm[5], physics_world_runtime_detail::si(ticks));
        this->s.xmm[5] = ordered_mul_ss(this->s.xmm[5], from_bits(tlen));
    }
    void set_zero_time_xmm5() { this->s.xmm[5] = this->s.xmm[3]; }
    bool enter_pass1_check(std::uint32_t cnt) {
        this->push(0x13792du, this->gp[ebp]);
        this->push(0x13792eu, this->gp[esi]);
        this->gp[ebp] = this->flags.logic(this->gp[ebp] ^ this->gp[ebp], 4);
        this->flags.logic(cnt & cnt, 4);
        this->push(0x137933u, this->gp[edi]);
        return !(this->flags.zf || (this->flags.sf != this->flags.of));
    }
    std::uint32_t init_pass1(std::uint32_t one, std::uint32_t bank) {
        this->s.xmm[4] = from_bits(one);
        this->gp[edi] = this->flags.logic(this->gp[edi] ^ this->gp[edi], 4);
        this->gp[edx] = this->flags.plus(bank, 0x14u, 4);
        return this->gp[edx];
    }
    std::uint32_t add_desc_off(std::uint32_t entries, std::uint32_t off) {
        this->gp[esi] = this->flags.plus(entries, off, 4);
        return this->gp[esi];
    }
    bool flag_bit0(std::uint8_t fl) { this->flags.logic(std::uint32_t(fl) & 1u, 1); return !this->flags.zf; }
    bool end_gt_start_and_init_xmm1(std::uint32_t et, std::uint32_t st) {
        this->s.xmm[0] = from_bits(et);
        this->flags.scalar_compare(this->s.xmm[0], from_bits(st), false);
        this->s.xmm[1] = this->s.xmm[3];
        return !this->flags.cf && !this->flags.zf;
    }
    void compute_t_ratio(std::uint32_t et, std::uint32_t st1, std::uint32_t st2) {
        this->s.xmm[1] = ordered_difference_ss(from_bits(et), from_bits(st1));
        this->s.xmm[0] = ordered_difference_ss(this->s.xmm[5], from_bits(st2));
        this->s.xmm[0] = _mm_div_ss(this->s.xmm[0], this->s.xmm[1]);
        this->flags.scalar_compare(this->s.xmm[3], this->s.xmm[0], false);
        if (!this->flags.cf && !this->flags.zf) this->s.xmm[0] = this->s.xmm[3];
    }
    bool flag_bit1(std::uint8_t fl) { this->flags.logic(std::uint32_t(fl) & 2u, 1); return !this->flags.zf; }
    void call_cosine_ease() { this->call_routed(route, 0x13798cu, 0x137991u, logic::kCosineEaseTarget); }
    void clamp_t_linear() {
        this->flags.scalar_compare(this->s.xmm[3], this->s.xmm[0], false);
        if (!this->flags.cf && !this->flags.zf) {
            this->s.xmm[0] = this->s.xmm[3];
        } else {
            this->flags.scalar_compare(this->s.xmm[0], this->s.xmm[4], false);
            if (!this->flags.cf && !this->flags.zf) this->s.xmm[0] = this->s.xmm[4];
        }
    }
    void blend_value(std::uint32_t target_v, std::uint32_t start_v) {
        this->s.xmm[2] = from_bits(target_v);
        this->s.xmm[1] = ordered_difference_ss(this->s.xmm[4], this->s.xmm[0]);
        this->s.xmm[1] = ordered_mul_ss(this->s.xmm[1], from_bits(start_v));
        this->s.xmm[2] = ordered_mul_ss(this->s.xmm[2], this->s.xmm[0]);
        this->s.xmm[1] = ordered_sum_ss(this->s.xmm[1], this->s.xmm[2]);
    }
    std::uint8_t update_bit2(std::uint8_t fl, std::uint8_t ftype) {
        this->flags.minus(ftype, 3u, 1);
        std::uint32_t al = this->flags.zf ? this->flags.logic(std::uint32_t(fl) | 4u, 1)
                                          : this->flags.logic(std::uint32_t(fl) & 0xfbu, 1);
        this->gp[eax] = (this->gp[eax] & ~0xffu) | (al & 0xffu);
        return static_cast<std::uint8_t>(al);
    }
    bool advance_pass1(std::uint32_t &i, std::uint32_t &ctrl, std::uint32_t &desc_off, std::uint32_t cnt) {
        this->gp[ebp] = this->flags.increment(i, 4, false);
        i = this->gp[ebp];
        this->gp[edx] = this->flags.plus(ctrl, 0x20u, 4);
        ctrl = this->gp[edx];
        this->gp[edi] = this->flags.plus(desc_off, 0x18u, 4);
        desc_off = this->gp[edi];
        this->flags.minus(i, cnt, 4);
        return this->flags.sf != this->flags.of;
    }
    bool init_pass2_compare(std::uint32_t cnt) {
        this->gp[ebp] = this->flags.logic(this->gp[ebp] ^ this->gp[ebp], 4);
        this->flags.minus(cnt, 0u, 4);
        return !(this->flags.zf || (this->flags.sf != this->flags.of));
    }
    std::uint32_t init_pass2_loop(std::uint32_t dt, std::uint32_t bank) {
        this->s.xmm[0] = from_bits(dt);
        this->gp[edi] = 0x1cu + bank;
        return this->gp[edi];
    }
    bool test_bit0(std::uint8_t fl) { this->flags.logic(std::uint32_t(fl) & 1u, 1); return !this->flags.zf; }
    bool parent_idx_valid(std::uint16_t pidx_raw, std::uint32_t cnt) {
        this->flags.logic(std::uint32_t(pidx_raw) & std::uint32_t(pidx_raw), 2);
        std::uint32_t clamped = 0u;
        if (this->flags.sf != this->flags.of) {
            this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
            clamped = 0u;
        } else {
            this->gp[edx] = std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(pidx_raw)));
            this->gp[eax] = this->flags.increment(cnt, 4, true);
            this->flags.minus(this->gp[edx], this->gp[eax], 4);
            if (!(!this->flags.zf && (this->flags.sf == this->flags.of))) {
                this->gp[eax] = this->gp[edx];
            }
            clamped = this->gp[eax];
        }
        this->gp[edx] = std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(pidx_raw)));
        this->flags.minus(clamped, this->gp[edx], 4);
        return this->flags.zf;
    }
    std::uint32_t compute_parent_desc(std::uint32_t entries, std::uint16_t pidx2_raw) {
        const std::uint32_t se = std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(pidx2_raw)));
        this->gp[eax] = se;
        this->gp[ecx] = se + se * 2u;
        this->gp[ecx] = entries + this->gp[ecx] * 8u;
        this->gp[edx] = this->flags.logic(this->gp[edx] | 0xffffffffu, 4);
        return this->gp[ecx];
    }
    bool is_neg_one16(std::uint16_t v) {
        this->flags.minus(v, this->gp[edx] & 0xffffu, 2);
        return this->flags.zf;
    }
    std::uint32_t shift_pidx_5() {
        this->gp[eax] = this->flags.shift(this->gp[eax], 5u, 4);
        return this->gp[eax];
    }
    std::uint32_t accum_mul_add(std::uint32_t pval, std::uint32_t cur_acc) {
        this->s.xmm[1] = ordered_mul_ss(from_bits(pval), this->s.xmm[0]);
        this->s.xmm[1] = ordered_sum_ss(this->s.xmm[1], from_bits(cur_acc));
        return xmm1_bits();
    }
    std::uint32_t advance_pass2(std::uint32_t cur_i, std::uint32_t &accum_ptr, std::uint32_t &desc_off, std::uint32_t cnt) {
        this->gp[ecx] = this->flags.increment(cur_i, 4, false);
        this->gp[edi] = this->flags.plus(accum_ptr, 0x20u, 4);
        accum_ptr = this->gp[edi];
        this->gp[ebp] = this->flags.plus(desc_off, 0x18u, 4);
        desc_off = this->gp[ebp];
        this->flags.minus(this->gp[ecx], cnt, 4);
        return this->gp[ecx];
    }
    bool p2_continues() const { return this->flags.sf != this->flags.of; }
    void finish_full() {
        this->gp[edi] = this->pop(0x137a8au);
        this->gp[esi] = this->pop(0x137a8bu);
        this->gp[ebp] = this->pop(0x137a8cu);
        this->gp[ebx] = this->pop(0x137a8du);
        this->gp[ecx] = this->pop(0x137a8eu);
        this->ret(0x137a8fu, 4u);
        this->publish(0x137a8fu);
    }
    void finish_no_scen() {
        this->gp[ebx] = this->pop(0x137a8du);
        this->gp[ecx] = this->pop(0x137a8eu);
        this->ret(0x137a8fu, 4u);
        this->publish(0x137a8fu);
    }
    void finish_no_bank() {
        this->gp[ecx] = this->pop(0x137a8eu);
        this->ret(0x137a8fu, 4u);
        this->publish(0x137a8fu);
    }
    void run() {
        Memory<Adapter> memory{*this};
        this->reached(unsigned(logic::campaign_environment_update_controllers::run(memory, *this)));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x1378e0u, 0x137a8fu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_campaign_environment_update_controllers_detail
