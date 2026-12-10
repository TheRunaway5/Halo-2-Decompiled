#pragma once
// Boundary adapter for sound allocator memory block registration, 38A603
// (native_tu15_sound_allocator_add_block_systems.hpp).
// ABI: thiscall ECX = SoundAllocatorLayout*, stack (base, total, offset) -> EAX = 1/0 (RET 12).
// Calls direct run_383d70, run_38a313, run_383d92.
// HALO2_REFERENCE_SOUND_ALLOCATOR_ADD_BLOCK=1 restores the translated body.
// HALO2_VERIFY_SOUND_ALLOCATOR_ADD_BLOCK=1 records the native run and replays
// the unmodified translated body against it.
#include "audio/native_tu15_sound_allocator_add_block_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_sound_allocator_add_block_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_allocator_add_block;
using Access = logic::sound_allocator_add_block::Access;
using Outcome = logic::sound_allocator_add_block::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_ALLOCATOR_ADD_BLOCK"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_ALLOCATOR_ADD_BLOCK"); return v; }
enum Branch : unsigned {
    block_too_small,
    added_as_first_largest,
    added_replaced_largest,
    added_kept_existing_largest,
    branch_count,
};
static_assert(unsigned(Outcome::added_kept_existing_largest) == Branch::added_kept_existing_largest);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound allocator add block"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x38a608u, 0x38a608u, 0x38a618u, 0x38a61bu, 0x38a62bu, 0x38a630u,
    0x38a636u, 0x38a639u, 0x38a63cu, 0x38a63fu, 0x38a642u, 0x38a645u,
    0x38a65au, 0x38a662u, 0x38a665u, 0x38a66au, 0x38a66du, 0x38a672u,
    0x38a675u, 0x38a675u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::pool_total_add_write) + 1u);

template<class State, class RaiseChild, class LinkChild, class LowerChild>
struct Adapter : Port<State> {
    RaiseChild &raise_child;
    LinkChild &link_child;
    LowerChild &lower_child;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, RaiseChild &rc, LinkChild &lc, LowerChild &loc)
        : Port<State>(s, c, t, {}), raise_child(rc), link_child(lc), lower_child(loc) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }

    void prologue_begin() {
        auto &gp = this->gp;
        this->push(0x38a603u, gp[ebp]);
        gp[ebp] = gp[esp];
        this->push(0x38a606u, gp[ecx]);
        this->push(0x38a607u, gp[ecx]);
    }

    std::uint32_t local_lock_raised_addr() const { return this->gp[ebp] + 0xfffffffcu; }
    std::uint32_t arg_base_addr() const { return this->gp[ebp] + 0x08u; }
    std::uint32_t arg_total_addr() const { return this->gp[ebp] + 0x0cu; }
    std::uint32_t arg_offset_addr() const { return this->gp[ebp] + 0x10u; }

    std::uint32_t clear_lock_flag(std::uint32_t old_val) { return this->flags.logic(old_val & 0u, 4); }

    void prologue_raise(std::uint32_t alloc_ptr) {
        auto &gp = this->gp;
        this->push(0x38a60cu, gp[esi]);
        gp[esi] = alloc_ptr;
        this->push(0x38a60fu, gp[edi]);
        gp[ecx] = gp[ebp] + 0xfffffff8u;
        this->call(0x38a613u, 0x38a618u, logic::irql_raise_target, raise_child);
    }

    bool check_usable_size(std::uint32_t total_bytes, std::uint32_t offset_bytes, std::uint32_t &usable) {
        auto &gp = this->gp;
        this->push(0x38a61eu, logic::min_usable_bytes);
        gp[edx] = this->flags.minus(total_bytes, offset_bytes, 4);
        usable = gp[edx];
        gp[ecx] = this->pop(0x38a622u);
        this->flags.minus(gp[ecx], gp[edx], 4);
        gp[edi] = this->flags.borrow(gp[edi], gp[edi], 4);
        gp[edi] = this->flags.minus(0u, gp[edi], 4);
        return !this->flags.zf;
    }

    std::uint32_t compute_header_addr(std::uint32_t offset_bytes, std::uint32_t base_addr) {
        this->gp[eax] = this->flags.plus(offset_bytes, base_addr, 4);
        return this->gp[eax];
    }

    std::uint32_t set_ecx_block_list(std::uint32_t alloc_ptr) {
        this->gp[ecx] = alloc_ptr + offsetof(logic::SoundAllocatorLayout, block_list_next);
        return this->gp[ecx];
    }

    void push_ebx() { this->push(0x38a638u, this->gp[ebx]); }

    std::uint32_t call_link_free_node(std::uint32_t alloc_ptr, std::uint32_t hdr, std::uint32_t usable) {
        auto &gp = this->gp;
        gp[ecx] = alloc_ptr + offsetof(logic::SoundAllocatorLayout, free_list_next);
        this->push(0x38a64au, gp[ecx]);
        gp[edx] = this->flags.plus(usable, 0xfffffff4u, 4);
        this->push(0x38a64eu, gp[edx]);
        gp[eax] = this->flags.plus(hdr, logic::block_header_bytes, 4);
        this->push(0x38a652u, gp[eax]);
        gp[ecx] = alloc_ptr;
        this->call(0x38a655u, 0x38a65au, logic::free_link_target, link_child);
        return gp[eax];
    }

    bool test_largest_and_pop_ebx(std::uint32_t largest) {
        this->flags.logic(largest & largest, 4);
        this->gp[ebx] = this->pop(0x38a65fu);
        return !this->flags.zf;
    }

    bool is_larger(std::uint32_t new_sz, std::uint32_t old_sz) {
        this->flags.minus(new_sz, old_sz, 4);
        return !(this->flags.cf || this->flags.zf);
    }

    std::uint32_t add_pool_total(std::uint32_t old_total, std::uint32_t delta) {
        return this->flags.plus(old_total, delta, 4);
    }

    void call_irql_lower() {
        this->gp[ecx] = this->gp[ebp] + 0xfffffff8u;
        this->call(0x38a67au, 0x38a67fu, logic::irql_lower_target, lower_child);
    }

    void finish() {
        auto &gp = this->gp;
        gp[eax] = gp[edi];
        gp[edi] = this->pop(0x38a681u);
        gp[esi] = this->pop(0x38a682u);
        gp[esp] = gp[ebp];
        gp[ebp] = this->pop(0x38a683u);
        this->ret(0x38a684u, logic::stack_cleanup_bytes);
        this->publish(0x38a684u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        auto &gp = this->gp;
        using enum Access;
        switch (a) {
        case total_bytes_arg_read:
        case new_node_size_read:
            gp[edx] = v;
            break;
        case offset_bytes_arg_read:
        case pool_total_ptr_read:
            gp[eax] = v;
            break;
        case base_addr_arg_read:
        case hdr_prev_reload:
        case largest_free_read:
        case total_bytes_reload:
            gp[ecx] = v;
            break;
        case block_list_tail_read:
            gp[ebx] = v;
            break;
        default:
            break;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::sound_allocator_add_block::run(memory, *this, this->gp[ecx]);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class RaiseChild, class LinkChild, class LowerChild>
bool bridge(State &s, Reference reference, RaiseChild raise_child, LinkChild link_child, LowerChild lower_child) {
    return run_owner(s, 0x38a603u, 0x38a684u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, RaiseChild, LinkChild, LowerChild>(v, c, t, raise_child, link_child, lower_child);
        });
}
} // namespace halo2::native_sound_allocator_add_block_detail
