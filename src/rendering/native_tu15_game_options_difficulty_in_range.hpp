#pragma once
// Boundary adapter for game options mode range check, 13B320
// (native_tu15_game_options_difficulty_in_range_systems.hpp).
// ABI: void -> AL = 0 or 1, RET 0.
// HALO2_REFERENCE_GAME_OPTIONS_DIFFICULTY_IN_RANGE=1 restores the translated body.
// HALO2_VERIFY_GAME_OPTIONS_DIFFICULTY_IN_RANGE=1 records the native run and replays
// the unmodified translated body against it.
#include "rendering/native_tu15_game_options_difficulty_in_range_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <bit>

namespace halo2::native_game_options_difficulty_in_range_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_game_options_difficulty_in_range;
using Access = logic::game_options_difficulty_in_range::Access;
using Outcome = logic::game_options_difficulty_in_range::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_GAME_OPTIONS_DIFFICULTY_IN_RANGE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_GAME_OPTIONS_DIFFICULTY_IN_RANGE"); return v; }
enum Branch : unsigned {
    below_min,
    above_max,
    in_range,
    branch_count,
};
static_assert(unsigned(Outcome::in_range) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Game options difficulty in range"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x13b320u, // game_options_ptr_read
    0x13b326u, // session_mode_read
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::session_mode_read) + 1u);

template<class State> struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }

    Outcome classify_mode(std::uint8_t mode8, std::uint32_t min_v, std::uint32_t max_v) {
        this->gp[ecx] = std::uint32_t(std::int32_t(std::bit_cast<std::int8_t>(mode8)));
        const std::uint8_t al = std::uint8_t(this->gp[eax] & 0xffu);
        const std::uint32_t z = this->flags.logic(al ^ al, 1);
        this->gp[eax] = (this->gp[eax] & ~0xffu) | (z & 0xffu);
        this->flags.minus(this->gp[ecx], min_v, 4);
        if (this->flags.sf != this->flags.of) return Outcome::below_min;
        this->flags.minus(this->gp[ecx], max_v, 4);
        if (!this->flags.zf && (this->flags.sf == this->flags.of)) return Outcome::above_max;
        this->gp[eax] = (this->gp[eax] & ~0xffu) | 1u;
        return Outcome::in_range;
    }
    void finish() {
        this->ret(0x13b338u, 0u);
        this->publish(0x13b338u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::game_options_ptr_read) this->gp[ecx] = v;
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::game_options_difficulty_in_range::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x13b320u, 0x13b338u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_game_options_difficulty_in_range_detail
