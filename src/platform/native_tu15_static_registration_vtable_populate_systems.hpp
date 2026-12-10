#pragma once
// Native game logic for static registration vtable populator, 85E70.
// Populates the 43 static registration descriptor pointers (17 primary entries
// at +0x04..+0x44 and 26 secondary entries at +0x88..+0xEC) into the table
// passed in EAX, then writes the primary count (17) and secondary count (26)
// into the two caller-provided output pointers.
#include <array>
#include <cstddef>
#include <cstdint>

namespace halo2::native_static_registration_vtable_populate {

inline constexpr std::uint32_t primary_entry_count = 0x11u;
inline constexpr std::uint32_t secondary_entry_count = 0x1au;

struct StaticRegistrationTable {
    std::uint32_t primary_count;
    std::array<std::uint32_t, 32> primary_entries;
    std::uint32_t secondary_count;
    std::array<std::uint32_t, 32> secondary_entries;
};
static_assert(offsetof(StaticRegistrationTable, primary_entries) == 0x04u);
static_assert(offsetof(StaticRegistrationTable, secondary_count) == 0x84u);
static_assert(offsetof(StaticRegistrationTable, secondary_entries) == 0x88u);

struct RegistrationSlot {
    std::uint32_t offset;
    std::uint32_t descriptor_address;
};

inline constexpr std::array<RegistrationSlot, 43> registration_slots{{
    {0x04u, 0x485f84u}, {0x08u, 0x485f88u}, {0x0cu, 0x485f8cu}, {0x10u, 0x485f90u},
    {0x14u, 0x485f94u}, {0x18u, 0x485f98u}, {0x1cu, 0x485f9cu}, {0x20u, 0x485fa0u},
    {0x24u, 0x485fb0u}, {0x28u, 0x485fb4u}, {0x2cu, 0x485fe0u}, {0x30u, 0x485fe4u},
    {0x34u, 0x485fe8u}, {0x38u, 0x485fecu}, {0x3cu, 0x486000u}, {0x40u, 0x48601cu},
    {0x44u, 0x486020u},
    {0x88u, 0x485fa4u}, {0x8cu, 0x485fa8u}, {0x94u, 0x485ff0u}, {0x98u, 0x485ff4u},
    {0x9cu, 0x485ff8u}, {0xa0u, 0x485ffcu}, {0xa4u, 0x486028u}, {0xa8u, 0x485fc0u},
    {0xacu, 0x485fdcu}, {0x90u, 0x485facu}, {0xb0u, 0x486018u}, {0xb4u, 0x485fbcu},
    {0xb8u, 0x486004u}, {0xbcu, 0x486008u}, {0xc0u, 0x485fc4u}, {0xc4u, 0x485fccu},
    {0xc8u, 0x48600cu}, {0xccu, 0x486010u}, {0xd0u, 0x486014u}, {0xd4u, 0x485fd4u},
    {0xd8u, 0x485fd8u}, {0xdcu, 0x486024u}, {0xe0u, 0x485fc8u}, {0xe4u, 0x485fd0u},
    {0xe8u, 0x485fb8u}, {0xecu, 0x48602cu},
}};

namespace static_registration_vtable_populate {

enum class Access : unsigned {
    arg_primary_count_ptr_read,
    primary_count_write,
    secondary_count_write,
};

enum class Outcome : unsigned {
    populated,
};

template<class Memory, class Frame>
Outcome run(Memory &memory, Frame &frame) {
    const std::uint32_t table_base = frame.table_base();
    const std::uint32_t secondary_count_ptr = frame.secondary_count_ptr();

    for (std::size_t i = 0; i < registration_slots.size(); ++i) {
        const auto &slot = registration_slots[i];
        frame.store_registration_slot(i, table_base + slot.offset, slot.descriptor_address);
    }

    const std::uint32_t primary_count_ptr =
        memory.load32(Access::arg_primary_count_ptr_read, frame.arg_primary_count_ptr_address());
    memory.store32(Access::primary_count_write, primary_count_ptr, primary_entry_count);
    memory.store32(Access::secondary_count_write, secondary_count_ptr, secondary_entry_count);
    frame.finish();
    return Outcome::populated;
}

} // namespace static_registration_vtable_populate
} // namespace halo2::native_static_registration_vtable_populate
