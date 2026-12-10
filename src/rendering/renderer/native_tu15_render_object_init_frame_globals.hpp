#pragma once
// Boundary adapter for render object frame globals initializer, 186CB0
// (native_tu15_render_object_init_frame_globals_systems.hpp).
// ABI: void -> void, child 166A80, RET 0.
// HALO2_REFERENCE_RENDER_OBJECT_INIT_FRAME_GLOBALS=1 restores translated body.
// HALO2_VERIFY_RENDER_OBJECT_INIT_FRAME_GLOBALS=1 verifies against reference.
#include "rendering/renderer/native_tu15_render_object_init_frame_globals_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_render_object_init_frame_globals_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_render_object_init_frame_globals;
using Access = logic::render_object_init_frame_globals::Access;
using Outcome = logic::render_object_init_frame_globals::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_RENDER_OBJECT_INIT_FRAME_GLOBALS"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_RENDER_OBJECT_INIT_FRAME_GLOBALS"); return v; }
enum Branch : unsigned { initialized, branch_count };
static_assert(unsigned(Outcome::initialized) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Render object init frame globals"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x186cb1u, 0x186cb6u, 0x186cc6u, 0x186cd9u,
    0x186ceau, 0x186cf0u,
    0x186cfau, 0x186cffu, 0x186d04u, 0x186d09u, 0x186d0eu, 0x186d13u, 0x186d18u, 0x186d1du,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::s7_w) + 1u);

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r)
        : Port<State>(s, c, t, {}), route(r) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp() const { return this->gp[Register::esp]; }
    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::heap_off_r) this->gp[eax] = v;
        else if (a == Access::heap_base_r) this->gp[ecx] = v;
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void prolog() { this->push(0x186cb0u, this->gp[ecx]); }
    std::uint32_t bump_heap(std::uint32_t off, std::uint32_t base) {
        this->push(0x186cbcu, this->gp[esi]);
        this->gp[esi] = off + base;
        this->gp[eax] = this->flags.plus(off, 0x4204u, 4);
        this->push(0x186cc5u, this->gp[edi]);
        return this->gp[esi];
    }
    void prepare_register() {
        this->push(0x186ccbu, logic::kHeapTagGlobal);
        this->gp[edi] = 4u;
        this->gp[eax] = this->gp[Register::esp] + 0xcu;
    }
    void call_register_and_set_neg1() {
        this->call_routed(route, 0x186ce1u, 0x186ce6u, 0x166a80u);
        this->gp[eax] = this->flags.logic(this->gp[eax] | 0xffffffffu, 4);
        this->gp[edi] = this->pop(0x186ce9u);
    }
    void epilog() {
        this->gp[esi] = this->pop(0x186d22u);
        this->gp[ecx] = this->pop(0x186d23u);
        this->ret(0x186d24u, 0u);
        this->publish(0x186d24u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::render_object_init_frame_globals::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x186cb0u, 0x186d24u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, Route>(v, c, t, route);
        });
}
} // namespace halo2::native_render_object_init_frame_globals_detail
