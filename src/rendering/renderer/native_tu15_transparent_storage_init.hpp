#pragma once
// Boundary adapter for transparent renderer storage initializer, 1E0F0
// (native_tu15_transparent_storage_init_systems.hpp).
// ABI: void () (RET 0); returns bool in AL.
// HALO2_REFERENCE_TRANSPARENT_STORAGE_INIT=1 restores the translated body.
// HALO2_VERIFY_TRANSPARENT_STORAGE_INIT=1 records the native run and replays
// the unmodified translated body against it.
#include "rendering/renderer/native_tu15_transparent_storage_init_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_transparent_storage_init_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_transparent_storage_init;
using Access = logic::transparent_storage_init::Access;
using Outcome = logic::transparent_storage_init::Outcome;
using Kept = logic::transparent_storage_init::Kept;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_TRANSPARENT_STORAGE_INIT"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_TRANSPARENT_STORAGE_INIT"); return v; }
enum Branch : unsigned {
    both_allocated,
    primary_failed,
    secondary_failed,
    both_failed,
    branch_count
};
static_assert(unsigned(Outcome::both_failed) == Branch::both_failed);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Transparent storage init"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x1e103u, 0x1e125u, 0x1e13bu, 0x1e141u, 0x1e147u, 0x1e150u,
    0x1e154u, 0x1e16bu, 0x1e171u, 0x1e177u, 0x1e18eu, 0x1e193u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::local_ok_read) + 1u);

template<class State, class Dispatch, class VAllocChild, class HashAllocChild> struct Adapter : Port<State> {
    Dispatch &dispatch;
    VAllocChild &valloc_child;
    HashAllocChild &hash_alloc_child;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Dispatch &d, VAllocChild &va, HashAllocChild &ha)
        : Port<State>(s, c, t, {}), dispatch(d), valloc_child(va), hash_alloc_child(ha) {}

    std::uint32_t instruction(Access a, std::uint32_t) { return sites[unsigned(a)]; }
    std::uint32_t esp_offset(std::uint32_t off) const { return this->gp[esp] + off; }

    void prologue_push_primary_args() {
        auto &gp = this->gp;
        this->push(0x1e0f0u, gp[ecx]);
        this->push(0x1e0f1u, gp[ebx]);
        this->push(0x1e0f2u, gp[esi]);
        this->push(0x1e0f3u, gp[edi]);
        this->push(0x1e0f4u, logic::page_readwrite_arg);
        this->push(0x1e0f6u, logic::alloc_flags_arg);
        this->push(0x1e0fbu, logic::primary_buffer_bytes);
        gp[ebx] = this->flags.logic(0u, 4);
        this->push(0x1e102u, gp[ebx]);
    }

    void sync_kept(Kept &kept) { kept = {this->gp[ebx], this->gp[esi], this->gp[edi]}; }

    std::uint32_t call_primary_alloc(Kept &kept) {
        auto child = [&](State &v) { valloc_child(v, 0x1e108u); };
        this->call(0x1e108u, 0x1e10du, logic::virtual_alloc_target, child);
        this->gp[esi] = this->gp[eax];
        sync_kept(kept);
        return this->gp[esi];
    }

    bool equals_u32(std::uint32_t a, std::uint32_t b) {
        this->flags.minus(a, b, 4);
        return this->flags.zf != 0;
    }

    void call_oom_1(Kept &kept) {
        auto child = [&](State &v) { dispatch(v, logic::oom_hook_target, 0x1e113u, false); };
        this->call(0x1e113u, 0x1e118u, logic::oom_hook_target, child);
        sync_kept(kept);
    }

    void push_secondary_args(std::uint32_t zero_ebx) {
        this->push(0x1e118u, logic::page_readwrite_arg);
        this->push(0x1e11au, logic::alloc_flags_arg);
        this->push(0x1e11fu, logic::secondary_buffer_bytes);
        this->push(0x1e124u, zero_ebx);
    }

    std::uint32_t call_secondary_alloc(Kept &kept) {
        auto child = [&](State &v) { valloc_child(v, 0x1e12bu); };
        this->call(0x1e12bu, 0x1e130u, logic::virtual_alloc_target, child);
        this->gp[esi] = this->gp[eax];
        sync_kept(kept);
        return this->gp[esi];
    }

    void call_oom_2(Kept &kept) {
        auto child = [&](State &v) { dispatch(v, logic::oom_hook_target, 0x1e136u, false); };
        this->call(0x1e136u, 0x1e13bu, logic::oom_hook_target, child);
        sync_kept(kept);
    }

    void push_hash_table_prefix_args() {
        this->push(0x1e15au, logic::hash_table_compare_fn);
        this->push(0x1e15fu, logic::hash_table_hash_fn);
        this->push(0x1e164u, logic::hash_table_buckets);
        this->push(0x1e169u, logic::hash_table_elem_size);
    }

    std::uint32_t call_hash_table_alloc(Kept &kept) {
        this->push(0x1e17du, logic::hash_table_name_addr);
        this->gp[ebx] = logic::hash_table_max_count;
        this->call(0x1e187u, 0x1e18cu, logic::hash_table_alloc_target, hash_alloc_child);
        sync_kept(kept);
        return this->gp[eax];
    }

    void pop_edi_esi() {
        this->gp[edi] = this->pop(0x1e18cu);
        this->gp[esi] = this->pop(0x1e18du);
    }

    void epilogue() {
        this->gp[ebx] = this->pop(0x1e197u);
        this->gp[ecx] = this->pop(0x1e198u);
        this->ret(0x1e199u, 0u);
        this->publish(0x1e199u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::allocator_ptr_read) this->gp[edi] = v;
        else if (a == Access::local_ok_read) set_low_byte(this->gp[eax], v);
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::transparent_storage_init::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Dispatch, class VAllocChild, class HashAllocChild>
bool bridge(State &s, Reference reference, Dispatch dispatch, VAllocChild valloc_child, HashAllocChild hash_alloc_child) {
    return run_owner(s, 0x1e0f0u, 0x1e199u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, Dispatch, VAllocChild, HashAllocChild>(v, c, t, dispatch, valloc_child, hash_alloc_child);
        });
}
} // namespace halo2::native_transparent_storage_init_detail
