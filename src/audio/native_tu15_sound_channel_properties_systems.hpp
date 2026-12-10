#pragma once
// Native TU1.5 sound channel property binding (2290C0).
// Resolves both source-specific (run_18fe80) and tag-level (run_18ff60) extra
// info blocks for a sound channel (EBX) and sound tag (EDI), selects the active
// extra-info entry with positive block count (+0x2C), inspects its referenced
// sound-effect tag's first component (+0x14/+0x18->+0x08), optionally copies
// 0x51DF90->+0x06 into channel+0x8E (setting flag 0x40), and maps the component
// string ID via run_1974b0 into channel+0x90 (setting flag 0x200).
#include <cstddef>
#include <cstdint>

namespace halo2::native_sound_channel_properties {

inline constexpr std::uint32_t tag_instances_global = 0x4f0414u;
inline constexpr std::uint32_t active_context_global = 0x51df90u;
inline constexpr std::uint32_t source_extra_info_target = 0x18fe80u;
inline constexpr std::uint32_t tag_extra_info_target = 0x18ff60u;
inline constexpr std::uint32_t property_id_map_target = 0x1974b0u;

inline constexpr std::uint32_t invalid_datum = 0xffffffffu;
inline constexpr std::uint32_t invalid_word = 0xffffu;
inline constexpr std::uint32_t special_string_id = 0x1300012du;
inline constexpr std::uint32_t channel_has_source_bit_hi = 0x01u;
inline constexpr std::uint32_t channel_flag_context_applied = 0x40u;
inline constexpr std::uint32_t channel_flag_property_applied = 0x200u;

struct SoundChannelLayout {
    std::uint32_t flags;         // +0x00
    std::byte pad_04[0x8au];
    std::uint16_t context_index; // +0x8E
    std::uint8_t property_enum;  // +0x90
    std::byte pad_91[0x07u];
    std::uint32_t source_handle; // +0x98
};
static_assert(offsetof(SoundChannelLayout, flags) == 0x00u);
static_assert(offsetof(SoundChannelLayout, context_index) == 0x8eu);
static_assert(offsetof(SoundChannelLayout, property_enum) == 0x90u);
static_assert(offsetof(SoundChannelLayout, source_handle) == 0x98u);

struct SoundExtraInfoLayout {
    std::byte pad_00[0x2cu];
    std::int32_t entries_count; // +0x2C
    std::uint32_t entries_data; // +0x30
};
static_assert(offsetof(SoundExtraInfoLayout, entries_count) == 0x2cu);
static_assert(offsetof(SoundExtraInfoLayout, entries_data) == 0x30u);

struct SoundExtraEntryLayout {
    std::uint32_t pad_00;
    std::uint32_t effect_tag_datum; // +0x04
};
static_assert(offsetof(SoundExtraEntryLayout, effect_tag_datum) == 0x04u);

struct TagInstanceLayout {
    std::byte pad_00[0x08u];
    std::uint32_t definition_ptr; // +0x08
};
static_assert(offsetof(TagInstanceLayout, definition_ptr) == 0x08u);

struct SoundEffectDefLayout {
    std::byte pad_00[0x14u];
    std::int32_t components_count; // +0x14
    std::uint32_t components_data; // +0x18
};
static_assert(offsetof(SoundEffectDefLayout, components_count) == 0x14u);
static_assert(offsetof(SoundEffectDefLayout, components_data) == 0x18u);

struct SoundEffectComponentLayout {
    std::byte pad_00[0x08u];
    std::uint32_t string_id; // +0x08
};
static_assert(offsetof(SoundEffectComponentLayout, string_id) == 0x08u);

struct ActiveContextLayout {
    std::byte pad_00[0x06u];
    std::uint16_t context_index; // +0x06
};
static_assert(offsetof(ActiveContextLayout, context_index) == 0x06u);

inline std::uint32_t at(std::uint32_t base, std::uint32_t offset) { return base + offset; }

struct sound_channel_properties {
    enum class Access : unsigned {
        channel_flags_read,
        channel_source_handle_read,
        tag_extra_count_read,
        source_extra_count_read,
        selected_extra_count_read,
        selected_extra_data_read,
        effect_tag_datum_read,
        tag_instances_ptr,
        effect_def_ptr_read,
        components_count_read,
        components_data_read,
        component_special_id_read,
        active_context_ptr_read,
        active_context_index_read,
        channel_context_write,
        channel_flags_or40_read,
        channel_flags_or40_write,
        component_map_id_read,
        channel_property_write,
        channel_flags_or200_read,
        channel_flags_or200_write,
    };

