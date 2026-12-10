#pragma once
// Boundary adapter for integer floor(log2(x)) helper, 140E80
// (native_tu15_floor_log2_u32_systems.hpp).
// ABI: ECX = unsigned value -> EAX = floor(log2(value)) (0 for <= 1) (RET 0).
// HALO2_REFERENCE_FLOOR_LOG2_U32=1 restores the translated body.
// HALO2_VERIFY_FLOOR_LOG2_U32=1 records the native run and replays
// the unmodified translated body against it.
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "rendering/renderer/native_tu15_floor_log2_u32_systems.hpp"

namespace halo2::native_floor_log2_u32_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_floor_log2_u32;
using Access = logic::floor_log2_u32::Access;
using Outcome = logic::floor_log2_u32::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_FLOOR_LOG2_U32"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_FLOOR_LOG2_U32"); return v; }
enum Branch : unsigned { zero_input, one_input, shifted_log2, branch_count };
static_assert(unsigned(Outcome::shifted_log2) == Branch::shifted_log2);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Floor log2 u32"}; return v; }

template<class State> struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}

    std::uint32_t instruction(Access, std::uint32_t) const { return 0x140e80u; }

    void zero_eax() {
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
    }

    bool is_input_zero() {
        this->flags.logic(this->gp[ecx] & this->gp[ecx], 4);
        return this->flags.cf || this->flags.zf;
    }

    bool is_input_one() {
        this->flags.minus(this->gp[ecx], 1u, 4);
        return this->flags.zf;
    }

    bool shift_step_reached_one() {
        this->gp[ecx] = this->flags.right(this->gp[ecx], 1u, 4, false);
        this->gp[eax] = this->flags.increment(this->gp[eax], 4, false);
        this->flags.minus(this->gp[ecx], 1u, 4);
        return this->flags.zf;
    }

    void finish() {
        this->ret(0x140e98u, 0u);
        this->publish(0x140e98u);
    }

    void loaded(Access, std::uint32_t, std::uint32_t) {}
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::floor_log2_u32::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x140e80u, 0x140e98u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_floor_log2_u32_detail
