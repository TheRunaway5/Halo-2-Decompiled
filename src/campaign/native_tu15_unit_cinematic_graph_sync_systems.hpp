#pragma once
// Native TU1.5 unit cinematic animation-graph sync (1118C0).
// Clears cinematic active flag byte (+3) on the unit's cinematic block, checks
// whether the unit's animation graph datum (+0x68) matches its model's graph
// datum (+0x14), and if mismatched dispatches 0x1D3380, resets +0x74/+0x78 to
// -1, and calls direct run_111940(unit_datum).
#include <cstddef>
#include <cstdint>

namespace halo2::native_unit_cinematic_graph_sync {

inline constexpr std::uint32_t objects_datum_array_global = 0x4ecbd0u;
inline constexpr std::uint32_t tag_instances_global = 0x4f0414u;
inline constexpr std::uint32_t anim_graph_init_target = 0x1d3380u;
inline constexpr std::uint32_t cinematic_reset_target = 0x111940u;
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

struct UnitObjectLayout {
    std::uint32_t definition_datum; // +0x00
    std::byte pad_04[0x126u];
    std::int16_t anim_sub_offset;   // +0x12a
    std::byte pad_12c[0x212u];
    std::int16_t cin_sub_offset;    // +0x33e
};
static_assert(offsetof(UnitObjectLayout, definition_datum) == 0x00u);
static_assert(offsetof(UnitObjectLayout, anim_sub_offset) == 0x12au);
static_assert(offsetof(UnitObjectLayout, cin_sub_offset) == 0x33eu);

struct ObjectDefLayout {
    std::byte pad_00[0x38u];
    std::uint32_t model_tag_datum; // +0x38
};
static_assert(offsetof(ObjectDefLayout, model_tag_datum) == 0x38u);

struct ModelDefLayout {
    std::byte pad_00[0x14u];
    std::uint32_t anim_graph_datum; // +0x14
};
static_assert(offsetof(ModelDefLayout, anim_graph_datum) == 0x14u);

struct AnimSubLayout {
    std::byte pad_00[0x68u];
    std::uint32_t graph_datum; // +0x68
    std::byte pad_6c[0x08u];
    std::uint32_t slot_74;     // +0x74
    std::uint32_t slot_78;     // +0x78
};
static_assert(offsetof(AnimSubLayout, graph_datum) == 0x68u);
static_assert(offsetof(AnimSubLayout, slot_74) == 0x74u);
static_assert(offsetof(AnimSubLayout, slot_78) == 0x78u);

inline std::uint32_t widen16(std::uint32_t raw) {
    return static_cast<std::uint32_t>(static_cast<std::int32_t>(static_cast<std::int16_t>(raw & 0xffffu)));
}
inline std::uint32_t at(std::uint32_t base, std::uint32_t offset) { return base + offset; }

struct unit_cinematic_graph_sync {
    enum class Access : unsigned {
        objects_array_ptr,
        objects_data_ptr,
        object_ptr_read,
        obj_tag_datum_read,
        tag_instances_ptr,
        anim_sub_off_read,
        obj_def_ptr_read,
        model_tag_datum_read,
        model_def_ptr_read,
        model_anim_graph_read,
        cin_sub_off_read,
        cin_active_clear_write,
        unit_anim_graph_read,
        model_tag_reload,
        slot_74_reset_write,
        slot_78_reset_write,
    };

    enum class Outcome : unsigned {
        graph_matched,
        graph_reset,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame, std::uint32_t unit_datum) {
        using enum Access;

        const std::uint32_t obj_arr = memory.load32(objects_array_ptr, objects_datum_array_global);
        const std::uint32_t obj_data = memory.load32(
            objects_data_ptr, at(obj_arr, offsetof(DatumArrayLayout, data)));
        const std::uint32_t obj_w = frame.compute_obj_triple(unit_datum);
        const std::uint32_t obj = memory.load32(
            object_ptr_read, obj_data + obj_w * 4u + offsetof(ObjectHeaderEntryLayout, object_ptr));

        const std::uint32_t obj_tag = memory.load32(
            obj_tag_datum_read, at(obj, offsetof(UnitObjectLayout, definition_datum)));
        const std::uint32_t tags = memory.load32(tag_instances_ptr, tag_instances_global);
        const std::uint32_t obj_tag_idx = frame.mask_ecx_push_esi(obj_tag);
        const std::uint32_t anim_off = widen16(memory.load16(
            anim_sub_off_read, at(obj, offsetof(UnitObjectLayout, anim_sub_offset))));
        const std::uint32_t obj_tag_off = frame.shl4_ecx(obj_tag_idx);
        const std::uint32_t obj_def = memory.load32(obj_def_ptr_read, obj_tag_off + tags + 8u);

        frame.push_edi();
        const std::uint32_t model_tag = memory.load32(
            model_tag_datum_read, at(obj_def, offsetof(ObjectDefLayout, model_tag_datum)));
        const std::uint32_t model_tag_off = frame.compute_model_tag_off(model_tag);
        const std::uint32_t model_def = memory.load32(model_def_ptr_read, model_tag_off + tags + 8u);
        const std::uint32_t model_graph = memory.load32(
            model_anim_graph_read, at(model_def, offsetof(ModelDefLayout, anim_graph_datum)));
        const std::uint32_t cin_off = widen16(memory.load16(
            cin_sub_off_read, at(obj, offsetof(UnitObjectLayout, cin_sub_offset))));

        const std::uint32_t anim_sub = frame.add_esi(anim_off, obj);
        memory.store8(cin_active_clear_write, cin_off + obj + 3u, 0u);

        const std::uint32_t cur_graph = memory.load32(
            unit_anim_graph_read, at(anim_sub, offsetof(AnimSubLayout, graph_datum)));
        if (frame.cmp_graphs_equal(cur_graph, model_graph)) {
            frame.finish();
            return Outcome::graph_matched;
        }

        (void)memory.load32(model_tag_reload, at(obj_def, offsetof(ObjectDefLayout, model_tag_datum)));
        frame.call_anim_graph_init();
        const std::uint32_t neg1 = frame.prepare_reset_and_push_unit(unit_datum);
        memory.store32(slot_74_reset_write, at(anim_sub, offsetof(AnimSubLayout, slot_74)), neg1);
        memory.store32(slot_78_reset_write, at(anim_sub, offsetof(AnimSubLayout, slot_78)), neg1);
        frame.call_cinematic_reset();
        frame.finish();
        return Outcome::graph_reset;
    }
};

} // namespace halo2::native_unit_cinematic_graph_sync
