#pragma once
// Boundary adapter for Bink memory allocator callbacks setter, 377460
// (native_tu15_bink_memory_handlers_systems.hpp).
// ABI: stdcall(alloc_fn, free_fn) (RET 8).
// HALO2_REFERENCE_BINK_MEMORY_HANDLERS=1 restores the translated body.
// HALO2_VERIFY_BINK_MEMORY_HANDLERS=1 records the native run and replays
// the unmodified translated body against it.
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "platform/media/native_tu15_bink_memory_handlers_systems.hpp"

namespace halo2::native_bink_memory_handlers_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_bink_memory_handlers;
using Access = logic::bink_memory_handlers::Access;
using Outcome = logic::bink_memory_handlers::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_BINK_MEMORY_HANDLERS"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_BINK_MEMORY_HANDLERS"); return v; }
enum Branch : unsigned { installed, branch_count };
static_assert(unsigned(Outcome::installed) == Branch::installed);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Bink memory handlers"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x377460u, 0x377464u, 0x377468u, 0x37746du,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::free_global_write) + 1u);

template<class State> struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t alloc_arg_addr() const { return this->gp[esp] + 4u; }
    std::uint32_t free_arg_addr() const { return this->gp[esp] + 8u; }

    void finish() {
        this->ret(0x377473u, 8u);
        this->publish(0x377473u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::alloc_fn_arg) this->gp[eax] = v;
        else if (a == Access::free_fn_arg) this->gp[ecx] = v;
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::bink_memory_handlers::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x377460u, 0x377473u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_bink_memory_handlers_detail
