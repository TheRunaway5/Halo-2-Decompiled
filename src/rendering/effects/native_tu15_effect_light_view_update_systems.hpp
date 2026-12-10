#pragma once
// Native TU1.5 effect light view fade updater (C3300).
// Looks up a light record (stride 0x110) and its tag definition, evaluates
// five distance fade tables via run_c2a80 into light+0x100/+0xf8/+0xfc/+0x104/+0x108,
// clamps +0xf8 <= +0x100, and clamps +0x104 <= +0xf8.
#include <cstddef>
#include <cstdint>

namespace halo2::native_effect_light_view_update {

inline constexpr std::uint32_t lights_datum_array_global = 0x4ecbdcu;
inline constexpr std::uint32_t tag_instances_global = 0x4f0414u;
inline constexpr std::uint32_t fade_range_scale_0_global = 0x46a110u;
inline constexpr std::uint32_t fade_range_scale_1_global = 0x46a100u;
inline constexpr std::uint32_t fade_range_scale_3_global = 0x46a0d0u;
inline constexpr std::uint32_t fade_range_mul_4_global = 0x46a0ccu;
inline constexpr std::uint32_t fade_table_0_addr = 0x44a6d8u;
inline constexpr std::uint32_t fade_table_1_addr = 0x44a6ecu;
inline constexpr std::uint32_t fade_table_2_addr = 0x44a700u;
inline constexpr std::uint32_t fade_table_3_addr = 0x44a714u;
inline constexpr std::uint32_t fade_table_4_addr = 0x44a728u;
inline constexpr std::uint32_t fade_eval_target = 0xc2a80u;

struct DatumArrayLayout {
    std::byte pad_00[0x44u];
    std::uint32_t data; // +0x44
};
static_assert(offsetof(DatumArrayLayout, data) == 0x44u);

struct LightRecordLayout {
    std::byte pad_00[0x04u];
    std::uint32_t definition_datum; // +0x04
    std::byte pad_08[0x20u];
    float position[3];              // +0x28
    float radius;                   // +0x34
    std::byte pad_38[0xc0u];
    float fade_1;                   // +0xf8
    float fade_2;                   // +0xfc
    float fade_0;                   // +0x100
    float fade_3;                   // +0x104
    float fade_4;                   // +0x108
    std::byte pad_10c[0x04u];
};
static_assert(offsetof(LightRecordLayout, definition_datum) == 0x04u);
static_assert(offsetof(LightRecordLayout, position) == 0x28u);
static_assert(offsetof(LightRecordLayout, radius) == 0x34u);
static_assert(offsetof(LightRecordLayout, fade_1) == 0xf8u);
static_assert(offsetof(LightRecordLayout, fade_2) == 0xfcu);
static_assert(offsetof(LightRecordLayout, fade_0) == 0x100u);
static_assert(offsetof(LightRecordLayout, fade_3) == 0x104u);
static_assert(offsetof(LightRecordLayout, fade_4) == 0x108u);
static_assert(sizeof(LightRecordLayout) == 0x110u);

struct LightDefinitionLayout {
    std::byte pad_00[0xb8u];
    std::int16_t fade_index_0; // +0xb8
    std::int16_t fade_index_1; // +0xba
    std::int16_t fade_index_3; // +0xbc
};
static_assert(offsetof(LightDefinitionLayout, fade_index_0) == 0xb8u);
static_assert(offsetof(LightDefinitionLayout, fade_index_1) == 0xbau);
static_assert(offsetof(LightDefinitionLayout, fade_index_3) == 0xbcu);

inline std::uint32_t widen16(std::uint32_t raw) {
    return static_cast<std::uint32_t>(static_cast<std::int32_t>(static_cast<std::int16_t>(raw & 0xffffu)));
}
inline std::uint32_t at(std::uint32_t base, std::uint32_t offset) { return base + offset; }

struct effect_light_view_update {
    enum class Access : unsigned {
        lights_array_ptr,
        lights_data_ptr,
        tag_instances_ptr,
        range_scale_0_read,
        light_def_datum_read,
        light_def_ptr_read,
        radius_read_0,
        fade_idx_0_read,
        radius_read_1,
        range_scale_1_read,
        fade_0_write,
        fade_idx_1_read,
        radius_read_2,
        range_scale_2_read,
        fade_1_write,
        fade_idx_2_read,
        radius_read_3,
        range_scale_3_read,
        fade_2_write,
        fade_idx_3_read,
        radius_read_4,
        range_base_4_read,
        range_mul_4_read,
        local_fade_3_write,
        fade_3_write,
        fade_4_write,
        fade_1_clamp_write,
        local_fade_3_read,
        fade_1_compare_read,
        fade_1_copy_read,
        fade_3_clamp_write,
    };

