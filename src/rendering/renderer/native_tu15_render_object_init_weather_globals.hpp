#pragma once
// Boundary adapter for render weather globals allocator, 228260
// (native_tu15_render_object_init_weather_globals_systems.hpp).
// ABI: void -> void, child 166A80, RET 0.
// HALO2_REFERENCE_RENDER_OBJECT_INIT_WEATHER_GLOBALS=1 restores translated body.
// HALO2_VERIFY_RENDER_OBJECT_INIT_WEATHER_GLOBALS=1 verifies against reference.
#include "rendering/renderer/native_tu15_render_object_init_weather_globals_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_render_object_init_weather_globals_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_render_object_init_weather_globals;
using Access = logic::render_object_init_weather_globals::Access;
using Outcome = logic::render_object_init_weather_globals::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_RENDER_OBJECT_INIT_WEATHER_GLOBALS"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_RENDER_OBJECT_INIT_WEATHER_GLOBALS"); return v; }
enum Branch : unsigned { initialized, branch_count };
static_assert(unsigned(Outcome::initialized) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Render object init weather globals"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x228261u, 0x228266u, 0x228276u, 0x228289u, 0x22829fu, 0x2282a2u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::ptr_w) + 1u);

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r)
        : Port<State>(s, c, t, {}), route(r) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp() const { return this->gp[Register::esp]; }
    bool df_set() const { return (this->s.other_flags & 0x400u) != 0u; }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::heap_off_r) this->gp[eax] = v;
        else if (a == Access::heap_base_r) this->gp[ecx] = v;
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void prolog() { this->push(0x228260u, this->gp[ecx]); }
    std::uint32_t bump_heap(std::uint32_t off, std::uint32_t base) {
        this->push(0x22826cu, this->gp[esi]);
        this->gp[esi] = off + base;
        this->gp[eax] = this->flags.plus(off, 0x360u, 4);
        this->push(0x228275u, this->gp[edi]);
        return this->gp[esi];
    }
    void prepare_register() {
        this->push(0x22827bu, logic::kHeapTagGlobal);
        this->gp[edi] = 4u;
        this->gp[eax] = this->gp[Register::esp] + 0xcu;
    }
    std::uint32_t call_register_and_begin_zero(std::uint32_t ptr) {
        this->call_routed(route, 0x228291u, 0x228296u, 0x166a80u);
        this->gp[edi] = ptr;
        this->gp[ecx] = 0xd8u;
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
        return this->gp[edi];
    }
    void step_stosd(std::uint32_t &dst, std::uint32_t step4) {
        this->gp[edi] = dst + step4;
        --this->gp[ecx];
        dst = this->gp[edi];
    }
    void restore_edi() { this->gp[edi] = this->pop(0x2282a1u); }
    void epilog() {
        this->gp[esi] = this->pop(0x2282a8u);
        this->gp[ecx] = this->pop(0x2282a9u);
        this->ret(0x2282aau, 0u);
        this->publish(0x2282aau);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::render_object_init_weather_globals::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x228260u, 0x2282aau, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, Route>(v, c, t, route);
        });
}
} // namespace halo2::native_render_object_init_weather_globals_detail
