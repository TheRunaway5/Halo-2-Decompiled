#pragma once
// Boundary adapter for starting linear environment controller transition, 137BF0.
#include "campaign/native_tu15_campaign_environment_start_controller_linear_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "physics/runtime/native_tu15_matrix_leaves.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include <bit>
#include <xmmintrin.h>

namespace halo2::native_campaign_environment_start_controller_linear_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
using native_tu15_leaves::ordered_mul_ss;
using native_tu15_leaves::ordered_sum_ss;
namespace logic = halo2::native_campaign_environment_start_controller_linear;
using Access = logic::campaign_environment_start_controller_linear::Access;
using Outcome = logic::campaign_environment_start_controller_linear::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_CAMPAIGN_ENVIRONMENT_START_CONTROLLER_LINEAR"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_CAMPAIGN_ENVIRONMENT_START_CONTROLLER_LINEAR"); return v; }
enum Branch : unsigned { controller_not_found, started_zero_time, started_game_time, branch_count };
static_assert(unsigned(Outcome::started_game_time) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Campaign environment start controller linear"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x137bf4u, 0x137c04u, 0x137c11u, 0x137c16u, 0x137c1bu, 0x137c25u, 0x137c28u, 0x137c30u,
    0x137c35u, 0x137c3au, 0x137c40u, 0x137c43u, 0x137c46u, 0x137c4bu, 0x137c50u, 0x137c55u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::local_idx_ret_r) + 1u);

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r) : Port<State>(s, c, t, {}), route(r) {}
    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_off(std::uint32_t off) const { return this->gp[Register::esp] + off; }
    static __m128 from_bits(std::uint32_t bits) { return _mm_set_ss(std::bit_cast<float>(bits)); }
    std::uint32_t xmm0_bits() const { return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(this->s.xmm[0])); }
    std::uint32_t xmm1_bits() const { return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(this->s.xmm[1])); }
    std::uint32_t xmm2_bits() const { return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(this->s.xmm[2])); }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::time_globals_ptr_r) this->gp[ecx] = v;
        else if (a == Access::ctrl_flags_r) this->gp[ecx] = (this->gp[ecx] & ~0xffu) | (v & 0xffu);
        else if (a == Access::ctrl_cur_val_r) this->gp[edx] = v;
        else if (a == Access::local_idx_ret_r) this->gp[eax] = v;
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    std::uint32_t enter_and_slot_addr() {
        this->push(0x137bf0u, this->gp[ecx]);
        this->gp[eax] = this->gp[Register::esp];
        return this->gp[eax];
    }
    std::uint32_t call_find_controller() {
        this->call_routed(route, 0x137bfbu, 0x137c00u, logic::kFindControllerTarget);
        return this->gp[eax];
    }
    bool is_zero32(std::uint32_t v) {
        this->flags.logic(v & v, 4);
        return this->flags.zf;
    }
    bool test_time_ptr_and_zero_xmm1(std::uint32_t tglob) {
        this->flags.logic(tglob & tglob, 4);
        this->s.xmm[1] = _mm_xor_ps(this->s.xmm[1], this->s.xmm[1]);
        return this->flags.zf;
    }
    bool is_zero8_cmp(std::uint8_t v) {
        this->flags.minus(v, 0u, 1);
        return this->flags.zf;
    }
    void compute_game_time(std::uint32_t ticks, std::uint32_t tlen) {
        this->s.xmm[0] = _mm_cvtsi32_ss(this->s.xmm[0], physics_world_runtime_detail::si(ticks));
        this->s.xmm[0] = ordered_mul_ss(this->s.xmm[0], from_bits(tlen));
    }
    void set_zero_time() { this->s.xmm[0] = this->s.xmm[1]; }
    std::uint8_t set_linear_flags(std::uint8_t fl) {
        std::uint32_t cl = this->flags.logic(std::uint32_t(fl) & 0xfdu, 1);
        cl = this->flags.logic(cl | 1u, 1);
        this->gp[ecx] = (this->gp[ecx] & ~0xffu) | (cl & 0xffu);
        return static_cast<std::uint8_t>(cl);
    }
    std::uint32_t add_duration_to_xmm0(std::uint32_t dur) {
        this->s.xmm[0] = ordered_sum_ss(this->s.xmm[0], from_bits(dur));
        return xmm0_bits();
    }
    void finish() {
        this->gp[ecx] = this->pop(0x137c58u);
        this->ret(0x137c59u, 4u);
        this->publish(0x137c59u);
    }
    void run() {
        Memory<Adapter> memory{*this};
        this->reached(unsigned(logic::campaign_environment_start_controller_linear::run(memory, *this)));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x137bf0u, 0x137c59u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_campaign_environment_start_controller_linear_detail
