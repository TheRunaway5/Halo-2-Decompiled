#pragma once
// Native game logic for AI actor prop consider activate, 265620.
// Resolves actor EAX (0x5020C8, stride 0x888) and prop_ref ECX (0x50EEF0,
// stride 0x3C); when actor->active_prop_ref (+0x368) equals ECX, either
// deactivates (+0x35C = 0 and optionally invokes 0x213D30 for actor->unit_handle)
// when actor->deactivate_flag (+0x35E) is set, or sets +0x35C = 1 immediately
// when actor->substate (+0x35A) != 0 or actor->prop_kind (+0x358) is 1 or 4,
// or evaluates a probability roll via 0x1ECD00 / 0x25980 and compares against
// [def + 0x0C] via x87 FCOMIP to write 1 or 0 to actor->prop_active (+0x35C).
#include <cstddef>
#include <cstdint>

namespace halo2::native_ai_actor_prop_consider_activate {

inline constexpr std::uint32_t actors_table_ptr_global = 0x5020c8u;
inline constexpr std::uint32_t prop_refs_table_ptr_global = 0x50eef0u;
inline constexpr std::uint32_t random_seed_ptr_global = 0x4f3cd8u;

inline constexpr std::uint32_t datum_index_mask = 0xffffu;
inline constexpr std::uint32_t actor_entry_stride = 0x888u;
inline constexpr std::uint32_t prop_ref_stride = 0x3cu;
inline constexpr std::uint32_t invalid_handle = 0xffffffffu;

inline constexpr std::uint32_t vocalize_event_id = 0xaeu;
inline constexpr std::uint32_t vocalize_target = 0x213d30u;
inline constexpr std::uint32_t character_def_lookup_target = 0x1ecd00u;
inline constexpr std::uint32_t random_unit_float_target = 0x25980u;

struct DatumTableHeader {
    std::uint8_t pad_00[0x44];
    std::uint32_t data_base;
};
static_assert(offsetof(DatumTableHeader, data_base) == 0x44u);

struct PropRefEntry {
    std::uint8_t pad_00[0x20];
    std::uint32_t target_object_handle;
};
static_assert(offsetof(PropRefEntry, target_object_handle) == 0x20u);

struct ActorPropFields {
    std::uint8_t pad_000[0x18];
    std::uint32_t unit_handle;
    std::uint8_t pad_01c[0x38];
    std::uint32_t character_def_handle;
    std::uint8_t pad_058[0x300];
    std::uint16_t prop_kind;
    std::uint16_t prop_substate;
    std::uint8_t prop_active;
    std::uint8_t pad_35d;
    std::uint8_t prop_deactivate_flag;
    std::uint8_t pad_35f;
    std::uint32_t prop_object_handle;
    std::uint32_t prop_secondary_handle;
    std::uint32_t active_prop_ref;
};
static_assert(offsetof(ActorPropFields, unit_handle) == 0x18u);
static_assert(offsetof(ActorPropFields, character_def_handle) == 0x54u);
static_assert(offsetof(ActorPropFields, prop_kind) == 0x358u);
static_assert(offsetof(ActorPropFields, prop_substate) == 0x35au);
static_assert(offsetof(ActorPropFields, prop_active) == 0x35cu);
static_assert(offsetof(ActorPropFields, prop_deactivate_flag) == 0x35eu);
static_assert(offsetof(ActorPropFields, active_prop_ref) == 0x368u);

namespace ai_actor_prop_consider_activate {

enum class Access : unsigned {
    actors_table_read,
    prop_refs_table_read,
    prop_refs_data_read,
    actors_data_read,
    prop_ref_target_read,
    actor_active_ref_read,
    actor_deactivate_flag_read,
    actor_prop_active_clear,
    actors_data_reload_read,
    actor_unit_handle_read,
    actor_substate_read,
    actor_prop_kind_read,
    actor_char_def_read,
    random_seed_ptr_read,
    char_def_threshold_read,
    actor_prop_active_roll_one,
    actor_prop_active_roll_zero,
    actor_prop_active_force_one,
};

enum class Outcome : unsigned {
    ref_mismatch,
    deactivate_no_unit,
    deactivate_with_vocalize,
    force_activate,
    roll_activate_one,
    roll_activate_zero,
};

template<class Memory, class Frame>
Outcome run(Memory &memory, Frame &frame) {
    const std::uint32_t actors_table = memory.load32(Access::actors_table_read, actors_table_ptr_global);
    frame.save_ebx();
    const std::uint32_t refs_table = memory.load32(Access::prop_refs_table_read, prop_refs_table_ptr_global);
    const std::uint32_t refs_data = memory.load32(Access::prop_refs_data_read,
        refs_table + offsetof(DatumTableHeader, data_base));
    frame.save_esi();
    const std::uint32_t actors_data = memory.load32(Access::actors_data_read,
        actors_table + offsetof(DatumTableHeader, data_base));

    const auto offsets = frame.compute_offsets(datum_index_mask, actor_entry_stride, prop_ref_stride);
    (void)memory.load32(Access::prop_ref_target_read,
        refs_data + offsets.prop_ref_offset + offsetof(PropRefEntry, target_object_handle));
    const std::uint32_t active_ref = memory.load32(Access::actor_active_ref_read,
        actors_data + offsets.actor_offset + offsetof(ActorPropFields, active_prop_ref));

    const std::uint32_t actor = frame.add_actor_base(actors_data, offsets.actor_offset);
    if (!frame.compare_prop_ref_match(active_ref)) {
        frame.finish_common();
        return Outcome::ref_mismatch;
    }

    const std::uint32_t deact_flag = memory.load8(Access::actor_deactivate_flag_read,
        actor + offsetof(ActorPropFields, prop_deactivate_flag));
    if (frame.test_byte_nonzero(deact_flag)) {
        memory.store8(Access::actor_prop_active_clear, actor + offsetof(ActorPropFields, prop_active), 0u);
        const std::uint32_t actors_data2 = memory.load32(Access::actors_data_reload_read,
            actors_table + offsetof(DatumTableHeader, data_base));
        const std::uint32_t unit_handle = memory.load32(Access::actor_unit_handle_read,
            actors_data2 + offsets.actor_offset + offsetof(ActorPropFields, unit_handle));
        if (frame.compare_invalid(unit_handle, invalid_handle)) {
            frame.finish_common();
            return Outcome::deactivate_no_unit;
        }
        frame.call_vocalize_and_finish(unit_handle, vocalize_event_id, vocalize_target);
        return Outcome::deactivate_with_vocalize;
    }

    const std::uint32_t substate = memory.load16(Access::actor_substate_read,
        actor + offsetof(ActorPropFields, prop_substate));
    if (!frame.compare_word_equal(substate, 0u)) {
        memory.store8(Access::actor_prop_active_force_one, actor + offsetof(ActorPropFields, prop_active), 1u);
        frame.finish_common();
        return Outcome::force_activate;
    }

    const std::uint32_t kind = memory.load16(Access::actor_prop_kind_read,
        actor + offsetof(ActorPropFields, prop_kind));
    if (frame.compare_word_equal(kind, 1u) || frame.compare_word_equal(kind, 4u)) {
        memory.store8(Access::actor_prop_active_force_one, actor + offsetof(ActorPropFields, prop_active), 1u);
        frame.finish_common();
        return Outcome::force_activate;
    }

    (void)memory.load32(Access::actor_char_def_read, actor + offsetof(ActorPropFields, character_def_handle));
    frame.call_char_def_lookup(character_def_lookup_target);
    (void)memory.load32(Access::random_seed_ptr_read, random_seed_ptr_global);
    const std::uint32_t char_def_ptr = frame.save_char_def_and_call_random(random_unit_float_target);

    const std::uint32_t threshold_bits = memory.load32(Access::char_def_threshold_read, char_def_ptr + 0x0cu);
    if (frame.compare_roll_strictly_greater(threshold_bits)) {
        frame.prepare_roll_one_and_pop_edi();
        memory.store8(Access::actor_prop_active_roll_one,
            frame.actor_ptr() + offsetof(ActorPropFields, prop_active), 1u);
        frame.finish_after_roll_one();
        return Outcome::roll_activate_one;
    }
    frame.prepare_roll_zero_and_pop_edi();
    memory.store8(Access::actor_prop_active_roll_zero,
        frame.actor_ptr() + offsetof(ActorPropFields, prop_active), 0u);
    frame.finish_after_roll_zero();
    return Outcome::roll_activate_zero;
}

} // namespace ai_actor_prop_consider_activate
} // namespace halo2::native_ai_actor_prop_consider_activate
