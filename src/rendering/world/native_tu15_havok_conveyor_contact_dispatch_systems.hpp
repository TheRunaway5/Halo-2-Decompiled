#pragma once
// Native TU1.5 Havok conveyor contact listener dispatch (1E1170).
// Pure logic: checks whether the listener's body state flag returned by 0x315C90
// is zero and its owner pointer (+0x44) is non-null (refreshing via 0x315CB0 if so),
// then forwards both stack arguments to the delegate's virtual method at vtable +0x60.
#include <cstddef>
#include <cstdint>

namespace halo2::native_havok_conveyor_contact_dispatch {

inline constexpr std::uint32_t query_flag_target = 0x315c90u;
inline constexpr std::uint32_t refresh_listener_target = 0x315cb0u;
inline constexpr std::uint32_t delegate_vtable_offset = 0x60u;
inline constexpr std::uint32_t ret_pop_bytes = 8u;

struct ConveyorContactListener {
    std::uint8_t reserved0[0x3c];
    std::uint32_t delegate_ptr;
    std::uint32_t reserved40;
    std::uint32_t owner_ptr;
};
static_assert(offsetof(ConveyorContactListener, delegate_ptr) == 0x3cu);
static_assert(offsetof(ConveyorContactListener, owner_ptr) == 0x44u);

namespace havok_conveyor_contact_dispatch {

enum class Access : unsigned {
    flag_byte_read,
    owner_ptr_read,
    arg1_read,
    delegate_ptr_read,
    delegate_vtable_read,
    arg0_read,
    delegate_method_read,
};

enum class Outcome : unsigned {
    flag_nonzero,
    flag_zero_null_owner,
    flag_zero_refreshed,
};

template<class Memory, class Frame>
Outcome run(Memory &memory, Frame &frame) {
    using enum Access;
    const std::uint32_t self = frame.self_ptr();
    const std::uint32_t flag_ptr = frame.push_scratch_and_query_flag(self, query_flag_target);
    const std::uint8_t flag_byte = memory.load8(flag_byte_read, flag_ptr);

    Outcome outcome = Outcome::flag_nonzero;
    if (frame.is_zero_flag_byte(flag_byte)) {
        const std::uint32_t owner = memory.load32(owner_ptr_read, self + offsetof(ConveyorContactListener, owner_ptr));
        if (frame.is_nonzero_owner(owner)) {
            frame.call_refresh(self, refresh_listener_target);
            outcome = Outcome::flag_zero_refreshed;
        } else {
            outcome = Outcome::flag_zero_null_owner;
        }
    }

    const std::uint32_t arg1 = memory.load32(arg1_read, frame.esp_off(0xcu));
    const std::uint32_t delegate = memory.load32(delegate_ptr_read, self + offsetof(ConveyorContactListener, delegate_ptr));
    const std::uint32_t vtable = memory.load32(delegate_vtable_read, delegate);
    frame.push_arg1(arg1);
    const std::uint32_t arg0 = memory.load32(arg0_read, frame.esp_off(0xcu));
    frame.push_arg0(arg0);
    const std::uint32_t method = memory.load32(delegate_method_read, vtable + delegate_vtable_offset);
    frame.call_delegate_method(method);
    frame.finish();
    return outcome;
}

} // namespace havok_conveyor_contact_dispatch
} // namespace halo2::native_havok_conveyor_contact_dispatch
