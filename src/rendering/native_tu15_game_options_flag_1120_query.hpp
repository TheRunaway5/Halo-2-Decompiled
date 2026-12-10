#pragma once
// Boundary adapter for game options flag +0x1120 query, 13B2E0
// (native_tu15_game_options_flag_1120_query_systems.hpp).
// ABI: void -> AL = 0 or 1, RET 0.
// HALO2_REFERENCE_GAME_OPTIONS_FLAG_1120_QUERY=1 restores the translated body.
// HALO2_VERIFY_GAME_OPTIONS_FLAG_1120_QUERY=1 records the native run and replays
// the unmodified translated body against it.
#include "rendering/native_tu15_game_options_flag_1120_query_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_game_options_flag_1120_query_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_game_options_flag_1120_query;
using Access = logic::game_options_flag_1120_query::Access;
using Outcome = logic::game_options_flag_1120_query::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_GAME_OPTIONS_FLAG_1120_QUERY"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_GAME_OPTIONS_FLAG_1120_QUERY"); return v; }
enum Branch : unsigned {
    null_options,
    flag_clear,
    flag_set,
    branch_count,
};
static_assert(unsigned(Outcome::flag_set) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Game options flag 1120 query"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x13b2e0u, // game_options_ptr_read
    0x13b2ecu, // flag_byte_read
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::flag_byte_read) + 1u);

template<class State> struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }

    bool clear_al_and_is_null(std::uint32_t opts) {
        this->gp[ecx] = opts;
        const std::uint8_t al = std::uint8_t(this->gp[eax] & 0xffu);
        const std::uint32_t z = this->flags.logic(al ^ al, 1);
        this->gp[eax] = (this->gp[eax] & ~0xffu) | (z & 0xffu);
        this->flags.logic(opts & opts, 4);
        return this->flags.zf;
    }
    bool test_flag_and_set_al(std::uint8_t b) {
        this->gp[edx] = (this->gp[edx] & ~0xffu) | b;
        this->flags.logic(b & b, 1);
        if (this->flags.zf) return false;
        this->gp[eax] = (this->gp[eax] & ~0xffu) | 1u;
        return true;
    }
    void finish() {
        this->ret(0x13b2f8u, 0u);
        this->publish(0x13b2f8u);
    }

    void loaded(Access, std::uint32_t, std::uint32_t) {}
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::game_options_flag_1120_query::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x13b2e0u, 0x13b2f8u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_game_options_flag_1120_query_detail
