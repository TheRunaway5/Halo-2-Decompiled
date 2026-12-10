#pragma once
// Boundary adapter for object name lookup, BD790
// (native_tu15_object_name_lookup_systems.hpp).
// ABI: AX = signed 16-bit name index; returns object handle (or -1) in EAX.
// HALO2_REFERENCE_OBJECT_NAME_LOOKUP=1 restores the translated body.
// HALO2_VERIFY_OBJECT_NAME_LOOKUP=1 records the native run and replays the
// unmodified translated body against it.
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "gameplay/objects/native_tu15_object_name_lookup_systems.hpp"

namespace halo2::native_object_name_lookup_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_object_name_lookup;
using Access = logic::object_name_lookup::Access;
using Outcome = logic::object_name_lookup::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_OBJECT_NAME_LOOKUP"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_OBJECT_NAME_LOOKUP"); return v; }
enum Branch : unsigned { negative_index, out_of_range, found, branch_count };
static_assert(unsigned(Outcome::found) == Branch::found);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Object name lookup"}; return v; }

template<class State> struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) {
        return a == Access::table_ptr ? 0xbd79bu : 0xbd7a4u;
    }

    bool test_non_negative(std::uint16_t raw_index) {
        this->flags.logic(raw_index & 0xffffu, 2);
        return this->flags.sf == this->flags.of;
    }

    bool test_in_range(std::uint16_t raw_index) {
        this->flags.minus(raw_index & 0xffffu, logic::max_object_names, 2);
        return this->flags.sf != this->flags.of;
    }

    void set_widened_index(std::uint32_t idx) { this->gp[eax] = idx; }

    void set_invalid() {
        this->gp[eax] = this->flags.logic(this->gp[eax] | logic::invalid_handle, 4);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::table_ptr) this->gp[ecx] = v;
        else this->gp[eax] = v;
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::object_name_lookup::lookup(
            memory, *this, static_cast<std::uint16_t>(this->gp[eax]));
        this->reached(unsigned(outcome));
        const std::uint32_t exit = (outcome == Outcome::found) ? 0xbd7a7u : 0xbd7abu;
        this->ret(exit, 0u);
        this->publish(exit);
    }
};

template<class State, class Reference> bool bridge(State &s, Reference reference) {
    return run_owner(s, 0xbd790u, 0xbd7abu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_object_name_lookup_detail
