#pragma once
// Boundary adapter for AI clump active-prop flag propagation, 20A6E0
// (native_tu15_ai_clump_active_flag_propagate_systems.hpp).
// Stack arg: [esp+4] clump_handle; RET 4. Self-recursive direct call to 20A6E0.
// HALO2_REFERENCE_AI_CLUMP_ACTIVE_FLAG_PROPAGATE=1 restores the translated body.
// HALO2_VERIFY_AI_CLUMP_ACTIVE_FLAG_PROPAGATE=1 verifies native execution against it.
#include "campaign/ai/native_tu15_ai_clump_active_flag_propagate_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <iterator>

namespace halo2::native_ai_clump_active_flag_propagate_detail {

using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::run_owner;
using native_small_queries_detail::VerifySummary;
namespace logic = halo2::native_ai_clump_active_flag_propagate;
using Access = logic::Access;

inline bool reference_mode() {
    static const bool value = flag("HALO2_REFERENCE_AI_CLUMP_ACTIVE_FLAG_PROPAGATE");
    return value;
}
inline bool verify_mode() {
    static const bool value = flag("HALO2_VERIFY_AI_CLUMP_ACTIVE_FLAG_PROPAGATE");
    return value;
}

enum Branch : unsigned {
    no_child_clumps,
    enter_child_clumps,
    child_clump_continue,
    child_clump_done,
    no_props,
    enter_props,
    prop_continue,
    prop_done,
    none_active_skip,
    any_active_check_self,
    already_active_skip,
    mark_self_active,
    branch_count,
};

inline std::atomic<std::uint64_t> &coverage() {
    static std::atomic<std::uint64_t> value{0};
    return value;
}
inline VerifySummary &summary() {
    static VerifySummary value{"AI clump active flag propagate"};
    return value;
}

inline constexpr std::uint32_t sites[]{
    0x20a6e0u, 0x20a6e8u, 0x20a6edu, 0x20a6fau,
    0x20a70du, 0x20a715u, 0x20a720u, 0x20a726u,
    0x20a730u, 0x20a738u, 0x20a73eu, 0x20a750u,
    0x20a753u, 0x20a768u, 0x20a76fu, 0x20a772u,
};
static_assert(std::size(sites) == unsigned(Access::count));

inline void set_low_byte(std::uint32_t &reg, std::uint32_t value) {
    reg = (reg & 0xffffff00u) | (value & 0xffu);
}
inline std::uint32_t sextend16(std::uint32_t raw) {
    return std::uint32_t(std::int32_t(std::int16_t(raw & 0xffffu)));
}

template<class State, class Recurse>
struct Adapter : Port<State> {
    Recurse &recurse_child;

    Adapter(State &state, std::uint32_t *cursor, Trace<State> *trace, Recurse &recurse_in)
        : Port<State>(state, cursor, trace, {}), recurse_child(recurse_in) {}

    std::uint32_t instruction(Access access, std::uint32_t) const { return sites[unsigned(access)]; }

