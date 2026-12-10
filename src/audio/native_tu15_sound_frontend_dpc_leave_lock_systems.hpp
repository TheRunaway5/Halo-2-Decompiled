#pragma once
// Pure native logic for DirectSound DPC global lock release (0x00383DCE).
#include <cstddef>
#include <cstdint>

namespace halo2::native_sound_frontend_dpc_leave_lock {

inline constexpr std::uint32_t kThreadLockDepthOffset = 0x58u;
inline constexpr std::uint32_t kLockRecursionCountAddr = 0x390c14u;
inline constexpr std::uint32_t kGlobalMutexObjectAddr = 0x391280u;
inline constexpr std::uint32_t kLeaveMutexImportAddr = 0x41b760u;

struct ThreadControlBlock {
    std::uint8_t pad0[0x58];
    std::uint32_t passive_dpc_flag;
};
static_assert(offsetof(ThreadControlBlock, passive_dpc_flag) == kThreadLockDepthOffset);

namespace sound_frontend_dpc_leave_lock {

enum class Access : unsigned {
    thread_flag_r,
    lock_count_rmw_r,
    lock_count_rmw_w,
    release_fn_r,
};

enum class Outcome : unsigned {
    no_thread_lock,
    still_locked,
    released_lock,
};

template<class Memory, class Control>
Outcome run(Memory &memory, Control &control) {
    const std::uint32_t thread_flag = memory.load32(Access::thread_flag_r, control.fs_base() + kThreadLockDepthOffset);
    if (control.test_zero(thread_flag)) {
        control.finish();
        return Outcome::no_thread_lock;
    }
    const std::uint32_t cur_depth = memory.load32(Access::lock_count_rmw_r, kLockRecursionCountAddr);
    const std::uint32_t next_depth = control.decrement_depth(cur_depth);
    memory.store32(Access::lock_count_rmw_w, kLockRecursionCountAddr, next_depth);
    if (!control.last_zero()) {
        control.finish();
        return Outcome::still_locked;
    }
    control.push_mutex_arg(kGlobalMutexObjectAddr);
    const std::uint32_t release_fn = memory.load32(Access::release_fn_r, kLeaveMutexImportAddr);
    control.call_release(release_fn);
    control.finish();
    return Outcome::released_lock;
}

} // namespace sound_frontend_dpc_leave_lock
} // namespace halo2::native_sound_frontend_dpc_leave_lock
