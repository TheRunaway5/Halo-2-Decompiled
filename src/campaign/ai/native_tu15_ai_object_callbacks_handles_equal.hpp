#pragma once
// Boundary adapter for AI callback handle equality predicate, 267A40.
#include "campaign/ai/native_tu15_ai_object_callbacks_handles_equal_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"

namespace halo2::native_ai_object_callbacks_handles_equal_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_ai_object_callbacks_handles_equal;
using Access = logic::ai_object_callbacks_handles_equal::Access;
using Outcome = logic::ai_object_callbacks_handles_equal::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_AI_OBJECT_CALLBACKS_HANDLES_EQUAL"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_AI_OBJECT_CALLBACKS_HANDLES_EQUAL"); return v; }
enum Branch : unsigned { not_equal, equal, branch_count };
static_assert(unsigned(Outcome::equal) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"AI object callbacks handles equal"}; return v; }

inline constexpr std::uint32_t sites[]{ 0x267a40u, 0x267a44u };
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::arg_rhs_r) + 1u);

template<class State>
struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}
    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_off(std::uint32_t off) const { return this->gp[Register::esp] + off; }
    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::arg_lhs_r) this->gp[ecx] = v;
        else if (a == Access::arg_rhs_r) this->gp[edx] = v;
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}
    bool compare_and_finish(std::uint32_t lhs, std::uint32_t rhs) {
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
        this->flags.minus(lhs, rhs, 4);
        const bool eq = this->flags.zf;
        this->gp[eax] = (this->gp[eax] & ~0xffu) | (eq ? 1u : 0u);
        this->ret(0x267a4fu, 8u);
        this->publish(0x267a4fu);
        return eq;
    }
    void run() {
        Memory<Adapter> memory{*this};
        this->reached(unsigned(logic::ai_object_callbacks_handles_equal::run(memory, *this)));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x267a40u, 0x267a4fu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_ai_object_callbacks_handles_equal_detail
