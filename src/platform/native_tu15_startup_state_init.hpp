#pragma once
// Boundary adapter for startup state reset, 22C100
// (native_tu15_startup_state_init_systems.hpp).
// ABI: void(void) (RET 0).
// HALO2_REFERENCE_STARTUP_STATE_INIT=1 restores the translated body.
// HALO2_VERIFY_STARTUP_STATE_INIT=1 records the native run and replays
// the unmodified translated body against it.
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "platform/native_tu15_startup_state_init_systems.hpp"

namespace halo2::native_startup_state_init_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_startup_state_init;
using Access = logic::startup_state_init::Access;
using Outcome = logic::startup_state_init::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_STARTUP_STATE_INIT"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_STARTUP_STATE_INIT"); return v; }
enum Branch : unsigned { initialized, branch_count };
static_assert(unsigned(Outcome::initialized) == Branch::initialized);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Startup state init"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x22c102u, 0x22c107u, 0x22c10cu, 0x22c111u, 0x22c116u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::slot_2_sentinel) + 1u);

template<class State> struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }

    std::uint32_t zero_eax() {
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
        return this->gp[eax];
    }

    void finish() {
        this->ret(0x22c120u, 0u);
        this->publish(0x22c120u);
    }

    void loaded(Access, std::uint32_t, std::uint32_t) {}
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::startup_state_init::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x22c100u, 0x22c120u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_startup_state_init_detail
