#pragma once
// Boundary adapter for CTF objective object placement reset, 160DA0
// (native_tu15_ctf_activation_reset_objective_object_systems.hpp).
// ABI: esi=object_datum, stdcall(pos_ptr) -> void, dispatches D0A00/B95D0/B93E0/3DDC0, RET 4.
// HALO2_REFERENCE_CTF_ACTIVATION_RESET_OBJECTIVE_OBJECT=1 restores translated body.
// HALO2_VERIFY_CTF_ACTIVATION_RESET_OBJECTIVE_OBJECT=1 verifies against reference.
#include "gameplay/multiplayer/native_tu15_ctf_activation_reset_objective_object_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_ctf_activation_reset_objective_object_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_ctf_activation_reset_objective_object;
using Access = logic::ctf_activation_reset_objective_object::Access;
using Outcome = logic::ctf_activation_reset_objective_object::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_CTF_ACTIVATION_RESET_OBJECTIVE_OBJECT"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_CTF_ACTIVATION_RESET_OBJECTIVE_OBJECT"); return v; }
enum Branch : unsigned { no_active_engine, reset_complete, branch_count };
static_assert(unsigned(Outcome::reset_complete) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"CTF activation reset objective object"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x160da0u, 0x160da5u, 0x160dabu, 0x160dc4u, 0x160dc9u, 0x160dcdu,
    0x160dd1u, 0x160ddfu, 0x160deeu, 0x160df4u, 0x160dfau, 0x160e1cu,
    0x160e22u, 0x160e2du, 0x160e32u, 0x160e38u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::obj_holder_w) + 1u);

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r)
        : Port<State>(s, c, t, {}), route(r) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp() const { return this->gp[Register::esp]; }
    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::globals_r || a == Access::engine_r || a == Access::objects_array_r ||
            a == Access::holder_datum_r || a == Access::pos_arg_r) {
            this->gp[eax] = v;
        } else if (a == Access::etype_r || a == Access::objects_base_r || a == Access::fwd_vec_r) {
            this->gp[ecx] = v;
        } else if (a == Access::up_vec_r || a == Access::aux_array_r || a == Access::aux_base_r) {
            this->gp[edx] = v;
        } else if (a == Access::obj_flags_r) {
            this->gp[edx] = (this->gp[edx] & 0xffffff00u) | (v & 0xffu);
        } else if (a == Access::object_ptr_r) {
            this->gp[edi] = v;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    bool test_nonnull(std::uint32_t v) {
        this->flags.logic(v & v, 4);
        return !this->flags.zf;
    }
    std::uint32_t scale_object_slot(std::uint32_t datum) {
        const std::uint32_t idx = this->flags.logic(datum & 0xffffu, 4);
        this->gp[eax] = idx;
        this->gp[edx] = idx + idx * 2u;
        return this->gp[edx];
    }
    void push_edi() { this->push(0x160dccu, this->gp[edi]); }
    bool test_held_bit(std::uint8_t oflags) {
        const std::uint8_t s = std::uint8_t(this->flags.right(oflags, 7u, 1, false));
        this->gp[edx] = (this->gp[edx] & 0xffffff00u) | s;
        this->flags.logic(s & 1u, 1);
        return !this->flags.zf;
    }
    void call_drop_from_unit(std::uint32_t holder, std::uint32_t obj_datum) {
        this->gp[eax] = holder;
        this->push(0x160de5u, 1u);
        this->gp[edx] = obj_datum;
        this->call_routed(route, 0x160de9u, 0x160deeu, logic::kDropFromUnitTarget);
    }
    void call_set_transform(std::uint32_t obj_datum) {
        this->push(0x160dfeu, 0u);
        this->push(0x160e00u, 0u);
        this->push(0x160e02u, obj_datum);
        this->call_routed(route, 0x160e03u, 0x160e08u, logic::kSetObjectTransformTarget);
    }
    void call_wake_physics(std::uint32_t obj_datum) {
        this->gp[eax] = obj_datum;
        this->call_routed(route, 0x160e0au, 0x160e0fu, logic::kWakeObjectPhysicsTarget);
    }
    std::uint32_t call_find_aux(std::uint32_t obj_datum) {
        this->push(0x160e0fu, obj_datum);
        this->call_routed(route, 0x160e10u, 0x160e15u, logic::kFindWeaponAuxTarget);
        return this->gp[eax];
    }
    bool is_invalid_aux(std::uint32_t aux_datum) {
        this->gp[ecx] = this->flags.logic(this->gp[ecx] | 0xffffffffu, 4);
        this->flags.minus(aux_datum, this->gp[ecx], 4);
        return this->flags.zf;
    }
    std::uint32_t scale_aux_slot(std::uint32_t aux_datum) {
        std::uint32_t idx = this->flags.logic(aux_datum & 0xffffu, 4);
        idx = this->flags.shift(idx, 8u, 4);
        this->gp[eax] = idx;
        return idx;
    }
    void finish_early() {
        this->ret(0x160e3fu, 4u);
        this->publish(0x160e3fu);
    }
    void finish_pop_edi() {
        this->gp[edi] = this->pop(0x160e3eu);
        finish_early();
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::ctf_activation_reset_objective_object::run(memory, *this, this->gp[esi]);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x160da0u, 0x160e3fu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_ctf_activation_reset_objective_object_detail
