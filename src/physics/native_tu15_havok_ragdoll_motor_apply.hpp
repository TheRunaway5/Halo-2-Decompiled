#pragma once
// Boundary adapter for Havok ragdoll/constraint motor applicator, 2FC570
// (native_tu15_havok_ragdoll_motor_apply_systems.hpp).
// ABI: stdcall(4 args, RET 16).
// HALO2_REFERENCE_HAVOK_RAGDOLL_MOTOR_APPLY=1 restores the translated body.
// HALO2_VERIFY_HAVOK_RAGDOLL_MOTOR_APPLY=1 records the native run and replays
// the unmodified translated body against it.
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "physics/native_tu15_havok_ragdoll_motor_apply_systems.hpp"

namespace halo2::native_havok_ragdoll_motor_apply_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_havok_ragdoll_motor_apply;
using Access = logic::havok_ragdoll_motor_apply::Access;
using Outcome = logic::havok_ragdoll_motor_apply::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_HAVOK_RAGDOLL_MOTOR_APPLY"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_HAVOK_RAGDOLL_MOTOR_APPLY"); return v; }
enum Branch : unsigned { applied, branch_count };
static_assert(unsigned(Outcome::applied) == Branch::applied);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Havok ragdoll motor apply"}; return v; }

template<class State, class Route> struct Adapter : Port<State> {
    Route route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route r)
        : Port<State>(s, c, t, {}), route(r) {}

    std::uint32_t esp_off(std::uint32_t off) const { return this->gp[esp] + off; }
    std::uint32_t fs_base() const { return this->s.fs_base; }

    std::uint32_t instruction(Access a, std::uint32_t) const {
        switch (a) {
        case Access::fs_prev_read: return 0x2fc577u;
        case Access::fs_install_write: return 0x2fc57eu;
        case Access::arg4_read: return 0x2fc588u;
        case Access::local_active_write: return 0x2fc58eu;
        case Access::local_vtable_write: return 0x2fc592u;
        case Access::local_payload_write: return 0x2fc599u;
        case Access::arg1_read: return 0x2fc59du;
        case Access::arg2_read: return 0x2fc5a5u;
        case Access::seh_state_write: return 0x2fc5a9u;
        case Access::arg3_read: return 0x2fc5adu;
        case Access::saved_seh_read: return 0x2fc5b9u;
        case Access::fs_restore_write: return 0x2fc5bdu;
        }
        return 0x2fc570u;
    }

    void push_seh_prologue(std::uint32_t handler) {
        this->push(0x2fc570u, 0xffffffffu);
        this->push(0x2fc572u, handler);
    }

    std::uint32_t push_prev_seh(std::uint32_t prev) {
        this->push(0x2fc57du, prev);
        return this->gp[esp];
    }

    void alloc_local(std::uint32_t bytes) {
        this->gp[esp] = this->flags.minus(this->gp[esp], bytes, 4);
    }

    std::uint32_t zero_eax() {
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
        return this->gp[eax];
    }

    void push_local_ptr() {
        this->gp[edx] = this->gp[esp];
        this->push(0x2fc5a4u, this->gp[edx]);
    }

    void push_args_and_call(std::uint32_t a3, std::uint32_t a1, std::uint32_t a2, std::uint32_t target) {
        this->push(0x2fc5b1u, a3);
        this->push(0x2fc5b2u, a1);
        this->push(0x2fc5b3u, a2);
        this->call_routed(route, 0x2fc5b4u, 0x2fc5b9u, target);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t value) {
        switch (a) {
        case Access::fs_prev_read: this->gp[eax] = value; break;
        case Access::arg4_read: this->gp[ecx] = value; break;
        case Access::arg1_read: this->gp[ecx] = value; break;
        case Access::arg2_read: this->gp[edx] = value; break;
        case Access::arg3_read: this->gp[eax] = value; break;
        case Access::saved_seh_read: this->gp[ecx] = value; break;
        default: break;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void finish(std::uint32_t epilogue_bytes, std::uint32_t cleanup_bytes) {
        this->gp[esp] = this->flags.plus(this->gp[esp], epilogue_bytes, 4);
        this->ret(0x2fc5c7u, cleanup_bytes);
        this->publish(0x2fc5c7u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::havok_ragdoll_motor_apply::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x2fc570u, 0x2fc5c7u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, Route>(v, c, t, route);
        });
}
} // namespace halo2::native_havok_ragdoll_motor_apply_detail
