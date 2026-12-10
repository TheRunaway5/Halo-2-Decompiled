#pragma once
// Native TU1.5 object cinematic-control flag mutator (BDF70).
// Looks up the object header for datum EAX in the object datum array
// ([0x4ECBD0]+0x44, 12-byte header stride) and sets or clears bit 19 (0x80000)
// in [object+4] depending on the byte argument at [ESP+4] (stdcall RET 4).
#include <cstddef>
#include <cstdint>

namespace halo2::native_object_set_cinematic_flag {

inline constexpr std::uint32_t objects_datum_array_global = 0x4ecbd0u;
inline constexpr std::uint32_t invalid_datum = 0xffffffffu;
inline constexpr std::uint32_t cinematic_flag_bit = 0x80000u;
inline constexpr std::uint32_t cinematic_flag_clear_mask = 0xfff7ffffu;
inline constexpr std::uint32_t stack_cleanup_bytes = 4u;

struct ObjectHeaderEntryLayout {
    std::byte pad_00[0x08u];
    std::uint32_t object_ptr; // +0x08
};
static_assert(offsetof(ObjectHeaderEntryLayout, object_ptr) == 0x08u);

struct ObjectBaseLayout {
    std::byte pad_00[0x04u];
    std::uint32_t flags; // +0x04
};
static_assert(offsetof(ObjectBaseLayout, flags) == 0x04u);

inline std::uint32_t at(std::uint32_t base, std::uint32_t offset) { return base + offset; }

struct object_set_cinematic_flag {
    enum class Access : unsigned {
        objects_array_read,
        objects_data_read,
        enable_arg_read,
        object_ptr_read,
        flags_read,
        flags_set_write,
        flags_clear_write,
    };

    enum class Outcome : unsigned {
        invalid_datum_noop,
        flag_set,
        flag_cleared,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame, std::uint32_t datum) {
        using enum Access;

        if (frame.is_invalid_datum(datum, invalid_datum)) {
            frame.finish_clear_or_noop(stack_cleanup_bytes);
            return Outcome::invalid_datum_noop;
        }

        const std::uint32_t arr = memory.load32(objects_array_read, objects_datum_array_global);
        const std::uint32_t data = memory.load32(objects_data_read, at(arr, 0x44u));
        const std::uint32_t enable = memory.load8(enable_arg_read, frame.esp_off(4u));
        const std::uint32_t idx3 = frame.scale_datum_index(datum);
        const std::uint32_t obj = memory.load32(
            object_ptr_read, at(data + idx3 * 4u, offsetof(ObjectHeaderEntryLayout, object_ptr)));
        const std::uint32_t flags_addr = frame.add_flags_offset(obj, offsetof(ObjectBaseLayout, flags));
        const bool want_set = frame.test_enable_byte(enable);
        const std::uint32_t cur_flags = memory.load32(flags_read, flags_addr);

        if (want_set) {
            const std::uint32_t next = frame.set_bit(cur_flags, cinematic_flag_bit);
            memory.store32(flags_set_write, flags_addr, next);
            frame.finish_set(stack_cleanup_bytes);
            return Outcome::flag_set;
        }

        const std::uint32_t next = frame.clear_bit(cur_flags, cinematic_flag_clear_mask);
        memory.store32(flags_clear_write, flags_addr, next);
        frame.finish_clear_or_noop(stack_cleanup_bytes);
        return Outcome::flag_cleared;
    }
};

} // namespace halo2::native_object_set_cinematic_flag
