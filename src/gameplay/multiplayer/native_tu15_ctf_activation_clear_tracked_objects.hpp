#pragma once
// Boundary adapter for CTF tracked objective objects teardown, 160F10
// (native_tu15_ctf_activation_clear_tracked_objects_systems.hpp).
// ABI: void -> void, dispatches 160B70 and BA570 per tracked object, RET 0.
// HALO2_REFERENCE_CTF_ACTIVATION_CLEAR_TRACKED_OBJECTS=1 restores translated body.
// HALO2_VERIFY_CTF_ACTIVATION_CLEAR_TRACKED_OBJECTS=1 verifies against reference.
#include "gameplay/multiplayer/native_tu15_ctf_activation_clear_tracked_objects_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_ctf_activation_clear_tracked_objects_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_ctf_activation_clear_tracked_objects;
using Access = logic::ctf_activation_clear_tracked_objects::Access;
using Outcome = logic::ctf_activation_clear_tracked_objects::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_CTF_ACTIVATION_CLEAR_TRACKED_OBJECTS"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_CTF_ACTIVATION_CLEAR_TRACKED_OBJECTS"); return v; }
enum Branch : unsigned { empty_tracked, cleared_tracked, branch_count };
static_assert(unsigned(Outcome::cleared_tracked) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"CTF activation clear tracked objects"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x160f10u, 0x160f15u, 0x160f30u, 0x160f32u, 0x160f44u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::snapshot_r) + 1u);

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r)
        : Port<State>(s, c, t, {}), route(r) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp() const { return this->gp[Register::esp]; }
    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::globals_r) this->gp[eax] = v;
        else if (a == Access::count_r) this->gp[ecx] = v;
        else if (a == Access::entry_datum_r) this->gp[edx] = v;
        else if (a == Access::snapshot_r) this->gp[ebx] = v;
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    bool alloc_frame_and_test(std::uint32_t count) {
        this->gp[Register::esp] = this->flags.minus(this->gp[Register::esp], 0x20u, 4);
        this->push(0x160f1eu, this->gp[esi]);
        this->gp[esi] = this->flags.logic(0u, 4);
        this->flags.logic(count & count, 4);
        this->push(0x160f23u, this->gp[edi]);
        return !(this->flags.zf || (this->flags.sf != this->flags.of));
    }
    std::uint32_t add_eax_c1c(std::uint32_t eg) {
        this->gp[eax] = this->flags.plus(eg, 0xc1cu, 4);
        return this->gp[eax];
    }
    std::uint32_t inc_esi(std::uint32_t v) {
        this->gp[esi] = this->flags.increment(v, 4, false);
        return this->gp[esi];
    }
    std::uint32_t add_eax_10(std::uint32_t v) {
        this->gp[eax] = this->flags.plus(v, 0x10u, 4);
        return this->gp[eax];
    }
    std::uint32_t dec_ecx(std::uint32_t v) {
        this->gp[ecx] = this->flags.increment(v, 4, true);
        return this->gp[ecx];
    }
    bool is_zero() const { return this->flags.zf; }
    bool begin_delete_loop(std::uint32_t snap_count) {
        this->gp[edi] = this->flags.logic(0u, 4);
        this->flags.logic(snap_count & snap_count, 4);
        if (this->flags.zf || (this->flags.sf != this->flags.of)) return false;
        this->push(0x160f43u, this->gp[ebx]);
        return true;
    }
    void call_unregister_and_delete(std::uint32_t datum) {
        this->gp[eax] = datum;
        this->call_routed(route, 0x160f4au, 0x160f4fu, logic::kUnregisterTrackedTarget);
        this->push(0x160f4fu, datum);
        this->call_routed(route, 0x160f50u, 0x160f55u, logic::kDeleteObjectTarget);
    }
    std::uint32_t inc_edi(std::uint32_t v) {
        this->gp[edi] = this->flags.increment(v, 4, false);
        return this->gp[edi];
    }
    bool lt_snap(std::uint32_t idx, std::uint32_t snap_count) {
        this->flags.minus(idx, snap_count, 4);
        return this->flags.sf != this->flags.of;
    }
    void finish_no_ebx() {
        this->gp[edi] = this->pop(0x160f5bu);
        this->gp[esi] = this->pop(0x160f5cu);
        this->gp[Register::esp] = this->flags.plus(this->gp[Register::esp], 0x20u, 4);
        this->ret(0x160f60u, 0u);
        this->publish(0x160f60u);
    }
    void finish_pop_ebx() {
        this->gp[ebx] = this->pop(0x160f5au);
        finish_no_ebx();
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::ctf_activation_clear_tracked_objects::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x160f10u, 0x160f60u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_ctf_activation_clear_tracked_objects_detail
