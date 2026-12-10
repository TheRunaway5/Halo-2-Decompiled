#pragma once
// Boundary adapter for auxiliary object state initializer, 10FA30
// (native_tu15_aux_object_state_systems.hpp).
// ABI: void(); dispatches 166A80 (RET 4).
// HALO2_REFERENCE_AUX_OBJECT_STATE=1 restores the translated body.
// HALO2_VERIFY_AUX_OBJECT_STATE=1 records the native run and replays the
// unmodified translated body against it.
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "gameplay/objects/native_tu15_aux_object_state_systems.hpp"

namespace halo2::native_aux_object_state_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_aux_object_state;
using Access = logic::aux_object_state::Access;
using Outcome = logic::aux_object_state::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_AUX_OBJECT_STATE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_AUX_OBJECT_STATE"); return v; }
enum Branch : unsigned { initialized, branch_count };
static_assert(unsigned(Outcome::initialized) == Branch::initialized);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Aux object state"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x10fa31u, 0x10fa36u, 0x10fa46u, 0x10fa59u, 0x10fa67u, 0x10fa6du,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::ready_flag_store) + 1u);

template<class State, class Dispatch> struct Adapter : Port<State> {
    Dispatch &dispatch;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Dispatch &d)
        : Port<State>(s, c, t, {}), dispatch(d) {}

    std::uint32_t instruction(Access a, std::uint32_t) { return sites[unsigned(a)]; }

    void push_ecx() { this->push(0x10fa30u, this->gp[ecx]); }

    std::uint32_t compute_allocation(std::uint32_t offset, std::uint32_t base) {
        auto &gp = this->gp;
        this->push(0x10fa3cu, gp[esi]);
        gp[esi] = offset + base;
        gp[eax] = this->flags.plus(offset, logic::allocation_size, 4);
        this->push(0x10fa45u, gp[edi]);
        return gp[eax];
    }

    void prepare_check_call() {
        auto &gp = this->gp;
        this->push(0x10fa4bu, logic::arena_limit_global);
        gp[edi] = 4u;
        gp[eax] = gp[esp] + 0xcu;
    }

    std::uint32_t size_slot_addr() const { return this->gp[esp] + 0xcu; }

    void call_arena_check() {
        auto child = [&](State &v) { dispatch(v, logic::arena_check_target, 0x10fa61u, false); };
        this->call(0x10fa61u, 0x10fa66u, logic::arena_check_target, child);
        this->gp[edi] = this->pop(0x10fa66u);
    }

    std::uint32_t allocated_ptr() const { return this->gp[esi]; }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::arena_offset_load) this->gp[eax] = v;
        else if (a == Access::arena_base_load) this->gp[ecx] = v;
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        auto &gp = this->gp;
        Memory<Adapter> memory{*this};
        const auto outcome = logic::aux_object_state::initialize(memory, *this);
        this->reached(unsigned(outcome));
        gp[esi] = this->pop(0x10fa74u);
        gp[ecx] = this->pop(0x10fa75u);
        this->ret(0x10fa76u, 0u);
        this->publish(0x10fa76u);
    }
};

template<class State, class Reference, class Dispatch>
bool bridge(State &s, Reference reference, Dispatch dispatch) {
    return run_owner(s, 0x10fa30u, 0x10fa76u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Dispatch>(v, c, t, dispatch); });
}
} // namespace halo2::native_aux_object_state_detail