    enum class Outcome : unsigned {
        no_selected_extra,
        invalid_effect_tag,
        no_components,
        applied_context_and_property,
        applied_property_only,
        unmapped_property,
        special_invalid_context,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame, std::uint32_t channel, std::uint32_t tag_datum) {
        using enum Access;

        const std::uint32_t flags = memory.load32(
            channel_flags_read, at(channel, offsetof(SoundChannelLayout, flags)));
        if (frame.has_source_handle(flags)) {
            (void)memory.load32(channel_source_handle_read,
                                at(channel, offsetof(SoundChannelLayout, source_handle)));
        } else {
            frame.set_edx_invalid();
        }

        const std::uint32_t source_extra = frame.call_source_extra_info(tag_datum);
        const std::uint32_t tag_extra = frame.call_tag_extra_info(tag_datum, source_extra);

        std::uint32_t selected = frame.zero_ecx();
        if (frame.test_nonzero(tag_extra)) {
            const std::uint32_t cnt = memory.load32(
                tag_extra_count_read, at(tag_extra, offsetof(SoundExtraInfoLayout, entries_count)));
            if (frame.test_positive(cnt)) {
                selected = frame.select_ecx(tag_extra);
            }
        }
        if (frame.test_nonzero(source_extra)) {
            const std::uint32_t cnt = memory.load32(
                source_extra_count_read, at(source_extra, offsetof(SoundExtraInfoLayout, entries_count)));
            if (frame.test_positive(cnt)) {
                selected = frame.select_ecx(source_extra);
            }
        }

        if (!frame.test_selected_and_pop_esi(selected)) {
            frame.finish();
            return Outcome::no_selected_extra;
        }

        const std::uint32_t cnt = memory.load32(
            selected_extra_count_read, at(selected, offsetof(SoundExtraInfoLayout, entries_count)));
        std::uint32_t entry_ptr = 0u;
        if (frame.test_positive(cnt)) {
            entry_ptr = memory.load32(
                selected_extra_data_read, at(selected, offsetof(SoundExtraInfoLayout, entries_data)));
        } else {
            entry_ptr = frame.zero_ecx();
        }

        const std::uint32_t effect_tag = memory.load32(
            effect_tag_datum_read, at(entry_ptr, offsetof(SoundExtraEntryLayout, effect_tag_datum)));
        if (frame.cmp_invalid_datum(effect_tag)) {
            frame.finish();
            return Outcome::invalid_effect_tag;
        }

        const std::uint32_t tags = memory.load32(tag_instances_ptr, tag_instances_global);
        const std::uint32_t tag_off = frame.compute_tag_off(effect_tag);
        const std::uint32_t effect_def = memory.load32(
            effect_def_ptr_read, tags + tag_off + offsetof(TagInstanceLayout, definition_ptr));
        const std::uint32_t comp_cnt = memory.load32(
            components_count_read, at(effect_def, offsetof(SoundEffectDefLayout, components_count)));
        if (!frame.test_positive(comp_cnt)) {
            frame.finish();
            return Outcome::no_components;
        }

        const std::uint32_t comp = memory.load32(
            components_data_read, at(effect_def, offsetof(SoundEffectDefLayout, components_data)));
        const std::uint32_t str_id = memory.load32(
            component_special_id_read, at(comp, offsetof(SoundEffectComponentLayout, string_id)));

        bool applied_context = false;
        bool special_invalid = false;
        if (frame.is_special_string_id(str_id)) {
            const std::uint32_t ctx = memory.load32(active_context_ptr_read, active_context_global);
            const std::uint32_t ctx_idx = memory.load16(
                active_context_index_read, at(ctx, offsetof(ActiveContextLayout, context_index)));
            if (!frame.is_invalid_word(ctx_idx)) {
                applied_context = true;
                memory.store16(channel_context_write,
                               at(channel, offsetof(SoundChannelLayout, context_index)),
                               ctx_idx & 0xffffu);
                const std::uint32_t cur_fl = memory.load32(
                    channel_flags_or40_read, at(channel, offsetof(SoundChannelLayout, flags)));
                memory.store32(channel_flags_or40_write,
                               at(channel, offsetof(SoundChannelLayout, flags)),
                               frame.or_flags(cur_fl, channel_flag_context_applied));
            } else {
                special_invalid = true;
            }
        }

        (void)memory.load32(component_map_id_read, at(comp, offsetof(SoundEffectComponentLayout, string_id)));
        const std::uint32_t prop = frame.call_property_id_map();
        bool applied_prop = false;
        if (!frame.is_invalid_word(prop)) {
            applied_prop = true;
            memory.store8(channel_property_write,
                          at(channel, offsetof(SoundChannelLayout, property_enum)),
                          prop & 0xffu);
            const std::uint32_t cur_fl = memory.load32(
                channel_flags_or200_read, at(channel, offsetof(SoundChannelLayout, flags)));
            memory.store32(channel_flags_or200_write,
                           at(channel, offsetof(SoundChannelLayout, flags)),
                           frame.or_flags(cur_fl, channel_flag_property_applied));
        }

        frame.finish();
        if (special_invalid) return Outcome::special_invalid_context;
        if (applied_context && applied_prop) return Outcome::applied_context_and_property;
        if (applied_prop) return Outcome::applied_property_only;
        return Outcome::unmapped_property;
    }
};

} // namespace halo2::native_sound_channel_properties
