#pragma once
// Native TU1.5 sound extra-info lookup by tag and source handle (18FE80).
// Resolves the sound extra-info block for (tag_datum=ECX, source_handle=EDX):
//   - source_handle == -1: direct lookup on 'snd!' tag_datum via gestalt +0x34.
//   - top 2 bits == 0: validates 'snd!' tag_datum and tail-jumps to 0x21FEB0.
//   - top 2 bits == 1: reads globals (0x4ECC1C)->+0xC0/+0xC4->+0x0C tag, indexes +0x04 by (EDX & 0x3FFFFFFF)*0x38 + 4.
//   - top 2 bits == 2: reads scenario (0x4ECC20)->+0x324 tag, indexes +0x04 by (EDX & 0x3FFFFFFF)*0x38 + 4.
//   - top 2 bits == 3: returns 0.
#include <cstddef>
#include <cstdint>

namespace halo2::native_sound_source_extra_info {

inline constexpr std::uint32_t tag_instances_global = 0x4f0414u;
inline constexpr std::uint32_t sound_gestalt_global = 0x52d664u;
inline constexpr std::uint32_t globals_ptr_global = 0x4ecc1cu;
inline constexpr std::uint32_t scenario_ptr_global = 0x4ecc20u;
inline constexpr std::uint32_t def_extra_info_target = 0x21feb0u;

inline constexpr std::uint32_t invalid_datum = 0xffffffffu;
inline constexpr std::uint32_t sound_group_tag = 0x736e6421u; // 'snd!'
inline constexpr std::uint32_t invalid_extra_index = 0xffu;
inline constexpr std::uint32_t extra_info_stride = 0x34u;
inline constexpr std::uint32_t indexed_record_stride = 0x38u;
inline constexpr std::uint32_t source_index_mask = 0x3fffffffu;
inline constexpr std::uint32_t source_kind_shift = 0x1eu;

struct TagInstanceLayout {
    std::uint32_t group_tag;      // +0x00
    std::uint32_t datum_handle;   // +0x04
    std::uint32_t definition_ptr; // +0x08
    std::uint32_t pad_0c;
};
static_assert(offsetof(TagInstanceLayout, group_tag) == 0x00u);
static_assert(offsetof(TagInstanceLayout, definition_ptr) == 0x08u);
static_assert(sizeof(TagInstanceLayout) == 0x10u);

struct SoundDefinitionLayout {
    std::byte pad_00[0x0du];
    std::uint8_t extra_info_index; // +0x0D
};
static_assert(offsetof(SoundDefinitionLayout, extra_info_index) == 0x0du);

struct SoundGestaltLayout {
    std::byte pad_00[0x34u];
    std::uint32_t extra_infos_data; // +0x34
};
static_assert(offsetof(SoundGestaltLayout, extra_infos_data) == 0x34u);

struct GlobalsSoundRefLayout {
    std::byte pad_00[0xc0u];
    std::uint32_t block_count; // +0xC0
    std::uint32_t block_data;  // +0xC4
};
static_assert(offsetof(GlobalsSoundRefLayout, block_count) == 0xc0u);
static_assert(offsetof(GlobalsSoundRefLayout, block_data) == 0xc4u);

struct GlobalsSoundEntryLayout {
    std::byte pad_00[0x0cu];
    std::uint32_t tag_datum; // +0x0C
};
static_assert(offsetof(GlobalsSoundEntryLayout, tag_datum) == 0x0cu);

struct ScenarioSoundRefLayout {
    std::byte pad_00[0x324u];
    std::uint32_t tag_datum; // +0x324
};
static_assert(offsetof(ScenarioSoundRefLayout, tag_datum) == 0x324u);

struct IndexedTableDefLayout {
    std::uint32_t count; // +0x00
    std::uint32_t data;  // +0x04
};
static_assert(offsetof(IndexedTableDefLayout, data) == 0x04u);

inline std::uint32_t widen8(std::uint32_t raw) {
    return static_cast<std::uint32_t>(static_cast<std::int32_t>(static_cast<std::int8_t>(raw & 0xffu)));
}
inline std::uint32_t widen16(std::uint32_t raw) {
    return static_cast<std::uint32_t>(static_cast<std::int32_t>(static_cast<std::int16_t>(raw & 0xffffu)));
}
inline std::uint32_t at(std::uint32_t base, std::uint32_t offset) { return base + offset; }

struct sound_source_extra_info {
    enum class Access : unsigned {
        direct_tags_ptr,
        direct_group_read,
        direct_def_ptr,
        direct_extra_idx_read,
        direct_gestalt_ptr,
        direct_extras_data_ptr,
        scenario_ptr_read,
        scenario_tag_read,
        indexed_tags_ptr,
        indexed_def_ptr,
        indexed_table_data_read,
        globals_ptr_read,
        globals_block_count_read,
        globals_block_data_read,
        globals_tag_read,
        kind0_tags_ptr,
        kind0_group_read,
        kind0_def_ptr,
    };

