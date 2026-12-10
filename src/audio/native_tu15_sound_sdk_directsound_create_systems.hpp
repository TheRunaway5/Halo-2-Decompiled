#pragma once
// Pure native logic for DirectSoundCreate public entry point (0x00387877).
#include <cstddef>
#include <cstdint>

namespace halo2::native_sound_sdk_directsound_create {

inline constexpr std::uint32_t kEnterApiLockTarget = 0x383f7eu;
inline constexpr std::uint32_t kCreateSingletonTarget = 0x38780au;
inline constexpr std::uint32_t kApiCritSecAddr = 0x390bf8u;
inline constexpr std::uint32_t kLeaveCritSecImportAddr = 0x41b67cu;

struct DirectSoundCreateArgs {
    std::uint32_t saved_ebp;
    std::uint32_t return_addr;
    std::uint32_t device_guid;
    std::uint32_t out_iface_ptr;
    std::uint32_t unk_outer;
};
static_assert(offsetof(DirectSoundCreateArgs, out_iface_ptr) == 0xcu);

namespace sound_sdk_directsound_create {

enum class Access : unsigned {
    local_obj_r,
    arg_out_ptr_r,
    out_iface_w,
    leave_cs_fn_r,
};

enum class Outcome : unsigned {
    failed_unlocked,
    failed_locked,
    created_unlocked,
    created_locked,
};

template<class Memory, class Control>
Outcome run(Memory &memory, Control &control) {
    const std::uint32_t ebp = control.prolog();
    const bool locked = control.enter_lock();
    const bool ok = control.create_singleton(ebp - 4u);
    if (ok) {
        const std::uint32_t raw_obj = memory.load32(Access::local_obj_r, ebp - 4u);
        const std::uint32_t iface = control.adjust_iface_ptr(raw_obj);
        const std::uint32_t out_ptr = memory.load32(Access::arg_out_ptr_r, ebp + std::uint32_t(offsetof(DirectSoundCreateArgs, out_iface_ptr)));
        memory.store32(Access::out_iface_w, out_ptr, iface);
    }
    if (!control.test_locked_zero()) {
        control.push_cs_addr(kApiCritSecAddr);
        const std::uint32_t leave_fn = memory.load32(Access::leave_cs_fn_r, kLeaveCritSecImportAddr);
        control.call_leave_cs(leave_fn);
    }
    control.finish();
    if (ok) return locked ? Outcome::created_locked : Outcome::created_unlocked;
    return locked ? Outcome::failed_locked : Outcome::failed_unlocked;
}

} // namespace sound_sdk_directsound_create
} // namespace halo2::native_sound_sdk_directsound_create
