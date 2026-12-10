#pragma once
// Boundary adapter for sound slab block coalescer, 38A768
// (native_tu15_sound_slab_block_coalesce_systems.hpp).
// ABI: stdcall (SlabBlock *first, SlabBlock *second) -> EAX = first (RET 8).
// HALO2_REFERENCE_SOUND_SLAB_BLOCK_COALESCE=1 restores the translated body.
// HALO2_VERIFY_SOUND_SLAB_BLOCK_COALESCE=1 records the native run and replays
// the unmodified translated body against it.
#include "audio/native_tu15_sound_slab_block_coalesce_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_sound_slab_block_coalesce_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_slab_block_coalesce;
using Access = logic::sound_slab_block_coalesce::Access;
using Outcome = logic::sound_slab_block_coalesce::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_SLAB_BLOCK_COALESCE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_SLAB_BLOCK_COALESCE"); return v; }
enum Branch : unsigned { coalesced, branch_count };
static_assert(unsigned(Outcome::coalesced) == Branch::coalesced);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound slab block coalesce"}; return v; }

template<class State, class Route> struct Adapter : Port<State> {
    Route route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route r)
        : Port<State>(s, c, t, {}), route(r) {}

    std::uint32_t esp_off(std::uint32_t off) const { return this->gp[esp] + off; }

    std::uint32_t instruction(Access a, std::uint32_t) const {
        switch (a) {
        case Access::second_arg_read: return 0x38a768u;
        case Access::second_size_read: return 0x38a76cu;
        case Access::first_arg_read: return 0x38a770u;
        case Access::first_size_read: return 0x38a774u;
        case Access::first_size_write: return 0x38a774u;
        }
        return 0x38a768u;
    }

    void push_esi() { this->push(0x38a76fu, this->gp[esi]); }

    std::uint32_t add_sizes(std::uint32_t a, std::uint32_t b) {
        return this->flags.plus(a, b, 4);
    }

    void call_unlink(std::uint32_t second, std::uint32_t target) {
        this->push(0x38a777u, second);
        this->call_routed(route, 0x38a778u, 0x38a77du, target);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t value) {
        switch (a) {
        case Access::second_arg_read: this->gp[eax] = value; break;
        case Access::second_size_read: this->gp[ecx] = value; break;
        case Access::first_arg_read: this->gp[esi] = value; break;
        default: break;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void finish(std::uint32_t first, std::uint32_t cleanup_bytes) {
        this->gp[eax] = first;
        this->gp[esi] = this->pop(0x38a77fu);
        this->ret(0x38a780u, cleanup_bytes);
        this->publish(0x38a780u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::sound_slab_block_coalesce::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x38a768u, 0x38a780u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, Route>(v, c, t, route);
        });
}
} // namespace halo2::native_sound_slab_block_coalesce_detail
