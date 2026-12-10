#pragma once
// Native TU1.5 object damage receiver registration (E89B0).
// Looks up object datum [ESP+4] via [0x4ECBD0]+0x44 and its tag definition via
// [0x4F0414]; when tag+0x30C != -1 and bit 8 of tag+0x1F0 is set, queries the
// object's world position into a 12-byte stack buffer via 0xBBE00 and registers
// the receiver via direct 0x1E9290 (RET 4).
#include <cstddef>
#include <cstdint>

namespace halo2::native_damage_receiver_register {

inline constexpr std::uint32_t stack_frame_bytes = 0xcu;
inline constexpr std::uint32_t object_header_array_global = 0x4ecbd0u;
inline constexpr std::uint32_t array_data_offset = 0x44u;
inline constexpr std::uint32_t header_ptr_offset = 0x8u;
inline constexpr std::uint32_t tag_instances_global = 0x4f0414u;
inline constexpr std::uint32_t tag_instance_def_offset = 0x8u;
inline constexpr std::uint32_t invalid_datum = 0xffffffffu;
inline constexpr std::uint32_t receiver_enabled_bit_shift = 0x8u;

inline constexpr std::uint32_t object_position_target = 0xbbe00u;
inline constexpr std::uint32_t receiver_create_target = 0x1e9290u;

struct ObjectTagHeaderLayout {
    std::uint32_t tag_datum; // +0x00
};
static_assert(offsetof(ObjectTagHeaderLayout, tag_datum) == 0x0u);

struct ObjectTagDamageReceiverLayout {
    std::byte pad_00[0x1f0];
    std::uint32_t flags;             // +0x1f0 (bit 8 enables damage receiver)
    std::byte pad_1f4[0x118];
    std::uint32_t receiver_tag;      // +0x30c
    std::uint16_t receiver_param;    // +0x310
};
static_assert(offsetof(ObjectTagDamageReceiverLayout, flags) == 0x1f0u);
static_assert(offsetof(ObjectTagDamageReceiverLayout, receiver_tag) == 0x30cu);
static_assert(offsetof(ObjectTagDamageReceiverLayout, receiver_param) == 0x310u);

inline std::uint32_t at(std::uint32_t base, std::uint32_t offset) { return base + offset; }

struct damage_receiver_register {
    enum class Access : unsigned {
        object_array_ptr,
        object_headers_ptr,
        object_datum_arg,
        object_ptr_read,
        object_tag_datum,
        tag_instances_ptr,
        tag_def_ptr,
        receiver_tag_read,
        tag_flags_read,
        receiver_param_read,
    };

    enum class Outcome : unsigned {
        no_receiver_tag,
        receiver_flag_clear,
        registered,
    };

    struct Kept {
        std::uint32_t receiver_tag;
        std::uint32_t object_datum;
        std::uint32_t pos_buf;
        std::uint32_t tag_def;
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame) {
        using enum Access;

        const std::uint32_t arr = memory.load32(object_array_ptr, object_header_array_global);
        const std::uint32_t headers = memory.load32(object_headers_ptr, at(arr, array_data_offset));
        frame.open_frame();
        const std::uint32_t obj_datum = memory.load32(object_datum_arg, frame.object_arg_addr());
        const std::uint32_t slot_words = frame.slot_triple_index(obj_datum);
        const std::uint32_t obj_ptr = memory.load32(object_ptr_read, headers + slot_words * 4u + header_ptr_offset);
        const std::uint32_t tag_datum =
            memory.load32(object_tag_datum, at(obj_ptr, offsetof(ObjectTagHeaderLayout, tag_datum)));
        const std::uint32_t tags = memory.load32(tag_instances_ptr, tag_instances_global);
        const std::uint32_t tag_off = frame.tag_offset_and_save_edi(tag_datum);
        const std::uint32_t tag_def = memory.load32(tag_def_ptr, tags + tag_off + tag_instance_def_offset);
        const std::uint32_t receiver_tag =
            memory.load32(receiver_tag_read, at(tag_def, offsetof(ObjectTagDamageReceiverLayout, receiver_tag)));

        if (frame.is_invalid_datum(receiver_tag)) {
            frame.close_frame();
            return Outcome::no_receiver_tag;
        }

        const std::uint32_t tag_flags =
            memory.load32(tag_flags_read, at(tag_def, offsetof(ObjectTagDamageReceiverLayout, flags)));
        if (!frame.test_receiver_enabled(tag_flags)) {
            frame.close_frame();
            return Outcome::receiver_flag_clear;
        }

        Kept kept{receiver_tag, obj_datum, 0u, tag_def};
        frame.call_object_position(kept);
        frame.zero_ecx();
        const std::uint32_t param = memory.load16(
            receiver_param_read, at(kept.tag_def, offsetof(ObjectTagDamageReceiverLayout, receiver_param)));
        frame.call_receiver_create(param, kept);
        frame.pop_esi();
        frame.close_frame();
        return Outcome::registered;
    }
};

} // namespace halo2::native_damage_receiver_register
