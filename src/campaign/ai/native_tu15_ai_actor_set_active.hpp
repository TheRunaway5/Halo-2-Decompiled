#pragma once
// Boundary adapter for AI actor active-state setter, 1E9460
// (native_tu15_ai_actor_set_active_systems.hpp).
// Register args: EAX = actor_handle, CL = want_active; returns AL (bool); RET 0.
// Shared across source_ai_frame, source_ai_actor, and physics_live_support.
// Direct child: 1E96A0. Child 272520 is direct in source_ai_actor and
// dispatched in source_ai_frame and physics_live_support.
// HALO2_REFERENCE_AI_ACTOR_SET_ACTIVE=1 restores the translated body.
// HALO2_VERIFY_AI_ACTOR_SET_ACTIVE=1 verifies native execution against it.
#include "campaign/ai/native_tu15_ai_actor_set_active_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <iterator>

namespace halo2::native_ai_actor_set_active_detail {

using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::run_owner;
using native_small_queries_detail::VerifySummary;
namespace logic = halo2::native_ai_actor_set_active;
using Access = logic::Access;

inline bool reference_mode() {
    static const bool value = flag("HALO2_REFERENCE_AI_ACTOR_SET_ACTIVE");
    return value;
}
inline bool verify_mode() {
    static const bool value = flag("HALO2_VERIFY_AI_ACTOR_SET_ACTIVE");
    return value;
}

enum Branch : unsigned {
    already_in_state,
    activate_rejected,
    activate_no_group,
    activate_group_already_active,
    activate_wake_group,
    deactivate_actor,
    branch_count,
};

inline std::atomic<std::uint64_t> &coverage() {
    static std::atomic<std::uint64_t> value{0};
    return value;
}
inline VerifySummary &summary() {
    static VerifySummary value{"AI actor set active"};
    return value;
}

inline constexpr std::uint32_t sites[]{
    0x1e9460u, 0x1e9467u, 0x1e9479u, 0x1e9492u, 0x1e949au, 0x1e94a0u,
    0x1e94b1u, 0x1e94bdu, 0x1e94c2u, 0x1e94c5u, 0x1e94c5u, 0x1e94d6u,
    0x1e94dbu, 0x1e94dfu, 0x1e94e2u, 0x1e94e7u, 0x1e94eau, 0x1e94eau,
};
static_assert(std::size(sites) == unsigned(Access::count));

template<class State, class CanActivate, class WakeGroup>
struct Adapter : Port<State> {
    CanActivate &can_activate;
    WakeGroup &wake_group;

    Adapter(State &state, std::uint32_t *cursor, Trace<State> *trace,
            CanActivate &can_in, WakeGroup &wake_in)
        : Port<State>(state, cursor, trace, {}), can_activate(can_in), wake_group(wake_in) {}

    std::uint32_t instruction(Access access, std::uint32_t) const { return sites[unsigned(access)]; }

