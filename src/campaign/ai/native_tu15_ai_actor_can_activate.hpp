#pragma once
// Boundary adapter for AI actor activation eligibility check, 1E96A0
// (native_tu15_ai_actor_can_activate_systems.hpp).
// Register arg: EAX = actor_handle; returns AL (bool); RET 0.
// Shared across source_ai_frame (direct BCFB0), source_ai_actor (dispatched
// BCFB0), and physics_live_support (dispatched BCFB0).
// HALO2_REFERENCE_AI_ACTOR_CAN_ACTIVATE=1 restores the translated body.
// HALO2_VERIFY_AI_ACTOR_CAN_ACTIVATE=1 verifies native execution against it.
#include "campaign/ai/native_tu15_ai_actor_can_activate_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <iterator>

namespace halo2::native_ai_actor_can_activate_detail {

using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::run_owner;
using native_small_queries_detail::VerifySummary;
namespace logic = halo2::native_ai_actor_can_activate;
using Access = logic::Access;

inline bool reference_mode() {
    static const bool value = flag("HALO2_REFERENCE_AI_ACTOR_CAN_ACTIVATE");
    return value;
}
inline bool verify_mode() {
    static const bool value = flag("HALO2_VERIFY_AI_ACTOR_CAN_ACTIVATE");
    return value;
}

enum Branch : unsigned {
    unit_flag18_blocked,
    unit_flag7_blocked,
    unit_allowed_true,
    no_unit_or_swarm_false,
    swarm_list_end_false,
    swarm_link_state_nonzero,
    swarm_link_ptr_null,
    swarm_link_next_loaded,
    walk_invalid_unreachable,
    swarm_parent_step,
    swarm_root_flag18_skip,
    swarm_root_flag7_skip,
    swarm_allowed_true,
    branch_count,
};

inline std::atomic<std::uint64_t> &coverage() {
    static std::atomic<std::uint64_t> value{0};
    return value;
}
inline VerifySummary &summary() {
    static VerifySummary value{"AI actor can activate"};
    return value;
}

inline constexpr std::uint32_t sites[]{
    0x1e96a0u, 0x1e96b3u, 0x1e96b6u, 0x1e96d0u, 0x1e96d5u, 0x1e96d8u, 0x1e96dcu,
    0x1e96fdu, 0x1e9709u, 0x1e970fu, 0x1e971au, 0x1e971fu, 0x1e972au, 0x1e9737u,
    0x1e973du, 0x1e9747u, 0x1e9752u, 0x1e976cu, 0x1e9770u, 0x1e9781u, 0x1e9785u,
};
static_assert(std::size(sites) == unsigned(Access::count));

inline std::uint32_t sextend16(std::uint32_t raw) {
    return std::uint32_t(std::int32_t(std::int16_t(raw & 0xffffu)));
}

template<class State, class RootChild>
struct Adapter : Port<State> {
    RootChild &root_child;

    Adapter(State &state, std::uint32_t *cursor, Trace<State> *trace, RootChild &root_in)
        : Port<State>(state, cursor, trace, {}), root_child(root_in) {}

    std::uint32_t instruction(Access access, std::uint32_t) const { return sites[unsigned(access)]; }

