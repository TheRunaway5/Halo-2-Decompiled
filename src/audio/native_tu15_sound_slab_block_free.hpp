#pragma once
// Boundary adapter for sound slab allocator block free & coalesce, 38A8A4
// (native_tu15_sound_slab_block_free_systems.hpp).
// ABI: ECX = SlabAllocator*, [ESP+4] = payload_ptr -> void (RET 4).
// HALO2_REFERENCE_SOUND_SLAB_BLOCK_FREE=1 restores the translated body.
// HALO2_VERIFY_SOUND_SLAB_BLOCK_FREE=1 records the native run and replays
// the unmodified translated body against it.
#include "audio/native_tu15_sound_slab_block_free_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_sound_slab_block_free_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_slab_block_free;
using Access = logic::sound_slab_block_free::Access;
using Outcome = logic::sound_slab_block_free::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_SLAB_BLOCK_FREE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_SLAB_BLOCK_FREE"); return v; }
enum Branch : unsigned {
    no_coalesce_kept_hint,
    no_coalesce_updated_hint,
    coalesced_forward,
    coalesced_backward,
    coalesced_both,
    branch_count
};
static_assert(unsigned(Outcome::coalesced_both) == Branch::coalesced_both);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound slab block free"}; return v; }

template<class State, class Route, class Coalesce> struct Adapter : Port<State> {
    Route route;
    Coalesce coalesce;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route r, Coalesce co)
        : Port<State>(s, c, t, {}), route(r), coalesce(co) {}

    std::uint32_t ebp_off(std::int32_t off) const { return this->gp[ebp] + static_cast<std::uint32_t>(off); }

    std::uint32_t instruction(Access a, std::uint32_t) const {
        switch (a) {
        case Access::irql_guard_clear_read: return 0x38a8a9u;
        case Access::irql_guard_clear_write: return 0x38a8a9u;
        case Access::payload_arg_read: return 0x38a8afu;
        case Access::alloc_counter_ptr_read: return 0x38a8c0u;
        case Access::block_size_read: return 0x38a8c5u;
        case Access::alloc_counter_sub_read: return 0x38a8c8u;
        case Access::alloc_counter_sub_write: return 0x38a8c8u;
        case Access::block_in_use_clear_read: return 0x38a8cau;
        case Access::block_in_use_clear_write: return 0x38a8cau;
        case Access::next_ptr_read: return 0x38a8edu;
        case Access::next_in_use_read: return 0x38a8d3u;
        case Access::cur_size_fwd_read: return 0x38a8d9u;
        case Access::prev_ptr_read: return 0x38a90fu;
        case Access::prev_in_use_read: return 0x38a8f5u;
        case Access::prev_size_bwd_read: return 0x38a8fbu;
        case Access::largest_free_read: return 0x38a916u;
        case Access::cur_size_cmp_read: return 0x38a91du;
        case Access::largest_size_cmp_read: return 0x38a920u;
        case Access::largest_free_write: return 0x38a925u;
        case Access::alloc_vtable_read: return 0x38a928u;
        case Access::alloc_release_fn_read: return 0x38a92bu;
        }
        return 0x38a8a4u;
    }

    void prologue_frame() {
        this->push(0x38a8a4u, this->gp[ebp]);
        this->gp[ebp] = this->gp[esp];
        this->push(0x38a8a7u, this->gp[ecx]);
        this->push(0x38a8a8u, this->gp[ecx]);
    }

    std::uint32_t and_zero(std::uint32_t val) { return this->flags.logic(val & 0u, 4); }

    void push_ebx_esi() {
        this->push(0x38a8adu, this->gp[ebx]);
        this->push(0x38a8aeu, this->gp[esi]);
    }

    std::uint32_t adjust_block_and_raise(std::uint32_t alloc, std::uint32_t payload,
                                         std::uint32_t delta, std::uint32_t raise_t) {
        this->push(0x38a8b2u, this->gp[edi]);
        this->gp[edi] = alloc;
        this->gp[ecx] = ebp_off(-8);
        this->gp[esi] = this->flags.plus(payload, delta, 4);
        this->call_routed(route, 0x38a8bbu, 0x38a8c0u, raise_t);
        return this->gp[esi];
    }

    std::uint32_t sub32(std::uint32_t a, std::uint32_t b) { return this->flags.minus(a, b, 4); }

    std::uint32_t set_sentinel(std::uint32_t addr) {
        this->gp[ebx] = addr;
        return addr;
    }

    bool equals32(std::uint32_t a, std::uint32_t b) {
        this->flags.minus(a, b, 4);
        return this->flags.zf;
    }

    bool is_zero32(std::uint32_t val) {
        this->flags.minus(val, 0u, 4);
        return this->flags.zf;
    }

    bool end_equals(std::uint32_t sz, std::uint32_t base, std::uint32_t target) {
        this->gp[ecx] = this->flags.plus(sz, base, 4);
        this->flags.minus(this->gp[ecx], target, 4);
        return this->flags.zf;
    }

    std::uint32_t call_coalesce_fwd(std::uint32_t second, std::uint32_t first,
                                    std::uint32_t alloc, std::uint32_t target) {
        this->push(0x38a8e2u, second);
        this->push(0x38a8e3u, first);
        this->gp[ecx] = alloc;
        this->call(0x38a8e6u, 0x38a8ebu, target, coalesce);
        this->gp[esi] = this->gp[eax];
        return this->gp[esi];
    }

    std::uint32_t call_coalesce_bwd(std::uint32_t second, std::uint32_t first,
                                    std::uint32_t alloc, std::uint32_t target) {
        this->push(0x38a904u, second);
        this->push(0x38a905u, first);
        this->gp[ecx] = alloc;
        this->call(0x38a908u, 0x38a90du, target, coalesce);
        this->gp[esi] = this->gp[eax];
        return this->gp[esi];
    }

    bool test_nonnull(std::uint32_t ptr) {
        this->flags.logic(ptr & ptr, 4);
        return !this->flags.zf;
    }

    bool is_greater_u32(std::uint32_t a, std::uint32_t b) {
        this->flags.minus(a, b, 4);
        return !(this->flags.cf || this->flags.zf);
    }

    void push_alloc_arg(std::uint32_t alloc) { this->push(0x38a92au, alloc); }

    void call_release_and_finish(std::uint32_t rel_fn, std::uint32_t lower_target, std::uint32_t cleanup_bytes) {
        this->call_routed(route, 0x38a92bu, 0x38a92eu, rel_fn);
        this->gp[ecx] = ebp_off(-8);
        this->call_routed(route, 0x38a931u, 0x38a936u, lower_target);
        this->gp[edi] = this->pop(0x38a936u);
        this->gp[esi] = this->pop(0x38a937u);
        this->gp[ebx] = this->pop(0x38a938u);
        this->gp[esp] = this->gp[ebp];
        this->gp[ebp] = this->pop(0x38a939u);
        this->ret(0x38a93au, cleanup_bytes);
        this->publish(0x38a93au);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t value) {
        switch (a) {
        case Access::payload_arg_read: this->gp[esi] = value; break;
        case Access::alloc_counter_ptr_read:
        case Access::next_ptr_read:
        case Access::prev_ptr_read:
        case Access::largest_free_read:
        case Access::alloc_vtable_read:
            this->gp[eax] = value; break;
        case Access::block_size_read:
        case Access::cur_size_fwd_read:
        case Access::prev_size_bwd_read:
        case Access::cur_size_cmp_read:
            this->gp[ecx] = value; break;
        default: break;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::sound_slab_block_free::run(memory, *this, this->gp[ecx]);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route, class Coalesce>
bool bridge(State &s, Reference reference, Route route, Coalesce coalesce) {
    return run_owner(s, 0x38a8a4u, 0x38a93au, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, Route, Coalesce>(v, c, t, route, coalesce);
        });
}
} // namespace halo2::native_sound_slab_block_free_detail