    enum class Outcome : unsigned {
        keep_both,
        clamp_f8_only,
        clamp_104_only,
        clamp_both,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame, std::uint32_t light_datum) {
        using enum Access;

        frame.push_local_slot();
        const std::uint32_t lights_arr = memory.load32(lights_array_ptr, lights_datum_array_global);
        const std::uint32_t lights_data = memory.load32(
            lights_data_ptr, at(lights_arr, offsetof(DatumArrayLayout, data)));
        const std::uint32_t tags = memory.load32(tag_instances_ptr, tag_instances_global);
        (void)memory.load32(range_scale_0_read, fade_range_scale_0_global);

        const std::uint32_t light = frame.compute_light_ptr(light_datum, lights_data);
        const std::uint32_t def_datum = memory.load32(
            light_def_datum_read, at(light, offsetof(LightRecordLayout, definition_datum)));
        frame.push_esi();
        const std::uint32_t tag_off = frame.compute_tag_offset_and_push_edi(def_datum);
        const std::uint32_t def = memory.load32(light_def_ptr_read, tag_off + tags + 8u);

        const std::uint32_t pos = at(light, offsetof(LightRecordLayout, position));

        // Pass 0
        const std::uint32_t rad0 = memory.load32(radius_read_0, at(light, offsetof(LightRecordLayout, radius)));
        (void)memory.load16(fade_idx_0_read, at(def, offsetof(LightDefinitionLayout, fade_index_0)));
        frame.call_fade_0(pos, rad0);

        // Pass 1
        const std::uint32_t rad1 = memory.load32(radius_read_1, at(light, offsetof(LightRecordLayout, radius)));
        (void)memory.load32(range_scale_1_read, fade_range_scale_1_global);
        const std::uint32_t fade0_bits = frame.capture_fade_0();
        memory.store32(fade_0_write, at(light, offsetof(LightRecordLayout, fade_0)), fade0_bits);
        (void)memory.load16(fade_idx_1_read, at(def, offsetof(LightDefinitionLayout, fade_index_1)));
        frame.call_fade_1(pos, rad1);

        // Pass 2
        const std::uint32_t rad2 = memory.load32(radius_read_2, at(light, offsetof(LightRecordLayout, radius)));
        (void)memory.load32(range_scale_2_read, at(light, offsetof(LightRecordLayout, radius)));
        const std::uint32_t fade1_bits = frame.capture_fade_1();
        memory.store32(fade_1_write, at(light, offsetof(LightRecordLayout, fade_1)), fade1_bits);
        (void)memory.load16(fade_idx_2_read, at(def, offsetof(LightDefinitionLayout, fade_index_1)));
        frame.call_fade_2(pos, rad2);

        // Pass 3
        const std::uint32_t rad3 = memory.load32(radius_read_3, at(light, offsetof(LightRecordLayout, radius)));
        (void)memory.load32(range_scale_3_read, fade_range_scale_3_global);
        memory.store32(fade_2_write, at(light, offsetof(LightRecordLayout, fade_2)), frame.current_xmm0_bits());
        (void)memory.load16(fade_idx_3_read, at(def, offsetof(LightDefinitionLayout, fade_index_3)));
        frame.call_fade_3(pos, rad3);

        // Pass 4
        const std::uint32_t rad4 = memory.load32(radius_read_4, at(light, offsetof(LightRecordLayout, radius)));
        (void)memory.load32(range_base_4_read, at(light, offsetof(LightRecordLayout, radius)));
        const std::uint32_t mul4_bits = memory.load32(range_mul_4_read, fade_range_mul_4_global);
        frame.prepare_fade_4(pos, rad4, mul4_bits);
        const std::uint32_t fade3_bits = frame.current_xmm0_bits();
        memory.store32(local_fade_3_write, frame.local_slot_addr_in_call4(), fade3_bits);
        memory.store32(fade_3_write, at(light, offsetof(LightRecordLayout, fade_3)), fade3_bits);
        frame.call_fade_4();

        // Post-pass clamps
        const bool clamp_f8 = frame.compare_fade1_gt_fade0_and_pop_edi();
        memory.store32(fade_4_write, at(light, offsetof(LightRecordLayout, fade_4)), frame.current_xmm0_bits());
        frame.pop_esi();
        if (clamp_f8) {
            memory.store32(fade_1_clamp_write, at(light, offsetof(LightRecordLayout, fade_1)), frame.fade_0_bits());
        }

        (void)memory.load32(local_fade_3_read, frame.local_slot_addr_post_pop());
        const std::uint32_t cur_f8 = memory.load32(
            fade_1_compare_read, at(light, offsetof(LightRecordLayout, fade_1)));
        const bool clamp_104 = frame.compare_fade3_gt_f8(cur_f8);
        if (clamp_104) {
            const std::uint32_t copy_f8 = memory.load32(
                fade_1_copy_read, at(light, offsetof(LightRecordLayout, fade_1)));
            memory.store32(fade_3_clamp_write, at(light, offsetof(LightRecordLayout, fade_3)), copy_f8);
        }

        frame.finish();
        if (clamp_f8 && clamp_104) return Outcome::clamp_both;
        if (clamp_f8) return Outcome::clamp_f8_only;
        if (clamp_104) return Outcome::clamp_104_only;
        return Outcome::keep_both;
    }
};

} // namespace halo2::native_effect_light_view_update
