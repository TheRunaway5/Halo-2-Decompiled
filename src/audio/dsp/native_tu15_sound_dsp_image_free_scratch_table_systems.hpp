#pragma once
// Pure TU1.5 DSP scratch table unlock & pool release (38DD26).
#include <cstdint>

namespace halo2::native_sound_dsp_image_free_scratch_table {

inline constexpr std::uint32_t lock_range_iat_addr = 0x41b7c0u;
inline constexpr std::uint32_t free_pool_target = 0x3879b3u;

enum class Access : unsigned {
    va_read,
    size_read,
    unlock_fn_read,
    va_reload,
    va_zero_read,
    va_zero_write,
};

struct Runtime {
    template<class Mem>
    static void run(Mem &mem) {
        const auto self = mem.prologue();
        const auto va = mem.template read<4>(Access::va_read, self + 0x14u);
        if (mem.ptr_nonzero(va)) {
            const auto sz = mem.template read<4>(Access::size_read, self + 0x1cu);
            if (mem.ptr_nonzero(sz)) {
                mem.push_unlock_args(sz, va);
                const auto ufn = mem.template read<4>(Access::unlock_fn_read, lock_range_iat_addr);
                mem.call_unlock(ufn);
                const auto va2 = mem.template read<4>(Access::va_reload, self + 0x14u);
                if (mem.ptr_nonzero(va2)) {
                    mem.mark_unlocked_and_freed();
                    mem.call_free_pool(va2);
                    const auto cur = mem.template read<4>(Access::va_zero_read, self + 0x14u);
                    mem.template write<4>(Access::va_zero_write, self + 0x14u, mem.and_zero(cur));
                } else {
                    mem.mark_unlocked_va_cleared();
                }
            } else {
                mem.mark_size_zero();
            }
        } else {
            mem.mark_va_null();
        }
        mem.epilogue_and_return();
    }
};

} // namespace halo2::native_sound_dsp_image_free_scratch_table
