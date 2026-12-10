#pragma once
// Boundary adapter for AI prop activation helper, 20BEB0
// (native_tu15_ai_prop_activate_systems.hpp).
// Stack arg: [esp+4] prop_handle; returns EAX (0 or 1); RET 4.
// Direct children: 20CFF0, 1E9460. Dispatched children: 20C190 (RET 4), 20C220.
// HALO2_REFERENCE_AI_PROP_ACTIVATE=1 restores the translated body.
// HALO2_VERIFY_AI_PROP_ACTIVATE=1 verifies native execution against it.
#include "campaign/ai/native_tu15_ai_prop_activate_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <iterator>

namespace halo2::native_ai_prop_activate_detail {

using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::run_owner;
using native_small_queries_detail::VerifySummary;
namespace logic = halo2::native_ai_prop_activate;
using Access = logic::Access;

inline bool reference_mode() {
    static const bool value = flag("HALO2_REFERENCE_AI_PROP_ACTIVATE");
    return value;
}
inline bool verify_mode() {
    static const bool value = flag("HALO2_VERIFY_AI_PROP_ACTIVATE");
    return value;
}

enum Branch : unsigned {
    bsp_mismatch_skip,
    already_active_refresh,
    loop_ai_disabled,
    loop_list_end,
    actor_activate_ok,
    actor_activate_detach,
    branch_count,
};

inline std::atomic<std::uint64_t> &coverage() {
    static std::atomic<std::uint64_t> value{0};
    return value;
}
inline VerifySummary &summary() {
    static VerifySummary value{"AI prop activate"};
    return value;
}

inline constexpr std::uint32_t sites[]{
    0x20beb3u, 0x20beb9u, 0x20bebdu, 0x20bed2u, 0x20bed6u, 0x20beddu, 0x20bee3u,
    0x20bef7u, 0x20befdu, 0x20bf01u, 0x20bf07u, 0x20bf13u, 0x20bf19u, 0x20bf2eu,
    0x20bf40u, 0x20bf53u, 0x20bf58u, 0x20bf5bu, 0x20bf5bu, 0x20bf5fu, 0x20bf64u,
};
static_assert(std::size(sites) == unsigned(Access::count));

template<class State, class Direct, class Route>
struct Adapter : Port<State> {
    Direct &direct_child;
    Route &route_child;

    Adapter(State &state, std::uint32_t *cursor, Trace<State> *trace, Direct &direct_in, Route &route_in)
        : Port<State>(state, cursor, trace, {}), direct_child(direct_in), route_child(route_in) {}

    std::uint32_t instruction(Access access, std::uint32_t) const { return sites[unsigned(access)]; }

