#pragma once
// Boundary adapter for datum array activation and clear, 16D210
// (native_tu15_datum_array_mark_valid_and_clear_systems.hpp).
// ABI: EAX = datum_array_ptr -> RET 0.
// HALO2_REFERENCE_DATUM_ARRAY_MARK_VALID_AND_CLEAR=1 restores the translated body.
// HALO2_VERIFY_DATUM_ARRAY_MARK_VALID_AND_CLEAR=1 records the native run and replays
// the unmodified translated body against it.
#include "physics/native_tu15_datum_array_mark_valid_and_clear_systems.hpp"
#include "physics/native_tu15_pool_startup_port.hpp"
#include <cstddef>
#include <cstdint>

namespace halo2::native_datum_array_mark_valid_and_clear_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_datum_array_mark_valid_and_clear;
using Access = logic::datum_array_mark_valid_and_clear::Access;
using Outcome = logic::datum_array_mark_valid_and_clear::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_DATUM_ARRAY_MARK_VALID_AND_CLEAR"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_DATUM_ARRAY_MARK_VALID_AND_CLEAR"); return v; }
enum Branch : unsigned { activated, branch_count };
static_assert(unsigned(Outcome::activated) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Datum array mark valid and clear"}; return v; }

template<class State, class ClearArray> struct Adapter : halo2::native_pool_startup_detail::PoolStartupPort<State, 0x13e0u> {
    ClearArray &clear_array;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, ClearArray &ca)
        : halo2::native_pool_startup_detail::PoolStartupPort<State, 0x13e0u>(s, c, t, {}), clear_array(ca) {}

    std::uint32_t instruction(Access, std::uint32_t) const { return 0x16d213u; }

    std::uint32_t push_esi_and_set_array() {
        this->push(0x16d210u, this->gp[esi]);
        this->gp[esi] = this->gp[eax];
        return this->gp[esi];
    }

    void call_clear_array() {
        this->call(0x16d217u, 0x16e5fcu, 0x16d220u, clear_array);
    }

    void finish() {
        this->gp[esi] = this->pop(0x16d21cu);
        this->ret(0x16d21du, 0u);
        this->publish(0x16d21du);
    }

    void loaded(Access, std::uint32_t, std::uint32_t) {}
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::datum_array_mark_valid_and_clear::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class ClearArray>
bool bridge(State &s, Reference reference, ClearArray clear_array) {
    return run_owner(s, 0x16e5f0u, 0x16e5fdu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, ClearArray>(v, c, t, clear_array);
        });
}
} // namespace halo2::native_datum_array_mark_valid_and_clear_detail
