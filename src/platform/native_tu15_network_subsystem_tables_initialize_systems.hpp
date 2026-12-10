#pragma once
// Native game logic for network subsystem tables initializer, 69220.
// Binds the three static network subsystem table pointers (0x4DC054 -> 0x555808,
// 0x4DC04C -> 0x5539B0, 0x4DC050 -> 0x554BD4), clears the two 0x84-byte
// registration banks at 0x555808 and 0x55588C (sentinel -1 count + 32 zeroed
// slots each), invokes 85E70 to populate the 43 descriptor entries and local
// counts, stores the two returned counts into the bank headers, and sets the
// subsystem-ready byte at 0x4DC040 to 1.
#include <cstddef>
#include <cstdint>

namespace halo2::native_network_subsystem_tables_initialize {

inline constexpr std::uint32_t initialized_flag_global = 0x4dc040u;
inline constexpr std::uint32_t primary_buffer_ptr_global = 0x4dc04cu;
inline constexpr std::uint32_t secondary_buffer_ptr_global = 0x4dc050u;
inline constexpr std::uint32_t registration_table_ptr_global = 0x4dc054u;

inline constexpr std::uint32_t primary_buffer_address = 0x5539b0u;
inline constexpr std::uint32_t secondary_buffer_address = 0x554bd4u;
inline constexpr std::uint32_t registration_table_address = 0x555808u;

inline constexpr std::uint32_t bank_slot_count = 0x20u;
inline constexpr std::uint32_t uninitialized_count = 0xffffffffu;

struct RegistrationBanks {
    std::uint32_t primary_count;
    std::uint32_t primary_slots[32];
    std::uint32_t secondary_count;
    std::uint32_t secondary_slots[32];
};
static_assert(offsetof(RegistrationBanks, primary_count) == 0x00u);
static_assert(offsetof(RegistrationBanks, primary_slots) == 0x04u);
static_assert(offsetof(RegistrationBanks, secondary_count) == 0x84u);
static_assert(offsetof(RegistrationBanks, secondary_slots) == 0x88u);

namespace network_subsystem_tables_initialize {

enum class Access : unsigned {
    table_ptr_write,
    primary_buf_ptr_write,
    secondary_buf_ptr_write,
    bank0_count_init_write,
    bank1_count_init_write,
    table_ptr_before_call_read,
    table_ptr_after_call_read,
    local_primary_count_read,
    local_secondary_count_read,
    bank0_count_final_write,
    bank1_count_final_write,
    initialized_flag_write,
};

enum class Outcome : unsigned {
    initialized,
};

template<class Memory, class Frame>
Outcome run(Memory &memory, Frame &frame) {
    frame.prologue_and_init_constants();
    memory.store32(Access::table_ptr_write, registration_table_ptr_global, registration_table_address);
    memory.store32(Access::primary_buf_ptr_write, primary_buffer_ptr_global, primary_buffer_address);
    memory.store32(Access::secondary_buf_ptr_write, secondary_buffer_ptr_global, secondary_buffer_address);

    memory.store32(Access::bank0_count_init_write,
        registration_table_address + offsetof(RegistrationBanks, primary_count), uninitialized_count);
    frame.zero_bank0(registration_table_address + offsetof(RegistrationBanks, primary_slots), bank_slot_count);

    memory.store32(Access::bank1_count_init_write,
        registration_table_address + offsetof(RegistrationBanks, secondary_count), uninitialized_count);
    frame.zero_bank1(registration_table_address + offsetof(RegistrationBanks, secondary_slots), bank_slot_count);

    frame.push_local_primary_count_ptr();
    (void)memory.load32(Access::table_ptr_before_call_read, registration_table_ptr_global);
    frame.prepare_secondary_count_ptr_and_call_populate();

    const std::uint32_t table_ptr = memory.load32(Access::table_ptr_after_call_read, registration_table_ptr_global);
    const std::uint32_t esp_now = frame.current_esp();
    const std::uint32_t primary_count = memory.load32(Access::local_primary_count_read, esp_now + 4u);
    const std::uint32_t secondary_count = memory.load32(Access::local_secondary_count_read, esp_now + 8u);

    memory.store32(Access::bank0_count_final_write,
        table_ptr + offsetof(RegistrationBanks, primary_count), primary_count);
    memory.store32(Access::bank1_count_final_write,
        table_ptr + offsetof(RegistrationBanks, secondary_count), secondary_count);
    memory.store8(Access::initialized_flag_write, initialized_flag_global, 1u);
    frame.finish();
    return Outcome::initialized;
}

} // namespace network_subsystem_tables_initialize
} // namespace halo2::native_network_subsystem_tables_initialize