    void loaded(Access access, std::uint32_t, std::uint32_t value) {
        auto &gp = this->gp;
        using enum Access;
        switch (access) {
        case props_array_load:
        case ai_globals_loop_load:
        case game_time_tick_load:
            gp[ecx] = value;
            break;
        case props_data_load:
        case actors_array_load:
            gp[edx] = value;
            break;
        case prop_handle_arg_load:
            gp[ebp] = value;
            break;
        case prop_bsp_load:
            gp[eax] = (gp[eax] & 0xffff0000u) | (value & 0xffffu);
            break;
        case prop_flags2_test_load:
        case ai_enabled_loop_load:
        case prop_flags2_return_load:
            gp[eax] = (gp[eax] & 0xffffff00u) | (value & 0xffu);
            break;
        case iter_next_actor_init_load:
        case actor_next_load:
            gp[ebx] = value;
            break;
        case local_prop_ptr_reload:
            gp[esi] = value;
            break;
        case actors_data_load:
            gp[edi] = value;
            break;
        case game_time_ptr_load:
            gp[eax] = value;
            break;
        default:
            break;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    std::uint32_t local(std::uint32_t offset) const { return this->gp[esp] + offset; }

    void open_frame() {
        this->gp[esp] = this->flags.minus(this->gp[esp], logic::frame_size, 4);
    }

    void save_ebp() {
        this->push(0x20bebcu, this->gp[ebp]);
    }

    std::uint32_t scale_prop_and_save_esi(std::uint32_t prop_handle, std::uint32_t props_data) {
        auto &gp = this->gp;
        gp[eax] = prop_handle;
        gp[eax] = this->flags.logic(gp[eax] & 0xffffu, 4);
        gp[eax] = this->flags.product(gp[eax], logic::prop_stride);
        this->push(0x20beceu, gp[esi]);
        gp[esi] = gp[eax] + props_data;
        return gp[esi];
    }

    void compare_bsp(std::uint32_t prop_bsp, std::uint32_t active_bsp) {
        this->flags.minus(prop_bsp & 0xffffu, active_bsp & 0xffffu, 2);
    }

    bool bsp_matches() {
        if (!this->flags.zf) {
            this->reached(Branch::bsp_mismatch_skip);
            return false;
        }
        return true;
    }

    bool already_active(std::uint32_t flags_2) {
        this->flags.logic(flags_2 & 0xffu, 1);
        if (this->flags.sf) {
            this->reached(Branch::already_active_refresh);
            return true;
        }
        return false;
    }

    void save_loop_regs_and_init_iter(std::uint32_t prop_handle) {
        auto &gp = this->gp;
        this->push(0x20beeau, gp[ebx]);
        this->push(0x20beebu, gp[edi]);
        gp[eax] = prop_handle;
        gp[ecx] = gp[esp] + 0x10u;
        this->call(0x20bef2u, 0x20bef7u, 0x20cff0u, [&](State &v) { direct_child(v, 0x20cff0u); });
    }

    bool loop_ai_enabled(std::uint32_t enabled) {
        this->flags.logic(enabled & 0xffu, 1);
        if (this->flags.zf) {
            this->reached(Branch::loop_ai_disabled);
            return false;
        }
        return true;
    }

    bool loop_has_actor(std::uint32_t actor_handle) {
        this->flags.minus(actor_handle, logic::invalid_handle, 4);
        if (this->flags.zf) {
            this->reached(Branch::loop_list_end);
            return false;
        }
        return true;
    }

    std::uint32_t compute_actor_ptr(std::uint32_t actor_handle, std::uint32_t actors_data) {
        auto &gp = this->gp;
        gp[esi] = actor_handle;
        gp[esi] = this->flags.logic(gp[esi] & 0xffffu, 4);
        gp[esi] = this->flags.product(gp[esi], logic::actor_stride);
        gp[esi] = this->flags.plus(gp[esi], actors_data, 4);
        return gp[esi];
    }

    std::uint32_t save_cur_actor(std::uint32_t actor_handle) {
        this->gp[edi] = actor_handle;
        return actor_handle;
    }

    bool call_activate_actor(std::uint32_t actor_handle) {
        auto &gp = this->gp;
        gp[ecx] = (gp[ecx] & 0xffffff00u) | 0x01u;
        gp[eax] = actor_handle;
        this->call(0x20bf35u, 0x20bf3au, 0x1e9460u, [&](State &v) { direct_child(v, 0x1e9460u); });
        this->flags.logic(gp[eax] & 0xffu, 1);
        if (!this->flags.zf) {
            this->reached(Branch::actor_activate_ok);
            return true;
        }
        this->reached(Branch::actor_activate_detach);
        return false;
    }

    void push_detach_zero() {
        this->push(0x20bf3eu, 0u);
    }

    void call_detach_handlers(std::uint32_t actor_handle) {
        this->call_routed(route_child, 0x20bf43u, 0x20bf48u, 0x20c190u);
        this->gp[ecx] = actor_handle;
        this->call_routed(route_child, 0x20bf4au, 0x20bf4fu, 0x20c220u);
    }

    void restore_loop_regs() {
        this->gp[edi] = this->pop(0x20bf51u);
        this->gp[ebx] = this->pop(0x20bf52u);
    }

    std::uint32_t set_active_bit(std::uint32_t f2) {
        return this->flags.logic((f2 & 0xffu) | logic::flags2_active_bit, 1);
    }

    void zero_eax() {
        this->gp[eax] = this->flags.logic(0u, 4);
    }

    void finish_return(std::uint32_t) {
        auto &gp = this->gp;
        gp[esi] = this->pop(0x20bf67u);
        gp[ebp] = this->pop(0x20bf68u);
        gp[eax] = this->flags.logic(gp[eax] & logic::flags2_active_bit, 4);
        gp[eax] = this->flags.right(gp[eax], logic::flags2_active_shift, 4, false);
        gp[esp] = this->flags.plus(gp[esp], logic::frame_size, 4);
        this->ret(0x20bf74u, 4u);
        this->publish(0x20bf74u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        logic::activate_prop(memory, *this);
    }
};

template<class State, class Reference, class Direct, class Route>
bool bridge(State &s, Reference reference, Direct direct_child, Route route_child) {
    return run_owner(s, 0x20beb0u, 0x20bf74u, reference_mode(), verify_mode(), coverage(), summary(),
        reference, [&](State &v, std::uint32_t *cursor, Trace<State> *trace) {
            return Adapter<State, Direct, Route>{v, cursor, trace, direct_child, route_child};
        });
}

} // namespace halo2::native_ai_prop_activate_detail
