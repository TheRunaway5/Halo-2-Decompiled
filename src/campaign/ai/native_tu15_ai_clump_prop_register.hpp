#pragma once
// Boundary adapter for AI clump prop register, 274450
// (native_tu15_ai_clump_prop_register_systems.hpp).
// ABI: EAX = prop_handle (ECX = object_handle, ESI = clump_handle) -> RET 0.
// HALO2_REFERENCE_AI_CLUMP_PROP_REGISTER=1 restores the translated body.
// HALO2_VERIFY_AI_CLUMP_PROP_REGISTER=1 records the native run and replays
// the unmodified translated body against it.
#include "campaign/ai/native_tu15_ai_clump_prop_register_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <cstddef>
#include <cstdint>

namespace halo2::native_ai_clump_prop_register_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_ai_clump_prop_register;
using Access = logic::ai_clump_prop_register::Access;
using Outcome = logic::ai_clump_prop_register::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_AI_CLUMP_PROP_REGISTER"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_AI_CLUMP_PROP_REGISTER"); return v; }
enum Branch : unsigned { registered, branch_count };
static_assert(unsigned(Outcome::registered) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"AI clump prop register"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x274454u, // build_counter_read
    0x274466u, // build_counter_write
    0x27446cu, // build_guard_set_write
    0x27447du, // build_guard_clear_write
};

template<class State, class Route, class AllocInit> struct Adapter : Port<State> {
    Route &route;
    AllocInit &alloc_init;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r, AllocInit &ai)
        : Port<State>(s, c, t, {}), route(r), alloc_init(ai) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }

    void prologue(std::uint32_t local_bytes) {
        this->gp[esp] = this->flags.minus(this->gp[esp], local_bytes, 4);
        this->push(0x274453u, this->gp[ebx]);
    }

    std::uint32_t push_fill_args_and_increment(std::uint32_t counter) {
        this->push(0x27445au, 1u);
        this->gp[eax] = this->gp[esp] + 8u;
        this->push(0x274460u, this->gp[eax]);
        this->push(0x274461u, 0xffffffffu);
        this->push(0x274463u, this->gp[esi]);
        this->gp[ebx] = this->flags.increment(counter, 4, false);
        this->push(0x274465u, this->gp[ecx]);
        return this->gp[ebx];
    }

    void call_descriptor_fill(std::uint32_t target) {
        this->call_routed(route, 0x274473u, 0x274478u, target);
    }

    void prepare_alloc_args() {
        this->push(0x274478u, this->gp[esi]);
        this->gp[ebx] = this->gp[esp] + 8u;
    }

    void call_alloc_and_initialize() {
        this->call(0x274484u, 0x274489u, 0x274490u, alloc_init);
    }

    void finish(std::uint32_t local_bytes) {
        this->gp[ebx] = this->pop(0x274489u);
        this->gp[esp] = this->flags.plus(this->gp[esp], local_bytes, 4);
        this->ret(0x27448du, 0u);
        this->publish(0x27448du);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t value) {
        if (a == Access::build_counter_read) this->gp[ebx] = value;
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::ai_clump_prop_register::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route, class AllocInit>
bool bridge(State &s, Reference reference, Route route, AllocInit alloc_init) {
    return run_owner(s, 0x274450u, 0x27448du, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route, AllocInit>(v, c, t, route, alloc_init); });
}
} // namespace halo2::native_ai_clump_prop_register_detail
