#pragma once
// Boundary adapter for Bink memory subsystem startup, 1589D0
// (native_tu15_bink_memory_startup_systems.hpp).
// ABI: void(void) (RET 0); calls direct run_3ec900.
// HALO2_REFERENCE_BINK_MEMORY_STARTUP=1 restores the translated body.
// HALO2_VERIFY_BINK_MEMORY_STARTUP=1 records the native run and replays
// the unmodified translated body against it.
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "platform/media/native_tu15_bink_memory_startup_systems.hpp"

namespace halo2::native_bink_memory_startup_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_bink_memory_startup;
using Access = logic::bink_memory_startup::Access;
using Outcome = logic::bink_memory_startup::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_BINK_MEMORY_STARTUP"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_BINK_MEMORY_STARTUP"); return v; }
enum Branch : unsigned { cleared_forward, cleared_backward, branch_count };
static_assert(unsigned(Outcome::cleared_backward) == Branch::cleared_backward);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Bink memory startup"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x1589e7u, 0x1589eeu,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::state_initialized_write) + 1u);

template<class State, class ThunkChild> struct Adapter : Port<State> {
    ThunkChild &thunk_child;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, ThunkChild &tc)
        : Port<State>(s, c, t, {}), thunk_child(tc) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }

    void prepare_rep_stosd() {
        auto &gp = this->gp;
        this->push(0x1589d0u, gp[edi]);
        this->push(0x1589d1u, logic::bink_free_fn_addr);
        gp[eax] = this->flags.logic(gp[eax] ^ gp[eax], 4);
        gp[ecx] = logic::bink_state_dwords;
        gp[edi] = logic::bink_state_global;
        this->push(0x1589e2u, logic::bink_alloc_fn_addr);
    }

    bool direction_backward() const { return (this->s.other_flags & 1024u) != 0u; }

    void step_rep_stosd(std::uint32_t next_edi, std::uint32_t next_ecx) {
        this->gp[edi] = next_edi;
        this->gp[ecx] = next_ecx;
    }

    void call_install_handlers() {
        this->call(0x1589e9u, 0x1589eeu, logic::bink_thunk_target, thunk_child);
    }

    void finish() {
        this->gp[edi] = this->pop(0x1589f5u);
        this->ret(0x1589f6u, 0u);
        this->publish(0x1589f6u);
    }

    void loaded(Access, std::uint32_t, std::uint32_t) {}
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::bink_memory_startup::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class ThunkChild>
bool bridge(State &s, Reference reference, ThunkChild thunk_child) {
    return run_owner(s, 0x1589d0u, 0x1589f6u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, ThunkChild>(v, c, t, thunk_child); });
}
} // namespace halo2::native_bink_memory_startup_detail
