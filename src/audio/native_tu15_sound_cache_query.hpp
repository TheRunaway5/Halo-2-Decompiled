#pragma once
// Boundary adapter for sound cache readiness query, 1296E0
// (native_tu15_sound_cache_query_systems.hpp).
// ABI: EAX = sound_datum; returns 0 or 1 in EAX.
// HALO2_REFERENCE_SOUND_CACHE_QUERY=1 restores the translated body.
// HALO2_VERIFY_SOUND_CACHE_QUERY=1 records the native run and replays the
// unmodified translated body against it.
#include "audio/native_tu15_sound_cache_query_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_sound_cache_query_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_cache_query;
using Access = logic::sound_cache_query::Access;
using Outcome = logic::sound_cache_query::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_CACHE_QUERY"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_CACHE_QUERY"); return v; }
enum Branch : unsigned {
    not_cached_false,
    no_cache_ptr_false,
    zero_pitch_ranges_false,
    zero_perms_false,
    ready_streamed_non2,
    ready_cached_mode2,
    branch_count
};
static_assert(unsigned(Outcome::ready_cached_mode2) == Branch::ready_cached_mode2);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound cache query"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x1296e0u, 0x1296eeu, 0x1296f2u, 0x1296fau, 0x1296ffu,
    0x129704u, 0x12970eu, 0x129715u, 0x12971cu, 0x129721u, 0x129724u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::perm_count_word) + 1u);

template<class State> struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) { return sites[unsigned(a)]; }

    std::uint32_t tag_offset(std::uint32_t datum) {
        auto &gp = this->gp;
        gp[eax] = this->flags.logic(datum & 0xffffu, 4);
        gp[eax] = this->flags.shift(gp[eax], 4u, 4);
        return gp[eax];
    }

    void set_cl_mode_cached() { set_low_byte(this->gp[ecx], logic::mode_cached); }

    std::uint32_t compute_range_offset(std::uint32_t pr_idx) {
        this->gp[edx] = pr_idx + pr_idx * 2u;
        return this->gp[edx] * 4u;
    }

    void return_zero() { this->gp[eax] = this->flags.logic(0u, 4); }
    void return_one() { this->gp[eax] = 1u; }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        auto &gp = this->gp;
        auto &fl = this->flags;
        using enum Access;
        switch (a) {
        case tag_instances:
        case pitch_ranges_data:
            gp[ecx] = v;
            break;
        case sound_def_ptr:
        case sound_gestalt_ptr:
            gp[eax] = v;
            break;
        case format_type:
            fl.minus(v & 0xffu, logic::format_streamed, 1);
            break;
        case cache_mode_streamed:
        case cache_mode_other:
            fl.minus(v & 0xffu, gp[ecx] & 0xffu, 1);
            break;
        case sound_cache_ptr:
            gp[ecx] = v;
            fl.logic(v & v, 4);
            break;
        case pitch_range_count:
            set_low_byte(gp[ecx], v);
            fl.logic(v & 0xffu, 1);
            break;
        case first_pitch_range:
            gp[eax] = logic::widen16(v);
            break;
        case perm_count_word:
            fl.minus(v & 0xffffu, 0u, 2);
            break;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::sound_cache_query::is_ready(memory, *this, this->gp[eax]);
        this->reached(unsigned(outcome));
        const bool is_true = (outcome == Outcome::ready_streamed_non2 || outcome == Outcome::ready_cached_mode2);
        const std::uint32_t exit = is_true ? 0x129731u : 0x129734u;
        this->ret(exit, 0u);
        this->publish(exit);
    }
};

template<class State, class Reference> bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x1296e0u, 0x129734u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_sound_cache_query_detail
