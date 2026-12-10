#pragma once
// Boundary adapter for AI actor cluster visibility check, 1E9560
// (native_tu15_ai_actor_cluster_visible_systems.hpp).
// Register arg: EAX = actor_handle; stack arg: [esp+4] vis_mask_ptr;
// returns AL (bool); RET 4. Direct children: 1E96A0, BCFB0.
// HALO2_REFERENCE_AI_ACTOR_CLUSTER_VISIBLE=1 restores the translated body.
// HALO2_VERIFY_AI_ACTOR_CLUSTER_VISIBLE=1 verifies native execution against it.
#include "campaign/ai/native_tu15_ai_actor_cluster_visible_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <iterator>

namespace halo2::native_ai_actor_cluster_visible_detail {

using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::run_owner;
using native_small_queries_detail::VerifySummary;
namespace logic = halo2::native_ai_actor_cluster_visible;
using Access = logic::Access;

inline bool reference_mode() {
    static const bool value = flag("HALO2_REFERENCE_AI_ACTOR_CLUSTER_VISIBLE");
    return value;
}
inline bool verify_mode() {
    static const bool value = flag("HALO2_VERIFY_AI_ACTOR_CLUSTER_VISIBLE");
    return value;
}

enum Branch : unsigned {
    cannot_activate_false,
    unit_cluster_invalid_false,
    unit_cluster_checked,
    swarm_invalid_handle_false,
    swarm_list_end,
    swarm_link_state_nonzero,
    swarm_link_ptr_null,
    swarm_link_next_loaded,
    walk_invalid_unreachable,
    swarm_parent_step,
    swarm_cluster_invalid_skip,
    swarm_cluster_hit_true,
    swarm_cluster_miss_next,
    branch_count,
};

inline std::atomic<std::uint64_t> &coverage() {
    static std::atomic<std::uint64_t> value{0};
    return value;
}
inline VerifySummary &summary() {
    static VerifySummary value{"AI actor cluster visible"};
    return value;
}

inline constexpr std::uint32_t sites[]{
    0x1e9560u, 0x1e9566u, 0x1e956bu, 0x1e958fu, 0x1e959au, 0x1e95a6u, 0x1e95acu,
    0x1e95b8u, 0x1e95bdu, 0x1e95ccu, 0x1e95d9u, 0x1e95dfu, 0x1e95e9u, 0x1e95f4u,
    0x1e960eu, 0x1e9612u, 0x1e9623u, 0x1e9627u, 0x1e963fu, 0x1e9657u, 0x1e965fu,
    0x1e9665u, 0x1e9670u, 0x1e9674u, 0x1e968cu,
};
static_assert(std::size(sites) == unsigned(Access::count));

inline std::uint32_t sextend16(std::uint32_t raw) {
    return std::uint32_t(std::int32_t(std::int16_t(raw & 0xffffu)));
}

template<class State, class CanActivate, class RootChild>
struct Adapter : Port<State> {
    CanActivate &can_activate;
    RootChild &root_child;

    Adapter(State &state, std::uint32_t *cursor, Trace<State> *trace,
            CanActivate &can_in, RootChild &root_in)
        : Port<State>(state, cursor, trace, {}), can_activate(can_in), root_child(root_in) {}

    std::uint32_t instruction(Access access, std::uint32_t) const { return sites[unsigned(access)]; }

