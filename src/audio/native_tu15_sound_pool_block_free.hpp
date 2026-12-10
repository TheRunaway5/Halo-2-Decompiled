#pragma once
// Boundary adapter for sound pool/slop tagged block free router, 387A9A
// (native_tu15_sound_pool_block_free_systems.hpp).
// ABI: stdcall (void *ptr) -> void (RET 4).
// HALO2_REFERENCE_SOUND_POOL_BLOCK_FREE=1 restores the translated body.
// HALO2_VERIFY_SOUND_POOL_BLOCK_FREE=1 records the native run and replays
// the unmodified translated body against it.
#include "audio/native_tu15_sound_pool_block_free_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_sound_pool_block_free_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_pool_block_free;
using Access = logic::sound_pool_block_free::Access;
using Outcome = logic::sound_pool_block_free::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_POOL_BLOCK_FREE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_POOL_BLOCK_FREE"); return v; }
enum Branch : unsigned { freed_pool, freed_slop, slop_no_allocator, unknown_tag_ignored, branch_count };
static_assert(unsigned(Outcome::unknown_tag_ignored) == Branch::unknown_tag_ignored);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound pool block free"}; return v; }

template<class State, class Route, class SlabFree> struct Adapter : Port<State> {
    Route route;
    SlabFree slab_free;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route r, SlabFree sf)
        : Port<State>(s, c, t, {}), route(r), slab_free(sf) {}

    std::uint32_t esp_off(std::uint32_t off) const { return this->gp[esp] + off; }

    std::uint32_t instruction(Access a, std::uint32_t) const {
        switch (a) {
        case Access::ptr_arg_read: return 0x387a9au;
        case Access::tag_read: return 0x387aa1u;
        case Access::slab_allocator_read: return 0x387abbu;
        }
        return 0x387a9au;
    }

    std::uint32_t compute_header_ptr(std::uint32_t ptr, std::uint32_t prefix_bytes) {
        this->gp[eax] = ptr - prefix_bytes;
        return this->gp[eax];
    }

    bool tag_equals(std::uint32_t tag, std::uint32_t expected) {
        this->flags.minus(tag, expected, 4);
        return this->flags.zf;
    }

    void call_pool_free(std::uint32_t hdr, std::uint32_t target) {
        this->push(0x387aabu, hdr);
        this->call_routed(route, 0x387aacu, 0x387ab1u, target);
    }

    bool test_allocator_nonnull(std::uint32_t alloc) {
        this->flags.logic(alloc & alloc, 4);
        return !this->flags.zf;
    }

    void call_slab_free(std::uint32_t ptr, std::uint32_t target) {
        this->push(0x387ac5u, ptr);
        this->call(0x387ac6u, 0x387acbu, target, slab_free);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t value) {
        switch (a) {
        case Access::ptr_arg_read: this->gp[edx] = value; break;
        case Access::tag_read:
        case Access::slab_allocator_read:
            this->gp[ecx] = value; break;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void finish(std::uint32_t cleanup_bytes) {
        this->ret(0x387acbu, cleanup_bytes);
        this->publish(0x387acbu);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::sound_pool_block_free::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route, class SlabFree>
bool bridge(State &s, Reference reference, Route route, SlabFree slab_free) {
    return run_owner(s, 0x387a9au, 0x387acbu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, Route, SlabFree>(v, c, t, route, slab_free);
        });
}
} // namespace halo2::native_sound_pool_block_free_detail
