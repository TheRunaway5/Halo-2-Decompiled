#pragma once
// Boundary adapter for Havok rigid-body deactivation predicate wrapper, 1D9B70
// (native_tu15_physics_deactivation_check_systems.hpp).
// ABI: ECX = body, stack [ESP+4] = out_bool_ptr, [ESP+8] = step_info (RET 8);
//      calls direct run_1d9bc0 and run_31e690.
// HALO2_REFERENCE_PHYSICS_DEACTIVATION_CHECK=1 restores the translated body.
// HALO2_VERIFY_PHYSICS_DEACTIVATION_CHECK=1 records the native run and replays
// the unmodified translated body against it.
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "physics/native_tu15_physics_deactivation_check_systems.hpp"

namespace halo2::native_physics_deactivation_check_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_physics_deactivation_check;
using Access = logic::physics_deactivation_check::Access;
using Outcome = logic::physics_deactivation_check::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_PHYSICS_DEACTIVATION_CHECK"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_PHYSICS_DEACTIVATION_CHECK"); return v; }
enum Branch : unsigned { prevented_by_gameplay, delegated_to_havok, branch_count };
static_assert(unsigned(Outcome::delegated_to_havok) == Branch::delegated_to_havok);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Physics deactivation check"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x1d9b83u, 0x1d9b88u, 0x1d9b8au, 0x1d9b8eu,
    0x1d9b95u, 0x1d9ba6u, 0x1d9ba8u, 0x1d9bacu,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::havok_out_byte_write) + 1u);

template<class State, class OverrideChild, class HavokChild> struct Adapter : Port<State> {
    OverrideChild &override_child;
    HavokChild &havok_child;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, OverrideChild &oc, HavokChild &hc)
        : Port<State>(s, c, t, {}), override_child(oc), havok_child(hc) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }

    void enter_frame(std::uint32_t body) {
        this->push(0x1d9b70u, this->gp[ecx]);
        this->push(0x1d9b71u, this->gp[esi]);
        this->gp[esi] = body;
    }

    std::uint32_t call_gameplay_override(std::uint32_t body) {
        this->gp[eax] = body;
        this->call(0x1d9b76u, 0x1d9b7bu, logic::gameplay_override_target, override_child);
        return this->gp[eax];
    }

    bool test_al_nonzero(std::uint32_t v) {
        const std::uint32_t lo = v & 0xffu;
        this->flags.logic(lo & lo, 1);
        return !this->flags.zf;
    }

    std::uint32_t override_scratch_addr() {
        this->gp[eax] = this->gp[esp] + 0x10u;
        return this->gp[eax];
    }

    std::uint32_t out_ptr_arg_addr() const { return this->gp[esp] + 0xcu; }
    std::uint32_t step_info_arg_addr() const { return this->gp[esp] + 0x10u; }

    std::uint32_t call_havok_deactivator(std::uint32_t body, std::uint32_t step_info) {
        this->push(0x1d9b99u, step_info);
        this->gp[ecx] = this->gp[esp] + 0xbu;
        this->push(0x1d9b9eu, this->gp[ecx]);
        this->gp[ecx] = body;
        this->call(0x1d9ba1u, 0x1d9ba6u, logic::havok_deactivator_target, havok_child);
        return this->gp[eax];
    }

    void finish_override() {
        this->gp[esi] = this->pop(0x1d9b90u);
        this->gp[ecx] = this->pop(0x1d9b91u);
        this->ret(0x1d9b92u, logic::stack_cleanup_bytes);
        this->publish(0x1d9b92u);
    }

    void finish_havok() {
        this->gp[esi] = this->pop(0x1d9baeu);
        this->gp[ecx] = this->pop(0x1d9bafu);
        this->ret(0x1d9bb0u, logic::stack_cleanup_bytes);
        this->publish(0x1d9bb0u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        auto &gp = this->gp;
        using enum Access;
        switch (a) {
        case override_local_zero_read:
        case havok_result_byte_read:
            set_low_byte(gp[edx], v);
            break;
        case override_out_ptr_read:
        case step_info_arg_read:
        case havok_out_ptr_read:
            gp[eax] = v;
            break;
        default:
            break;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::physics_deactivation_check::run(memory, *this, this->gp[ecx]);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class OverrideChild, class HavokChild>
bool bridge(State &s, Reference reference, OverrideChild override_child, HavokChild havok_child) {
    return run_owner(s, 0x1d9b70u, 0x1d9bb0u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, OverrideChild, HavokChild>(v, c, t, override_child, havok_child);
        });
}
} // namespace halo2::native_physics_deactivation_check_detail
