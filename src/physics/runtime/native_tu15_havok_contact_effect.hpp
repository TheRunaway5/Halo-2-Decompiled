#pragma once
// Boundary adapter for Havok contact effect update, 20FBB0
// (native_tu15_havok_contact_effect_systems.hpp).
// Five stack arguments (RET 20); returns the contact effect handle in EAX.
// Dispatches 1DD710, 230F60, 20FCB0, 1DD7B0, 22CEA0, 20D940 and directly calls
// 230E40 (RET 8).
// HALO2_REFERENCE_HAVOK_CONTACT_EFFECT=1 restores the translated body.
// HALO2_VERIFY_HAVOK_CONTACT_EFFECT=1 verifies native execution against it.
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "physics/runtime/native_tu15_havok_contact_effect_systems.hpp"
#include <iterator>

namespace halo2::native_havok_contact_effect_detail {

using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::run_owner;
using native_small_queries_detail::VerifySummary;
namespace logic = halo2::native_havok_contact_effect;
namespace fp_math = halo2::physics_step_detail;
using Access = logic::Access;
using Kept = logic::Kept;

inline bool reference_mode() {
    static const bool value = flag("HALO2_REFERENCE_HAVOK_CONTACT_EFFECT");
    return value;
}
inline bool verify_mode() {
    static const bool value = flag("HALO2_VERIFY_HAVOK_CONTACT_EFFECT");
    return value;
}

enum Branch : unsigned {
    existing_effect,
    budget_rejected,
    allocation_failed,
    allocated,
    update_skipped,
    updated,
    branch_count,
};

inline std::atomic<std::uint64_t> &coverage() {
    static std::atomic<std::uint64_t> value{0};
    return value;
}
inline VerifySummary &summary() {
    static VerifySummary value{"Havok contact effect"};
    return value;
}

inline constexpr std::uint32_t sites[]{
    0x20fbb0u, 0x20fbb4u, 0x20fbb6u, 0x20fbc4u, 0x20fbc7u, 0x20fbcbu,
    0x20fbd1u, 0x20fbd9u, 0x20fbdeu, 0x20fc0bu, 0x20fc10u, 0x20fc13u,
    0x20fc1au, 0x20fc24u, 0x20fc3eu, 0x20fc4eu, 0x20fc5eu, 0x20fc5eu,
    0x20fc67u, 0x20fc6eu, 0x20fc72u, 0x20fc76u, 0x20fc85u, 0x20fc90u,
};
static_assert(std::size(sites) == unsigned(Access::count));

template<class State, class Dispatch, class Update>
struct Adapter : Port<State> {
    Dispatch &dispatch;
    Update &update_child;

    Adapter(State &state, std::uint32_t *cursor, Trace<State> *trace,
            Dispatch &dispatch_child, Update &update_fn)
        : Port<State>(state, cursor, trace, {}),
          dispatch(dispatch_child), update_child(update_fn) {}

    std::uint32_t instruction(Access access, std::uint32_t) const { return sites[unsigned(access)]; }