    enum class Outcome : unsigned {
        direct_invalid_datum,
        direct_not_sound_tag,
        direct_no_extra_info,
        direct_extra_info_found,
        kind0_not_sound_tag,
        kind0_tail_forwarded,
        kind1_empty_blocks,
        kind1_null_block_data,
        kind1_extra_info_found,
        kind2_extra_info_found,
        indexed_invalid_tag,
        kind3_unsupported,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame, std::uint32_t tag_datum, std::uint32_t source_handle) {
        using enum Access;

        if (frame.prologue_is_direct(source_handle)) {
            if (frame.direct_is_invalid_tag(tag_datum, source_handle)) {
                frame.finish_null();
                return Outcome::direct_invalid_datum;
            }
            const std::uint32_t tags = memory.load32(direct_tags_ptr, tag_instances_global);
            const std::uint32_t signed_off = frame.signed_tag_off(tag_datum);
            const std::uint32_t group = memory.load32(direct_group_read, tags + signed_off);
            if (!frame.is_sound_group(group)) {
                frame.finish_null();
                return Outcome::direct_not_sound_tag;
            }
            const std::uint32_t tag_off = frame.unsigned_tag_off(tag_datum);
            const std::uint32_t def = memory.load32(
                direct_def_ptr, tags + tag_off + offsetof(TagInstanceLayout, definition_ptr));
            const std::uint32_t idx_byte = memory.load8(
                direct_extra_idx_read, at(def, offsetof(SoundDefinitionLayout, extra_info_index)));
            if (frame.is_invalid_extra_index(idx_byte)) {
                frame.zero_eax();
                frame.finish_null();
                return Outcome::direct_no_extra_info;
            }
            const std::uint32_t gestalt = memory.load32(direct_gestalt_ptr, sound_gestalt_global);
            const std::uint32_t data = memory.load32(
                direct_extras_data_ptr, at(gestalt, offsetof(SoundGestaltLayout, extra_infos_data)));
            frame.finish_direct_found(idx_byte, data);
            return Outcome::direct_extra_info_found;
        }

        const unsigned kind = frame.decode_source_kind(source_handle);
        if (kind == 0u) {
            const std::uint32_t tags = memory.load32(kind0_tags_ptr, tag_instances_global);
            const std::uint32_t signed_off = frame.signed_tag_off(tag_datum);
            const std::uint32_t group = memory.load32(kind0_group_read, tags + signed_off);
            if (!frame.is_sound_group(group)) {
                frame.finish_null();
                return Outcome::kind0_not_sound_tag;
            }
            const std::uint32_t tag_off = frame.unsigned_tag_off(tag_datum);
            (void)memory.load32(kind0_def_ptr, tags + tag_off + offsetof(TagInstanceLayout, definition_ptr));
            frame.tail_enter_def_extra_info();
            return Outcome::kind0_tail_forwarded;
        }

        std::uint32_t resolved_tag = invalid_datum;
        if (kind == 1u) {
            const std::uint32_t globals = memory.load32(globals_ptr_read, globals_ptr_global);
            const std::uint32_t count = memory.load32(
                globals_block_count_read, at(globals, offsetof(GlobalsSoundRefLayout, block_count)));
            if (!frame.test_nonzero(count)) {
                frame.finish_null();
                return Outcome::kind1_empty_blocks;
            }
            const std::uint32_t blk = memory.load32(
                globals_block_data_read, at(globals, offsetof(GlobalsSoundRefLayout, block_data)));
            if (!frame.test_nonzero(blk)) {
                frame.finish_null();
                return Outcome::kind1_null_block_data;
            }
            resolved_tag = memory.load32(
                globals_tag_read, at(blk, offsetof(GlobalsSoundEntryLayout, tag_datum)));
        } else if (kind == 2u) {
            const std::uint32_t scenario = memory.load32(scenario_ptr_read, scenario_ptr_global);
            resolved_tag = memory.load32(
                scenario_tag_read, at(scenario, offsetof(ScenarioSoundRefLayout, tag_datum)));
        } else {
            frame.finish_null();
            return Outcome::kind3_unsupported;
        }

        if (frame.cmp_invalid_tag(resolved_tag)) {
            frame.finish_null();
            return Outcome::indexed_invalid_tag;
        }

        const std::uint32_t tags = memory.load32(indexed_tags_ptr, tag_instances_global);
        const std::uint32_t tag_off = frame.unsigned_tag_off(resolved_tag);
        const std::uint32_t def = memory.load32(
            indexed_def_ptr, tags + tag_off + offsetof(TagInstanceLayout, definition_ptr));
        const std::uint32_t table_data = memory.load32(
            indexed_table_data_read, at(def, offsetof(IndexedTableDefLayout, data)));
        frame.finish_indexed_found(table_data, source_handle);
        return (kind == 1u) ? Outcome::kind1_extra_info_found : Outcome::kind2_extra_info_found;
    }
};

} // namespace halo2::native_sound_source_extra_info
