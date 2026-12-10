#pragma once
// Native TU1.5 object material index lookup, entered at 18B4C0
// (source_object_material_tu15_generated.cpp): resolves the global material
// index for an object datum (EAX) into an out_material_ptr ([ESP+4], RET 4).
// Queries bcdf0 (unit type check); if a unit has a non-default shield or body
// material index (+0x282/+0x280 gated by object flag bit 2 at +0x10A), returns
// that. Otherwise looks up the object's model tag (+0x38) and reads the first
// material index (+0xCE of material block +0x64) if material_count (+0x60) != 0,
// else falls back to the default material global (0x48A0B0).
//
//   object_material_lookup::resolve   18B4C0(EAX = object_datum, [ESP+4] = out_ptr) -> EAX = out_ptr
#include "physics/runtime/native_tu15_object_tick_systems.hpp"
#include <cstddef>
#include <cstdint>

namespace halo2::native_object_material_lookup {
using native_object_update::at;

inline constexpr std::uint32_t object_headers_global = 0x4ecbd0u;
inline constexpr std::uint32_t object_headers_data_offset = 0x44u;
inline constexpr std::uint32_t object_header_ptr_offset = 0x8u;
inline constexpr std::uint32_t tag_instances_global = 0x4f0414u;
inline constexpr std::uint32_t tag_instance_def_offset = 0x8u;
inline constexpr std::uint32_t default_material_global = 0x48a0b0u;
inline constexpr std::uint32_t invalid_datum = 0xffffffffu;
inline constexpr std::uint32_t unit_query_type_mask = 0x1u;

struct ObjectInstanceLayout {
    std::uint32_t definition_datum;
    std::uint8_t pad0[0x106u];
    std::uint8_t shield_flags_byte;
};
static_assert(offsetof(ObjectInstanceLayout, definition_datum) == 0x0u);
static_assert(offsetof(ObjectInstanceLayout, shield_flags_byte) == 0x10au);

struct ObjectDefinitionLayout {
    std::uint8_t pad0[0x38u];
    std::uint32_t model_datum;
    std::uint8_t pad1[0x244u];
    std::uint16_t body_material_index;
    std::uint16_t shield_material_index;
};
static_assert(offsetof(ObjectDefinitionLayout, model_datum) == 0x38u);
static_assert(offsetof(ObjectDefinitionLayout, body_material_index) == 0x280u);
static_assert(offsetof(ObjectDefinitionLayout, shield_material_index) == 0x282u);

struct ModelDefinitionLayout {
    std::uint8_t pad0[0x60u];
    std::uint32_t material_count;
    std::uint32_t material_block_ptr;
};
static_assert(offsetof(ModelDefinitionLayout, material_count) == 0x60u);
static_assert(offsetof(ModelDefinitionLayout, material_block_ptr) == 0x64u);

struct ModelMaterialEntryLayout {
    std::uint8_t pad0[0xceu];
    std::uint16_t global_material_index;
};
static_assert(offsetof(ModelMaterialEntryLayout, global_material_index) == 0xceu);

namespace object_material_lookup {
enum class Access {
    object_headers,
    object_headers_data,
    out_ptr_arg,
    object_ptr,
    definition_datum,
    tag_instances_obj,
    default_material_init,
    object_def_ptr,
    shield_flags_byte,
    shield_material_idx,
    body_material_idx,
    default_material_cmp,
    model_datum,
    tag_instances_model,
    model_def_ptr,
    material_count,
    material_block_ptr,
    first_material_idx,
    out_material_model,
    out_material_default,
};

enum class Outcome {
    unit_shield_material,
    unit_body_material,
    unit_default_no_model,
    non_unit_no_model,
    empty_model_default,
    model_first_material,
};

template<class Memory, class Frame>
Outcome resolve(Memory &memory, Frame &frame, std::uint32_t object_datum) {
    using enum Access;
    const std::uint32_t headers = memory.load32(object_headers, object_headers_global);
    const std::uint32_t data = memory.load32(object_headers_data, at(headers, object_headers_data_offset));
    frame.push_ebx_ebp();
    const std::uint32_t out_ptr = memory.load32(out_ptr_arg, frame.out_ptr_arg_addr());
    const std::uint32_t slot_off = frame.object_slot_offset(object_datum);
    frame.push_esi();
    const std::uint32_t obj = memory.load32(object_ptr, data + slot_off + object_header_ptr_offset);
    const std::uint32_t def_datum = memory.load32(definition_datum, at(obj, offsetof(ObjectInstanceLayout, definition_datum)));
    const std::uint32_t instances = memory.load32(tag_instances_obj, tag_instances_global);
    frame.push_edi();
    std::uint32_t mat = memory.load16(default_material_init, default_material_global);
    const std::uint32_t obj_def_off = frame.obj_tag_offset(def_datum);
    const std::uint32_t obj_def = memory.load32(object_def_ptr, instances + obj_def_off + tag_instance_def_offset);

    const std::uint32_t unit_ptr = frame.query_unit_object();
    bool unit_matched_default = false;
    if (unit_ptr != 0u) {
        const std::uint32_t flags = memory.load8(shield_flags_byte, at(obj, offsetof(ObjectInstanceLayout, shield_flags_byte)));
        const bool use_shield = frame.test_shield_flag(flags);
        if (use_shield) {
            mat = memory.load16(shield_material_idx, at(obj_def, offsetof(ObjectDefinitionLayout, shield_material_index)));
        } else {
            mat = memory.load16(body_material_idx, at(obj_def, offsetof(ObjectDefinitionLayout, body_material_index)));
        }
        const std::uint32_t def_mat = memory.load16(default_material_cmp, default_material_global);
        if ((mat & 0xffffu) != (def_mat & 0xffffu)) {
            memory.store16(out_material_default, out_ptr, mat);
            frame.epilogue_default();
            return use_shield ? Outcome::unit_shield_material : Outcome::unit_body_material;
        }
        unit_matched_default = true;
    }

    const std::uint32_t model = memory.load32(model_datum, at(obj_def, offsetof(ObjectDefinitionLayout, model_datum)));
    if (model == invalid_datum) {
        memory.store16(out_material_default, out_ptr, mat);
        frame.epilogue_default();
        return unit_matched_default ? Outcome::unit_default_no_model : Outcome::non_unit_no_model;
    }

    const std::uint32_t model_instances = memory.load32(tag_instances_model, tag_instances_global);
    const std::uint32_t model_off = frame.model_tag_offset(model);
    const std::uint32_t model_def = memory.load32(model_def_ptr, model_instances + model_off + tag_instance_def_offset);
    const std::uint32_t count = memory.load32(material_count, at(model_def, offsetof(ModelDefinitionLayout, material_count)));
    if (count == 0u) {
        memory.store16(out_material_default, out_ptr, mat);
        frame.epilogue_default();
        return Outcome::empty_model_default;
    }

    const std::uint32_t block = memory.load32(material_block_ptr, at(model_def, offsetof(ModelDefinitionLayout, material_block_ptr)));
    const std::uint32_t first_mat = memory.load16(first_material_idx, at(block, offsetof(ModelMaterialEntryLayout, global_material_index)));
    frame.pop_edi_before_model_store();
    memory.store16(out_material_model, out_ptr, first_mat);
    frame.epilogue_model();
    return Outcome::model_first_material;
}
} // namespace object_material_lookup
} // namespace halo2::native_object_material_lookup
