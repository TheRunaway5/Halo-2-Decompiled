#pragma once
// Boundary adapter for Havok vehicle auxiliary static instance constructor, 30BAE0
// (native_tu15_havok_aux_singleton_ctor_systems.hpp).
// ABI: ECX = this_ptr -> EAX = this_ptr, RET 0.
// HALO2_REFERENCE_HAVOK_AUX_SINGLETON_CTOR=1 restores the translated body.
// HALO2_VERIFY_HAVOK_AUX_SINGLETON_CTOR=1 records the native run and replays
// the unmodified translated body against it.
#include "gameplay/vehicles/native_tu15_havok_aux_singleton_ctor_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_havok_aux_singleton_ctor_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_havok_aux_singleton_ctor;
using Access = logic::havok_aux_singleton_ctor::Access;
using Outcome = logic::havok_aux_singleton_ctor::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_HAVOK_AUX_SINGLETON_CTOR"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_HAVOK_AUX_SINGLETON_CTOR"); return v; }
enum Branch : unsigned {
    constructed,
    branch_count,
};
static_assert(unsigned(Outcome::constructed) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Havok aux singleton ctor"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x30bae2u, // state_zero_write
    0x30bae9u, // vtable_write
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::vtable_write) + 1u);

template<class State> struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t set_eax_from_ecx() { this->gp[eax] = this->gp[ecx]; return this->gp[eax]; }
    void finish() {
        this->ret(0x30baefu, 0u);
        this->publish(0x30baefu);
    }

    void loaded(Access, std::uint32_t, std::uint32_t) {}
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::havok_aux_singleton_ctor::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x30bae0u, 0x30baefu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_havok_aux_singleton_ctor_detail
