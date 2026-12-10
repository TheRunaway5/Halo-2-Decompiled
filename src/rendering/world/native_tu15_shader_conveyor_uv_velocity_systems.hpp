#pragma once
// Native TU1.5 shader conveyor UV velocity evaluator (355D0).
// Pure logic: resolves a shader tag's postprocess animation block for the given
// property index, scans its animation entries for U (type 4) and V (type 5)
// translation functions, evaluates each at t=0 and t=1 via 0x13DE70 (applying
// optional [0,1] clamp + linear range mapping), writes (v1 - v0) / period into
// out_u / out_v, and returns whether any translation entry was found.
#include <cstddef>
#include <cstdint>

namespace halo2::native_shader_conveyor_uv_velocity {

inline constexpr std::uint32_t tag_instances_global = 0x4f0414u;
inline constexpr std::uint32_t float_one_global = 0x46a0d0u;
inline constexpr std::uint32_t eval_mapping_target = 0x13de70u;
inline constexpr std::uint32_t stack_frame_bytes = 0xcu;
inline constexpr std::uint32_t ret_pop_bytes = 12u;
inline constexpr std::uint32_t datum_index_mask = 0xffffu;
inline constexpr std::uint32_t tag_entry_shift = 4u;
inline constexpr std::uint32_t invalid_anim_block = 0xffffffffu;
inline constexpr std::uint32_t start_index_mask = 0x1ffu;
inline constexpr std::uint32_t entry_count_shift = 9u;
inline constexpr std::uint16_t anim_type_u_translation = 4u;
inline constexpr std::uint16_t anim_type_v_translation = 5u;
inline constexpr std::uint8_t unranged_flag_mask = 0xf0u;
inline constexpr std::uint32_t float_one_bits = 0x3f800000u;

struct TagInstance {
    std::uint8_t reserved[0x8];
    std::uint32_t definition_ptr;
};
static_assert(offsetof(TagInstance, definition_ptr) == 0x8u);

struct ShaderDefinition {
    std::uint8_t reserved[0x24];
    std::uint32_t postprocess_ptr;
};
static_assert(offsetof(ShaderDefinition, postprocess_ptr) == 0x24u);

struct ShaderPostprocess {
    std::uint8_t reserved0[0x40];
    std::uint32_t functions_ptr;
    std::uint32_t reserved44;
    std::uint32_t anim_entries_ptr;
    std::uint32_t reserved4c;
    std::uint32_t anim_packed_ptr;
    std::uint8_t reserved54[0xc];
    std::uint32_t prop_to_anim_ptr;
};
static_assert(offsetof(ShaderPostprocess, functions_ptr) == 0x40u);
static_assert(offsetof(ShaderPostprocess, anim_entries_ptr) == 0x48u);
static_assert(offsetof(ShaderPostprocess, anim_packed_ptr) == 0x50u);
static_assert(offsetof(ShaderPostprocess, prop_to_anim_ptr) == 0x60u);

struct AnimFunction {
    std::uint8_t reserved0[0x8];
    std::uint32_t period;
    std::uint32_t mapping_header;
    std::uint32_t mapping_data_ptr;
};
static_assert(offsetof(AnimFunction, period) == 0x8u);
static_assert(offsetof(AnimFunction, mapping_header) == 0xcu);
static_assert(offsetof(AnimFunction, mapping_data_ptr) == 0x10u);

struct MappingDataHeader {
    std::uint8_t kind;
    std::uint8_t flags;
    std::uint16_t reserved2;
    std::uint32_t range_min;
    std::uint32_t range_max;
};
static_assert(offsetof(MappingDataHeader, flags) == 0x1u);
static_assert(offsetof(MappingDataHeader, range_min) == 0x4u);
static_assert(offsetof(MappingDataHeader, range_max) == 0x8u);

namespace shader_conveyor_uv_velocity {

enum class Access : unsigned {
    tag_instances_read,
    shader_def_ptr_read,
    arg_out_u_init_read,
    arg_out_v_init_read,
    postprocess_ptr_read,
    out_u_zero_write,
    arg_prop_idx_read,
    out_v_zero_write,
    prop_to_anim_ptr_read,
    anim_block_index_read,
    local_found_init_write,
    anim_packed_ptr_read,
    packed_word_init_read,
    anim_entries_ptr_read,
    local_packed_ptr_write,
    entry_type_read,
    entry_func_idx_read,
    functions_ptr_read,
    const_one_period_read,
    local_period_default_write,
    func_period_read,
    local_period_override_write,
    t0_data_ptr_read,
    t0_flags_read,
    t0_range_min_read,
    t0_range_max_read,
    t0_const_one_read,
    local_v0_ranged_write,
    local_v0_direct_write,
    t1_data_ptr_read,
    t1_flags_read,
    t1_range_min_read,
    t1_range_max_read,
    t1_const_one_read,
    entry_type_store_read,
    local_v0_sub_read,
    local_period_div_read,
    arg_out_v_write_read,
    out_v_vel_write,
    arg_out_u_write_read,
    out_u_vel_write,
    local_found_inc_read,
    local_packed_ptr_reload_read,
    local_found_inc_write,
    packed_word_loop_read,
    local_found_final_read,
};

enum class Outcome : unsigned {
    no_anim_block,
    empty_entries,
    no_matching_type,
    computed_u_ranged,
    computed_v_direct,
    computed_both_u_and_v,
};

template<class Memory, class Frame>
Outcome run(Memory &memory, Frame &frame) {
    using enum Access;
    frame.reserve_stack();
    const std::uint32_t tag_base = memory.load32(tag_instances_read, tag_instances_global);
    const std::uint32_t tag_off = frame.zero_xmm0_and_tag_offset();
    const std::uint32_t shader_def = memory.load32(shader_def_ptr_read, tag_base + tag_off + offsetof(TagInstance, definition_ptr));

    const std::uint32_t out_u0 = memory.load32(arg_out_u_init_read, frame.esp_off(0x14u));
    const std::uint32_t out_v0 = memory.load32(arg_out_v_init_read, frame.esp_off(0x18u));
    frame.push_ebx_ebp();
    const std::uint32_t pp = memory.load32(postprocess_ptr_read, shader_def + offsetof(ShaderDefinition, postprocess_ptr));
    memory.store32(out_u_zero_write, out_u0, frame.xmm0_bits());
    const std::uint32_t prop_idx = memory.load32(arg_prop_idx_read, frame.esp_off(0x18u));
    memory.store32(out_v_zero_write, out_v0, frame.xmm0_bits());

    const std::uint32_t prop_map = memory.load32(prop_to_anim_ptr_read, pp + offsetof(ShaderPostprocess, prop_to_anim_ptr));
    const std::uint16_t raw_blk = memory.load16(anim_block_index_read, prop_map + prop_idx * 4u + 2u);
    const bool has_blk = frame.check_anim_block(raw_blk);
    memory.store32(local_found_init_write, frame.esp_off(0x8u), 0u);
    if (!has_blk) {
        const std::uint32_t fc = memory.load32(local_found_final_read, frame.esp_off(0x8u));
        frame.finish(fc);
        return Outcome::no_anim_block;
    }

    const std::uint32_t blk_idx = frame.eax_reg();
    const std::uint32_t packed_base = memory.load32(anim_packed_ptr_read, pp + offsetof(ShaderPostprocess, anim_packed_ptr));
    const std::uint32_t packed_ptr = frame.set_packed_ptr(packed_base, blk_idx);
    const std::uint16_t packed_word = memory.load16(packed_word_init_read, packed_ptr);
    frame.prepare_packed_and_push_esi(packed_word);
    const std::uint32_t entries_base = memory.load32(anim_entries_ptr_read, pp + offsetof(ShaderPostprocess, anim_entries_ptr));
    const bool has_entries = frame.split_packed_and_check_count(packed_word);
    memory.store32(local_packed_ptr_write, frame.esp_off(0x14u), packed_ptr);
    frame.advance_entries_base(entries_base);
    if (!has_entries) {
        frame.pop_esi();
        const std::uint32_t fc = memory.load32(local_found_final_read, frame.esp_off(0x8u));
        frame.finish(fc);
        return Outcome::empty_entries;
    }

    frame.push_edi();
    bool saw_u = false;
    bool saw_v = false;
    bool saw_ranged = false;
    bool saw_direct = false;

    while (true) {
        const std::uint32_t entry_ptr = frame.esi_reg();
        const std::uint16_t etype = memory.load16(entry_type_read, entry_ptr + 2u);
        if (frame.is_uv_translation_type(etype)) {
            const std::uint16_t raw_fidx = memory.load16(entry_func_idx_read, entry_ptr);
            const std::uint32_t funcs_base = memory.load32(functions_ptr_read, pp + offsetof(ShaderPostprocess, functions_ptr));
            const std::uint32_t one_bits = memory.load32(const_one_period_read, float_one_global);
            const std::uint32_t func_ptr = frame.resolve_func_and_set_xmm1(raw_fidx, funcs_base, one_bits);
            memory.store32(local_period_default_write, frame.esp_off(0x14u), frame.xmm1_bits());
            const std::uint32_t fperiod = memory.load32(func_period_read, func_ptr + offsetof(AnimFunction, period));
            if (frame.is_nonzero_period(fperiod)) {
                frame.set_xmm0_from_xmm1();
                memory.store32(local_period_override_write, frame.esp_off(0x14u), frame.xmm0_bits());
            }

            // Evaluate at t = 0.0f
            const std::uint32_t mapping_hdr = frame.call_eval_t0(func_ptr, eval_mapping_target);
            const std::uint32_t d0 = memory.load32(t0_data_ptr_read, mapping_hdr + 4u);
            const std::uint8_t fl0 = memory.load8(t0_flags_read, d0 + offsetof(MappingDataHeader, flags));
            if (frame.is_ranged_mapping(fl0)) {
                saw_ranged = true;
                const bool lt0 = frame.compare_zero_gt_xmm0();
                const std::uint32_t rmin = memory.load32(t0_range_min_read, d0 + offsetof(MappingDataHeader, range_min));
                const std::uint32_t rmax = memory.load32(t0_range_max_read, d0 + offsetof(MappingDataHeader, range_max));
                frame.load_range_xmm2_xmm1(rmin, rmax);
                if (lt0) {
                    frame.assign_xmm0_from_xmm3();
                } else {
                    const std::uint32_t one_b = memory.load32(t0_const_one_read, float_one_global);
                    if (frame.compare_xmm0_gt_one(one_b)) {
                        frame.assign_xmm0_from_xmm3();
                    }
                }
                frame.lerp_xmm1();
                memory.store32(local_v0_ranged_write, frame.esp_off(0x20u), frame.xmm1_bits());
            } else {
                saw_direct = true;
                memory.store32(local_v0_direct_write, frame.esp_off(0x20u), frame.xmm0_bits());
            }

            // Evaluate at t = 1.0f
            frame.call_eval_t1(float_one_bits, eval_mapping_target);
            const std::uint32_t d1 = memory.load32(t1_data_ptr_read, mapping_hdr + 4u);
            const std::uint8_t fl1 = memory.load8(t1_flags_read, d1 + offsetof(MappingDataHeader, flags));
            if (frame.is_ranged_mapping(fl1)) {
                const bool lt0 = frame.compare_zero_gt_xmm0();
                const std::uint32_t rmin = memory.load32(t1_range_min_read, d1 + offsetof(MappingDataHeader, range_min));
                const std::uint32_t rmax = memory.load32(t1_range_max_read, d1 + offsetof(MappingDataHeader, range_max));
                frame.load_range_xmm2_xmm1(rmin, rmax);
                if (lt0) {
                    frame.assign_xmm0_from_xmm3();
                } else {
                    const std::uint32_t one_b = memory.load32(t1_const_one_read, float_one_global);
                    if (frame.compare_xmm0_gt_one(one_b)) {
                        frame.assign_xmm0_from_xmm3();
                    }
                }
                frame.lerp_xmm1_to_xmm0();
            }

            const std::uint16_t raw_type2 = memory.load16(entry_type_store_read, entry_ptr + 2u);
            const bool is_u = frame.sub_four_from_type(raw_type2);
            const std::uint32_t v0_bits = memory.load32(local_v0_sub_read, frame.esp_off(0x20u));
            const std::uint32_t per_bits = memory.load32(local_period_div_read, frame.esp_off(0x14u));
            frame.compute_velocity(v0_bits, per_bits);

            if (is_u) {
                const std::uint32_t out_u = memory.load32(arg_out_u_write_read, frame.esp_off(0x24u));
                memory.store32(out_u_vel_write, out_u, frame.xmm0_bits());
                saw_u = true;
            } else if (frame.dec_is_v()) {
                const std::uint32_t out_v = memory.load32(arg_out_v_write_read, frame.esp_off(0x28u));
                memory.store32(out_v_vel_write, out_v, frame.xmm0_bits());
                saw_v = true;
            }

            const std::uint32_t cur_fc = memory.load32(local_found_inc_read, frame.esp_off(0x10u));
            frame.zero_xmm0();
            (void)memory.load32(local_packed_ptr_reload_read, frame.esp_off(0x18u));
            const std::uint32_t next_fc = frame.inc_found(cur_fc);
            memory.store32(local_found_inc_write, frame.esp_off(0x10u), next_fc);
        }

        const std::uint16_t pw = memory.load16(packed_word_loop_read, frame.ecx_reg());
        if (!frame.advance_loop(pw)) break;
    }

    frame.pop_edi_esi();
    const std::uint32_t fc = memory.load32(local_found_final_read, frame.esp_off(0x8u));
    frame.finish(fc);

    if (saw_u && saw_v) return Outcome::computed_both_u_and_v;
    if (saw_u && saw_ranged) return Outcome::computed_u_ranged;
    if (saw_v && saw_direct) return Outcome::computed_v_direct;
    if (saw_u) return Outcome::computed_u_ranged;
    if (saw_v) return Outcome::computed_v_direct;
    return Outcome::no_matching_type;
}

} // namespace shader_conveyor_uv_velocity
} // namespace halo2::native_shader_conveyor_uv_velocity
