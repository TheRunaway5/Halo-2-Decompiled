#pragma once
// Boundary adapter for Havok binary-action base destructor, 325AF0
// (native_tu15_havok_binary_action_destroy_systems.hpp).
// ABI: ECX = this -> void (RET 0).
// HALO2_REFERENCE_HAVOK_BINARY_ACTION_DESTROY=1 restores the translated body.
// HALO2_VERIFY_HAVOK_BINARY_ACTION_DESTROY=1 records the native run and replays
// the unmodified translated body against it.
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "physics/native_tu15_havok_binary_action_destroy_systems.hpp"

namespace halo2::native_havok_binary_action_destroy_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_havok_binary_action_destroy;
using Access = logic::havok_binary_action_destroy::Access;
using Outcome = logic::havok_binary_action_destroy::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_HAVOK_BINARY_ACTION_DESTROY"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_HAVOK_BINARY_ACTION_DESTROY"); return v; }
enum Branch : unsigned { both_null, released_alive, kept_alive, deleted_body, branch_count };
static_assert(unsigned(Outcome::deleted_body) == Branch::deleted_body);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Havok binary action destroy"}; return v; }

template<class State, class Route, class DetachBody, class KeepAlive> struct Adapter : Port<State> {
    Route route;
    DetachBody detach_body;
    KeepAlive keep_alive;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route r, DetachBody d, KeepAlive k)
        : Port<State>(s, c, t, {}), route(r), detach_body(d), keep_alive(k) {}

    std::uint32_t esp_off(std::uint32_t off) const { return this->gp[esp] + off; }
    std::uint32_t fs_base() const { return this->s.fs_base; }

    std::uint32_t instruction(Access a, std::uint32_t) const {
        switch (a) {
        case Access::fs_prev_read: return 0x325af7u;
        case Access::fs_install_write: return 0x325afeu;
        case Access::self_spill_write: return 0x325b0cu;
        case Access::vtable_primary_write: return 0x325b10u;
        case Access::vtable_secondary_write: return 0x325b16u;
        case Access::body_a_ptr_read: return 0x325b1du;
        case Access::seh_state1_write: return 0x325b22u;
        case Access::body_a_reload_read: return 0x325b32u;
        case Access::body_a_ref_dec_read: return 0x325b35u;
        case Access::body_a_ref_dec_write: return 0x325b35u;
        case Access::body_a_ref_zero_read: return 0x325b39u;
        case Access::body_a_ref_restore_write: return 0x325b4du;
        case Access::body_a_vtbl_read: return 0x325b55u;
        case Access::body_a_dtor_fn_read: return 0x325b5bu;
        case Access::body_b_ptr_read: return 0x325b5du;
        case Access::body_b_reload_read: return 0x325b6au;
        case Access::body_b_ref_dec_read: return 0x325b6du;
        case Access::body_b_ref_dec_write: return 0x325b6du;
        case Access::body_b_ref_zero_read: return 0x325b71u;
        case Access::body_b_ref_restore_write: return 0x325b85u;
        case Access::body_b_vtbl_read: return 0x325b8du;
        case Access::body_b_dtor_fn_read: return 0x325b93u;
        case Access::vtable_base_write: return 0x325b97u;
        case Access::seh_state_done_write: return 0x325b9eu;
        case Access::saved_seh_read: return 0x325babu;
        case Access::fs_restore_write: return 0x325bb1u;
        }
        return 0x325af0u;
    }

    void push_seh_prologue(std::uint32_t handler) {
        this->push(0x325af0u, 0xffffffffu);
        this->push(0x325af2u, handler);
    }

    std::uint32_t push_prev_seh(std::uint32_t prev) {
        this->push(0x325afdu, prev);
        return this->gp[esp];
    }

    void alloc_and_save_regs(std::uint32_t alloc_bytes, std::uint32_t self) {
        this->gp[esp] = this->flags.minus(this->gp[esp], alloc_bytes, 4);
        this->push(0x325b08u, this->gp[esi]);
        this->gp[esi] = self;
        this->push(0x325b0bu, this->gp[edi]);
    }

    bool test_body_ptr(std::uint32_t ptr) {
        this->flags.logic(ptr & ptr, 4);
        return !this->flags.zf;
    }

    void call_detach_a(std::uint32_t self) {
        this->push(0x325b2cu, self);
        this->call(0x325b2du, 0x325b32u, logic::body_detach_target, detach_body);
    }

    void call_detach_b(std::uint32_t self) {
        this->push(0x325b64u, self);
        this->call(0x325b65u, 0x325b6au, logic::body_detach_target, detach_body);
    }

    std::uint32_t dec_refcount16(std::uint32_t ref_val) {
        return this->flags.increment(ref_val & 0xffffu, 2, true);
    }

    bool is_zero_u16(std::uint32_t val) {
        this->flags.minus(val & 0xffffu, 0u, 2);
        return this->flags.zf;
    }

    bool call_keepalive_a(std::uint32_t body) {
        this->push(0x325b40u, body);
        this->call(0x325b41u, 0x325b46u, logic::body_keepalive_target, keep_alive);
        this->gp[esp] = this->flags.plus(this->gp[esp], 4u, 4);
        this->flags.logic((this->gp[eax] & 0xffu) & (this->gp[eax] & 0xffu), 1);
        return !this->flags.zf;
    }

    bool call_keepalive_b(std::uint32_t body) {
        this->push(0x325b78u, body);
        this->call(0x325b79u, 0x325b7eu, logic::body_keepalive_target, keep_alive);
        this->gp[esp] = this->flags.plus(this->gp[esp], 4u, 4);
        this->flags.logic((this->gp[eax] & 0xffu) & (this->gp[eax] & 0xffu), 1);
        return !this->flags.zf;
    }

    void prepare_delete_a(std::uint32_t body) {
        this->push(0x325b57u, 1u);
        this->gp[ecx] = body;
    }

    void call_delete_a(std::uint32_t fn) {
        this->call_routed(route, 0x325b5bu, 0x325b5du, fn);
    }

    void prepare_delete_b(std::uint32_t body) {
        this->push(0x325b8fu, 1u);
        this->gp[ecx] = body;
    }

    void call_delete_b(std::uint32_t fn) {
        this->call_routed(route, 0x325b93u, 0x325b95u, fn);
    }

    void set_ecx_self(std::uint32_t self) { this->gp[ecx] = self; }

    void call_action_base_dtor(std::uint32_t target) {
        this->call_routed(route, 0x325ba6u, 0x325babu, target);
    }

    void pop_edi_esi() {
        this->gp[edi] = this->pop(0x325bafu);
        this->gp[esi] = this->pop(0x325bb0u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t value) {
        switch (a) {
        case Access::fs_prev_read:
        case Access::body_a_vtbl_read:
            this->gp[eax] = value; break;
        case Access::body_a_ptr_read:
        case Access::body_b_ptr_read:
        case Access::saved_seh_read:
            this->gp[ecx] = value; break;
        case Access::body_a_reload_read:
        case Access::body_b_reload_read:
            this->gp[edi] = value; break;
        case Access::body_b_vtbl_read:
            this->gp[edx] = value; break;
        default:
            break;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void finish(std::uint32_t epilogue_bytes) {
        this->gp[esp] = this->flags.plus(this->gp[esp], epilogue_bytes, 4);
        this->ret(0x325bbbu, 0u);
        this->publish(0x325bbbu);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::havok_binary_action_destroy::run(memory, *this, this->gp[ecx]);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route, class DetachBody, class KeepAlive>
bool bridge(State &s, Reference reference, Route route, DetachBody detach_body, KeepAlive keep_alive) {
    return run_owner(s, 0x325af0u, 0x325bbbu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, Route, DetachBody, KeepAlive>(v, c, t, route, detach_body, keep_alive);
        });
}
} // namespace halo2::native_havok_binary_action_destroy_detail
