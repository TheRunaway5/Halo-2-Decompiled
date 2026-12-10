#pragma once
// Boundary adapter for Havok action-group destructor, 31F660
// (native_tu15_havok_action_group_destroy_systems.hpp).
// ABI: ECX = this -> void (RET 0).
// HALO2_REFERENCE_HAVOK_ACTION_GROUP_DESTROY=1 restores the translated body.
// HALO2_VERIFY_HAVOK_ACTION_GROUP_DESTROY=1 records the native run and replays
// the unmodified translated body against it.
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "physics/native_tu15_havok_action_group_destroy_systems.hpp"

namespace halo2::native_havok_action_group_destroy_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_havok_action_group_destroy;
using Access = logic::havok_action_group_destroy::Access;
using Outcome = logic::havok_action_group_destroy::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_HAVOK_ACTION_GROUP_DESTROY"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_HAVOK_ACTION_GROUP_DESTROY"); return v; }
enum Branch : unsigned { freed_none, freed_partial, freed_all_three, branch_count };
static_assert(unsigned(Outcome::freed_all_three) == Branch::freed_all_three);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Havok action group destroy"}; return v; }

template<class State, class Route, class BaseDtor> struct Adapter : Port<State> {
    Route route;
    BaseDtor base_dtor;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route r, BaseDtor b)
        : Port<State>(s, c, t, {}), route(r), base_dtor(b) {}

    std::uint32_t esp_off(std::uint32_t off) const { return this->gp[esp] + off; }
    std::uint32_t fs_base() const { return this->s.fs_base; }

    std::uint32_t instruction(Access a, std::uint32_t) const {
        switch (a) {
        case Access::fs_prev_read: return 0x31f667u;
        case Access::fs_install_write: return 0x31f66eu;
        case Access::self_spill_write: return 0x31f67au;
        case Access::arr_c_cap_read: return 0x31f67eu;
        case Access::seh_state2_write: return 0x31f686u;
        case Access::arr_c_data_read: return 0x31f690u;
        case Access::arr_c_alloc_read: return 0x31f696u;
        case Access::arr_c_vtbl_read: return 0x31f69cu;
        case Access::arr_c_free_fn_read: return 0x31f6aau;
        case Access::arr_b_cap_read: return 0x31f6adu;
        case Access::seh_state1_write: return 0x31f6b2u;
        case Access::arr_b_data_read: return 0x31f6b9u;
        case Access::arr_b_alloc_read: return 0x31f6bcu;
        case Access::arr_b_vtbl_read: return 0x31f6c2u;
        case Access::arr_b_free_fn_read: return 0x31f6d0u;
        case Access::arr_a_cap_read: return 0x31f6d3u;
        case Access::seh_state0_write: return 0x31f6d8u;
        case Access::arr_a_data_read: return 0x31f6dfu;
        case Access::arr_a_alloc_read: return 0x31f6e2u;
        case Access::arr_a_vtbl_read: return 0x31f6e8u;
        case Access::arr_a_free_fn_read: return 0x31f6f3u;
        case Access::seh_state_done_write: return 0x31f6f8u;
        case Access::saved_seh_read: return 0x31f705u;
        case Access::fs_restore_write: return 0x31f70bu;
        }
        return 0x31f660u;
    }

    void push_seh_prologue(std::uint32_t handler) {
        this->push(0x31f660u, 0xffffffffu);
        this->push(0x31f662u, handler);
    }

    std::uint32_t push_prev_seh(std::uint32_t prev) {
        this->push(0x31f66du, prev);
        return this->gp[esp];
    }

    void save_self_and_regs(std::uint32_t self) {
        this->push(0x31f675u, self);
        this->push(0x31f676u, this->gp[esi]);
        this->gp[esi] = self;
        this->push(0x31f679u, this->gp[edi]);
    }

    bool test_owned_cap(std::uint32_t cap) {
        this->flags.logic(cap & cap, 4);
        return !this->flags.sf;
    }

    void prepare_free_c(std::uint32_t cap, std::uint32_t mask, std::uint32_t stride,
                        std::uint32_t tag, std::uint32_t data) {
        this->gp[eax] = this->flags.logic(cap & mask, 4);
        this->gp[eax] = this->flags.product(this->gp[eax], stride);
        this->push(0x31f6a6u, tag);
        this->push(0x31f6a8u, this->gp[eax]);
        this->push(0x31f6a9u, data);
    }

    void call_free_c(std::uint32_t fn) {
        this->call_routed(route, 0x31f6aau, 0x31f6adu, fn);
    }

    void prepare_free_b(std::uint32_t cap, std::uint32_t mask, std::uint32_t shift,
                        std::uint32_t tag, std::uint32_t data) {
        this->gp[eax] = this->flags.logic(cap & mask, 4);
        this->push(0x31f6c9u, tag);
        this->gp[eax] = this->flags.shift(this->gp[eax], shift, 4);
        this->push(0x31f6ceu, this->gp[eax]);
        this->push(0x31f6cfu, data);
    }

    void call_free_b(std::uint32_t fn) {
        this->call_routed(route, 0x31f6d0u, 0x31f6d3u, fn);
    }

    void prepare_free_a(std::uint32_t cap, std::uint32_t mask, std::uint32_t tag, std::uint32_t data) {
        this->push(0x31f6eau, tag);
        this->gp[eax] = this->flags.logic(cap & mask, 4);
        this->push(0x31f6f1u, this->gp[eax]);
        this->push(0x31f6f2u, data);
    }

    void call_free_a(std::uint32_t fn) {
        this->call_routed(route, 0x31f6f3u, 0x31f6f6u, fn);
    }

    void set_ecx_self(std::uint32_t self) { this->gp[ecx] = self; }

    void call_base_dtor(std::uint32_t target) {
        this->call(0x31f700u, 0x31f705u, target, base_dtor);
    }

    void pop_edi_esi() {
        this->gp[edi] = this->pop(0x31f709u);
        this->gp[esi] = this->pop(0x31f70au);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t value) {
        switch (a) {
        case Access::fs_prev_read:
        case Access::arr_c_cap_read:
        case Access::arr_b_cap_read:
        case Access::arr_a_cap_read:
            this->gp[eax] = value; break;
        case Access::arr_c_data_read:
        case Access::arr_b_data_read:
        case Access::arr_a_data_read:
            this->gp[edx] = value; break;
        case Access::arr_c_alloc_read:
        case Access::arr_b_alloc_read:
        case Access::arr_a_alloc_read:
        case Access::saved_seh_read:
            this->gp[ecx] = value; break;
        case Access::arr_c_vtbl_read:
        case Access::arr_b_vtbl_read:
        case Access::arr_a_vtbl_read:
            this->gp[edi] = value; break;
        default:
            break;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void finish(std::uint32_t epilogue_bytes) {
        this->gp[esp] = this->flags.plus(this->gp[esp], epilogue_bytes, 4);
        this->ret(0x31f715u, 0u);
        this->publish(0x31f715u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::havok_action_group_destroy::run(memory, *this, this->gp[ecx]);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route, class BaseDtor>
bool bridge(State &s, Reference reference, Route route, BaseDtor base_dtor) {
    return run_owner(s, 0x31f660u, 0x31f715u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, Route, BaseDtor>(v, c, t, route, base_dtor);
        });
}
} // namespace halo2::native_havok_action_group_destroy_detail
