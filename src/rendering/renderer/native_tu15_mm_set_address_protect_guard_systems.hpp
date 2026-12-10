#pragma once
// Native TU1.5 MmSetAddressProtect zero-size guard (2DB4CA).
// Checks whether byte_count ([ESP+8]) is zero; if zero, returns immediately
// (stdcall RET 12). Otherwise tail-dispatches to the Xbox kernel
// MmSetAddressProtect import at [0x41B648].
#include <cstdint>

namespace halo2::native_mm_set_address_protect_guard {

inline constexpr std::uint32_t mm_set_address_protect_iat = 0x41b648u;
inline constexpr std::uint32_t size_arg_offset = 8u;
inline constexpr std::uint32_t stack_cleanup_bytes = 12u;

struct mm_set_address_protect_guard {
    enum class Access : unsigned {
        size_arg_read,
        iat_target_read,
    };

    enum class Outcome : unsigned {
        zero_size_noop,
        tail_dispatched_protect,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame) {
        using enum Access;

        const std::uint32_t size = memory.load32(size_arg_read, frame.esp_off(size_arg_offset));
        if (frame.is_zero(size)) {
            frame.finish_noop();
            return Outcome::zero_size_noop;
        }
        const std::uint32_t target = memory.load32(iat_target_read, mm_set_address_protect_iat);
        frame.tail_dispatch(target);
        return Outcome::tail_dispatched_protect;
    }
};

} // namespace halo2::native_mm_set_address_protect_guard
