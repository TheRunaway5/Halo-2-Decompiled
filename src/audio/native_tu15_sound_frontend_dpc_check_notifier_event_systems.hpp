#pragma once
// Pure native logic for DirectSound voice notifier status check (0x003894E7).
#include <cstddef>
#include <cstdint>

namespace halo2::native_sound_frontend_dpc_check_notifier_event {

struct NotifierEntry {
    std::uint8_t pad0[0xf];
    std::uint8_t status_byte;
};
static_assert(offsetof(NotifierEntry, status_byte) == 0xfu);
static_assert(sizeof(NotifierEntry) == 0x10u);

struct NotifierTable {
    std::uint32_t entries_ptr;
};
static_assert(offsetof(NotifierTable, entries_ptr) == 0x0u);

namespace sound_frontend_dpc_check_notifier_event {

enum class Access : unsigned {
    arg_index_r,
    entries_ptr_r,
    status_byte_r,
};

enum class Outcome : unsigned {
    signaled,
    not_signaled,
};

template<class Memory, class Control>
Outcome run(Memory &memory, Control &control) {
    const std::uint32_t index = memory.load32(Access::arg_index_r, control.esp() + 4u);
    const std::uint32_t entries = memory.load32(Access::entries_ptr_r, control.table_ptr());
    const std::uint32_t offset = control.scale_index(index);
    const std::uint32_t status = memory.load8(Access::status_byte_r, entries + offset + std::uint32_t(offsetof(NotifierEntry, status_byte)));
    if (control.dec_is_signaled(status)) {
        control.return_one();
        return Outcome::signaled;
    }
    control.return_zero();
    return Outcome::not_signaled;
}

} // namespace sound_frontend_dpc_check_notifier_event
} // namespace halo2::native_sound_frontend_dpc_check_notifier_event
