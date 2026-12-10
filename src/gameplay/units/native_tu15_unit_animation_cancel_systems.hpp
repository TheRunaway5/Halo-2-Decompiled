#pragma once
// Native TU1.5 unit animation overlay canceler (116790).
// Looks up a unit's animation state block ([unit+0x33E] relative to unit ptr)
// and cancels a matching animation ID across primary slot (+0x9C..+0xB8),
// secondary slot (+0xBC..+0xD8), or active overlay queried via 0x111D10 and
// cleared via 0x111B10. Returns AL = 1 if canceled, 0 otherwise (RET 4).
#include <cstddef>
#include <cstdint>

namespace halo2::native_unit_animation_cancel {

inline constexpr std::uint32_t object_header_array_global = 0x4ecbd0u;
inline constexpr std::uint32_t array_data_offset = 0x44u;
inline constexpr std::uint32_t header_ptr_offset = 0x8u;
inline constexpr std::uint32_t default_blend_weight_global = 0x46a0d0u;
inline constexpr std::uint32_t cancel_blend_time_bits = 0x3e88b439u;
inline constexpr std::uint32_t invalid_handle = 0xffffffffu;
inline constexpr std::uint32_t overlay_clear_mode_0 = 0x7000001u;
inline constexpr std::uint32_t overlay_clear_mode_rest = 0x7000101u;

inline constexpr std::uint32_t blend_reset_target = 0xbc380u;
inline constexpr std::uint32_t overlay_query_target = 0x111d10u;
inline constexpr std::uint32_t overlay_apply_target = 0x111b10u;

struct UnitObjectAnimHeaderLayout {
    std::byte pad_00[0x33e];
    std::int16_t anim_state_offset; // +0x33e
};
static_assert(offsetof(UnitObjectAnimHeaderLayout, anim_state_offset) == 0x33eu);

struct AnimSlotLayout {
    std::uint32_t header_id;      // +0x00 (0x9c / 0xbc)
    std::uint16_t word_04;        // +0x04 (0xa0 / 0xc0)
    std::uint16_t word_06;        // +0x06 (0xa2 / 0xc2)
    std::uint32_t anim_id;        // +0x08 (0xa4 / 0xc4)
    std::uint8_t byte_0c;         // +0x0c (0xa8 / 0xc8)
    std::uint8_t byte_0d;         // +0x0d (0xa9 / 0xc9)
    std::uint16_t word_0e;        // +0x0e (0xaa / 0xca)
    std::uint8_t byte_10;         // +0x10 (0xac / 0xcc)
    std::uint8_t byte_11;         // +0x11 (0xad / 0xcd)
    std::uint16_t word_12;        // +0x12 (0xae / 0xce)
    std::uint16_t word_14;        // +0x14 (0xb0 / 0xd0)
    std::uint16_t word_16;        // +0x16 (0xb2 / 0xd2)
    std::uint32_t blend_weight;   // +0x18 (0xb4 / 0xd4)
    std::uint32_t elapsed_time;   // +0x1c (0xb8 / 0xd8)
};
static_assert(offsetof(AnimSlotLayout, anim_id) == 0x8u);
static_assert(offsetof(AnimSlotLayout, blend_weight) == 0x18u);
static_assert(offsetof(AnimSlotLayout, elapsed_time) == 0x1cu);
static_assert(sizeof(AnimSlotLayout) == 0x20u);

inline constexpr std::uint32_t slot0_base_offset = 0x9cu;
inline constexpr std::uint32_t slot1_base_offset = 0xbcu;

inline std::uint32_t widen16(std::uint32_t raw) {
    return static_cast<std::uint32_t>(static_cast<std::int32_t>(static_cast<std::int16_t>(raw & 0xffffu)));
}

inline std::uint32_t at(std::uint32_t base, std::uint32_t offset) { return base + offset; }

struct unit_animation_cancel {
    enum class Access : unsigned {
        object_array_ptr,
        object_headers_ptr,
        unit_object_ptr,
        anim_state_offset_read,
        slot0_anim_id_read,
        target_anim_arg,
        s0_header_id,
        s0_word_04,
        s0_word_06,
        s0_elapsed,
        s0_default_weight,
        s0_byte_10,
        s0_byte_11,
        s0_word_12,
        s0_blend_weight,
        s0_word_14,
        s0_word_16,
        s0_anim_id,
        s0_byte_0c,
        s0_byte_0d,
        s0_word_0e,
        slot1_anim_id_read,
        s1_header_id,
        s1_word_04,
        s1_word_06,
        s1_elapsed,
        s1_default_weight,
        s1_byte_10,
        s1_byte_11,
        s1_word_12,
        s1_blend_weight,
        s1_word_14,
        s1_word_16,
        s1_anim_id,
        s1_byte_0c,
        s1_byte_0d,
        s1_word_0e,
        overlay_anim_id_read,
    };

    enum class Outcome : unsigned {
        canceled_slot0,
        canceled_slot1,
        canceled_overlay,
        query_not_active,
        query_id_mismatch,
    };

