#pragma once
// Boundary adapter for hash table storage allocator, 140C80
// (native_tu15_hash_table_alloc_systems.hpp).
// ABI: EBX=max_count, EDI=allocator, [ESP+4..+20]=name,elem_size,buckets,hash_fn,cmp_fn (RET 20).
// HALO2_REFERENCE_HASH_TABLE_ALLOC=1 restores the translated body.
// HALO2_VERIFY_HASH_TABLE_ALLOC=1 records the native run and replays
// the unmodified translated body against it.
#include "rendering/renderer/native_tu15_hash_table_alloc_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_hash_table_alloc_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_hash_table_alloc;
using Access = logic::hash_table_alloc::Access;
using Outcome = logic::hash_table_alloc::Outcome;
using Kept = logic::hash_table_alloc::Kept;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_HASH_TABLE_ALLOC"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_HASH_TABLE_ALLOC"); return v; }
enum Branch : unsigned { alloc_failed, allocated, branch_count };
static_assert(unsigned(Outcome::allocated) == Branch::allocated);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Hash table alloc"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x140c80u, 0x140c84u, 0x140c8du, 0x140c99u, 0x140ca1u,
    0x140caeu, 0x140cb2u, 0x140cb6u, 0x140cbau, 0x140cc2u,
    0x140cc6u, 0x140cc9u, 0x140cccu, 0x140ccfu, 0x140cd2u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::elem_size_write) + 1u);

template<class State, class Dispatch, class StrncpyChild, class ResetChild> struct Adapter : Port<State> {
    Dispatch &dispatch;
    StrncpyChild &strncpy_child;
    ResetChild &reset_child;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Dispatch &d, StrncpyChild &sc, ResetChild &rc)
        : Port<State>(s, c, t, {}), dispatch(d), strncpy_child(sc), reset_child(rc) {}

    std::uint32_t instruction(Access a, std::uint32_t) { return sites[unsigned(a)]; }
    std::uint32_t esp_offset(std::uint32_t off) const { return this->gp[esp] + off; }

    std::uint32_t compute_entries_bytes(std::uint32_t elem_sz, std::uint32_t max_count) {
        auto &gp = this->gp;
        gp[ecx] = this->flags.plus(elem_sz, logic::entry_header_overhead, 4);
        gp[ecx] = this->flags.product(gp[ecx], max_count);
        return gp[ecx];
    }

    void push_ebp() { this->push(0x140c8cu, this->gp[ebp]); }

    std::uint32_t compute_total_and_push(std::uint32_t entries_bytes, std::uint32_t buckets, std::uint32_t allocator) {
        auto &gp = this->gp;
        gp[edx] = logic::table_header_bytes + entries_bytes + buckets * 4u;
        this->push(0x140c95u, gp[esi]);
        this->push(0x140c96u, gp[edx]);
        gp[ecx] = allocator;
        return gp[edx];
    }

    void sync_kept(Kept &kept) { kept = {this->gp[ebx], this->gp[ebp], this->gp[esi], this->gp[edi]}; }

    std::uint32_t call_vtable_alloc(std::uint32_t target, Kept &kept) {
        auto child = [&](State &v) { dispatch(v, target, 0x140c99u, false); };
        this->call(0x140c99u, 0x140c9bu, target, child);
        this->gp[esi] = this->gp[eax];
        sync_kept(kept);
        return this->gp[esi];
    }

    bool test_nonzero(std::uint32_t v) {
        this->flags.logic(v & v, 4);
        return !this->flags.zf;
    }

    void call_strncpy(std::uint32_t table, std::uint32_t name_ptr, Kept &kept) {
        this->push(0x140ca5u, logic::name_copy_limit);
        this->push(0x140ca7u, name_ptr);
        this->push(0x140ca8u, table);
        this->call(0x140ca9u, 0x140caeu, logic::strncpy_target, strncpy_child);
        sync_kept(kept);
    }

    void cleanup_cdecl_and_set_edx(std::uint32_t table) {
        this->gp[esp] = this->flags.plus(this->gp[esp], logic::cdecl_cleanup_bytes, 4);
        this->gp[edx] = table;
    }

    void call_table_reset(Kept &kept) {
        this->call(0x140cd5u, 0x140cdau, logic::table_reset_target, reset_child);
        sync_kept(kept);
    }

    void epilogue(std::uint32_t table) {
        auto &gp = this->gp;
        gp[eax] = table;
        gp[esi] = this->pop(0x140cdcu);
        gp[ebp] = this->pop(0x140cddu);
        this->ret(0x140cdeu, logic::stack_cleanup_bytes);
        this->publish(0x140cdeu);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        auto &gp = this->gp;
        using enum Access;
        switch (a) {
        case elem_size_arg:
        case hash_fn_arg:
            gp[ecx] = v;
            break;
        case vtable_ptr_read:
        case name_arg_read:
        case elem_size_reload:
            gp[eax] = v;
            break;
        case buckets_arg_read:
            gp[ebp] = v;
            break;
        case compare_fn_arg:
            gp[edx] = v;
            break;
        default:
            break;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::hash_table_alloc::run(memory, *this, this->gp[ebx], this->gp[edi]);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Dispatch, class StrncpyChild, class ResetChild>
bool bridge(State &s, Reference reference, Dispatch dispatch, StrncpyChild strncpy_child, ResetChild reset_child) {
    return run_owner(s, 0x140c80u, 0x140cdeu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, Dispatch, StrncpyChild, ResetChild>(v, c, t, dispatch, strncpy_child, reset_child);
        });
}
} // namespace halo2::native_hash_table_alloc_detail
