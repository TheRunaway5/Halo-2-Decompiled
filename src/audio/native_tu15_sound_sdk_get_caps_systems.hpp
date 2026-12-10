#pragma once
// Pure native logic for DirectSound GetCaps query (0x003842B0).
#include <cstddef>
#include <cstdint>

namespace halo2::native_sound_sdk_get_caps {

inline constexpr std::uint32_t kEnterApiLockTarget = 0x383f7eu;
inline constexpr std::uint32_t kApiCritSecAddr = 0x390bf8u;
inline constexpr std::uint32_t kLeaveCritSecImportAddr = 0x41b67cu;
inline constexpr std::uint32_t kShutdownFlagAddr = 0x390becu;
inline constexpr std::uint32_t kFree2dVoicesAddr = 0x390bd0u;
inline constexpr std::uint32_t kFree3dVoicesAddr = 0x390bd4u;
inline constexpr std::uint32_t kFreeBufferSgesAddr = 0x390bd8u;
inline constexpr std::uint32_t kPoolMemBytesAddr = 0x390bc0u;
inline constexpr std::uint32_t kExtraMemBytesAddr = 0x390bc4u;
inline constexpr std::uint32_t kHresultFail = 0x80004005u;

struct DsCapsOutput {
    std::uint32_t free_2d_voices;
    std::uint32_t free_3d_voices;
    std::uint32_t free_buffer_sges;
    std::uint32_t total_memory_allocated;
};
static_assert(offsetof(DsCapsOutput, free_2d_voices) == 0x0u);
static_assert(offsetof(DsCapsOutput, free_3d_voices) == 0x4u);
static_assert(offsetof(DsCapsOutput, free_buffer_sges) == 0x8u);
static_assert(offsetof(DsCapsOutput, total_memory_allocated) == 0xcu);

namespace sound_sdk_get_caps {

enum class Access : unsigned {
    shutdown_flag_r,
    leave_cs_fail_fn_r,
    free_2d_r,
    arg_out_r,
    out_2d_w,
    free_3d_r,
    out_3d_w,
    free_sges_r,
    out_sges_w,
    mem_pool_r,
    mem_extra_r,
    out_mem_w,
    leave_cs_ok_fn_r,
};

enum class Outcome : unsigned {
    failed_unlocked,
    failed_locked,
    succeeded_unlocked,
    succeeded_locked,
};

template<class Memory, class Control>
Outcome run(Memory &memory, Control &control) {
    const std::uint32_t lock_ret = control.call_enter_lock();
    const std::uint32_t shutdown = memory.load32(Access::shutdown_flag_r, kShutdownFlagAddr);
    const bool locked = control.capture_lock_and_check_shutdown(lock_ret, shutdown);
    if (!control.shutdown_is_zero()) {
        if (locked) {
            control.push_cs_addr(0x3842c5u, kApiCritSecAddr);
            const std::uint32_t leave_fn = memory.load32(Access::leave_cs_fail_fn_r, kLeaveCritSecImportAddr);
            control.call_leave_cs(0x3842cau, 0x3842d0u, leave_fn);
        }
        control.finish_fail();
        return locked ? Outcome::failed_locked : Outcome::failed_unlocked;
    }

    const std::uint32_t v2d = memory.load32(Access::free_2d_r, kFree2dVoicesAddr);
    const std::uint32_t out = memory.load32(Access::arg_out_r, control.esp() + 8u);
    memory.store32(Access::out_2d_w, out + std::uint32_t(offsetof(DsCapsOutput, free_2d_voices)), v2d);
    const std::uint32_t v3d = memory.load32(Access::free_3d_r, kFree3dVoicesAddr);
    memory.store32(Access::out_3d_w, out + std::uint32_t(offsetof(DsCapsOutput, free_3d_voices)), v3d);
    const std::uint32_t sges = memory.load32(Access::free_sges_r, kFreeBufferSgesAddr);
    control.push_esi();
    memory.store32(Access::out_sges_w, out + std::uint32_t(offsetof(DsCapsOutput, free_buffer_sges)), sges);
    const std::uint32_t m0 = memory.load32(Access::mem_pool_r, kPoolMemBytesAddr);
    const std::uint32_t m1 = memory.load32(Access::mem_extra_r, kExtraMemBytesAddr);
    const std::uint32_t total = control.add_mem_and_test_lock(m1, m0);
    memory.store32(Access::out_mem_w, out + std::uint32_t(offsetof(DsCapsOutput, total_memory_allocated)), total);
    control.pop_esi();
    if (locked) {
        control.push_cs_addr(0x38430cu, kApiCritSecAddr);
        const std::uint32_t leave_fn = memory.load32(Access::leave_cs_ok_fn_r, kLeaveCritSecImportAddr);
        control.call_leave_cs(0x384311u, 0x384317u, leave_fn);
    }
    control.finish_ok();
    return locked ? Outcome::succeeded_locked : Outcome::succeeded_unlocked;
}

} // namespace sound_sdk_get_caps
} // namespace halo2::native_sound_sdk_get_caps
