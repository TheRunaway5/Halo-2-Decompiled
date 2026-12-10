#pragma once
// Native TU1.5 unit cinematic state reset (111940).
// Resets a unit's cinematic block (+0x33E): invokes 0x111720, clears fields
// +0x00..+0x23 and invalidates +0x28, resolves two default model node indices
// (0x080001A2, 0x090001A3) via 0x1708F0 into +0x7C/+0x7E, invalidates animation
// slots (+0x74/+0x78) when present, invokes 0x111000/0x1102A0/0x115F50, and
// invalidates cinematic handles +0x94/+0x98.
#include <cstddef>
#include <cstdint>

namespace halo2::native_unit_cinematic_reset {

inline constexpr std::uint32_t objects_datum_array_global = 0x4ecbd0u;
inline constexpr std::uint32_t tag_instances_global = 0x4f0414u;
inline constexpr std::uint32_t reset_substate_target = 0x111720u;
inline constexpr std::uint32_t find_model_node_target = 0x1708f0u;
inline constexpr std::uint32_t reset_emotion_target = 0x111000u;
inline constexpr std::uint32_t reset_gaze_target = 0x1102a0u;
inline constexpr std::uint32_t reset_dialogue_target = 0x115f50u;
inline constexpr std::uint32_t node_string_id_a = 0x080001a2u;
inline constexpr std::uint32_t node_string_id_b = 0x090001a3u;
inline constexpr std::uint32_t invalid_datum = 0xffffffffu;

struct DatumArrayLayout {
    std::byte pad_00[0x44u];
    std::uint32_t data; // +0x44
};
static_assert(offsetof(DatumArrayLayout, data) == 0x44u);

struct ObjectHeaderEntryLayout {
    std::byte pad_00[0x08u];
    std::uint32_t object_ptr; // +0x08
};
static_assert(offsetof(ObjectHeaderEntryLayout, object_ptr) == 0x08u);
static_assert(sizeof(ObjectHeaderEntryLayout) == 0x0cu);

struct TagInstanceEntryLayout {
    std::byte pad_00[0x08u];
    std::uint32_t definition_ptr; // +0x08
    std::uint32_t pad_0c;
};
static_assert(offsetof(TagInstanceEntryLayout, definition_ptr) == 0x08u);
static_assert(sizeof(TagInstanceEntryLayout) == 0x10u);

struct ObjectDefinitionLayout {
    std::byte pad_00[0x38u];
    std::uint32_t model_tag_datum; // +0x38
};
static_assert(offsetof(ObjectDefinitionLayout, model_tag_datum) == 0x38u);

struct ObjectUnitLayout {
    std::uint32_t tag_datum;       // +0x00
    std::byte pad_04[0x126u];
    std::int16_t animation_offset; // +0x12A
    std::byte pad_12c[0x212u];
    std::int16_t cinematic_offset; // +0x33E
};
static_assert(offsetof(ObjectUnitLayout, tag_datum) == 0x00u);
static_assert(offsetof(ObjectUnitLayout, animation_offset) == 0x12au);
static_assert(offsetof(ObjectUnitLayout, cinematic_offset) == 0x33eu);

struct UnitAnimationBlockLayout {
    std::byte pad_00[0x74u];
    std::uint32_t slot_74; // +0x74
    std::uint32_t slot_78; // +0x78
};
static_assert(offsetof(UnitAnimationBlockLayout, slot_74) == 0x74u);
static_assert(offsetof(UnitAnimationBlockLayout, slot_78) == 0x78u);

struct UnitCinematicBlockLayout {
    std::uint16_t flags;         // +0x00
    std::uint8_t state_byte_2;   // +0x02
    std::uint8_t state_byte_3;   // +0x03
    std::uint32_t block_a[4];    // +0x04..+0x13
    std::uint32_t block_b[4];    // +0x14..+0x23
    std::byte pad_24[0x04u];
    std::uint32_t handle_28;     // +0x28
    std::byte pad_2c[0x50u];
    std::uint16_t node_index_a;  // +0x7C
    std::uint16_t node_index_b;  // +0x7E
    std::byte pad_80[0x14u];
    std::uint32_t handle_94;     // +0x94
    std::uint32_t handle_98;     // +0x98
};
static_assert(offsetof(UnitCinematicBlockLayout, flags) == 0x00u);
static_assert(offsetof(UnitCinematicBlockLayout, state_byte_2) == 0x02u);
static_assert(offsetof(UnitCinematicBlockLayout, state_byte_3) == 0x03u);
static_assert(offsetof(UnitCinematicBlockLayout, block_a) == 0x04u);
static_assert(offsetof(UnitCinematicBlockLayout, block_b) == 0x14u);
static_assert(offsetof(UnitCinematicBlockLayout, handle_28) == 0x28u);
static_assert(offsetof(UnitCinematicBlockLayout, node_index_a) == 0x7cu);
static_assert(offsetof(UnitCinematicBlockLayout, node_index_b) == 0x7eu);
static_assert(offsetof(UnitCinematicBlockLayout, handle_94) == 0x94u);
static_assert(offsetof(UnitCinematicBlockLayout, handle_98) == 0x98u);

inline std::uint32_t widen16(std::uint32_t raw) {
    return static_cast<std::uint32_t>(static_cast<std::int32_t>(static_cast<std::int16_t>(raw & 0xffffu)));
}
inline std::uint32_t at(std::uint32_t base, std::uint32_t offset) { return base + offset; }

struct unit_cinematic_reset {
    enum class Access : unsigned {
        unit_datum_arg,
        objects_array_ptr,
        objects_data_ptr,
        object_record_ptr,
        cinematic_offset_read,
        handle_28_write,
        flags_write,
        block_a_0_write,
        block_a_1_write,
        block_a_2_write,
        block_a_3_write,
        block_b_0_write,
        block_b_1_write,
        block_b_2_write,
        block_b_3_write,
        tag_instances_ptr,
        state_byte_2_write,
        state_byte_3_write,
        obj_tag_datum_read,
        obj_def_ptr_read,
        model_tag_a_read,
        node_index_a_write,
        model_tag_b_read,
        node_index_b_write,
        anim_offset_read,
        anim_slot_74_write,
        anim_slot_78_write,
        unit_datum_reload,
        handle_94_write,
        handle_98_write,
    };

