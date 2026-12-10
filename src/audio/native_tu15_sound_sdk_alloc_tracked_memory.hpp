#pragma once
// Boundary adapter for DirectSound tracked arena/pool allocator, 387A32
// (native_tu15_sound_sdk_alloc_tracked_memory_systems.hpp).
// ABI: stdcall (tag, size, zero_fill) -> void*, RET 12.
#include "audio/native_tu15_sound_sdk_alloc_tracked_memory_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_sound_sdk_alloc_tracked_memory_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_sdk_alloc_tracked_memory;
using Access = logic::sound_sdk_alloc_tracked_memory::Access;
using Outcome = logic::sound_sdk_alloc_tracked_memory::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_SDK_ALLOC_TRACKED_MEMORY"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_SDK_ALLOC_TRACKED_MEMORY"); return v; }
enum Branch : unsigned { allocated_arena_unzeroed, allocated_arena_zeroed, allocated_pool_fallback, alloc_failed, branch_count };
static_assert(unsigned(Outcome::alloc_failed) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound SDK alloc tracked memory"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x387a32u, 0x387a3bu, 0x387a4du, 0x387a74u, 0x387a7cu, 0x387a8bu,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::pool_magic_w) + 1u);

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r)
        : Port<State>(s, c, t, {}), route(r) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp() const { return this->gp[Register::esp]; }
    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::arena_ptr_r) this->gp[ecx] = v;
        else if (a == Access::arg_size_r) this->gp[esi] = v;
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    bool test_arena_and_push_esi(std::uint32_t arena) {
        this->flags.logic(arena & arena, 4);
        this->push(0x387a3au, this->gp[esi]);
        return this->flags.zf;
    }
    std::uint32_t call_arena_alloc(std::uint32_t size) {
        this->push(0x387a41u, size);
        this->call_routed(route, 0x387a42u, 0x387a47u, logic::kArenaAllocTarget);
        this->gp[edx] = this->gp[eax];
        return this->gp[edx];
    }
    bool test_zero32(std::uint32_t v) {
        this->flags.logic(v & v, 4);
        return this->flags.zf;
    }
    bool equals_zero(std::uint32_t v) {
        this->flags.minus(v, 0u, 4);
        return this->flags.zf;
    }
    void zero_arena_block(std::uint32_t dst, std::uint32_t size) {
        this->push(0x387a54u, this->gp[ebx]);
        this->push(0x387a55u, this->gp[edi]);
        this->gp[ecx] = size;
        this->gp[ebx] = this->gp[ecx];
        this->gp[ecx] = this->flags.right(this->gp[ecx], 2u, 4, false);
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
        this->gp[edi] = dst;
        const bool df = (this->s.other_flags & 1024u) != 0u;
        while (this->gp[ecx]) {
            this->store(0x387a61u, this->gp[edi], 4, this->gp[eax]);
            this->gp[edi] += df ? 4294967292u : 4u;
            --this->gp[ecx];
        }
        this->gp[ecx] = this->gp[ebx];
        this->gp[ecx] = this->flags.logic(this->gp[ecx] & 3u, 4);
        while (this->gp[ecx]) {
            this->store(0x387a68u, this->gp[edi], 1, this->gp[eax]);
            this->gp[edi] += df ? 4294967295u : 1u;
            --this->gp[ecx];
        }
        this->gp[edi] = this->pop(0x387a6au);
        this->gp[ebx] = this->pop(0x387a6bu);
    }
    void zero_edx() { this->gp[edx] = this->flags.logic(this->gp[edx] ^ this->gp[edx], 4); }
    void push_pool_zero_and_bump_size(std::uint32_t zero_pool, std::uint32_t size) {
        this->push(0x387a74u, zero_pool);
        this->gp[esi] = this->flags.plus(size, 4u, 4);
        this->push(0x387a7bu, this->gp[esi]);
    }
    std::uint32_t call_pool_alloc(std::uint32_t tag) {
        this->push(0x387a7cu, tag);
        this->call_routed(route, 0x387a80u, 0x387a85u, logic::kPoolAllocFallbackTarget);
        this->gp[edx] = this->gp[eax];
        return this->gp[edx];
    }
    std::uint32_t advance_past_header(std::uint32_t ptr) {
        this->gp[edx] = this->flags.plus(ptr, 4u, 4);
        return this->gp[edx];
    }
    void finish(std::uint32_t ptr) {
        this->gp[eax] = ptr;
        this->gp[esi] = this->pop(0x387a96u);
        this->ret(0x387a97u, 12u);
        this->publish(0x387a97u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::sound_sdk_alloc_tracked_memory::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x387a32u, 0x387a97u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_sound_sdk_alloc_tracked_memory_detail
