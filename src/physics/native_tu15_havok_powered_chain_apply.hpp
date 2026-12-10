#pragma once
// Boundary adapter for Havok powered chain applicator, 2FC630
// (native_tu15_havok_powered_chain_apply_systems.hpp).
// ABI: stdcall(4 args, RET 16).
// HALO2_REFERENCE_HAVOK_POWERED_CHAIN_APPLY=1 restores the translated body.
// HALO2_VERIFY_HAVOK_POWERED_CHAIN_APPLY=1 records the native run and replays
// the unmodified translated body against it.
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "physics/native_tu15_havok_powered_chain_apply_systems.hpp"

namespace halo2::native_havok_powered_chain_apply_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_havok_powered_chain_apply;
using Access = logic::havok_powered_chain_apply::Access;
using Outcome = logic::havok_powered_chain_apply::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_HAVOK_POWERED_CHAIN_APPLY"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_HAVOK_POWERED_CHAIN_APPLY"); return v; }
enum Branch : unsigned { applied, branch_count };
static_assert(unsigned(Outcome::applied) == Branch::applied);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Havok powered chain apply"}; return v; }

template<class State, class ChainDispatch> struct Adapter : Port<State> {
    ChainDispatch chain_dispatch;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, ChainDispatch d)
        : Port<State>(s, c, t, {}), chain_dispatch(d) {}

    std::uint32_t esp_off(std::uint32_t off) const { return this->gp[esp] + off; }
    std::uint32_t fs_base() const { return this->s.fs_base; }

    std::uint32_t instruction(Access a, std::uint32_t) const {
        switch (a) {
        case Access::fs_prev_read: return 0x2fc637u;
        case Access::fs_install_write: return 0x2fc63eu;
        case Access::arg4_read: return 0x2fc648u;
        case Access::local_limit_write: return 0x2fc64cu;
        case Access::local_vtable_write: return 0x2fc654u;
        case Access::local_payload_write: return 0x2fc65bu;
        case Access::arg3_read: return 0x2fc65fu;
        case Access::arg1_read: return 0x2fc667u;
        case Access::arg2_read: return 0x2fc66cu;
        case Access::seh_state_write: return 0x2fc672u;
        case Access::saved_seh_read: return 0x2fc67fu;
        case Access::fs_restore_write: return 0x2fc683u;
        }
        return 0x2fc630u;
    }

    void push_seh_prologue(std::uint32_t handler) {
        this->push(0x2fc630u, 0xffffffffu);
        this->push(0x2fc632u, handler);
    }

    std::uint32_t push_prev_seh(std::uint32_t prev) {
        this->push(0x2fc63du, prev);
        return this->gp[esp];
    }

    void alloc_local(std::uint32_t bytes) {
        this->gp[esp] = this->flags.minus(this->gp[esp], bytes, 4);
    }

    void push_local_ptr() {
        this->gp[edx] = this->gp[esp];
        this->push(0x2fc666u, this->gp[edx]);
    }

    void push_arg3(std::uint32_t a3) { this->push(0x2fc66bu, a3); }

    void push_arg1_arg2(std::uint32_t a1, std::uint32_t a2) {
        this->push(0x2fc670u, a1);
        this->push(0x2fc671u, a2);
    }

    void call_chain_dispatch() {
        this->call(0x2fc67au, 0x2fc67fu, logic::chain_dispatch_target, chain_dispatch);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t value) {
        switch (a) {
        case Access::fs_prev_read: this->gp[eax] = value; break;
        case Access::arg4_read: this->gp[eax] = value; break;
        case Access::arg3_read: this->gp[eax] = value; break;
        case Access::arg1_read: this->gp[edx] = value; break;
        case Access::arg2_read: this->gp[eax] = value; break;
        case Access::saved_seh_read: this->gp[ecx] = value; break;
        default: break;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void finish(std::uint32_t epilogue_bytes, std::uint32_t cleanup_bytes) {
        this->gp[esp] = this->flags.plus(this->gp[esp], epilogue_bytes, 4);
        this->ret(0x2fc68du, cleanup_bytes);
        this->publish(0x2fc68du);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::havok_powered_chain_apply::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class ChainDispatch>
bool bridge(State &s, Reference reference, ChainDispatch chain_dispatch) {
    return run_owner(s, 0x2fc630u, 0x2fc68du, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, ChainDispatch>(v, c, t, chain_dispatch);
        });
}
} // namespace halo2::native_havok_powered_chain_apply_detail
