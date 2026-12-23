#pragma once
// Boundary adapter for scenario weather/fog controller lookup by string ID, 137800.
#include "campaign/native_tu15_campaign_environment_find_controller_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"

namespace halo2::native_campaign_environment_find_controller_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_campaign_environment_find_controller;
using Access = logic::campaign_environment_find_controller::Access;
using Outcome = logic::campaign_environment_find_controller::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_CAMPAIGN_ENVIRONMENT_FIND_CONTROLLER"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_CAMPAIGN_ENVIRONMENT_FIND_CONTROLLER"); return v; }
enum Branch : unsigned { not_found_no_out, not_found_with_out, found_no_out, found_with_out, branch_count };
static_assert(unsigned(Outcome::found_with_out) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Campaign environment find controller"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x137801u, 0x13780du, 0x13781bu, 0x137827u, 0x137830u, 0x137846u, 0x137855u, 0x13785eu,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::out_idx_found_w) + 1u);

template<class State>
struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}
    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::bank_ptr_r) this->gp[ebp] = v;
        else if (a == Access::scenario_ptr_r || a == Access::entry_id_r) this->gp[edx] = v;
        else if (a == Access::ctrl_count_r) this->gp[edi] = v;
        else if (a == Access::ctrl_entries_r) this->gp[esi] = v;
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    std::uint32_t target_id() const { return this->gp[ebx]; }
    std::uint32_t out_index_ptr() const { return this->gp[eax]; }
    void push_ebp() { this->push(0x137800u, this->gp[ebp]); }
    bool test_bank_and_push_esi_edi(std::uint32_t bank) {
        this->flags.logic(bank & bank, 4);
        this->push(0x137809u, this->gp[esi]);
        this->push(0x13780au, this->gp[edi]);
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
    bool init_loop_and_has_entries(std::uint32_t count) {
        this->gp[ecx] = this->flags.logic(this->gp[ecx] ^ this->gp[ecx], 4);
        this->flags.logic(count & count, 4);
        return !(this->flags.zf || (this->flags.sf != this->flags.of));
    }
    bool matches_target(std::uint32_t id) {
        this->flags.minus(id, this->gp[ebx], 4);
        return this->flags.zf;
    }
    bool advance_loop(std::uint32_t &idx, std::uint32_t &cursor, std::uint32_t count) {
        this->gp[ecx] = this->flags.increment(idx, 4, false);
        idx = this->gp[ecx];
        this->gp[esi] = this->flags.plus(cursor, logic::kScenarioControllerStride, 4);
        cursor = this->gp[esi];
        this->flags.minus(idx, count, 4);
        return this->flags.sf != this->flags.of;
    }
    bool is_neg_one_idx(std::uint32_t idx) {
        this->flags.minus(idx, 0xffffffffu, 4);
        return this->flags.zf;
    }
    void finish_not_found() {
        this->gp[edi] = this->pop(0x13784cu);
        this->gp[esi] = this->pop(0x13784du);
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
        this->gp[ebp] = this->pop(0x137850u);
        this->ret(0x137851u, 0u);
        this->publish(0x137851u);
    }
    void finish_found(std::uint32_t bank, std::uint32_t idx) {
        this->gp[edi] = this->pop(0x137860u);
        this->gp[ecx] = this->flags.shift(idx, 5u, 4);
        this->gp[esi] = this->pop(0x137864u);
        this->gp[eax] = 4u + this->gp[ecx] + bank;
        this->gp[ebp] = this->pop(0x137869u);
        this->ret(0x13786au, 0u);
        this->publish(0x13786au);
    }
    void run() {
        Memory<Adapter> memory{*this};
        this->reached(unsigned(logic::campaign_environment_find_controller::run(memory, *this)));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x137800u, 0x13786au, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_campaign_environment_find_controller_detail
