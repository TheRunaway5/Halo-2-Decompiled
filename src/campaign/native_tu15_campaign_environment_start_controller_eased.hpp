#pragma once
// Boundary adapter for starting cosine-eased environment controller transition, 137C60.
#include "campaign/native_tu15_campaign_environment_start_controller_eased_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"

namespace halo2::native_campaign_environment_start_controller_eased_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_campaign_environment_start_controller_eased;
using Access = logic::campaign_environment_start_controller_eased::Access;
using Outcome = logic::campaign_environment_start_controller_eased::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_CAMPAIGN_ENVIRONMENT_START_CONTROLLER_EASED"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_CAMPAIGN_ENVIRONMENT_START_CONTROLLER_EASED"); return v; }
enum Branch : unsigned { linear_start_failed, early_guard_or_empty, search_exhausted, marked_eased, branch_count };
static_assert(unsigned(Outcome::marked_eased) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Campaign environment start controller eased"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x137c63u, 0x137c70u, 0x137c77u, 0x137c83u, 0x137c92u, 0x137c9fu, 0x137ca5u,
    0x137cb7u, 0x137cc0u, 0x137cc3u, 0x137cceu, 0x137cdcu, 0x137cdcu, 0x137ce0u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::hit_ret_idx_r) + 1u);

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r) : Port<State>(s, c, t, {}), route(r) {}
    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_off(std::uint32_t off) const { return this->gp[Register::esp] + off; }
    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::arg_dur_r || a == Access::miss_ret_idx_r || a == Access::hit_ret_idx_r) this->gp[eax] = v;
        else if (a == Access::bank_ptr_r) this->gp[ebp] = v;
        else if (a == Access::scenario_ptr_r || a == Access::entry_id_r) this->gp[edx] = v;
        else if (a == Access::ctrl_count_r) this->gp[edi] = v;
        else if (a == Access::ctrl_entries_r) this->gp[esi] = v;
        else if (a == Access::miss_flags_r) this->gp[ecx] = (this->gp[ecx] & ~0xffu) | (v & 0xffu);
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    std::uint32_t target_id() const { return this->gp[ebx]; }
    void enter() {
        this->push(0x137c60u, this->gp[ebx]);
        this->gp[ebx] = this->gp[eax];
    }
    std::uint32_t call_start_linear(std::uint32_t dur) {
        this->push(0x137c67u, dur);
        this->call_routed(route, 0x137c68u, 0x137c6du, logic::kStartLinearTarget);
        return this->gp[eax];
    }
    bool is_neg_one32(std::uint32_t v) {
        this->flags.minus(v, 0xffffffffu, 4);
        return this->flags.zf;
    }
    void finish_failed() {
        this->gp[ebx] = this->pop(0x137ce5u);
        this->ret(0x137ce6u, 4u);
        this->publish(0x137ce6u);
    }
    void push_ebp() { this->push(0x137c76u, this->gp[ebp]); }
    bool clear_eax_and_is_null(std::uint32_t bank) {
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
        this->flags.logic(bank & bank, 4);
        return this->flags.zf;
    }
    bool is_zero32(std::uint32_t v) {
        this->flags.logic(v & v, 4);
        return this->flags.zf;
    }
    bool target_id_is_zero() {
        this->flags.logic(this->gp[ebx] & this->gp[ebx], 4);
        return this->flags.zf;
    }
    void push_edi() { this->push(0x137c91u, this->gp[edi]); }
    bool init_loop_and_has_entries(std::uint32_t count) {
        this->gp[ecx] = this->flags.logic(this->gp[ecx] ^ this->gp[ecx], 4);
        this->flags.logic(count & count, 4);
        return !(this->flags.zf || (this->flags.sf != this->flags.of));
    }
    void push_esi() { this->push(0x137c9eu, this->gp[esi]); }
    bool matches_target(std::uint32_t id) {
        this->flags.minus(id, this->gp[ebx], 4);
        return this->flags.zf;
    }
    bool advance_loop(std::uint32_t &i, std::uint32_t &cursor, std::uint32_t count) {
        this->gp[ecx] = this->flags.increment(i, 4, false);
        i = this->gp[ecx];
        this->gp[esi] = this->flags.plus(cursor, logic::kScenarioControllerStride, 4);
        cursor = this->gp[esi];
        this->flags.minus(i, count, 4);
        return this->flags.sf != this->flags.of;
    }
    std::uint8_t pop_esi_edi_set_bit1_pop_ebp(std::uint8_t fl) {
        this->gp[esi] = this->pop(0x137cbau);
        this->gp[edi] = this->pop(0x137cbbu);
        const std::uint32_t next = this->flags.logic(std::uint32_t(fl) | 2u, 1);
        this->gp[ecx] = (this->gp[ecx] & ~0xffu) | (next & 0xffu);
        this->gp[ebp] = this->pop(0x137cbfu);
        return static_cast<std::uint8_t>(next);
    }
    void finish_exhausted() {
        this->gp[ebx] = this->pop(0x137cc7u);
        this->ret(0x137cc8u, 4u);
        this->publish(0x137cc8u);
    }
    std::uint32_t compute_ctrl_ptr(std::uint32_t bank, std::uint32_t i) {
        this->gp[ecx] = this->flags.shift(i, 5u, 4);
        this->gp[eax] = 4u + this->gp[ecx] + bank;
        return this->gp[eax];
    }
    void pop_esi_edi_for_rmw() {
        this->gp[esi] = this->pop(0x137cdau);
        this->gp[edi] = this->pop(0x137cdbu);
    }
    void pop_edi_for_rmw() {
        this->gp[edi] = this->pop(0x137cdbu);
    }
    std::uint8_t or_bit1_rmw(std::uint8_t fl) {
        return static_cast<std::uint8_t>(this->flags.logic(std::uint32_t(fl) | 2u, 1));
    }
    void finish_after_rmw() {
        this->gp[ebp] = this->pop(0x137ce4u);
        this->gp[ebx] = this->pop(0x137ce5u);
        this->ret(0x137ce6u, 4u);
        this->publish(0x137ce6u);
    }
    void run() {
        Memory<Adapter> memory{*this};
        this->reached(unsigned(logic::campaign_environment_start_controller_eased::run(memory, *this)));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x137c60u, 0x137ce6u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_campaign_environment_start_controller_eased_detail
