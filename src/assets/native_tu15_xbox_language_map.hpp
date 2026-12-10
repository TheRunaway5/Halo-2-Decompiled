#pragma once
// Boundary adapter for Xbox language code mapper, 11F440
// (native_tu15_xbox_language_map_systems.hpp).
// ABI: EAX = xbox_language -> EAX = halo2_language (RET 0).
// HALO2_REFERENCE_XBOX_LANGUAGE_MAP=1 restores the translated body.
// HALO2_VERIFY_XBOX_LANGUAGE_MAP=1 records the native run and replays
// the unmodified translated body against it.
#include "assets/native_tu15_xbox_language_map_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <stdexcept>

namespace halo2::native_xbox_language_map_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_xbox_language_map;
using Access = logic::xbox_language_map::Access;
using Outcome = logic::xbox_language_map::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_XBOX_LANGUAGE_MAP"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_XBOX_LANGUAGE_MAP"); return v; }
enum Branch : unsigned {
    out_of_range,
    mapped_1,
    mapped_2,
    mapped_3,
    mapped_4,
    mapped_5,
    mapped_6,
    mapped_7,
    mapped_0_table,
    branch_count,
};
static_assert(unsigned(Outcome::mapped_0_table) == Branch::mapped_0_table);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Xbox language map"}; return v; }

template<class State> struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}

    std::uint32_t instruction(Access, std::uint32_t) const { return 0x11f446u; }

    std::uint32_t decrement_and_check_range() {
        auto &gp = this->gp;
        gp[eax] = this->flags.increment(gp[eax], 4, true);
        this->flags.minus(gp[eax], logic::max_table_index, 4);
        return gp[eax];
    }

    bool in_table_range() const { return this->flags.cf || this->flags.zf; }

    void finish_value(std::uint32_t val, std::uint32_t ret_pc) {
        this->gp[eax] = val;
        this->ret(ret_pc, 0u);
        this->publish(ret_pc);
    }

    void finish_zero() {
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
        this->ret(0x11f479u, 0u);
        this->publish(0x11f479u);
    }

    void unbound_target() {
        this->publish(0x11f446u);
        throw std::runtime_error("Unbound TU1.5 contact dispatch target");
    }

    void loaded(Access, std::uint32_t, std::uint32_t) {}
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::xbox_language_map::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x11f440u, 0x11f479u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_xbox_language_map_detail