    void loaded(Access access, std::uint32_t, std::uint32_t value) {
        auto &gp = this->gp;
        using enum Access;
        switch (access) {
        case actors_array_load:
        case groups_array_load:
        case groups_data_load:
            gp[edx] = value;
            break;
        case actors_data_load:
            gp[ebx] = value;
            break;
        case actor_active_load:
            gp[edx] = (gp[edx] & 0xffffff00u) | (value & 0xffu);
            break;
        case actor_group_handle_load:
        case ai_globals_inc_load:
        case game_time_ptr_load:
        case ai_globals_dec_load:
            gp[eax] = value;
            break;
        case game_time_tick_load:
            gp[ecx] = value;
            break;
        default:
            break;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void save_ebx() {
        this->push(0x1e9466u, this->gp[ebx]);
    }

    std::uint32_t save_esi_and_scale_actor() {
        auto &gp = this->gp;
        this->push(0x1e946au, gp[esi]);
        gp[esi] = gp[eax];
        gp[esi] = this->flags.logic(gp[esi] & 0xffffu, 4);
        gp[esi] = this->flags.product(gp[esi], logic::actor_stride);
        return gp[esi];
    }

    std::uint32_t add_actor_base_and_cmp(std::uint32_t off, std::uint32_t data, std::uint32_t cur_active) {
        auto &gp = this->gp;
        gp[esi] = this->flags.plus(off, data, 4);
        this->flags.minus(cur_active & 0xffu, gp[ecx] & 0xffu, 1);
        gp[ebx] = (gp[ebx] & 0xffffff00u) | 0x01u;
        return gp[esi];
    }

    bool already_matches_requested() {
        if (this->flags.zf) {
            this->reached(Branch::already_in_state);
            return true;
        }
        return false;
    }

    bool wants_activate() {
        this->flags.logic(this->gp[ecx] & 0xffu, 1);
        if (this->flags.zf) {
            this->reached(Branch::deactivate_actor);
            return false;
        }
        return true;
    }

    bool call_can_activate() {
        this->call(0x1e9489u, 0x1e948eu, 0x1e96a0u, can_activate);
        this->flags.logic(this->gp[eax] & 0xffu, 1);
        if (this->flags.zf) {
            this->reached(Branch::activate_rejected);
            return false;
        }
        return true;
    }

    bool has_linked_group(std::uint32_t group_handle) {
        this->flags.minus(group_handle, logic::invalid_handle, 4);
        if (this->flags.zf) {
            this->reached(Branch::activate_no_group);
            return false;
        }
        return true;
    }

    std::uint32_t scale_group_handle(std::uint32_t group_handle) {
        auto &gp = this->gp;
        gp[ecx] = group_handle;
        gp[ecx] = this->flags.logic(gp[ecx] & 0xffffu, 4);
        gp[ecx] = gp[ecx] + gp[ecx] * 4u;
        gp[ecx] = this->flags.shift(gp[ecx], 4u, 4);
        return gp[ecx];
    }

    bool group_needs_wake(std::uint32_t group_active) {
        this->flags.minus(group_active & 0xffu, 0u, 1);
        if (!this->flags.zf) {
            this->reached(Branch::activate_group_already_active);
            return false;
        }
        this->reached(Branch::activate_wake_group);
        return true;
    }

    void call_wake_group() {
        this->call(0x1e94b8u, 0x1e94bdu, 0x272520u, wake_group);
    }

    std::uint32_t inc_u16(std::uint32_t v) {
        return this->flags.increment(v & 0xffffu, 2, false);
    }

    std::uint32_t dec_u16(std::uint32_t v) {
        return this->flags.increment(v & 0xffffu, 2, true);
    }

    void finish_true_activated() {
        auto &gp = this->gp;
        gp[esi] = this->pop(0x1e94ccu);
        gp[eax] = (gp[eax] & 0xffffff00u) | (gp[ebx] & 0xffu);
        gp[ebx] = this->pop(0x1e94cfu);
        this->ret(0x1e94d0u, 0u);
        this->publish(0x1e94d0u);
    }

    void finish_false() {
        auto &gp = this->gp;
        gp[esi] = this->pop(0x1e94d1u);
        gp[eax] = (gp[eax] & 0xffffff00u) | this->flags.logic(0u, 1);
        gp[ebx] = this->pop(0x1e94d4u);
        this->ret(0x1e94d5u, 0u);
        this->publish(0x1e94d5u);
    }

    void finish_true_common() {
        auto &gp = this->gp;
        gp[esi] = this->pop(0x1e94f1u);
        gp[eax] = (gp[eax] & 0xffffff00u) | (gp[ebx] & 0xffu);
        gp[ebx] = this->pop(0x1e94f4u);
        this->ret(0x1e94f5u, 0u);
        this->publish(0x1e94f5u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        logic::set_actor_active(memory, *this);
    }
};

template<class State, class Reference, class CanActivate, class WakeGroup>
bool bridge(State &s, Reference reference, CanActivate can_activate, WakeGroup wake_group) {
    return run_owner(s, 0x1e9460u, 0x1e94f5u, reference_mode(), verify_mode(), coverage(), summary(),
        reference, [&](State &v, std::uint32_t *cursor, Trace<State> *trace) {
            return Adapter<State, CanActivate, WakeGroup>{v, cursor, trace, can_activate, wake_group};
        });
}

} // namespace halo2::native_ai_actor_set_active_detail