    template<class Memory, class Frame>
    static void clear_slot(Memory &memory, Frame &frame, std::uint32_t slot_base, std::uint32_t unit_datum,
                           bool is_slot1) {
        using enum Access;
        const std::uint32_t zero_f = frame.zero_xmm0();
        const std::uint32_t neg1 = frame.set_ecx_invalid();
        const auto s = [&](Access a0, Access a1) { return is_slot1 ? a1 : a0; };

        memory.store32(s(s0_header_id, s1_header_id), at(slot_base, offsetof(AnimSlotLayout, header_id)), neg1);
        memory.store16(s(s0_word_04, s1_word_04), at(slot_base, offsetof(AnimSlotLayout, word_04)), neg1);
        memory.store16(s(s0_word_06, s1_word_06), at(slot_base, offsetof(AnimSlotLayout, word_06)), neg1);
        memory.store32(s(s0_elapsed, s1_elapsed), at(slot_base, offsetof(AnimSlotLayout, elapsed_time)), zero_f);

        const std::uint32_t def_w = memory.load32(s(s0_default_weight, s1_default_weight), default_blend_weight_global);
        frame.push_blend_and_set_esi(unit_datum, is_slot1);

        memory.store8(s(s0_byte_10, s1_byte_10), at(slot_base, offsetof(AnimSlotLayout, byte_10)), 0u);
        memory.store8(s(s0_byte_11, s1_byte_11), at(slot_base, offsetof(AnimSlotLayout, byte_11)), 0u);
        memory.store16(s(s0_word_12, s1_word_12), at(slot_base, offsetof(AnimSlotLayout, word_12)), 0u);
        memory.store32(s(s0_blend_weight, s1_blend_weight), at(slot_base, offsetof(AnimSlotLayout, blend_weight)), def_w);
        memory.store16(s(s0_word_14, s1_word_14), at(slot_base, offsetof(AnimSlotLayout, word_14)), 0u);
        memory.store16(s(s0_word_16, s1_word_16), at(slot_base, offsetof(AnimSlotLayout, word_16)), 0u);
        memory.store32(s(s0_anim_id, s1_anim_id), at(slot_base, offsetof(AnimSlotLayout, anim_id)), neg1);
        memory.store8(s(s0_byte_0c, s1_byte_0c), at(slot_base, offsetof(AnimSlotLayout, byte_0c)), neg1);
        memory.store8(s(s0_byte_0d, s1_byte_0d), at(slot_base, offsetof(AnimSlotLayout, byte_0d)), neg1);
        memory.store16(s(s0_word_0e, s1_word_0e), at(slot_base, offsetof(AnimSlotLayout, word_0e)), neg1);

        frame.call_blend_reset(is_slot1);
    }

    template<class Memory, class Frame>
    static Outcome cancel(Memory &memory, Frame &frame, std::uint32_t unit_datum) {
        using enum Access;

        frame.push_local_ecx();
        const std::uint32_t arr = memory.load32(object_array_ptr, object_header_array_global);
        const std::uint32_t headers = memory.load32(object_headers_ptr, at(arr, array_data_offset));
        const std::uint32_t slot_words = frame.slot_triple_index(unit_datum);
        const std::uint32_t unit_ptr = memory.load32(unit_object_ptr, headers + slot_words * 4u + header_ptr_offset);
        const std::uint32_t rel_off = widen16(memory.load16(
            anim_state_offset_read, at(unit_ptr, offsetof(UnitObjectAnimHeaderLayout, anim_state_offset))));
        frame.push_ebx();
        const std::uint32_t anim_state = frame.add_anim_base(rel_off, unit_ptr);
        const std::uint32_t slot0_id = memory.load32(
            slot0_anim_id_read, at(anim_state + slot0_base_offset, offsetof(AnimSlotLayout, anim_id)));
        frame.push_ebp();
        const std::uint32_t target_id = memory.load32(target_anim_arg, frame.target_arg_addr());
        const bool match0 = frame.zero_ebx_cmp_and_save_esi(slot0_id, target_id);
        if (match0) {
            clear_slot(memory, frame, anim_state + slot0_base_offset, unit_datum, false);
            frame.return_slot0();
            return Outcome::canceled_slot0;
        }

        const std::uint32_t slot1_id = memory.load32(
            slot1_anim_id_read, at(anim_state + slot1_base_offset, offsetof(AnimSlotLayout, anim_id)));
        if (frame.cmp_equal(slot1_id, target_id)) {
            clear_slot(memory, frame, anim_state + slot1_base_offset, unit_datum, true);
            frame.return_slot1();
            return Outcome::canceled_slot1;
        }

        if (!frame.call_overlay_query(unit_datum)) {
            frame.return_not_canceled();
            return Outcome::query_not_active;
        }

        const std::uint32_t found_id = memory.load32(overlay_anim_id_read, frame.overlay_id_addr());
        if (!frame.cmp_equal(found_id, frame.live_target_id())) {
            frame.return_not_canceled();
            return Outcome::query_id_mismatch;
        }

        frame.call_overlay_clear();
        frame.return_overlay();
        return Outcome::canceled_overlay;
    }
};

} // namespace halo2::native_unit_animation_cancel
