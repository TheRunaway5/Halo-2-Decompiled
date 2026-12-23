#pragma once
// Boundary adapter for zeroing campaign environment controller bank, 1378C0.
#include "campaign/native_tu15_campaign_environment_reset_controllers_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"

namespace halo2::native_campaign_environment_reset_controllers_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_campaign_environment_reset_controllers;
using Access = logic::campaign_environment_reset_controllers::Access;
using Outcome = logic::campaign_environment_reset_controllers::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_CAMPAIGN_ENVIRONMENT_RESET_CONTROLLERS"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_CAMPAIGN_ENVIRONMENT_RESET_CONTROLLERS"); return v; }
enum Branch : unsigned { null_bank, cleared_forward, cleared_backward, branch_count };
static_assert(unsigned(Outcome::cleared_backward) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Campaign environment reset controllers"}; return v; }

inline constexpr std::uint32_t sites[]{ 0x1378c1u, 0x1378d2u };
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::clear_dword_w) + 1u);

template<class State>
struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}
    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::controllers_ptr_r) this->gp[edi] = v;
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}
    void push_edi() { this->push(0x1378c0u, this->gp[edi]); }
    bool is_null(std::uint32_t bank) {
        this->flags.logic(bank & bank, 4);
        return this->flags.zf;
    }
    void prepare_clear() {
        this->gp[ecx] = logic::kControllerBankDwords;
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
    }
    bool direction_backward() const { return (this->s.other_flags & 1024u) != 0u; }
    void step_clear(std::uint32_t next_edi, std::uint32_t next_ecx) {
        this->gp[edi] = next_edi;
        this->gp[ecx] = next_ecx;
    }
    void finish() {
        this->gp[edi] = this->pop(0x1378d4u);
        this->ret(0x1378d5u, 0u);
        this->publish(0x1378d5u);
    }
    void run() {
        Memory<Adapter> memory{*this};
        this->reached(unsigned(logic::campaign_environment_reset_controllers::run(memory, *this)));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x1378c0u, 0x1378d5u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_campaign_environment_reset_controllers_detail
