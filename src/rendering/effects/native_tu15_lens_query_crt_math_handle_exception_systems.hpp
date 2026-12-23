#pragma once
// Pure native domain logic for CRT math exception dispatcher (32EAE8).
#include <cstddef>
#include <cstdint>

namespace halo2::native_lens_query_crt_math_handle_exception {

inline constexpr std::uint32_t kMathErrModeGlobalAddr = 0x46ecd0u;
inline constexpr std::uint32_t kCheckMaskedTarget = 0x32e7b5u;
inline constexpr std::uint32_t kHandleExcTarget = 0x32e511u;
inline constexpr std::uint32_t kClassifyExcTarget = 0x32e9cau;
inline constexpr std::uint32_t kInvokeMathErrTarget = 0x32e9f7u;
inline constexpr std::uint32_t kSetErrnoTarget = 0x32e9a2u;
inline constexpr std::uint32_t kSetStatFpTarget = 0x32ece9u;

struct ExceptionDispatchFrame {
    std::uint32_t saved_ebp;
    std::uint32_t ret_addr;
    std::uint32_t exc_flags;
    std::uint32_t name_ptr;
    std::uint64_t arg1_bits;
    std::uint64_t arg2_bits;
    std::uint32_t control_word;
};
static_assert(offsetof(ExceptionDispatchFrame, exc_flags) == 0x8u);
static_assert(offsetof(ExceptionDispatchFrame, name_ptr) == 0xcu);
static_assert(offsetof(ExceptionDispatchFrame, arg1_bits) == 0x10u);
static_assert(offsetof(ExceptionDispatchFrame, arg2_bits) == 0x18u);
static_assert(offsetof(ExceptionDispatchFrame, control_word) == 0x20u);

namespace lens_query_crt_math_handle_exception {

enum class Access : unsigned {
    arg_ctrl_1_r,
    arg_flags_1_r,
    local_exc_word_r,
    local_exc_word_w,
    arg_name_1_r,
    arg_flags_2_r,
    arg_flags_3_r,
    matherr_mode_r,
    arg_ctrl_2_r,
    arg_d2_matherr_r,
    spill_d2_w,
    spill_zero_w,
    arg_d1_matherr_r,
    spill_d1_w,
    arg_name_2_r,
    local_mask_w,
    arg_ctrl_3_r,
    arg_d2_ret_r,
};

enum class Outcome : unsigned {
    handled_matherr,
    handled_errno,
    unhandled_matherr,
    unhandled_errno,
};

template<class Memory, class Adapter>
Outcome run(Memory &memory, Adapter &adapter) {
    const std::uint32_t frame = adapter.enter_and_align();
    const std::uint32_t ctrl1 = memory.load32(Access::arg_ctrl_1_r, frame + offsetof(ExceptionDispatchFrame, control_word));
    adapter.push_ctrl_and_arg2_ptr(ctrl1, frame);
    const std::uint32_t flags1 = memory.load32(Access::arg_flags_1_r, frame + offsetof(ExceptionDispatchFrame, exc_flags));
    const bool need_handle = adapter.call_check_masked(flags1);
    if (need_handle) {
        const std::uint32_t w0 = memory.load32(Access::local_exc_word_r, adapter.esp_off(0x40u));
        const std::uint32_t w1 = adapter.clear_bit0(w0);
        memory.store32(Access::local_exc_word_w, adapter.esp_off(0x40u), w1);
        adapter.push_arg2_and_arg1_ptrs(frame);
        const std::uint32_t name1 = memory.load32(Access::arg_name_1_r, frame + offsetof(ExceptionDispatchFrame, name_ptr));
        adapter.push_name_and_load_ctrl_ptr(name1, frame);
        const std::uint32_t flags2 = memory.load32(Access::arg_flags_2_r, frame + offsetof(ExceptionDispatchFrame, exc_flags));
        adapter.call_handle_exc(flags2);
    }
    const std::uint32_t flags3 = memory.load32(Access::arg_flags_3_r, frame + offsetof(ExceptionDispatchFrame, exc_flags));
    const std::uint32_t exc_type = adapter.call_classify_exc(flags3);
    const std::uint32_t mode = memory.load32(Access::matherr_mode_r, kMathErrModeGlobalAddr);
    bool did_matherr = false;
    if (adapter.should_dispatch_matherr(mode, exc_type)) {
        did_matherr = true;
        const std::uint32_t ctrl2 = memory.load32(Access::arg_ctrl_2_r, frame + offsetof(ExceptionDispatchFrame, control_word));
        adapter.push_ctrl_2(ctrl2);
        const std::uint64_t d2 = memory.read64_bits(Access::arg_d2_matherr_r, frame + offsetof(ExceptionDispatchFrame, arg2_bits));
        const std::uint64_t s2 = adapter.fp_load_alloc24_spill(d2);
        memory.write64_bits(Access::spill_d2_w, adapter.esp_off(0x10u), s2);
        const std::uint64_t s0 = adapter.fp_push_zero_spill();
        memory.write64_bits(Access::spill_zero_w, adapter.esp_off(0x8u), s0);
        const std::uint64_t d1 = memory.read64_bits(Access::arg_d1_matherr_r, frame + offsetof(ExceptionDispatchFrame, arg1_bits));
        const std::uint64_t s1 = adapter.fp_load_spill(d1);
        memory.write64_bits(Access::spill_d1_w, adapter.esp_off(0x0u), s1);
        const std::uint32_t name2 = memory.load32(Access::arg_name_2_r, frame + offsetof(ExceptionDispatchFrame, name_ptr));
        adapter.call_matherr(name2, exc_type);
    } else {
        adapter.call_set_errno(exc_type);
        memory.store32(Access::local_mask_w, adapter.esp_off(0x0u), 0xffffu);
        const std::uint32_t ctrl3 = memory.load32(Access::arg_ctrl_3_r, frame + offsetof(ExceptionDispatchFrame, control_word));
        adapter.push_ctrl_and_set_statfp(ctrl3);
        const std::uint64_t d2_ret = memory.read64_bits(Access::arg_d2_ret_r, frame + offsetof(ExceptionDispatchFrame, arg2_bits));
        adapter.fp_push_and_pop2(d2_ret);
    }
    adapter.finish();
    return static_cast<Outcome>((need_handle ? 0u : 2u) + (did_matherr ? 0u : 1u));
}

} // namespace lens_query_crt_math_handle_exception
} // namespace halo2::native_lens_query_crt_math_handle_exception
