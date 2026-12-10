#pragma once
// Boundary adapter for AI reference iterator initializer, 27CA60
// (native_tu15_workshop_script_ai_ref_iter_init_systems.hpp).
// ABI: eax=ai_ref, ecx=iter_ptr -> void, direct tail call 20D070 or RET 0.
// HALO2_REFERENCE_WORKSHOP_SCRIPT_AI_REF_ITER_INIT=1 restores translated body.
// HALO2_VERIFY_WORKSHOP_SCRIPT_AI_REF_ITER_INIT=1 verifies against reference.
#include "campaign/scripting/native_tu15_workshop_script_ai_ref_iter_init_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_workshop_script_ai_ref_iter_init_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_workshop_script_ai_ref_iter_init;
using Access = logic::workshop_script_ai_ref_iter_init::Access;
using Outcome = logic::workshop_script_ai_ref_iter_init::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_WORKSHOP_SCRIPT_AI_REF_ITER_INIT"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_WORKSHOP_SCRIPT_AI_REF_ITER_INIT"); return v; }
enum Branch : unsigned { group_tail_init, single_squad_init, invalid_kind, branch_count };
static_assert(unsigned(Outcome::invalid_kind) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Workshop script ai ref iter init"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x27ca6fu, 0x27ca80u, 0x27ca87u, 0x27ca8eu, 0x27ca91u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::invalid_sq_w) + 1u);

template<class State, class TailChild>
struct Adapter : Port<State> {
    TailChild &tail_child;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, TailChild &tc) : Port<State>(s, c, t, {}), tail_child(tc) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t iter_ptr() const { return this->gp[ecx]; }
    void loaded(Access, std::uint32_t, std::uint32_t) {}
    void stored(Access, std::uint32_t, std::uint32_t) {}

    std::uint32_t extract_kind() {
        this->gp[edx] = this->flags.right(this->gp[eax], 0x1eu, 4, false);
        return this->gp[edx];
    }
    bool is_group_kind(std::uint32_t k) { this->flags.minus(k, 1u, 4); return this->flags.zf; }
    bool is_single_kind(std::uint32_t k) { this->flags.logic(k & k, 4); return this->flags.zf; }
    std::uint32_t mask_low16() {
        this->gp[eax] = this->flags.logic(this->gp[eax] & 0xffffu, 4);
        return this->gp[eax];
    }
    void tail_group_init() {
        this->at(0x27ca72u);
        this->enter(0x20d070u, tail_child);
        this->publish(0x27ca72u);
    }
    std::uint32_t set_neg1() {
        this->gp[eax] = this->flags.logic(this->gp[eax] | 0xffffffffu, 4);
        return this->gp[eax];
    }
    void ret_single() { this->ret(0x27ca8au, 0u); this->publish(0x27ca8au); }
    void ret_invalid() { this->ret(0x27ca94u, 0u); this->publish(0x27ca94u); }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::workshop_script_ai_ref_iter_init::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class TailChild>
bool bridge(State &s, Reference reference, TailChild tail_child) {
    return run_owner(s, 0x27ca60u, 0x27ca94u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, TailChild>(v, c, t, tail_child); });
}
} // namespace halo2::native_workshop_script_ai_ref_iter_init_detail