    void loaded(Access access, std::uint32_t, std::uint32_t value) {
        auto &gp = this->gp;
        using enum Access;
        switch (access) {
        case clumps_ptr_init:
        case clumps_ptr_child:
            gp[ecx] = value;
            break;
        case clumps_data_init:
            gp[ebp] = value;
            break;
        case handle_arg_load:
            gp[edi] = value;
            break;
        case first_child_load:
        case clumps_data_child:
        case child_next_sibling_load:
        case props_data_load:
            gp[esi] = value;
            break;
        case child_active_load:
        case prop_flags2_load:
            set_low_byte(gp[edx], value);
            break;
        case first_prop_load:
        case clumps_data_write:
            gp[eax] = value;
            break;
        case props_ptr_load:
            gp[edx] = value;
            break;
        case prop_next_load:
            gp[eax] = sextend16(value);
            break;
        case self_active_load:
            set_low_byte(gp[eax], value);
            break;
        default:
            break;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    std::uint32_t local(std::uint32_t offset) const { return this->gp[esp] + offset; }

    void save_ebx_ebp() {
        this->push(0x20a6e6u, this->gp[ebx]);
        this->push(0x20a6e7u, this->gp[ebp]);
    }

    void save_esi_edi() {
        this->push(0x20a6ebu, this->gp[esi]);
        this->push(0x20a6ecu, this->gp[edi]);
    }

    std::uint32_t scale_clump_offset(std::uint32_t handle) {
        auto &gp = this->gp;
        gp[edi] = this->flags.logic(handle & 0xffffu, 4);
        gp[edi] = this->flags.product(gp[edi], logic::clump_stride);
        return gp[edi];
    }

    std::uint32_t finish_init_clump(std::uint32_t data, std::uint32_t offset) {
        auto &gp = this->gp;
        gp[ebp] = this->flags.plus(data, offset, 4);
        set_low_byte(gp[ebx], this->flags.logic((gp[ebx] & 0xffu) ^ (gp[ebx] & 0xffu), 1));
        return gp[ebp];
    }

    bool has_child_clump(std::uint32_t child) {
        this->flags.minus(child, logic::invalid_handle, 4);
        if (this->flags.zf) {
            this->reached(Branch::no_child_clumps);
            return false;
        }
        this->reached(Branch::enter_child_clumps);
        return true;
    }

    void recurse_child_clump(std::uint32_t child) {
        this->push(0x20a707u, child);
        this->call(0x20a708u, 0x20a70du, 0x20a6e0u, recurse_child);
    }

    std::uint32_t copy_child_to_eax(std::uint32_t child) {
        this->gp[eax] = child;
        return child;
    }

    std::uint32_t scale_child_offset(std::uint32_t child_handle) {
        auto &gp = this->gp;
        gp[eax] = this->flags.logic(child_handle & 0xffffu, 4);
        gp[eax] = this->flags.product(gp[eax], logic::clump_stride);
        return gp[eax];
    }

    std::uint32_t add_child_base(std::uint32_t offset, std::uint32_t data) {
        this->gp[eax] = this->flags.plus(offset, data, 4);
        return this->gp[eax];
    }

    void merge_child_active(std::uint32_t child_active) {
        set_low_byte(this->gp[ebx], this->flags.logic((this->gp[ebx] & 0xffu) | (child_active & 0xffu), 1));
    }

    bool more_child_clumps(std::uint32_t next_child) {
        this->flags.minus(next_child, logic::invalid_handle, 4);
        if (!this->flags.zf) {
            this->reached(Branch::child_clump_continue);
            return true;
        }
        this->reached(Branch::child_clump_done);
        return false;
    }

    bool has_props(std::uint32_t first_prop) {
        this->flags.minus(first_prop, logic::invalid_handle, 4);
        if (this->flags.zf) {
            this->reached(Branch::no_props);
            return false;
        }
        this->reached(Branch::enter_props);
        return true;
    }

    std::uint32_t compute_prop_ptr(std::uint32_t prop_handle, std::uint32_t props_data) {
        auto &gp = this->gp;
        gp[eax] = this->flags.logic(prop_handle & 0xffffu, 4);
        gp[eax] = this->flags.product(gp[eax], logic::prop_stride);
        gp[eax] = this->flags.plus(gp[eax], props_data, 4);
        gp[edx] = this->flags.logic(0u, 4);
        return gp[eax];
    }

    std::uint32_t sextend_next_prop(std::uint32_t) const { return this->gp[eax]; }

    void merge_prop_active(std::uint32_t) {
        auto &gp = this->gp;
        gp[edx] = this->flags.right(gp[edx], logic::prop_active_bit_shift, 4, false);
        set_low_byte(gp[edx], this->flags.logic((gp[edx] & 0xffu) & logic::prop_active_bit_mask, 1));
        set_low_byte(gp[ebx], this->flags.logic((gp[ebx] & 0xffu) | (gp[edx] & 0xffu), 1));
    }

    bool more_props(std::uint32_t next_prop) {
        this->flags.minus(next_prop, logic::invalid_handle, 4);
        if (!this->flags.zf) {
            this->reached(Branch::prop_continue);
            return true;
        }
        this->reached(Branch::prop_done);
        return false;
    }

    bool any_active_found() {
        this->flags.logic(this->gp[ebx] & 0xffu, 1);
        if (this->flags.zf) {
            this->reached(Branch::none_active_skip);
            return false;
        }
        this->reached(Branch::any_active_check_self);
        return true;
    }

    bool self_not_yet_active(std::uint32_t cur_active) {
        this->flags.logic(cur_active & 0xffu, 1);
        if (!this->flags.zf) {
            this->reached(Branch::already_active_skip);
            return false;
        }
        this->reached(Branch::mark_self_active);
        return true;
    }

    void finish() {
        auto &gp = this->gp;
        gp[edi] = this->pop(0x20a777u);
        gp[esi] = this->pop(0x20a778u);
        gp[ebp] = this->pop(0x20a779u);
        gp[ebx] = this->pop(0x20a77au);
        this->ret(0x20a77bu, 4u);
        this->publish(0x20a77bu);
    }

    void run() {
        Memory<Adapter> memory{*this};
        logic::propagate_clump_active_flag(memory, *this);
    }
};

template<class State, class Reference, class Recurse>
bool bridge(State &s, Reference reference, Recurse recurse_child) {
    return run_owner(s, 0x20a6e0u, 0x20a77bu, reference_mode(), verify_mode(), coverage(), summary(),
        reference, [&](State &v, std::uint32_t *cursor, Trace<State> *trace) {
            return Adapter<State, Recurse>{v, cursor, trace, recurse_child};
        });
}

} // namespace halo2::native_ai_clump_active_flag_propagate_detail
