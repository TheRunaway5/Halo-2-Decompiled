#pragma once
// Boundary adapter for DirectSound kernel pool allocation, 38796C
// (native_tu15_sound_sdk_alloc_pool_block_systems.hpp).
// ABI: stdcall (tag, size, zero_fill) -> void*, RET 12.
#include "audio/native_tu15_sound_sdk_alloc_pool_block_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_sound_sdk_alloc_pool_block_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_sdk_alloc_pool_block;
using Access = logic::sound_sdk_alloc_pool_block::Access;
using Outcome = logic::sound_sdk_alloc_pool_block::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_SDK_ALLOC_POOL_BLOCK"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_SDK_ALLOC_POOL_BLOCK"); return v; }
enum Branch : unsigned { alloc_failed, allocated_unzeroed, allocated_zeroed, branch_count };
static_assert(unsigned(Outcome::allocated_zeroed) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound SDK alloc pool block"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x38796du, 0x387971u, 0x387975u, 0x387982u, 0x387988u, 0x38798eu, 0x38798eu, 0x387990u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::arg_zero_flag_r) + 1u);

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r)
        : Port<State>(s, c, t, {}), route(r) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp() const { return this->gp[Register::esp]; }
    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::counter_ptr_r) this->gp[edx] = v;
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void push_esi() { this->push(0x38796cu, this->gp[esi]); }
    void push_tag(std::uint32_t tag) { this->push(0x38796du, tag); }
    void push_size(std::uint32_t size) { this->push(0x387971u, size); }
    std::uint32_t call_alloc(std::uint32_t target) {
        this->call_routed(route, 0x387975u, 0x38797bu, target);
        this->gp[esi] = this->gp[eax];
        return this->gp[esi];
    }
    bool test_zero32(std::uint32_t v) {
        this->flags.logic(v & v, 4);
        return this->flags.zf;
    }
    void push_block(std::uint32_t block) { this->push(0x387981u, block); }
    std::uint32_t call_query_size(std::uint32_t target) {
        this->call_routed(route, 0x387982u, 0x387988u, target);
        return this->gp[eax];
    }
    std::uint32_t add32(std::uint32_t a, std::uint32_t b) { return this->flags.plus(a, b, 4); }
    bool equals_zero(std::uint32_t v) {
        this->flags.minus(v, 0u, 4);
        return this->flags.zf;
    }
    void zero_memory(std::uint32_t dst, std::uint32_t bytes) {
        this->gp[ecx] = bytes;
        this->gp[edx] = this->gp[ecx];
        this->push(0x38799bu, this->gp[edi]);
        this->gp[ecx] = this->flags.right(this->gp[ecx], 2u, 4, false);
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
        this->gp[edi] = dst;
        const bool df = (this->s.other_flags & 1024u) != 0u;
        while (this->gp[ecx]) {
            this->store(0x3879a3u, this->gp[edi], 4, this->gp[eax]);
            this->gp[edi] += df ? 4294967292u : 4u;
            --this->gp[ecx];
        }
        this->gp[ecx] = this->gp[edx];
        this->gp[ecx] = this->flags.logic(this->gp[ecx] & 3u, 4);
        while (this->gp[ecx]) {
            this->store(0x3879aau, this->gp[edi], 1, this->gp[eax]);
            this->gp[edi] += df ? 4294967295u : 1u;
            --this->gp[ecx];
        }
        this->gp[edi] = this->pop(0x3879acu);
    }
    void finish(std::uint32_t block) {
        this->gp[eax] = block;
        this->gp[esi] = this->pop(0x3879afu);
        this->ret(0x3879b0u, 12u);
        this->publish(0x3879b0u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::sound_sdk_alloc_pool_block::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x38796cu, 0x3879b0u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_sound_sdk_alloc_pool_block_detail