    void loaded(Access access, std::uint32_t, std::uint32_t value) {
        auto &gp = this->gp;
        using enum Access;
        switch (access) {
        case actors_array_load:
        case actor_unit_handle_load:
        case unit_obj_headers_data_load:
        case swarms_array_load:
        case swarm_member_datum_load:
            gp[ecx] = value;
            break;
        case actors_data_load:
        case swarm_first_member_load:
        case swarm_member_link_state_load:
        case swarm_member_next_load:
            gp[esi] = value;
            break;
        case unit_obj_headers_load:
        case unit_root_datum_load:
        case unit_root_flags_load:
        case actor_swarm_handle_load:
        case swarm_parent_datum_load:
        case swarm_parent_handle_load:
        case swarm_root_flags_load:
            gp[eax] = value;
            break;
        case swarms_data_load:
        case swarm_obj_headers_data_load:
        case swarm_root_datum_load:
            gp[edx] = value;
            break;
        case swarm_obj_headers_load:
            gp[edi] = value;
            break;
        case swarm_member_link_off_load:
            gp[esi] = sextend16(value);
            break;
        default:
            break;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    std::uint32_t scale_actor_and_save() {
        auto &gp = this->gp;
        gp[eax] = this->flags.logic(gp[eax] & 0xffffu, 4);
        gp[eax] = this->flags.product(gp[eax], logic::actor_stride);
        this->push(0x1e96b1u, gp[ebx]);
        this->push(0x1e96b2u, gp[esi]);
        return gp[eax];
    }

    std::uint32_t add_actor_base_zero_bl_and_cmp_unit(std::uint32_t off, std::uint32_t data, std::uint32_t unit_h) {
        auto &gp = this->gp;
        gp[eax] = this->flags.plus(off, data, 4);
        gp[ebx] = (gp[ebx] & 0xffffff00u) | this->flags.logic(0u, 1);
        this->flags.minus(unit_h, logic::invalid_handle, 4);
        return gp[eax];
    }

    bool actor_has_unit() const { return !this->flags.zf; }

    std::uint32_t call_root_parent() {
        this->call(0x1e96c3u, 0x1e96c8u, 0xbcfb0u, root_child);
        return this->gp[eax];
    }

    std::uint32_t scale_unit_header(std::uint32_t root_h) {
        auto &gp = this->gp;
        gp[eax] = this->flags.logic(root_h & 0xffffu, 4);
        gp[edx] = gp[eax] + gp[eax] * 2u;
        return gp[edx] * 4u;
    }

    bool unit_root_flags_allow(std::uint32_t flags) {
        auto &gp = this->gp;
        gp[edx] = flags;
        gp[edx] = this->flags.right(gp[edx], logic::obj_flag_bit18_shift, 4, false);
        this->flags.logic((gp[edx] & 0xffu) & 1u, 1);
        if (!this->flags.zf) {
            this->reached(Branch::unit_flag18_blocked);
            return false;
        }
        gp[eax] = this->flags.right(gp[eax], logic::obj_flag_bit7_shift, 4, false);
        this->flags.logic((gp[eax] & 0xffu) & 1u, 1);
        if (!this->flags.zf) {
            this->reached(Branch::unit_flag7_blocked);
            return false;
        }
        this->reached(Branch::unit_allowed_true);
        return true;
    }

    void finish_unit_true() {
        auto &gp = this->gp;
        gp[esi] = this->pop(0x1e96f8u);
        gp[eax] = (gp[eax] & 0xffffff00u) | 1u;
        gp[ebx] = this->pop(0x1e96fbu);
        this->ret(0x1e96fcu, 0u);
        this->publish(0x1e96fcu);
    }

    bool actor_has_swarm(std::uint32_t swarm_h) {
        this->flags.minus(swarm_h, logic::invalid_handle, 4);
        if (this->flags.zf) {
            this->reached(Branch::no_unit_or_swarm_false);
            return false;
        }
        return true;
    }

    std::uint32_t scale_swarm_handle(std::uint32_t swarm_h) {
        auto &gp = this->gp;
        gp[eax] = this->flags.logic(swarm_h & 0xffffu, 4);
        gp[eax] = this->flags.product(gp[eax], logic::swarm_stride);
        return gp[eax];
    }

    void save_edi() {
        this->push(0x1e971eu, this->gp[edi]);
    }

    bool swarm_has_member(std::uint32_t member_h) {
        this->flags.minus(member_h, logic::invalid_handle, 4);
        if (this->flags.zf) {
            this->reached(Branch::swarm_list_end_false);
            return false;
        }
        return true;
    }

    std::uint32_t scale_member_header(std::uint32_t member_h) {
        auto &gp = this->gp;
        gp[eax] = member_h;
        gp[eax] = this->flags.logic(gp[eax] & 0xffffu, 4);
        gp[eax] = gp[eax] + gp[eax] * 2u;
        return gp[eax] * 4u;
    }

    std::uint32_t copy_member_to_eax(std::uint32_t member_h) {
        this->gp[eax] = member_h;
        return member_h;
    }

    bool member_link_state_is_zero(std::uint32_t st) {
        this->flags.logic(st, 4);
        if (!this->flags.zf) {
            this->reached(Branch::swarm_link_state_nonzero);
            return false;
        }
        return true;
    }

    std::uint32_t sextend_link_off(std::uint32_t) const { return this->gp[esi]; }

    std::uint32_t add_link_base(std::uint32_t link_off, std::uint32_t obj) {
        this->gp[esi] = this->flags.plus(link_off, obj, 4);
        return this->gp[esi];
    }

    bool link_ptr_nonnull() {
        if (this->flags.zf) {
            this->reached(Branch::swarm_link_ptr_null);
            return false;
        }
        this->reached(Branch::swarm_link_next_loaded);
        return true;
    }

    std::uint32_t set_member_end() {
        this->gp[esi] = this->flags.logic(this->gp[esi] | logic::invalid_handle, 4);
        return this->gp[esi];
    }

    std::uint32_t init_root_walk(std::uint32_t walk_h) {
        this->gp[ecx] = this->flags.logic(this->gp[ecx] | logic::invalid_handle, 4);
        this->flags.minus(walk_h, logic::invalid_handle, 4);
        return this->gp[ecx];
    }

    bool walk_handle_valid() {
        if (this->flags.zf) {
            this->reached(Branch::walk_invalid_unreachable);
            return false;
        }
        return true;
    }

    std::uint32_t set_root_candidate(std::uint32_t walk_h) {
        this->gp[ecx] = walk_h;
        return walk_h;
    }

    std::uint32_t scale_parent_header(std::uint32_t walk_h) {
        auto &gp = this->gp;
        gp[eax] = this->flags.logic(walk_h & 0xffffu, 4);
        gp[eax] = gp[eax] + gp[eax] * 2u;
        return gp[eax] * 4u;
    }

    bool parent_walk_continue(std::uint32_t parent_h) {
        this->flags.minus(parent_h, logic::invalid_handle, 4);
        if (!this->flags.zf) {
            this->reached(Branch::swarm_parent_step);
            return true;
        }
        return false;
    }

    std::uint32_t scale_root_header(std::uint32_t root_h) {
        auto &gp = this->gp;
        gp[ecx] = this->flags.logic(root_h & 0xffffu, 4);
        gp[ecx] = gp[ecx] + gp[ecx] * 2u;
        return gp[ecx] * 4u;
    }

    bool swarm_root_flags_allow(std::uint32_t flags) {
        auto &gp = this->gp;
        gp[edx] = flags;
        gp[edx] = this->flags.right(gp[edx], logic::obj_flag_bit18_shift, 4, false);
        this->flags.logic((gp[edx] & 0xffu) & 1u, 1);
        if (!this->flags.zf) {
            this->reached(Branch::swarm_root_flag18_skip);
            return false;
        }
        gp[eax] = this->flags.right(gp[eax], logic::obj_flag_bit7_shift, 4, false);
        this->flags.logic((gp[eax] & 0xffu) & 1u, 1);
        if (!this->flags.zf) {
            this->reached(Branch::swarm_root_flag7_skip);
            return false;
        }
        this->reached(Branch::swarm_allowed_true);
        return true;
    }

    void finish_swarm_true() {
        auto &gp = this->gp;
        gp[edi] = this->pop(0x1e9799u);
        gp[esi] = this->pop(0x1e979au);
        gp[eax] = (gp[eax] & 0xffffff00u) | 1u;
        gp[ebx] = this->pop(0x1e979du);
        this->ret(0x1e979eu, 0u);
        this->publish(0x1e979eu);
    }

    void finish_false_with_edi() {
        auto &gp = this->gp;
        gp[edi] = this->pop(0x1e979fu);
        gp[esi] = this->pop(0x1e97a0u);
        gp[eax] = (gp[eax] & 0xffffff00u) | (gp[ebx] & 0xffu);
        gp[ebx] = this->pop(0x1e97a3u);
        this->ret(0x1e97a4u, 0u);
        this->publish(0x1e97a4u);
    }

    void finish_false_no_edi() {
        auto &gp = this->gp;
        gp[esi] = this->pop(0x1e97a5u);
        gp[eax] = (gp[eax] & 0xffffff00u) | (gp[ebx] & 0xffu);
        gp[ebx] = this->pop(0x1e97a8u);
        this->ret(0x1e97a9u, 0u);
        this->publish(0x1e97a9u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        logic::check_actor_can_activate(memory, *this);
    }
};

template<class State, class Reference, class RootChild>
bool bridge(State &s, Reference reference, RootChild root_child) {
    return run_owner(s, 0x1e96a0u, 0x1e97a9u, reference_mode(), verify_mode(), coverage(), summary(),
        reference, [&](State &v, std::uint32_t *cursor, Trace<State> *trace) {
            return Adapter<State, RootChild>{v, cursor, trace, root_child};
        });
}

} // namespace halo2::native_ai_actor_can_activate_detail
