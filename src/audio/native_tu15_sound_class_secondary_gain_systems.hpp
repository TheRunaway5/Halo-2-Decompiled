#pragma once
// Native TU1.5 sound class secondary gain query (21F7F0).
// Resolves the sound_classes tag from scenario sound globals ([0x4ECC1C]+0xC0/+0xC4),
// reads the class secondary gain at class_entry[sound_def->class_byte * 0x5C + 0x24],
// adds the mix group secondary gain from [0x52D664]->entries[sound_def->mix_byte * 0x14 + 0x04],
// and returns the float bit pattern in EAX (and XMM0).
#include <cstddef>
#include <cstdint>

namespace halo2::native_sound_class_secondary_gain {

inline constexpr std::uint32_t scenario_globals_global = 0x4ecc1cu;
inline constexpr std::uint32_t tag_instances_global = 0x4f0414u;
inline constexpr std::uint32_t sound_mix_globals_global = 0x52d664u;
inline constexpr std::uint32_t sound_class_stride = 0x5cu;
inline constexpr std::uint32_t stack_frame_bytes = 8u;

struct ScenarioGlobalsLayout {
    std::byte pad_00[0xc0u];
    std::uint32_t sound_globals_count; // +0xC0
    std::uint32_t sound_globals_data;  // +0xC4
};
static_assert(offsetof(ScenarioGlobalsLayout, sound_globals_count) == 0xc0u);
static_assert(offsetof(ScenarioGlobalsLayout, sound_globals_data) == 0xc4u);

struct SoundGlobalsBlockLayout {
    std::uint32_t pad_00;
    std::uint32_t sound_classes_tag; // +0x04
};
static_assert(offsetof(SoundGlobalsBlockLayout, sound_classes_tag) == 0x04u);

struct TagInstanceEntryLayout {
    std::byte pad_00[0x08u];
    std::uint32_t definition_ptr; // +0x08
    std::uint32_t pad_0c;
};
static_assert(offsetof(TagInstanceEntryLayout, definition_ptr) == 0x08u);
static_assert(sizeof(TagInstanceEntryLayout) == 0x10u);

struct SoundClassesDefLayout {
    std::uint32_t count; // +0x00
    std::uint32_t data;  // +0x04
};
static_assert(offsetof(SoundClassesDefLayout, data) == 0x04u);

struct SoundDefGainKeysLayout {
    std::byte pad_00[2];
    std::int8_t sound_class; // +0x02
    std::byte pad_03[8];
    std::int8_t mix_group;   // +0x0B
};
static_assert(offsetof(SoundDefGainKeysLayout, sound_class) == 0x02u);
static_assert(offsetof(SoundDefGainKeysLayout, mix_group) == 0x0bu);

struct SoundMixGlobalsLayout {
    std::byte pad_00[0x0cu];
    std::uint32_t entries_ptr; // +0x0C
};
static_assert(offsetof(SoundMixGlobalsLayout, entries_ptr) == 0x0cu);

inline std::uint32_t at(std::uint32_t base, std::uint32_t offset) { return base + offset; }

struct sound_class_secondary_gain {
    enum class Access : unsigned {
        scenario_ptr_read,
        globals_count_read,
        globals_data_read,
        classes_tag_read,
        tag_instances_read,
        classes_def_read,
        sound_class_key_read,
        classes_data_read,
        class_gain_read,
        mix_group_key_read,
        mix_globals_read,
        mix_entries_read,
        mix_gain_read,
        local_mix_write,
        local_mix_sse_read,
        local_class_write,
        local_class_sse_read,
        local_sum_write,
        local_sum_ret_read,
    };

    enum class Outcome : unsigned {
        resolved_from_globals,
        resolved_null_globals,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame, std::uint32_t sound_def) {
        using enum Access;

        const std::uint32_t scen = memory.load32(scenario_ptr_read, scenario_globals_global);
        const std::uint32_t gcnt = memory.load32(
            globals_count_read, at(scen, offsetof(ScenarioGlobalsLayout, sound_globals_count)));
        frame.sub_stack();

        std::uint32_t gblock = 0u;
        bool has_globals = false;
        if (frame.test_nonzero(gcnt)) {
            gblock = memory.load32(globals_data_read, at(scen, offsetof(ScenarioGlobalsLayout, sound_globals_data)));
            has_globals = true;
        } else {
            gblock = frame.zero_eax();
        }

        const std::uint32_t cls_tag = memory.load32(
            classes_tag_read, at(gblock, offsetof(SoundGlobalsBlockLayout, sound_classes_tag)));
        const std::uint32_t tags = memory.load32(tag_instances_read, tag_instances_global);
        const std::uint32_t tag_off = frame.compute_tag_off(cls_tag);
        const std::uint32_t cls_def = memory.load32(
            classes_def_read, tags + tag_off + offsetof(TagInstanceEntryLayout, definition_ptr));

        const std::uint32_t cls_key = memory.load8(
            sound_class_key_read, at(sound_def, offsetof(SoundDefGainKeysLayout, sound_class)));
        const std::uint32_t cls_data = memory.load32(
            classes_data_read, at(cls_def, offsetof(SoundClassesDefLayout, data)));
        const std::uint32_t cls_off = frame.mul_class_stride(cls_key);
        const std::uint32_t cls_gain = memory.load32(class_gain_read, cls_data + cls_off + 0x24u);

        const std::uint32_t mix_key = memory.load8(
            mix_group_key_read, at(sound_def, offsetof(SoundDefGainKeysLayout, mix_group)));
        const std::uint32_t mix_idx5 = frame.compute_mix_idx5(mix_key);
        const std::uint32_t mix_glob = memory.load32(mix_globals_read, sound_mix_globals_global);
        const std::uint32_t mix_entries = memory.load32(
            mix_entries_read, at(mix_glob, offsetof(SoundMixGlobalsLayout, entries_ptr)));
        const std::uint32_t mix_gain = memory.load32(mix_gain_read, mix_entries + mix_idx5 * 4u + 4u);

        memory.store32(local_mix_write, frame.esp_off(4u), mix_gain);
        const std::uint32_t lhs = memory.load32(local_mix_sse_read, frame.esp_off(4u));
        memory.store32(local_class_write, frame.esp_off(0u), cls_gain);
        const std::uint32_t rhs = memory.load32(local_class_sse_read, frame.esp_off(0u));
        const std::uint32_t sum = frame.add_gains(lhs, rhs);
        memory.store32(local_sum_write, frame.esp_off(0u), sum);
        (void)memory.load32(local_sum_ret_read, frame.esp_off(0u));

        frame.finish();
        return has_globals ? Outcome::resolved_from_globals : Outcome::resolved_null_globals;
    }
};

} // namespace halo2::native_sound_class_secondary_gain
