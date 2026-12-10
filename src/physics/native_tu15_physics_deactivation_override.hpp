#pragma once
// Boundary adapter for gameplay rigid-body deactivation override check, 1D9BC0
// (native_tu15_physics_deactivation_override_systems.hpp).
// ABI: EAX = body -> AL = prevent_deactivation (RET 0); calls 0xF20C0 and 0xE7790.
// HALO2_REFERENCE_PHYSICS_DEACTIVATION_OVERRIDE=1 restores the translated body.
// HALO2_VERIFY_PHYSICS_DEACTIVATION_OVERRIDE=1 records the native run and replays
// the unmodified translated body against it.
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "physics/native_tu15_physics_deactivation_override_systems.hpp"

namespace halo2::native_physics_deactivation_override_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_physics_deactivation_override;
using Access = logic::physics_deactivation_override::Access;
using Outcome = logic::physics_deactivation_override::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_PHYSICS_DEACTIVATION_OVERRIDE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_PHYSICS_DEACTIVATION_OVERRIDE"); return v; }
enum Branch : unsigned {
    other_object_type,
    vehicle_body_locked,
    vehicle_controls_active,
    vehicle_can_deactivate,
    biped_exempt_zero,
    biped_body_locked,
    biped_guard_active,
    biped_can_deactivate,
    branch_count,
};
static_assert(unsigned(Outcome::biped_can_deactivate) == Branch::biped_can_deactivate);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Physics deactivation override"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x1d9bc1u, 0x1d9bc7u, 0x1d9bd0u, 0x1d9bdeu, 0x1d9be5u, 0x1d9bf4u, 0x1d9bfau,
    0x1d9bfdu, 0x1d9c03u, 0x1d9c0du, 0x1d9c11u, 0x1d9c1eu, 0x1d9c43u, 0x1d9c67u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::local_zero_read) + 1u);

