#pragma once
// Boundary adapter for AI firing position facing-dot weighting, 268810.
#include "campaign/ai/native_tu15_ai_object_callbacks_weight_positions_by_facing_dot_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "gameplay/native_tu15_x87_helpers.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include <bit>
#include <cmath>

namespace halo2::native_ai_object_callbacks_weight_positions_by_facing_dot_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_ai_object_callbacks_weight_positions_by_facing_dot;
using Access = logic::ai_object_callbacks_weight_positions_by_facing_dot::Access;
using Outcome = logic::ai_object_callbacks_weight_positions_by_facing_dot::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_AI_OBJECT_CALLBACKS_WEIGHT_POSITIONS_BY_FACING_DOT"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_AI_OBJECT_CALLBACKS_WEIGHT_POSITIONS_BY_FACING_DOT"); return v; }
enum Branch : unsigned { skipped, weighted_positions, branch_count };
static_assert(unsigned(Outcome::weighted_positions) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"AI object callbacks weight positions by facing dot"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x268810u, 0x268814u, 0x26881eu, 0x268825u, 0x26882fu, 0x268839u, 0x268844u,
    0x26884bu, 0x26884eu, 0x268854u, 0x26885au, 0x26885eu, 0x268861u, 0x26886bu, 0x26886eu,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::pos_score_w) + 1u);

template<class State>
struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}
    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_off(std::uint32_t off) const { return this->gp[Register::esp] + off; }
    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        switch (a) {
        case Access::arg_ctx_r: this->gp[ecx] = v; break;
        case Access::ctx_flag_618_r: case Access::ctx_flag_54_r: case Access::ctx_flag_668_r:
            this->gp[eax] = (this->gp[eax] & ~0xffu) | (v & 0xffu); break;
        case Access::arg_count_r: this->gp[edx] = (this->gp[edx] & ~0xffffu) | (v & 0xffffu); break;
        case Access::arg_arr_r: this->gp[eax] = v; break;
        case Access::pos_active_r: this->gp[ebx] = (this->gp[ebx] & ~0xffu) | (v & 0xffu); break;
        default: break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    bool is_nz_al(std::uint8_t v) { this->flags.logic(v & v, 1); return !this->flags.zf; }
    bool is_nz_bl(std::uint8_t v) { this->flags.logic(v & v, 1); return !this->flags.zf; }
    bool count_positive(std::uint16_t cnt) {
        this->flags.logic(cnt & cnt, 2);
        return !this->flags.zf && (this->flags.sf == this->flags.of);
    }
    std::uint32_t init_loop(std::uint32_t arr, std::uint16_t cnt) {
        this->gp[eax] = this->flags.plus(arr, 0x38u, 4);
        this->gp[edx] = cnt;
        this->push(0x268843u, this->gp[ebx]);
        return this->gp[eax];
    }
    std::uint32_t fp_abs_dot_mul(std::uint32_t pny, std::uint32_t cvy, std::uint32_t cvx,
                                 std::uint32_t pnx, std::uint32_t pnz, std::uint32_t cvz, std::uint32_t sc) {
        using namespace physics_world_runtime_detail;
        auto &fp = this->s.fp;
        fp.push(ext(std::bit_cast<float>(pny))); fp.status &= ~0x200u;
        fp.st(0) = mul(fp.st(0), ext(std::bit_cast<float>(cvy)));
        fp.push(ext(std::bit_cast<float>(cvx))); fp.status &= ~0x200u;
        fp.st(0) = mul(fp.st(0), ext(std::bit_cast<float>(pnx)));
        fp.st(1) = add(fp.st(1), fp.st(0)); fp.pop();
        fp.push(ext(std::bit_cast<float>(pnz))); fp.status &= ~0x200u;
        fp.st(0) = mul(fp.st(0), ext(std::bit_cast<float>(cvz)));
        fp.st(1) = add(fp.st(1), fp.st(0)); fp.pop();
        fp.st(0) = std::fabs(fp.st(0)); fp.status &= ~0x200u;
        fp.st(0) = mul(fp.st(0), ext(std::bit_cast<float>(sc)));
        const std::uint32_t out = native_tu15_x87::single_spill(fp.st(0), fp.status);
        fp.pop();
        return out;
    }
    std::uint32_t step_loop(std::uint32_t cur) {
        this->gp[eax] = this->flags.plus(cur, logic::kFiringPosStride, 4);
        this->gp[edx] = this->flags.increment(this->gp[edx], 4, true);
        return this->gp[eax];
    }
    bool loop_more() const { return !this->flags.zf; }
    void finish_loop() {
        this->gp[ebx] = this->pop(0x268877u);
        this->ret(0x268878u, 16u);
        this->publish(0x268878u);
    }
    void finish_early() {
        this->ret(0x268878u, 16u);
        this->publish(0x268878u);
    }
    void run() {
        Memory<Adapter> memory{*this};
        this->reached(unsigned(logic::ai_object_callbacks_weight_positions_by_facing_dot::run(memory, *this)));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x268810u, 0x268878u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_ai_object_callbacks_weight_positions_by_facing_dot_detail
