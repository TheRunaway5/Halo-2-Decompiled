#pragma once
// Boundary adapter for renderer pool initializer, 1C7F0
// (native_tu15_renderer_pool_init_systems.hpp).
// ABI: void(); indirect allocator vtable call + dispatched 13FC50.
// HALO2_REFERENCE_RENDERER_POOL_INIT=1 restores the translated body.
// HALO2_VERIFY_RENDERER_POOL_INIT=1 records the native run and replays the
// unmodified translated body against it.
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "rendering/renderer/native_tu15_renderer_pool_init_systems.hpp"

namespace halo2::native_renderer_pool_init_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_renderer_pool_init;
using Access = logic::renderer_pool_init::Access;
using Outcome = logic::renderer_pool_init::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_RENDERER_POOL_INIT"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_RENDERER_POOL_INIT"); return v; }
enum Branch : unsigned { initialized, branch_count };
static_assert(unsigned(Outcome::initialized) == Branch::initialized);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Renderer pool init"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x1c7f2u, 0x1c7fbu, 0x1c800u, 0x1c806u, 0x1c80cu,
    0x1c814u, 0x1c819u, 0x1c81fu, 0x1c826u, 0x1c82cu,
    0x1c832u, 0x1c838u, 0x1c83eu, 0x1c843u, 0x1c84cu,
    0x1c870u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::store_pool_handle) + 1u);

template<class State, class Dispatch> struct Adapter : Port<State> {
    Dispatch &dispatch;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Dispatch &d)
        : Port<State>(s, c, t, {}), dispatch(d) {}

    std::uint32_t instruction(Access a, std::uint32_t) { return sites[unsigned(a)]; }

    void zero_ecx() { this->gp[ecx] = this->flags.logic(0u, 4); }
    void zero_eax_push_ebx() {
        this->gp[eax] = this->flags.logic(0u, 4);
        this->push(0x1c7fau, this->gp[ebx]);
    }
    void push_esi_zero_ebx() {
        this->push(0x1c811u, this->gp[esi]);
        this->gp[ebx] = this->flags.logic(0u, 4);
    }
    void push_edi() { this->push(0x1c825u, this->gp[edi]); }

    void prepare_alloc_call(std::uint32_t alloc) {
        this->push(0x1c845u, logic::pool_descriptor_bytes);
        this->gp[edi] = alloc;
    }

    std::uint32_t call_alloc(std::uint32_t target) {
        auto child = [&](State &v) { dispatch(v, target, 0x1c84cu, false); };
        this->call(0x1c84cu, 0x1c84eu, target, child);
        return this->gp[eax];
    }

    void call_init_pool(std::uint32_t pool) {
        auto &gp = this->gp;
        this->push(0x1c84eu, gp[edi]);
        this->push(0x1c84fu, gp[ebx]);
        this->push(0x1c850u, logic::pool_unlock_fn_addr);
        this->push(0x1c855u, logic::pool_lock_fn_addr);
        this->push(0x1c85au, logic::pool_alignment_arg);
        this->push(0x1c85cu, gp[ebx]);
        this->push(0x1c85du, logic::pool_element_bytes);
        gp[esi] = pool;
        this->push(0x1c864u, logic::pool_name_string_addr);
        this->push(0x1c869u, gp[esi]);
        auto child = [&](State &v) { dispatch(v, logic::memory_pool_init_target, 0x1c86au, false); };
        this->call(0x1c86au, 0x1c86fu, logic::memory_pool_init_target, child);
    }

    void pop_edi() { this->gp[edi] = this->pop(0x1c86fu); }

    void epilogue() {
        this->gp[esi] = this->pop(0x1c876u);
        this->gp[ebx] = this->pop(0x1c877u);
        this->ret(0x1c878u, 0u);
        this->publish(0x1c878u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::allocator_ptr) this->gp[ecx] = v;
        else if (a == Access::allocator_vtable) this->gp[edx] = v;
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::renderer_pool_init::initialize(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Dispatch>
bool bridge(State &s, Reference reference, Dispatch dispatch) {
    return run_owner(s, 0x1c7f0u, 0x1c878u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Dispatch>(v, c, t, dispatch); });
}
} // namespace halo2::native_renderer_pool_init_detail
