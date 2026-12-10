#pragma once
// Native TU1.5 effect spawn on object marker (179700).
// Zero-initializes a 0x60-byte effect creation descriptor on the stack, fills
// default sentinel fields and optional location overrides, queries object
// marker transform via 0xBAD60, builds the effect location via 0x1791C0, and
// submits the descriptor to 0x178E30.
#include <cstddef>
#include <cstdint>

namespace halo2::native_effect_spawn_on_marker {

inline constexpr std::uint32_t stack_frame_bytes = 0x108u;
inline constexpr std::uint32_t zero_fill_dwords = 0x18u;
inline constexpr std::uint32_t invalid_datum = 0xffffffffu;
inline constexpr std::uint32_t default_tint_argb = 0xff808080u;
inline constexpr std::uint32_t desc_flags_or_mask = 0x5u;
inline constexpr std::uint32_t effect_spawn_mode = 0x2u;

inline constexpr std::uint32_t marker_query_target = 0xbad60u;
inline constexpr std::uint32_t location_init_target = 0x1791c0u;
inline constexpr std::uint32_t effect_submit_target = 0x178e30u;

struct EffectLocationOverrideLayout {
    std::uint32_t word0; // +0x00
    std::uint32_t word1; // +0x04
    std::uint32_t word2; // +0x08
};
static_assert(offsetof(EffectLocationOverrideLayout, word0) == 0x0u);
static_assert(offsetof(EffectLocationOverrideLayout, word1) == 0x4u);
static_assert(offsetof(EffectLocationOverrideLayout, word2) == 0x8u);

struct EffectDescriptorStackLayout {
    std::uint32_t flags;             // +0x00 (esp+0x08)
    std::uint32_t effect_tag_datum;  // +0x04 (esp+0x0c)
    std::uint32_t object_datum;      // +0x08 (esp+0x10)
    std::uint32_t loc_word0;         // +0x0c (esp+0x14)
    std::uint32_t loc_word1;         // +0x10 (esp+0x18)
    std::uint32_t loc_word2;         // +0x14 (esp+0x1c)
    std::uint16_t variant_word;      // +0x18 (esp+0x20)
    std::uint16_t pad_1a;
    std::uint32_t location_ptr;      // +0x1c (esp+0x24)
    std::uint32_t spawn_mode;        // +0x20 (esp+0x28)
    std::byte pad_24[0xc];
    std::uint32_t marker_name_id;    // +0x30 (esp+0x38)
    std::uint32_t zero_34;           // +0x34 (esp+0x3c)
    std::uint32_t zero_38;           // +0x38 (esp+0x40)
    std::uint16_t zero_3c;           // +0x3c (esp+0x44)
    std::uint16_t pad_3e;
    std::uint32_t primary_scale;     // +0x40 (esp+0x48)
    std::uint32_t secondary_scale;   // +0x44 (esp+0x4c)
    std::uint32_t param3;            // +0x48 (esp+0x50)
    std::uint32_t param4;            // +0x4c (esp+0x54)
    std::uint32_t pad_50;            // +0x50 (esp+0x58)
    std::uint32_t tint_a;            // +0x54 (esp+0x5c)
    std::uint32_t tint_b;            // +0x58 (esp+0x60)
    std::uint32_t zero_5c;           // +0x5c (esp+0x64)
};
static_assert(offsetof(EffectDescriptorStackLayout, flags) == 0x0u);
static_assert(offsetof(EffectDescriptorStackLayout, effect_tag_datum) == 0x4u);
static_assert(offsetof(EffectDescriptorStackLayout, object_datum) == 0x8u);
static_assert(offsetof(EffectDescriptorStackLayout, loc_word0) == 0xcu);
static_assert(offsetof(EffectDescriptorStackLayout, loc_word1) == 0x10u);
static_assert(offsetof(EffectDescriptorStackLayout, loc_word2) == 0x14u);
static_assert(offsetof(EffectDescriptorStackLayout, variant_word) == 0x18u);
static_assert(offsetof(EffectDescriptorStackLayout, location_ptr) == 0x1cu);
static_assert(offsetof(EffectDescriptorStackLayout, spawn_mode) == 0x20u);
static_assert(offsetof(EffectDescriptorStackLayout, marker_name_id) == 0x30u);
static_assert(offsetof(EffectDescriptorStackLayout, zero_34) == 0x34u);
static_assert(offsetof(EffectDescriptorStackLayout, zero_38) == 0x38u);
static_assert(offsetof(EffectDescriptorStackLayout, zero_3c) == 0x3cu);
static_assert(offsetof(EffectDescriptorStackLayout, primary_scale) == 0x40u);
static_assert(offsetof(EffectDescriptorStackLayout, secondary_scale) == 0x44u);
static_assert(offsetof(EffectDescriptorStackLayout, param3) == 0x48u);
static_assert(offsetof(EffectDescriptorStackLayout, param4) == 0x4cu);
static_assert(offsetof(EffectDescriptorStackLayout, tint_a) == 0x54u);
static_assert(offsetof(EffectDescriptorStackLayout, tint_b) == 0x58u);
static_assert(offsetof(EffectDescriptorStackLayout, zero_5c) == 0x5cu);

inline std::uint32_t at(std::uint32_t base, std::uint32_t offset) { return base + offset; }

struct effect_spawn_on_marker {
    enum class Access : unsigned {
        zero_fill,
        desc_flags_read,
        desc_loc1_sentinel,
        desc_loc0_sentinel,
        desc_loc2_sentinel,
        desc_tint_a,
        desc_tint_b,
        arg_effect_tag,
        desc_zero_34,
        desc_zero_38,
        desc_zero_3c,
        desc_zero_5c,
        desc_flags_write,
        desc_tag_write,
        loc_override_word0,
        loc_override_word1,
        loc_override_word2,
        desc_loc0_override,
        desc_loc1_override,
        desc_loc2_override,
        arg_param3,
        arg_variant_word,
        arg_param4,
        desc_object_write,
        desc_primary_scale,
        arg_secondary_scale,
        desc_param3_write,
        desc_variant_write,
        desc_marker_write,
        desc_secondary_scale,
        desc_param4_write,
        desc_location_ptr_write,
        desc_mode_write,
    };