    void loaded(Access access, std::uint32_t, std::uint32_t value) {
        auto &gp = this->gp;
        using enum Access;
        switch (access) {
        case actors_array_load:
        case swarm_member_datum_load:
        case actor_unit_handle_load:
        case unit_obj_headers_load:
        case unit_vis_word_load:
            gp[ecx] = value;
            break;
        case actors_data_load:
        case swarms_array_load:
        case swarm_obj_headers_data_load:
        case swarm_root_datum_load:
        case unit_obj_headers_data_load:
            gp[edx] = value;
            break;
        case vis_mask_arg_load:
            gp[ebp] = value;
            break;
        case actor_is_swarm_load:
            gp[eax] = (gp[eax] & 0xffffff00u) | (value & 0xffu);
            break;
        case actor_swarm_handle_load:
        case swarm_first_member_load:
        case swarm_member_link_state_load:
        case swarm_member_next_load:
            gp[esi] = value;
            break;
        case swarms_data_load:
        case swarm_parent_datum_load:
        case swarm_parent_handle_load:
        case unit_root_datum_load:
            gp[eax] = value;
            break;
        case swarm_obj_headers_load:
            gp[edi] = value;
            break;
        case swarm_member_link_off_load:
            gp[esi] = sextend16(value);
            break;
        case swarm_root_cluster_load:
        case unit_root_cluster_load:
            gp[eax] = sextend16(value);
            break;
        default:
            break;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    std::uint32_t local(std::uint32_t offset) const { return this->gp[esp] + offset; }
    std::uint32_t sextend_unit_cluster(std::uint32_t) const { return this->gp[eax]; }
    std::uint32_t sextend_swarm_cluster(std::uint32_t) const { return this->gp[eax]; }
    std::uint32_t sextend_link_off(std::uint32_t) const { return this->gp[esi]; }

    void save_ebx_ebp() {
        this->push(0x1e9569u, this->gp[ebx]);
        this->push(0x1e956au, this->gp[ebp]);
    }

    std::uint32_t save_esi_scale_actor_and_zero_bl(std::uint32_t actors_data) {
        auto &gp = this->gp;
        this->push(0x1e956fu, gp[esi]);
        gp[esi] = gp[eax];
        gp[esi] = this->flags.logic(gp[esi] & 0xffffu, 4);
        gp[esi] = this->flags.product(gp[esi], logic::actor_stride);
        gp[esi] = this->flags.plus(gp[esi], actors_data, 4);
        gp[ebx] = (gp[ebx] & 0xffffff00u) | this->flags.logic(0u, 1);
        return gp[esi];
    }

    bool call_can_activate() {
        this->call(0x1e9582u, 0x1e9587u, 0x1e96a0u, can_activate);
        this->flags.logic(this->gp[eax] & 0xffu, 1);
        if (this->flags.zf) {
            this->reached(Branch::cannot_activate_false);
            return false;
        }
        return true;
    }

    bool actor_is_swarm(std::uint32_t flag_b) {
        this->flags.logic(flag_b & 0xffu, 1);
        return !this->flags.zf;
    }

    std::uint32_t call_unit_root_parent() {
        this->call(0x1e965au, 0x1e965fu, 0xbcfb0u, root_child);
        return this->gp[eax];
    }

    std::uint32_t scale_unit_root_header(std::uint32_t root_h) {
        auto &gp = this->gp;
        gp[eax] = this->flags.logic(root_h & 0xffffu, 4);
        gp[eax] = gp[eax] + gp[eax] * 2u;
        return gp[eax] * 4u;
    }

    bool unit_cluster_valid(std::uint32_t cl) {
        this->flags.minus(cl, logic::invalid_handle, 4);
        if (this->flags.zf) {
            this->reached(Branch::unit_cluster_invalid_false);
            return false;
        }
        return true;
    }

    std::uint32_t unit_cluster_word_addr(std::uint32_t vis_mask, std::uint32_t cl) {
        auto &gp = this->gp;
        gp[ecx] = cl;
        gp[ecx] = this->flags.logic(gp[ecx] & 0x1fu, 4);
        gp[edx] = 1u;
        gp[edx] = this->flags.shift(gp[edx], gp[ecx] & 0xffu, 4);
        gp[eax] = this->flags.right(cl, 5u, 4, true);
        return vis_mask + gp[eax] * 4u;
    }

    void finish_unit_bit_result(std::uint32_t w_val) {
        auto &gp = this->gp;
        this->reached(Branch::unit_cluster_checked);
        gp[esi] = this->pop(0x1e9690u);
        this->flags.logic(w_val & gp[edx], 4);
        gp[ebp] = this->pop(0x1e9693u);
        gp[eax] = (gp[eax] & 0xffffff00u) | (this->flags.zf ? 0u : 1u);
        gp[ebx] = this->pop(0x1e9697u);
        this->ret(0x1e9698u, 4u);
        this->publish(0x1e9698u);
    }

    bool actor_has_swarm(std::uint32_t swarm_h) {
        this->flags.minus(swarm_h, logic::invalid_handle, 4);
        if (this->flags.zf) {
            this->reached(Branch::swarm_invalid_handle_false);
            return false;
        }
        return true;
    }

    std::uint32_t scale_swarm_handle(std::uint32_t swarm_h) {
        auto &gp = this->gp;
        gp[esi] = this->flags.logic(swarm_h & 0xffffu, 4);
        gp[esi] = this->flags.product(gp[esi], logic::swarm_stride);
        return gp[esi];
    }

    void save_edi() {
        this->push(0x1e95bcu, this->gp[edi]);
    }

    bool swarm_has_member(std::uint32_t member_h) {
        this->flags.minus(member_h, logic::invalid_handle, 4);
        if (this->flags.zf) {
            this->reached(Branch::swarm_list_end);
            return false;
        }
        return true;
    }

    std::uint32_t scale_member_header(std::uint32_t member_h) {
        auto &gp = this->gp;
        gp[eax] = member_h;
        gp[eax] = this->flags.logic(gp[eax] & 0xffffu, 4);
        gp[ecx] = gp[eax] + gp[eax] * 2u;
        return gp[ecx] * 4u;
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

    bool swarm_cluster_valid(std::uint32_t cl) {
        this->flags.minus(cl, logic::invalid_handle, 4);
        if (this->flags.zf) {
            this->reached(Branch::swarm_cluster_invalid_skip);
            return false;
        }
        return true;
    }

    std::uint32_t swarm_cluster_word_addr(std::uint32_t vis_mask, std::uint32_t cl) {
        auto &gp = this->gp;
        gp[ecx] = cl;
        gp[ecx] = this->flags.logic(gp[ecx] & 0x1fu, 4);
        gp[edx] = 1u;
        gp[edx] = this->flags.shift(gp[edx], gp[ecx] & 0xffu, 4);
        gp[eax] = this->flags.right(cl, 5u, 4, true);
        return vis_mask + gp[eax] * 4u;
    }

    bool swarm_cluster_bit_is_set(std::uint32_t w_val) {
        auto &gp = this->gp;
        this->flags.logic(w_val & gp[edx], 4);
        gp[ebx] = (gp[ebx] & 0xffffff00u) | (this->flags.zf ? 0u : 1u);
        this->flags.logic(gp[ebx] & 0xffu, 1);
        if (this->flags.zf) {
            this->reached(Branch::swarm_cluster_miss_next);
            return false;
        }
        this->reached(Branch::swarm_cluster_hit_true);
        return true;
    }

    void finish_bl_with_edi() {
        this->gp[edi] = this->pop(0x1e964eu);
        finish_bl_no_edi();
    }

    void finish_bl_no_edi() {
        auto &gp = this->gp;
        gp[esi] = this->pop(0x1e964fu);
        gp[ebp] = this->pop(0x1e9650u);
        gp[eax] = (gp[eax] & 0xffffff00u) | (gp[ebx] & 0xffu);
        gp[ebx] = this->pop(0x1e9653u);
        this->ret(0x1e9654u, 4u);
        this->publish(0x1e9654u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        logic::check_actor_cluster_visible(memory, *this);
    }
};

template<class State, class Reference, class CanActivate, class RootChild>
bool bridge(State &s, Reference reference, CanActivate can_activate, RootChild root_child) {
    return run_owner(s, 0x1e9560u, 0x1e9698u, reference_mode(), verify_mode(), coverage(), summary(),
        reference, [&](State &v, std::uint32_t *cursor, Trace<State> *trace) {
            return Adapter<State, CanActivate, RootChild>{v, cursor, trace, can_activate, root_child};
        });
}

} // namespace halo2::native_ai_actor_cluster_visible_detail
