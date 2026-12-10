#pragma once
// Boundary adapter for Havok constraint instance destroyer, 2FBB10
// (native_tu15_havok_constraint_instance_destroy_systems.hpp).
// ABI: ECX = ConstraintInstance* -> void (RET 0).
// HALO2_REFERENCE_HAVOK_CONSTRAINT_INSTANCE_DESTROY=1 restores the translated body.
// HALO2_VERIFY_HAVOK_CONSTRAINT_INSTANCE_DESTROY=1 records the native run and replays
// the unmodified translated body against it.
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "physics/native_tu15_havok_constraint_instance_destroy_systems.hpp"

namespace halo2::native_havok_constraint_instance_destroy_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_havok_constraint_instance_destroy;
using Access = logic::havok_constraint_instance_destroy::Access;
using Outcome = logic::havok_constraint_instance_destroy::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_HAVOK_CONSTRAINT_INSTANCE_DESTROY"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_HAVOK_CONSTRAINT_INSTANCE_DESTROY"); return v; }
enum Branch : unsigned { destroyed_without_release, released_and_destroyed, branch_count };
static_assert(unsigned(Outcome::released_and_destroyed) == Branch::released_and_destroyed);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Havok constraint instance destroy"}; return v; }

template<class State, class Route> struct Adapter : Port<State> {
    Route route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route r)
        : Port<State>(s, c, t, {}), route(r) {}

    std::uint32_t instruction(Access a, std::uint32_t) const {
        switch (a) {
        case Access::handle_read: return 0x2fbb15u;
        case Access::owner_ptr_read: return 0x2fbb1fu;
        case Access::owner_vtable_read: return 0x2fbb22u;
        case Access::owner_release_fn_read: return 0x2fbb25u;
        case Access::self_vtable_read: return 0x2fbb28u;
        case Access::self_dtor_fn_read: return 0x2fbb2eu;
        }
        return 0x2fbb10u;
    }

    void prologue_save_self(std::uint32_t self) {
        this->push(0x2fbb10u, this->gp[esi]);
        this->gp[esi] = self;
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
    }

    bool handle_is_valid(std::uint32_t handle, std::uint32_t invalid_val) {
        this->flags.minus(handle & 0xffffu, invalid_val & 0xffffu, 2);
        return !this->flags.zf;
    }

    void push_handle_arg(std::uint32_t handle) {
        this->push(0x2fbb24u, handle & 0xffffu);
    }

    void call_owner_release(std::uint32_t fn) {
        this->call_routed(route, 0x2fbb25u, 0x2fbb28u, fn);
    }

    void prepare_dtor_call(std::uint32_t self, std::uint32_t delete_flag) {
        this->push(0x2fbb2au, delete_flag);
        this->gp[ecx] = self;
    }

    void call_self_dtor(std::uint32_t fn) {
        this->call_routed(route, 0x2fbb2eu, 0x2fbb30u, fn);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t value) {
        switch (a) {
        case Access::handle_read:
            this->gp[eax] = (this->gp[eax] & 0xffff0000u) | (value & 0xffffu);
            break;
        case Access::owner_ptr_read: this->gp[ecx] = value; break;
        case Access::owner_vtable_read: this->gp[edx] = value; break;
        case Access::self_vtable_read: this->gp[eax] = value; break;
        default: break;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void finish() {
        this->gp[esi] = this->pop(0x2fbb30u);
        this->ret(0x2fbb31u, 0u);
        this->publish(0x2fbb31u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::havok_constraint_instance_destroy::run(memory, *this, this->gp[ecx]);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x2fbb10u, 0x2fbb31u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, Route>(v, c, t, route);
        });
}
} // namespace halo2::native_havok_constraint_instance_destroy_detail
