#pragma once
// Native TU1.5 Havok contact effect lookup/spawn/update (20FBB0).
// Resolves an object handle to its Havok physics state, looks up an existing
// contact effect (1DD710), allocates and attaches one when absent and permitted
// by the budget (230F60, 20FCB0, 1DD7B0, 22CEA0, 20D940), increments its active
// counter, and updates it when the descriptor requests an update (230E40).
#include <cstdint>

namespace halo2::native_havok_contact_effect {

inline constexpr std::uint32_t objects_global = 0x4ecbd0u;
inline constexpr std::uint32_t physics_states_global = 0x52be5cu;
inline constexpr std::uint32_t contact_effects_global = 0x52d68cu;
inline constexpr std::uint32_t none = 0xffffffffu;
inline constexpr std::uint32_t handle_mask = 0xffffu;

namespace datum_array {
inline constexpr std::uint32_t data = 0x44u;
} // namespace datum_array

namespace object_field {
inline constexpr std::uint32_t physics_handle = 0xb4u;
} // namespace object_field

namespace desc_field {
inline constexpr std::uint32_t energy_input = 0x1cu;
inline constexpr std::uint32_t effect_kind = 0x34u;
inline constexpr std::uint32_t skip_update = 0x38u;
} // namespace desc_field

namespace effect_field {
inline constexpr std::uint32_t active_count = 0x08u;
} // namespace effect_field

enum class Access {
    arg_object_ptr,
    object_handle,
    objects_table,
    objects_data,
    object_entry,
    object_physics_handle,
    physics_states_table,
    arg_descriptor,
    physics_states_data,
    alloc_effect_kind,
    alloc_skip_flag,
    spill_energy,
    reload_arg_object_ptr,
    reload_energy,
    alloc_effects_table,
    alloc_effects_data,
    effect_count_read,
    effect_count_write,
    check_skip_flag,
    update_arg5,
    update_arg4,
    update_effects_table,
    update_effects_data,
    update_arg3,
    count,
};

struct Kept {
    std::uint32_t descriptor{};
    std::uint32_t physics_state{};
    std::uint32_t effect_handle{};
    std::uint32_t effect_entry{};
};

template<class Memory, class Frame>
Kept resolve_contact(Memory &memory, Frame &frame) {
    using enum Access;
    const auto obj_ptr_arg = memory.load32(arg_object_ptr, frame.slot(0x04u));
    const auto obj_handle = memory.load32(object_handle, obj_ptr_arg);
    const auto objects = memory.load32(objects_table, objects_global);
    const auto obj_index = frame.object_header_offset(obj_handle);
    const auto obj_data = memory.load32(objects_data, objects + datum_array::data);
    const auto obj = memory.load32(object_entry, obj_data + obj_index * 4u + 8u);
    const auto phys_handle = memory.load32(object_physics_handle, obj + object_field::physics_handle);
    const auto phys_table = memory.load32(physics_states_table, physics_states_global);

    frame.save_outer_regs();
    Kept kept{};
    kept.descriptor = memory.load32(arg_descriptor, frame.slot(0x10u));
    frame.save_esi();
    const auto phys_data = memory.load32(physics_states_data, phys_table + datum_array::data);
    frame.save_edi();
    kept.physics_state = frame.physics_state_address(phys_handle, phys_data);
    return kept;
}

template<class Memory, class Frame>
void visit_contacts(Memory &memory, Frame &frame, Kept &kept, std::uint32_t kind, std::uint32_t flag) {
    if constexpr (requires { frame.try_visit(kind,flag,kept); }) {
        if (frame.try_visit(kind,flag,kept)) return;
    }
    frame.push_alloc_flag(flag);
    (void)memory.load32(Access::reload_arg_object_ptr, frame.slot(0x18u));
    frame.configure_effect(kind, kept);
}

template<class Memory, class Frame>
void update_resolved(Memory &memory, Frame &frame, Kept kept) {
    using enum Access;
    kept.effect_handle = frame.find_existing(kept);
    if (frame.is_missing_effect(kept.effect_handle)) {
        const auto energy = frame.evaluate_energy(kept);
        const auto kind = memory.load32(alloc_effect_kind, kept.descriptor + desc_field::effect_kind);
        frame.clear_eax();
        const auto flag = memory.load8(alloc_skip_flag, kept.descriptor + desc_field::skip_update);
        memory.store32(spill_energy, frame.slot(0x18u), energy);
        visit_contacts(memory,frame,kept,kind,flag);
        frame.reload_energy_xmm0(memory.load32(reload_energy, frame.slot(0x18u)));

        if (!frame.admit_budget(kept)) {
            frame.finish(kept.effect_handle);
            return;
        }
        kept.effect_handle = frame.allocate_effect(kept);
        const auto effects = memory.load32(alloc_effects_table, contact_effects_global);
        const auto slot_index = frame.effect_slot_scaled(kept.effect_handle);
        const auto effects_data = memory.load32(alloc_effects_data, effects + datum_array::data);
        kept.effect_entry = frame.effect_entry_address(slot_index, effects_data);
        frame.attach_effect(kept);

        const auto count_addr = kept.effect_entry + effect_field::active_count;
        const auto count = memory.load16(effect_count_read, count_addr);
        memory.store16(effect_count_write, count_addr, frame.increment_active_count(count));
        if (!frame.allocation_succeeded(kept.effect_handle)) {
            frame.finish(kept.effect_handle);
            return;
        }
    }

    const auto skip = memory.load8(check_skip_flag, kept.descriptor + desc_field::skip_update);
    if (frame.should_update(skip)) {
        const auto arg5 = memory.load32(update_arg5, frame.slot(0x24u));
        const auto arg4 = memory.load32(update_arg4, frame.slot(0x20u));
        const auto effects = memory.load32(update_effects_table, contact_effects_global);
        frame.push_update_args(arg5, kept.effect_handle, arg4);
        const auto effects_data = memory.load32(update_effects_data, effects + datum_array::data);
        frame.compute_update_entry(effects_data);
        (void)memory.load32(update_arg3, frame.slot(0x24u));
        frame.run_update(kept);
    }
    frame.finish(kept.effect_handle);
}

template<class Memory, class Frame>
void update_contact_effect(Memory &memory, Frame &frame) {
    update_resolved(memory, frame, resolve_contact(memory, frame));
}

} // namespace halo2::native_havok_contact_effect
