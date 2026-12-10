#pragma once
// Native game logic for AI prop allocate and initialize, 274490.
// Allocates a prop datum via 0x274200(clump_handle, desc->type_word) using
// descriptor pointer EBX; when the allocated handle is not NONE (-1), resolves
// the prop entry in prop_table->data + (handle & 0xFFFF) * 0xC4 and populates
// it via 0x274020, returning the prop handle in EAX.
#include <cstddef>
#include <cstdint>

namespace halo2::native_ai_prop_allocate_and_initialize {

inline constexpr std::uint32_t prop_table_ptr_global = 0x50eef4u;
inline constexpr std::uint32_t prop_allocate_target = 0x274200u;
inline constexpr std::uint32_t prop_populate_target = 0x274020u;
inline constexpr std::uint32_t invalid_handle = 0xffffffffu;
inline constexpr std::uint32_t datum_index_mask = 0xffffu;
inline constexpr std::uint32_t prop_entry_stride = 0xc4u;

struct PropDescriptor {
    std::uint16_t flags_word;
    std::uint16_t pad_02;
    std::uint32_t object_handle;
    std::uint16_t prop_type;
    std::uint16_t pad_0a;
};
static_assert(offsetof(PropDescriptor, flags_word) == 0x00u);
static_assert(offsetof(PropDescriptor, object_handle) == 0x04u);
static_assert(offsetof(PropDescriptor, prop_type) == 0x08u);

struct DatumTableHeader {
    std::uint8_t pad_00[0x44];
    std::uint32_t data_base;
};
static_assert(offsetof(DatumTableHeader, data_base) == 0x44u);

namespace ai_prop_allocate_and_initialize {

enum class Access : unsigned {
    desc_type_alloc_read,
    arg_clump_read,
    prop_table_read,
    prop_data_base_read,
    desc_type_init_read,
    desc_object_read,
    desc_flags_read,
};

enum class Outcome : unsigned {
    allocation_failed,
    allocated_and_initialized,
};

template<class Memory, class Frame>
Outcome run(Memory &memory, Frame &frame) {
    frame.clear_eax();
    const std::uint32_t desc = frame.descriptor_ptr();
    (void)memory.load16(Access::desc_type_alloc_read, desc + offsetof(PropDescriptor, prop_type));
    frame.save_ebp();
    const std::uint32_t clump = memory.load32(Access::arg_clump_read, frame.current_esp() + 8u);
    frame.push_alloc_args_and_call(clump, prop_allocate_target);

    if (frame.capture_and_check_invalid(invalid_handle)) {
        frame.finish();
        return Outcome::allocation_failed;
    }

    const std::uint32_t table = memory.load32(Access::prop_table_read, prop_table_ptr_global);
    const std::uint32_t data_base = memory.load32(Access::prop_data_base_read,
        table + offsetof(DatumTableHeader, data_base));
    frame.prepare_entry_offset(datum_index_mask, prop_entry_stride);

    const std::uint32_t desc_after = frame.descriptor_ptr();
    (void)memory.load16(Access::desc_type_init_read, desc_after + offsetof(PropDescriptor, prop_type));
    frame.add_data_base(data_base);
    (void)memory.load32(Access::desc_object_read, desc_after + offsetof(PropDescriptor, object_handle));
    frame.push_type_and_set_clump();
    (void)memory.load16(Access::desc_flags_read, desc_after + offsetof(PropDescriptor, flags_word));
    frame.call_populate_and_restore_edi(prop_populate_target);
    frame.finish();
    return Outcome::allocated_and_initialized;
}

} // namespace ai_prop_allocate_and_initialize
} // namespace halo2::native_ai_prop_allocate_and_initialize
