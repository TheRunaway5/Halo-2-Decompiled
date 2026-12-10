#pragma once
// Boundary adapter for render object visibility state initializer, 157E10
// (native_tu15_render_object_init_visibility_state_systems.hpp).
// ABI: void -> void, child 166A80, RET 0.
// HALO2_REFERENCE_RENDER_OBJECT_INIT_VISIBILITY_STATE=1 restores translated body.
// HALO2_VERIFY_RENDER_OBJECT_INIT_VISIBILITY_STATE=1 verifies against reference.
#include "rendering/renderer/native_tu15_render_object_init_visibility_state_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_render_object_init_visibility_state_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_render_object_init_visibility_state;
using Access = logic::render_object_init_visibility_state::Access;
using Outcome = logic::render_object_init_visibility_state::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_RENDER_OBJECT_INIT_VISIBILITY_STATE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_RENDER_OBJECT_INIT_VISIBILITY_STATE"); return v; }
enum Branch : unsigned { initialized, branch_count };
static_assert(unsigned(Outcome::initialized) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Render object init visibility state"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x157e1fu,
    0x157e21u, 0x157e26u, 0x157e36u, 0x157e44u,
    0x157e4du,
    0x157e50u, 0x157e55u, 0x157e5bu, 0x157e67u, 0x157e75u,
    0x157e83u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::state_ptr_write) + 1u);

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r)
        : Port<State>(s, c, t, {}), route(r) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp() const { return this->gp[Register::esp]; }
    bool df_set() const { return (this->s.other_flags & 0x400u) != 0u; }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::heap_off1_read || a == Access::heap_off2_read) this->gp[eax] = v;
        else if (a == Access::heap_base1_read) this->gp[ecx] = v;
        else if (a == Access::heap_base2_read) this->gp[edx] = v;
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    std::uint32_t prolog_and_begin_zero() {
        this->push(0x157e10u, this->gp[ecx]);
        this->push(0x157e11u, this->gp[esi]);
        this->push(0x157e12u, this->gp[edi]);
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
        this->gp[ecx] = 0x143u;
        this->gp[edi] = logic::kZeroTableDest;
        return this->gp[edi];
    }
    void step_stosd(std::uint32_t &dst, std::uint32_t step4) {
        this->gp[edi] = dst + step4;
        --this->gp[ecx];
        dst = this->gp[edi];
    }
    std::uint32_t bump_heap1(std::uint32_t off, std::uint32_t base) {
        this->gp[edi] = 4u;
        this->gp[esi] = off + base;
        this->gp[eax] = this->flags.plus(off, 4u, 4);
        return this->gp[esi];
    }
    void prepare_reg1() {
        this->push(0x157e3bu, logic::kHeapTagGlobal);
        this->gp[eax] = this->gp[Register::esp] + 0xcu;
    }
    std::uint32_t bump_heap2(std::uint32_t off, std::uint32_t base) {
        this->gp[esi] = off + base;
        this->gp[eax] = this->flags.plus(off, 0x78u, 4);
        return this->gp[esi];
    }
    void prepare_reg2() {
        this->push(0x157e6cu, logic::kHeapTagGlobal);
        this->gp[eax] = this->gp[Register::esp] + 0xcu;
    }
    void call_register(std::uint32_t site, std::uint32_t next) {
        this->call_routed(route, site, next, 0x166a80u);
    }
    void restore_edi() { this->gp[edi] = this->pop(0x157e82u); }
    void epilog() {
        this->gp[esi] = this->pop(0x157e89u);
        this->gp[ecx] = this->pop(0x157e8au);
        this->ret(0x157e8bu, 0u);
        this->publish(0x157e8bu);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::render_object_init_visibility_state::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x157e10u, 0x157e8bu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, Route>(v, c, t, route);
        });
}
} // namespace halo2::native_render_object_init_visibility_state_detail