    enum class Outcome : unsigned {
        without_location_override,
        with_location_override,
    };

    template<class Memory, class Frame>
    static Outcome spawn(Memory &memory, Frame &frame, std::uint32_t object_datum,
                         std::uint32_t location_override_ptr, std::uint32_t marker_name_id) {
        using enum Access;

        frame.open_frame(object_datum);
        std::uint32_t cursor = frame.begin_zero_fill();
        const std::uint32_t step = frame.zero_fill_step();
        for (std::uint32_t i = 0u; i < zero_fill_dwords; ++i) {
            memory.store32(zero_fill, cursor, 0u);
            cursor += step;
        }

        const std::uint32_t desc = frame.esp_offset(0x8u);
        const std::uint32_t initial_flags =
            memory.load32(desc_flags_read, at(desc, offsetof(EffectDescriptorStackLayout, flags)));
        const std::uint32_t sentinel = frame.set_ecx_sentinel();
        memory.store32(desc_loc1_sentinel, at(desc, offsetof(EffectDescriptorStackLayout, loc_word1)), sentinel);
        memory.store32(desc_loc0_sentinel, at(desc, offsetof(EffectDescriptorStackLayout, loc_word0)), sentinel);
        memory.store16(desc_loc2_sentinel, at(desc, offsetof(EffectDescriptorStackLayout, loc_word2)), sentinel);
        const std::uint32_t tint = frame.set_ecx_tint();
        memory.store32(desc_tint_a, at(desc, offsetof(EffectDescriptorStackLayout, tint_a)), tint);
        memory.store32(desc_tint_b, at(desc, offsetof(EffectDescriptorStackLayout, tint_b)), tint);

        const std::uint32_t effect_tag = memory.load32(arg_effect_tag, frame.esp_offset(0x114u));
        const std::uint32_t updated_flags = frame.or_desc_flags(initial_flags);
        const bool has_override = frame.cmp_override_nonzero(location_override_ptr);
        memory.store32(desc_zero_34, at(desc, offsetof(EffectDescriptorStackLayout, zero_34)), 0u);
        memory.store32(desc_zero_38, at(desc, offsetof(EffectDescriptorStackLayout, zero_38)), 0u);
        memory.store16(desc_zero_3c, at(desc, offsetof(EffectDescriptorStackLayout, zero_3c)), 0u);
        memory.store32(desc_zero_5c, at(desc, offsetof(EffectDescriptorStackLayout, zero_5c)), 0u);
        memory.store32(desc_flags_write, at(desc, offsetof(EffectDescriptorStackLayout, flags)), updated_flags);
        memory.store32(desc_tag_write, at(desc, offsetof(EffectDescriptorStackLayout, effect_tag_datum)), effect_tag);

        if (has_override) {
            const std::uint32_t w0 = memory.load32(loc_override_word0,
                at(location_override_ptr, offsetof(EffectLocationOverrideLayout, word0)));
            const std::uint32_t w1 = memory.load32(loc_override_word1,
                at(location_override_ptr, offsetof(EffectLocationOverrideLayout, word1)));
            const std::uint32_t w2 = memory.load32(loc_override_word2,
                at(location_override_ptr, offsetof(EffectLocationOverrideLayout, word2)));
            memory.store32(desc_loc0_override, at(desc, offsetof(EffectDescriptorStackLayout, loc_word0)), w0);
            memory.store32(desc_loc1_override, at(desc, offsetof(EffectDescriptorStackLayout, loc_word1)), w1);
            memory.store32(desc_loc2_override, at(desc, offsetof(EffectDescriptorStackLayout, loc_word2)), w2);
        }

        const std::uint32_t param3 = memory.load32(arg_param3, frame.esp_offset(0x120u));
        const std::uint32_t variant_word = memory.load16(arg_variant_word, frame.esp_offset(0x118u));
        const std::uint32_t param4 = memory.load32(arg_param4, frame.esp_offset(0x124u));

        frame.push_marker_args_prefix(marker_name_id);
        memory.store32(desc_object_write, frame.esp_offset(0x18u), object_datum);
        memory.store32(desc_primary_scale, frame.esp_offset(0x50u), frame.xmm0_bits());
        const std::uint32_t secondary_scale = memory.load32(arg_secondary_scale, frame.esp_offset(0x124u));
        memory.store32(desc_param3_write, frame.esp_offset(0x58u), param3);

        frame.push_marker_args_finish(object_datum);
        memory.store16(desc_variant_write, frame.esp_offset(0x2cu), variant_word);
        memory.store32(desc_marker_write, frame.esp_offset(0x44u), marker_name_id);
        memory.store32(desc_secondary_scale, frame.esp_offset(0x58u), secondary_scale);
        memory.store32(desc_param4_write, frame.esp_offset(0x60u), param4);

        frame.call_marker_query();
        const std::uint32_t loc_out = frame.call_location_init();
        frame.push_descriptor_arg();
        memory.store32(desc_location_ptr_write, frame.esp_offset(0x28u), loc_out);
        memory.store32(desc_mode_write, frame.esp_offset(0x2cu), effect_spawn_mode);
        frame.call_effect_submit();
        frame.close_frame();
        return has_override ? Outcome::with_location_override : Outcome::without_location_override;
    }
};

} // namespace halo2::native_effect_spawn_on_marker
