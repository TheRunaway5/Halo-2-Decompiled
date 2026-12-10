#pragma once
// Pure native logic for DirectSound DPC global lock acquisition (0x00383DA9).
#include <cstddef>
#include <cstdint>

namespace halo2::native_sound_frontend_dpc_enter_lock {

inline constexpr std::uint32_t kThreadLockDepthOffset = 0x58u;
inline constexpr std::uint32_t kLockRecursionCountAddr = 0x390c14u;
inline constexpr std::uint32_t kGlobalMutexObjectAddr = 0x391280u;
inline constexpr std::uint32_t kEnterMutexImportAddr = 0x41b75cu;

struct ThreadControlBlock {
    std::uint8_t pad0[0x58];
    std::uint32_t passive_dpc_flag;
};
static_assert(offsetof(ThreadControlBlock, passive_dpc_flag) == kThreadLockDepthOffset);

namespace sound_frontend_dpc_enter_lock {

enum class Access : unsigned {
    thread_flag_r,
    lock_count_r,
    lock_count_rmw_r,
    lock_count_rmw_w,
    acquire_fn_r,
};

enum class Outcome : unsigned {
    no_thread_lock,
    nested_lock,
    acquired_lock,
};

template<class Memory, class Control>
Outcome run(Memory &memory, Control &control) {
    const std::uint32_t thread_flag = memory.load32(Access::thread_flag_r, control.fs_base() + kThreadLockDepthOffset);
    if (control.test_zero(thread_flag)) {
        control.finish();
        return Outcome::no_thread_lock;
    }
    const std::uint32_t prior_depth = memory.load32(Access::lock_count_r, kLockRecursionCountAddr);
    const std::uint32_t cur_depth = memory.load32(Access::lock_count_rmw_r, kLockRecursionCountAddr);
    const std::uint32_t next_depth = control.increment_depth(cur_depth);
    memory.store32(Access::lock_count_rmw_w, kLockRecursionCountAddr, next_depth);
    if (!control.test_zero(prior_depth)) {
        control.finish();
        return Outcome::nested_lock;
    }
    control.push_mutex_arg(kGlobalMutexObjectAddr);
    const std::uint32_t acquire_fn = memory.load32(Access::acquire_fn_r, kEnterMutexImportAddr);
    control.call_acquire(acquire_fn);
    control.finish();
    return Outcome::acquired_lock;
}

} // namespace sound_frontend_dpc_enter_lock
} // namespace halo2::native_sound_frontend_dpc_enter_lock
