#pragma once
// Boundary adapter for startup sound cache storage allocator, 21EFE0
// (native_tu15_startup_sound_alloc_cache_storage_systems.hpp).
// ABI: void () -> void, RET 0. Direct child: 2DB4CA.
// Routed calls: allocator vtable[0], 16E450, 13FC50.
// HALO2_REFERENCE_STARTUP_SOUND_ALLOC_CACHE_STORAGE=1 restores the translated body.
// HALO2_VERIFY_STARTUP_SOUND_ALLOC_CACHE_STORAGE=1 records and replays against reference.
#include "audio/native_tu15_startup_sound_alloc_cache_storage_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_startup_sound_alloc_cache_storage_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_startup_sound_alloc_cache_storage;
using Access = logic::startup_sound_alloc_cache_storage::Access;
using Outcome = logic::startup_sound_alloc_cache_storage::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_STARTUP_SOUND_ALLOC_CACHE_STORAGE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_STARTUP_SOUND_ALLOC_CACHE_STORAGE"); return v; }
enum Branch : unsigned {
    pool_underflow,
    pool_zero_base,
    first_null_carved,
    both_allocated_carved,
    branch_count,
};
static_assert(unsigned(Outcome::both_allocated_carved) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Startup sound alloc cache storage"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x21efe0u, 0x21efe6u, 0x21eff1u, 0x21f012u, 0x21f012u,
    0x21f017u, 0x21f01du, 0x21f024u, 0x21f02cu, 0x21f054u,
    0x21f05bu, 0x21f061u, 0x21f068u, 0x21f076u, 0x21f089u,
    0x21f0a4u, 0x21f0adu,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::cache_mem_write_zero) + 1u);

template<class State, class CommitChild, class Route>
struct Adapter : Port<State> {
    CommitChild &commit_child;
    Route &route;

    Adapter(State &s, std::uint32_t *c, Trace<State> *t, CommitChild &cc, Route &rt)
        : Port<State>(s, c, t, {}), commit_child(cc), route(rt) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }

    void push_esi_edi_and_alloc1_arg(std::uint32_t bytes, std::uint32_t allocator) {
        this->push(0x21efe8u, this->gp[esi]);
        this->push(0x21efe9u, this->gp[edi]);
        this->push(0x21efeau, bytes);
        this->gp[edi] = allocator;
    }
    std::uint32_t call_alloc1(std::uint32_t target) {
        this->call_routed(route, 0x21eff1u, 0x21eff3u, target);
        this->gp[esi] = this->gp[eax];
        return this->gp[esi];
    }
    bool is_nonzero_esi(std::uint32_t v) {
        this->flags.logic(v & v, 4);
        return !this->flags.zf;
    }
    void call_init_table(std::uint32_t allocator, std::uint32_t name, std::uint32_t table,
                         std::uint32_t stride, std::uint32_t count, std::uint32_t target) {
        this->push(0x21eff9u, this->gp[ebx]);
        this->push(0x21effau, allocator);
        this->push(0x21effbu, name);
        this->push(0x21f000u, table);
        this->gp[ecx] = this->flags.logic(this->gp[ecx] ^ this->gp[ecx], 4);
        this->gp[edx] = stride;
        this->gp[ebx] = count;
        this->call_routed(route, 0x21f00du, 0x21f012u, target);
    }
    std::uint8_t or_byte_flag(std::uint8_t cur, std::uint8_t mask) {
        return std::uint8_t(this->flags.logic(std::uint32_t(cur) | std::uint32_t(mask), 1));
    }
    void pop_ebx() { this->gp[ebx] = this->pop(0x21f016u); }
    void push_alloc2_arg(std::uint32_t bytes) { this->push(0x21f01fu, bytes); }
    void set_edi(std::uint32_t v) { this->gp[edi] = v; }
    std::uint32_t call_alloc2(std::uint32_t target) {
        this->call_routed(route, 0x21f02cu, 0x21f02eu, target);
        return this->gp[eax];
    }
    void call_init_block(std::uint32_t allocator, std::uint32_t cb_a, std::uint32_t cb_b,
                         std::uint32_t name, std::uint32_t block, std::uint32_t target) {
        this->push(0x21f02eu, allocator);
        this->push(0x21f02fu, 0u);
        this->push(0x21f031u, cb_a);
        this->push(0x21f036u, cb_b);
        this->push(0x21f03bu, 0x200u);
        this->push(0x21f040u, 0xeu);
        this->push(0x21f042u, 0xc0u);
        this->gp[esi] = block;
        this->push(0x21f049u, name);
        this->push(0x21f04eu, block);
        this->call_routed(route, 0x21f04fu, 0x21f054u, target);
    }
    void set_top_slot_addr(std::uint32_t addr) { this->gp[edx] = addr; }
    bool carve_and_check_floor(std::uint32_t top, std::uint32_t region, std::uint32_t floor, std::uint32_t &candidate) {
        this->gp[eax] = this->flags.minus(top, region, 4);
        this->gp[esi] = this->flags.logic(this->gp[esi] ^ this->gp[esi], 4);
        candidate = this->gp[eax];
        this->flags.minus(candidate, floor, 4);
        return this->flags.sf == this->flags.of;
    }
    bool is_nonzero32(std::uint32_t v) {
        this->flags.logic(v & v, 4);
        return !this->flags.zf;
    }
    std::uint32_t set_high_bit_to_esi(std::uint32_t candidate) {
        this->gp[eax] = this->flags.logic(candidate | 0x80000000u, 4);
        this->gp[esi] = this->gp[eax];
        return this->gp[esi];
    }
    bool is_zf_clear() const { return !this->flags.zf; }
    void call_commit(std::uint32_t flags, std::uint32_t size, std::uint32_t addr, std::uint32_t target) {
        this->push(0x21f096u, flags);
        this->push(0x21f098u, size);
        this->push(0x21f09du, addr);
        this->call(0x21f09eu, 0x21f0a3u, target, commit_child);
    }
    void pop_edi_at_a3() { this->gp[edi] = this->pop(0x21f0a3u); }
    void finish_at_a3() {
        this->gp[esi] = this->pop(0x21f0aau);
        this->ret(0x21f0abu, 0u);
        this->publish(0x21f0abu);
    }
    void pop_edi_at_ac() { this->gp[edi] = this->pop(0x21f0acu); }
    void finish_at_ac() {
        this->gp[esi] = this->pop(0x21f0b2u);
        this->ret(0x21f0b3u, 0u);
        this->publish(0x21f0b3u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        using enum Access;
        switch (a) {
        case allocator1_read:
        case allocator2_read:
        case pool_index_read: this->gp[ecx] = v; break;
        case vtable1_read:
        case pool_top_read: this->gp[eax] = v; break;
        case vtable2_read: this->gp[edx] = v; break;
        case pool_floor_read: this->gp[edi] = v; break;
        default: break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::startup_sound_alloc_cache_storage::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class CommitChild, class Route>
bool bridge(State &s, Reference reference, CommitChild commit_child, Route route) {
    return run_owner(s, 0x21efe0u, 0x21f0abu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, CommitChild, Route>(v, c, t, commit_child, route);
        });
}
} // namespace halo2::native_startup_sound_alloc_cache_storage_detail
