#pragma once
// Pure native domain logic for CRT math domain error handler (32EA95).
#include <cstddef>
#include <cstdint>

namespace halo2::native_lens_query_crt_math_raise_domain_error {

inline constexpr std::uint32_t kMathErrModeGlobalAddr = 0x46ecd0u;
inline constexpr std::uint32_t kInvokeMathErrTarget = 0x32e9f7u;
inline constexpr std::uint32_t kErrnoPtrTarget = 0x32f1e5u;
inline constexpr std::uint32_t kSetStatFpTarget = 0x32ece9u;
inline constexpr std::uint32_t kErrnoDomain = 0x21u;

struct DomainErrorFrame {
    std::uint32_t saved_ebp;
    std::uint32_t ret_addr;
    std::uint32_t name_ptr;
    std::uint32_t arg_bits[2];
    std::uint32_t control_word;
};
static_assert(offsetof(DomainErrorFrame, name_ptr) == 0x8u);
static_assert(offsetof(DomainErrorFrame, arg_bits) == 0xcu);
static_assert(offsetof(DomainErrorFrame, control_word) == 0x14u);

namespace lens_query_crt_math_raise_domain_error {

enum class Access : unsigned {
    matherr_mode_r,
    arg_ctrl_matherr_r,
    arg_double_1_r,
    spill_arg_hi_w,
    spill_zero_w,
    arg_double_2_r,
    spill_arg_lo_w,
    arg_name_r,
    arg_ctrl_errno_r,
    errno_w,
    arg_double_ret_r,
};

enum class Outcome : unsigned {
    dispatched_matherr,
    set_errno_edom,
};

template<class Memory, class Adapter>
Outcome run(Memory &memory, Adapter &adapter) {
    const std::uint32_t frame = adapter.enter();
    const std::uint32_t mode = memory.load32(Access::matherr_mode_r, kMathErrModeGlobalAddr);
    if (adapter.is_zero(mode)) {
        const std::uint32_t ctrl = memory.load32(Access::arg_ctrl_matherr_r, frame + offsetof(DomainErrorFrame, control_word));
        adapter.push_ctrl_matherr(ctrl);
        const std::uint64_t d1 = memory.read64_bits(Access::arg_double_1_r, frame + offsetof(DomainErrorFrame, arg_bits));
        const std::uint64_t s1 = adapter.fp_load_alloc24_spill(d1);
        memory.write64_bits(Access::spill_arg_hi_w, adapter.esp_off(0x10u), s1);
        const std::uint64_t s0 = adapter.fp_push_zero_spill();
        memory.write64_bits(Access::spill_zero_w, adapter.esp_off(0x8u), s0);
        const std::uint64_t d2 = memory.read64_bits(Access::arg_double_2_r, frame + offsetof(DomainErrorFrame, arg_bits));
        const std::uint64_t s2 = adapter.fp_load_spill(d2);
        memory.write64_bits(Access::spill_arg_lo_w, adapter.esp_off(0x0u), s2);
        const std::uint32_t name = memory.load32(Access::arg_name_r, frame + offsetof(DomainErrorFrame, name_ptr));
        adapter.call_matherr_and_finish(name);
        return Outcome::dispatched_matherr;
    }
    const std::uint32_t errno_ptr = adapter.call_errno_and_push_mask();
    const std::uint32_t ctrl = memory.load32(Access::arg_ctrl_errno_r, frame + offsetof(DomainErrorFrame, control_word));
    adapter.push_ctrl_errno(ctrl);
    memory.store32(Access::errno_w, errno_ptr, kErrnoDomain);
    adapter.call_set_statfp();
    const std::uint64_t ret_d = memory.read64_bits(Access::arg_double_ret_r, frame + offsetof(DomainErrorFrame, arg_bits));
    adapter.fp_push_and_finish_errno(ret_d);
    return Outcome::set_errno_edom;
}

} // namespace lens_query_crt_math_raise_domain_error
} // namespace halo2::native_lens_query_crt_math_raise_domain_error
