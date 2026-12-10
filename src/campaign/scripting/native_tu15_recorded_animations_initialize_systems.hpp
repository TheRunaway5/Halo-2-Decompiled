#pragma once
// Native TU1.5 recorded animations data-array initializer (2035B0).
// Allocates a 0xF0-byte data_array header from the global allocator at
// 0x51DF2C via vtable[0], initializes it with run_16e450 (name at 0x4621E8,
// stride 0xA0, count 1, flags 0), sets flag bit 2 at header+0x2A, and stores
// the resulting header pointer into 0x5021FC.
#include <cstddef>
#include <cstdint>

namespace halo2::native_recorded_animations_initialize {

inline constexpr std::uint32_t allocator_ptr_global = 0x51df2cu;
inline constexpr std::uint32_t recorded_animations_global = 0x5021fcu;
inline constexpr std::uint32_t array_name_global = 0x4621e8u;
inline constexpr std::uint32_t data_array_init_target = 0x16e450u;

inline constexpr std::uint32_t header_alloc_bytes = 0xf0u;
inline constexpr std::uint32_t element_stride = 0xa0u;
inline constexpr std::uint32_t element_count = 1u;
inline constexpr std::uint32_t header_flag_bit = 0x04u;

struct DataArrayHeaderLayout {
    std::byte pad_00[0x2au];
    std::uint8_t flags; // +0x2A
};
static_assert(offsetof(DataArrayHeaderLayout, flags) == 0x2au);

inline std::uint32_t at(std::uint32_t base, std::uint32_t offset) { return base + offset; }

struct recorded_animations_initialize {
    enum class Access : unsigned {
        allocator_ptr_read,
        allocator_vtable_read,
        allocator_vfn_read,
        header_flags_read,
        header_flags_write,
        global_ptr_write,
    };

    enum class Outcome : unsigned {
        allocation_null,
        initialized,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame) {
        using enum Access;

        const std::uint32_t alloc_obj = memory.load32(allocator_ptr_read, allocator_ptr_global);
        const std::uint32_t vtable = memory.load32(allocator_vtable_read, alloc_obj);
        frame.prepare_alloc_call(alloc_obj, header_alloc_bytes);
        const std::uint32_t vfn = memory.load32(allocator_vfn_read, vtable);
        const std::uint32_t header = frame.call_allocator(vfn);

        Outcome outcome = Outcome::allocation_null;
        if (frame.header_non_null(header)) {
            frame.call_data_array_init(header, array_name_global, element_stride, element_count);
            const std::uint32_t old_flags = memory.load8(
                header_flags_read, at(header, offsetof(DataArrayHeaderLayout, flags)));
            const std::uint32_t new_flags = frame.or_header_flag(old_flags, header_flag_bit);
            memory.store8(header_flags_write, at(header, offsetof(DataArrayHeaderLayout, flags)), new_flags);
            frame.pop_ebx();
            outcome = Outcome::initialized;
        }

        frame.pop_edi();
        memory.store32(global_ptr_write, recorded_animations_global, header);
        frame.finish();
        return outcome;
    }
};

} // namespace halo2::native_recorded_animations_initialize