template<class State, class VehicleChild, class BipedChild> struct Adapter : Port<State> {
    VehicleChild &vehicle_child;
    BipedChild &biped_child;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, VehicleChild &vc, BipedChild &bc)
        : Port<State>(s, c, t, {}), vehicle_child(vc), biped_child(bc) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }

    void push_ecx() { this->push(0x1d9bc0u, this->gp[ecx]); }

    void push_saved_regs(std::uint32_t body) {
        this->push(0x1d9bcau, this->gp[ebx]);
        this->push(0x1d9bcbu, this->gp[ebp]);
        this->push(0x1d9bccu, this->gp[esi]);
        this->push(0x1d9bcdu, this->gp[edi]);
        this->gp[edi] = body;
    }

    std::uint32_t compute_obj_triple(std::uint32_t obj_datum) {
        auto &gp = this->gp;
        gp[ecx] = obj_datum;
        gp[ecx] = this->flags.logic(gp[ecx] & 0xffffu, 4);
        gp[ecx] = gp[ecx] + gp[ecx] * 2u;
        return gp[ecx];
    }

    void set_edx_header(std::uint32_t header) { this->gp[edx] = header; }

    std::uint32_t compute_phys_x5(std::uint32_t phys_datum) {
        auto &gp = this->gp;
        gp[ecx] = this->flags.logic(phys_datum & 0xffffu, 4);
        gp[ebx] = gp[ecx] + gp[ecx] * 4u;
        return gp[ebx];
    }

    std::uint32_t shl5_ebx(std::uint32_t v) {
        this->gp[ebx] = this->flags.shift(v, 5u, 4);
        return this->gp[ebx];
    }

    std::uint32_t compute_body_off(std::uint32_t body_idx) {
        auto &gp = this->gp;
        gp[ecx] = body_idx + body_idx * 2u;
        gp[ecx] = this->flags.shift(gp[ecx], 5u, 4);
        return gp[ecx];
    }

    bool eval_lock_and_sub_type(std::uint32_t lock_byte, std::uint32_t obj_type) {
        auto &gp = this->gp;
        this->flags.minus(lock_byte & 0xffu, logic::body_locked_flag, 1);
        const bool locked = this->flags.zf;
        set_low_byte(gp[ebx], locked ? 1u : 0u);
        gp[ecx] = this->flags.minus(obj_type & 0xffu, 0u, 4);
        return locked;
    }

    std::uint32_t local_zero_addr() const { return this->gp[esp] + 0x13u; }
    bool type_is_biped() const { return this->flags.zf; }

    bool dec_type_is_vehicle() {
        this->gp[ecx] = this->flags.increment(this->gp[ecx], 4, true);
        return this->flags.zf;
    }

    bool is_biped_exempt(std::uint32_t exempt) {
        this->flags.minus(exempt & 0xffu, logic::biped_exempt_state, 1);
        return this->flags.zf;
    }

    bool test_bl_nonzero(bool) {
        const std::uint32_t bl = this->gp[ebx] & 0xffu;
        this->flags.logic(bl & bl, 1);
        return !this->flags.zf;
    }

    std::uint32_t call_biped_guard() {
        this->call(0x1d9c50u, 0x1d9c55u, logic::biped_guard_target, biped_child);
        return this->gp[eax];
    }

    std::uint32_t call_vehicle_controls() {
        this->call(0x1d9c34u, 0x1d9c39u, logic::vehicle_controls_target, vehicle_child);
        return this->gp[eax];
    }

    bool test_al_nonzero(std::uint32_t v) {
        const std::uint32_t lo = v & 0xffu;
        this->flags.logic(lo & lo, 1);
        return !this->flags.zf;
    }

    void finish_other_type() {
        auto &gp = this->gp;
        gp[edi] = this->pop(0x1d9c28u);
        gp[esi] = this->pop(0x1d9c29u);
        gp[ebp] = this->pop(0x1d9c2au);
        set_low_byte(gp[eax], gp[ebx] & 0xffu);
        gp[ebx] = this->pop(0x1d9c2du);
        gp[ecx] = this->pop(0x1d9c2eu);
        this->ret(0x1d9c2fu, 0u);
        this->publish(0x1d9c2fu);
    }

    void finish_vehicle_false() {
        auto &gp = this->gp;
        gp[edi] = this->pop(0x1d9c3du);
        gp[esi] = this->pop(0x1d9c3eu);
        gp[ebp] = this->pop(0x1d9c3fu);
        gp[ebx] = this->pop(0x1d9c40u);
        gp[ecx] = this->pop(0x1d9c41u);
        this->ret(0x1d9c42u, 0u);
        this->publish(0x1d9c42u);
    }

    void finish_biped_false() {
        auto &gp = this->gp;
        gp[edi] = this->pop(0x1d9c59u);
        gp[esi] = this->pop(0x1d9c5au);
        gp[ebp] = this->pop(0x1d9c5bu);
        gp[ebx] = this->pop(0x1d9c5cu);
        gp[ecx] = this->pop(0x1d9c5du);
        this->ret(0x1d9c5eu, 0u);
        this->publish(0x1d9c5eu);
    }

    void finish_true() {
        auto &gp = this->gp;
        gp[edi] = this->pop(0x1d9c5fu);
        gp[esi] = this->pop(0x1d9c60u);
        gp[ebp] = this->pop(0x1d9c61u);
        set_low_byte(gp[eax], 1u);
        gp[ebx] = this->pop(0x1d9c64u);
        gp[ecx] = this->pop(0x1d9c65u);
        this->ret(0x1d9c66u, 0u);
        this->publish(0x1d9c66u);
    }

    void finish_biped_exempt() {
        auto &gp = this->gp;
        gp[edi] = this->pop(0x1d9c6bu);
        gp[esi] = this->pop(0x1d9c6cu);
        gp[ebp] = this->pop(0x1d9c6du);
        gp[ebx] = this->pop(0x1d9c6eu);
        gp[ecx] = this->pop(0x1d9c6fu);
        this->ret(0x1d9c70u, 0u);
        this->publish(0x1d9c70u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        auto &gp = this->gp;
        using enum Access;
        switch (a) {
        case objects_array_ptr:
        case objects_data_ptr:
            gp[edx] = v;
            break;
        case body_object_datum_read:
            gp[eax] = v;
            break;
        case object_ptr_read:
            gp[esi] = v;
            break;
        case obj_physics_datum_read:
        case phys_array_ptr:
        case body_index_read:
            gp[ecx] = v;
            break;
        case phys_data_ptr:
            gp[ebp] = v;
            break;
        case rigid_bodies_ptr_read:
            gp[edi] = v;
            break;
        case body_lock_state_read:
            set_low_byte(gp[ebx], v);
            break;
        case object_type_read:
            gp[ecx] = v & 0xffu;
            break;
        case local_zero_read:
            set_low_byte(gp[eax], v);
            break;
        default:
            break;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::physics_deactivation_override::run(memory, *this, this->gp[eax]);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class VehicleChild, class BipedChild>
bool bridge(State &s, Reference reference, VehicleChild vehicle_child, BipedChild biped_child) {
    return run_owner(s, 0x1d9bc0u, 0x1d9c70u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, VehicleChild, BipedChild>(v, c, t, vehicle_child, biped_child);
        });
}
} // namespace halo2::native_physics_deactivation_override_detail
