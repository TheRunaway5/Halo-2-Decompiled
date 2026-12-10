#pragma once
// Boundary adapter for render object subsystem state initializer, 2B480
// (native_tu15_render_object_init_state_systems.hpp).
// ABI: void -> void, x87 double load/spill, children 3B890, 3D260, 16780, 166A80, RET 0.
// HALO2_REFERENCE_RENDER_OBJECT_INIT_STATE=1 restores translated body.
// HALO2_VERIFY_RENDER_OBJECT_INIT_STATE=1 verifies against reference.
#include "rendering/renderer/native_tu15_render_object_init_state_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "gameplay/native_tu15_x87_helpers.hpp"
#include <bit>
#include <cstring>

namespace halo2::native_render_object_init_state_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_render_object_init_state;
using Access = logic::render_object_init_state::Access;
using Outcome = logic::render_object_init_state::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_RENDER_OBJECT_INIT_STATE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_RENDER_OBJECT_INIT_STATE"); return v; }
enum Branch : unsigned { initialized, branch_count };
static_assert(unsigned(Outcome::initialized) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Render object init state"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x2b489u, 0x2b494u, 0x2b499u,
    0x2b4a4u, 0x2b4a9u, 0x2b4afu, 0x2b4b4u,
    0x2b4bbu, 0x2b4c0u, 0x2b4c7u, 0x2b4ccu,
    0x2b4e1u, 0x2b4e6u, 0x2b4f2u, 0x2b505u, 0x2b513u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::state_ptr_write) + 1u);

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r)
        : Port<State>(s, c, t, {}), route(r) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp() const { return this->gp[Register::esp]; }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::heap_off_read) this->gp[eax] = v;
        else if (a == Access::heap_base_read) this->gp[edx] = v;
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void prolog_and_load_double() {
        this->push(0x2b480u, this->gp[ecx]);
        const __m128 raw = this->read_half(0x2b481u, logic::kDefaultDoubleConst, _mm_setzero_ps(), 0);
        std::uint64_t bits = 0u;
        std::memcpy(&bits, &raw, 8);
        this->s.fp.push(static_cast<long double>(std::bit_cast<double>(bits)));
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
    }
    void spill_double() {
        const std::uint64_t dbits = native_tu15_x87::double_spill(this->s.fp.st(0), this->s.fp.status);
        __m128 tmp = _mm_setzero_ps();
        std::memcpy(&tmp, &dbits, 8);
        this->store_half(0x2b48eu, 0x4c6860u, tmp, 0);
        this->s.fp.pop();
    }
    void set_neg1_regs() {
        this->gp[eax] = this->flags.logic(this->gp[eax] | 0xffffffffu, 4);
        this->gp[ecx] = this->flags.logic(this->gp[ecx] | 0xffffffffu, 4);
    }
    void save_esi() { this->push(0x2b4bau, this->gp[esi]); }
    void save_edi() { this->push(0x2b4c6u, this->gp[edi]); }
    void call_sub_inits() {
        this->call_routed(route, 0x2b4d2u, 0x2b4d7u, 0x3b890u);
        this->call_routed(route, 0x2b4d7u, 0x2b4dcu, 0x3d260u);
        this->call_routed(route, 0x2b4dcu, 0x2b4e1u, 0x16780u);
    }
    std::uint32_t bump_heap(std::uint32_t off, std::uint32_t base, std::uint32_t sz) {
        this->gp[esi] = off + base;
        this->gp[eax] = this->flags.plus(off, sz, 4);
        return this->gp[esi];
    }
    void prepare_register_alloc() {
        this->push(0x2b4f7u, logic::kHeapTagGlobal);
        this->gp[edi] = 4u;
        this->gp[eax] = this->gp[Register::esp] + 0xcu;
    }
    void call_register_alloc() {
        this->call_routed(route, 0x2b50du, 0x2b512u, 0x166a80u);
        this->gp[edi] = this->pop(0x2b512u);
    }
    void epilog() {
        this->gp[esi] = this->pop(0x2b519u);
        this->gp[ecx] = this->pop(0x2b51au);
        this->ret(0x2b51bu, 0u);
        this->publish(0x2b51bu);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::render_object_init_state::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x2b480u, 0x2b51bu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, Route>(v, c, t, route);
        });
}
} // namespace halo2::native_render_object_init_state_detail