    enum class Outcome : unsigned {
        reset_with_animation_block,
        reset_without_animation_block,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame) {
        using enum Access;

        const std::uint32_t unit_datum = memory.load32(unit_datum_arg, frame.unit_arg_entry_addr());
        const std::uint32_t obj_arr = memory.load32(objects_array_ptr, objects_datum_array_global);
        const std::uint32_t obj_data = memory.load32(
            objects_data_ptr, at(obj_arr, offsetof(DatumArrayLayout, data)));
        frame.push_ebx();
        const std::uint32_t triple = frame.compute_obj_triple(unit_datum);
        const std::uint32_t obj = memory.load32(
            object_record_ptr, obj_data + triple * 4u + offsetof(ObjectHeaderEntryLayout, object_ptr));
        frame.push_ebp_esi();
        const std::uint32_t cin_off = widen16(
            memory.load16(cinematic_offset_read, at(obj, offsetof(ObjectUnitLayout, cinematic_offset))));
        frame.push_edi();
        const std::uint32_t cin = frame.add_cinematic_base(unit_datum, cin_off, obj);
        frame.call_reset_substate();

        memory.store32(handle_28_write, at(cin, offsetof(UnitCinematicBlockLayout, handle_28)), invalid_datum);
        frame.zero_ecx_eax();
        memory.store16(flags_write, at(cin, offsetof(UnitCinematicBlockLayout, flags)), 0u);

        const std::uint32_t block_a = frame.set_edx_block(at(cin, offsetof(UnitCinematicBlockLayout, block_a)));
        memory.store32(block_a_0_write, block_a + 0x0u, 0u);
        memory.store32(block_a_1_write, block_a + 0x4u, 0u);
        memory.store32(block_a_2_write, block_a + 0x8u, 0u);
        memory.store32(block_a_3_write, block_a + 0xcu, 0u);

        const std::uint32_t block_b = frame.set_edx_block(at(cin, offsetof(UnitCinematicBlockLayout, block_b)));
        memory.store32(block_b_0_write, block_b + 0x0u, 0u);
        memory.store32(block_b_1_write, block_b + 0x4u, 0u);
        memory.store32(block_b_2_write, block_b + 0x8u, 0u);
        memory.store32(block_b_3_write, block_b + 0xcu, 0u);

        const std::uint32_t tags = memory.load32(tag_instances_ptr, tag_instances_global);
        memory.store8(state_byte_2_write, at(cin, offsetof(UnitCinematicBlockLayout, state_byte_2)), 0u);
        memory.store8(state_byte_3_write, at(cin, offsetof(UnitCinematicBlockLayout, state_byte_3)), 0u);

        const std::uint32_t obj_tag = memory.load32(obj_tag_datum_read, at(obj, offsetof(ObjectUnitLayout, tag_datum)));
        const std::uint32_t tag_off = frame.compute_tag_offset(obj_tag);
        const std::uint32_t obj_def = memory.load32(
            obj_def_ptr_read, tags + tag_off + offsetof(TagInstanceEntryLayout, definition_ptr));

        (void)memory.load32(model_tag_a_read, at(obj_def, offsetof(ObjectDefinitionLayout, model_tag_datum)));
        const std::uint32_t node_a = frame.call_find_node_a();
        memory.store16(node_index_a_write, at(cin, offsetof(UnitCinematicBlockLayout, node_index_a)), node_a & 0xffffu);

        (void)memory.load32(model_tag_b_read, at(obj_def, offsetof(ObjectDefinitionLayout, model_tag_datum)));
        const std::uint32_t node_b = frame.call_find_node_b();
        memory.store16(node_index_b_write, at(cin, offsetof(UnitCinematicBlockLayout, node_index_b)), node_b & 0xffffu);

        const std::uint32_t anim_off = widen16(
            memory.load16(anim_offset_read, at(obj, offsetof(ObjectUnitLayout, animation_offset))));
        const std::uint32_t anim_ptr = frame.add_anim_base(anim_off, obj);
        const bool has_anim = frame.anim_nonnull();
        frame.set_ebx_invalid();
        if (has_anim) {
            memory.store32(anim_slot_74_write, at(anim_ptr, offsetof(UnitAnimationBlockLayout, slot_74)), invalid_datum);
            memory.store32(anim_slot_78_write, at(anim_ptr, offsetof(UnitAnimationBlockLayout, slot_78)), invalid_datum);
        }

        const std::uint32_t reloaded_unit = memory.load32(unit_datum_reload, frame.unit_arg_saved_addr());
        frame.call_reset_children(reloaded_unit);
        frame.pop_edi();
        memory.store32(handle_94_write, at(cin, offsetof(UnitCinematicBlockLayout, handle_94)), invalid_datum);
        memory.store32(handle_98_write, at(cin, offsetof(UnitCinematicBlockLayout, handle_98)), invalid_datum);
        frame.finish();
        return has_anim ? Outcome::reset_with_animation_block : Outcome::reset_without_animation_block;
    }
};

} // namespace halo2::native_unit_cinematic_reset