    void loaded(Access access, std::uint32_t, std::uint32_t value) {
        auto &gp = this->gp;
        using enum Access;
        switch (access) {
        case arg_object_ptr:
        case object_handle:
        case objects_data:
        case object_physics_handle:
        case reload_arg_object_ptr:
        case alloc_effects_data:
        case update_arg5: gp[eax] = value; break;
        case objects_table:
        case physics_states_table:
        case alloc_effects_table:
        case update_effects_table: gp[edx] = value; break;
        case object_entry:
        case alloc_effect_kind:
        case update_arg4:
        case update_effects_data:
        case update_arg3: gp[ecx] = value; break;
        case arg_descriptor: gp[ebp] = value; break;
        case physics_states_data: gp[esi] = value; break;
        case alloc_skip_flag:
        case check_skip_flag: set_low_byte(gp[eax], value); break;
        default: break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    std::uint32_t slot(std::uint32_t offset) const { return this->gp[esp] + offset; }

    void refresh(Kept &kept) {
        auto &gp = this->gp;
        kept.descriptor = gp[ebp];
        kept.physics_state = gp[edi];
        kept.effect_handle = gp[esi];
        kept.effect_entry = gp[ebx];
    }

    void routed(std::uint32_t pc, std::uint32_t target, Kept &kept) {
        auto route = [&](State &v, std::uint32_t t, std::uint32_t site) { dispatch(v, t, site); };
        this->call_routed(route, pc, pc + 5u, target);
        refresh(kept);
    }

    std::uint32_t object_header_offset(std::uint32_t handle) {
        auto &gp = this->gp;
        gp[eax] = this->flags.logic(handle & logic::handle_mask, 4);
        return gp[ecx] = 3u * gp[eax];
    }

    void save_outer_regs() {
        this->push(0x20fbd7u, this->gp[ebx]);
        this->push(0x20fbd8u, this->gp[ebp]);
    }
    void save_esi() { this->push(0x20fbddu, this->gp[esi]); }
    void save_edi() { this->push(0x20fbe1u, this->gp[edi]); }

    std::uint32_t physics_state_address(std::uint32_t handle, std::uint32_t data) {
        auto &gp = this->gp;
        gp[eax] = this->flags.logic(handle & logic::handle_mask, 4);
        gp[edi] = 5u * gp[eax];
        gp[edi] = this->flags.shift(gp[edi], 5u, 4);
        return gp[edi] = this->flags.plus(gp[edi], data, 4);
    }

    std::uint32_t find_existing(Kept &kept) {
        auto &gp = this->gp;
        this->push(0x20fbefu, 0u);
        gp[ecx] = kept.descriptor;
        gp[eax] = kept.physics_state;
        routed(0x20fbf5u, 0x1dd710u, kept);
        return kept.effect_handle = gp[esi] = gp[eax];
    }

    bool is_missing_effect(std::uint32_t handle) {
        this->flags.minus(handle, logic::none, 4);
        if (!this->flags.zf) {
            this->reached(existing_effect);
            return false;
        }
        return true;
    }

    std::uint32_t evaluate_energy(Kept &kept) {
        auto &gp = this->gp;
        this->push(0x20fc01u, 1u);
        gp[ebx] = kept.descriptor + logic::desc_field::energy_input;
        routed(0x20fc06u, 0x230f60u, kept);
        return fp_math::u(_mm_cvtss_f32(this->s.xmm[0]));
    }

    void clear_eax() { this->gp[eax] = this->flags.logic(0u, 4); }
    void push_alloc_flag(std::uint32_t) { this->push(0x20fc19u, this->gp[eax]); }

    void configure_effect(std::uint32_t kind, Kept &kept) {
        this->push(0x20fc1eu, kind);
        routed(0x20fc1fu, 0x20fcb0u, kept);
    }

    void reload_energy_xmm0(std::uint32_t bits) {
        this->s.xmm[0] = _mm_set_ss(fp_math::f(bits));
    }

    bool admit_budget(Kept &kept) {
        auto &gp = this->gp;
        this->push(0x20fc2au, kept.physics_state);
        gp[ecx] = this->flags.logic(gp[ecx] | kept.effect_handle, 4);
        routed(0x20fc2du, 0x1dd7b0u, kept);
        this->test8(gp[eax]);
        if (this->flags.zf) {
            this->reached(budget_rejected);
            return false;
        }
        return true;
    }

    std::uint32_t allocate_effect(Kept &kept) {
        this->push(0x20fc36u, 1u);
        this->push(0x20fc38u, kept.descriptor);
        routed(0x20fc39u, 0x22cea0u, kept);
        return kept.effect_handle = this->gp[eax];
    }

    std::uint32_t effect_slot_scaled(std::uint32_t handle) {
        auto &gp = this->gp;
        gp[esi] = handle;
        gp[eax] = this->flags.logic(handle & logic::handle_mask, 4);
        return gp[ebx] = 5u * gp[eax];
    }

    std::uint32_t effect_entry_address(std::uint32_t scaled, std::uint32_t data) {
        auto &gp = this->gp;
        gp[ebx] = this->flags.shift(scaled, 5u, 4);
        return gp[ebx] = this->flags.plus(gp[ebx], data, 4);
    }

    void attach_effect(Kept &kept) {
        auto &gp = this->gp;
        this->push(0x20fc56u, kept.effect_handle);
        gp[eax] = kept.physics_state;
        routed(0x20fc59u, 0x20d940u, kept);
    }

    std::uint32_t increment_active_count(std::uint32_t value) {
        return this->flags.increment(value, 2, false);
    }

    bool allocation_succeeded(std::uint32_t handle) {
        this->flags.minus(handle, logic::none, 4);
        const bool ok = !this->flags.zf;
        this->reached(ok ? allocated : allocation_failed);
        return ok;
    }

    bool should_update(std::uint32_t skip_flag) {
        this->test8(skip_flag);
        const bool run = this->flags.zf;
        this->reached(run ? updated : update_skipped);
        return run;
    }

    void push_update_args(std::uint32_t arg5, std::uint32_t handle, std::uint32_t arg4) {
        auto &gp = this->gp;
        this->push(0x20fc7cu, arg5);
        gp[eax] = this->flags.logic(handle & logic::handle_mask, 4);
        this->push(0x20fc84u, arg4);
    }

    void compute_update_entry(std::uint32_t data) {
        auto &gp = this->gp;
        gp[eax] = 5u * gp[eax];
        gp[eax] = this->flags.shift(gp[eax], 5u, 4);
        gp[eax] = this->flags.plus(gp[eax], data, 4);
    }

    void run_update(Kept &kept) {
        this->gp[edx] = kept.descriptor;
        this->call(0x20fc96u, 0x20fc9bu, 0x230e40u, [&](State &v) { update_child(v); });
        refresh(kept);
    }

    void finish(std::uint32_t effect_handle) {
        auto &gp = this->gp;
        gp[edi] = this->pop(0x20fc9bu);
        gp[eax] = effect_handle;
        gp[esi] = this->pop(0x20fc9eu);
        gp[ebp] = this->pop(0x20fc9fu);
        gp[ebx] = this->pop(0x20fca0u);
        this->ret(0x20fca1u, 20u);
        this->publish(0x20fca1u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        logic::update_contact_effect(memory, *this);
    }
};

template<class State, class Reference, class Dispatch, class Update>
bool bridge(State &state, Reference reference, Dispatch dispatch, Update update_fn) {
    return run_owner(state, 0x20fbb0u, 0x20fca1u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *cursor, Trace<State> *trace) {
            return Adapter<State, Dispatch, Update>{v, cursor, trace, dispatch, update_fn};
        });
}

} // namespace halo2::native_havok_contact_effect_detail
