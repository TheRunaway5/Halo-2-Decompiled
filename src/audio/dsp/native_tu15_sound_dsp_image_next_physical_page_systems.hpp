#pragma once
// Pure TU1.5 DSP physical page iterator step (38E6DF).
#include <cstdint>

namespace halo2::native_sound_dsp_image_next_physical_page {

inline constexpr std::uint32_t query_span_target = 0x38e668u;
inline constexpr std::uint32_t page_bytes = 0x1000u;

enum class Access : unsigned {
    rem_ptr_read,
    va_ptr_read,
    rem_arg_read,
    va_arg_read,
    rem_reload,
    page_off_read,
    va_upd_read,
    va_upd_write,
    rem_upd_read,
    rem_upd_write,
    out_chunk_ptr_read,
    out_chunk_write,
};

struct Runtime {
    template<class Mem>
    static void run(Mem &mem) {
        mem.prologue_begin();
        const auto rem_ptr = mem.template read<4>(Access::rem_ptr_read, mem.ebp_off(0xcu));
        mem.push_edi();
        const auto va_ptr = mem.template read<4>(Access::va_ptr_read, mem.ebp_off(8u));
        mem.push_query_prefix();
        const auto rem_val = mem.template read<4>(Access::rem_arg_read, rem_ptr);
        mem.push_arg(0x38e6f0u, rem_val);
        const auto va_val = mem.template read<4>(Access::va_arg_read, va_ptr);
        mem.push_arg(0x38e6f2u, va_val);
        mem.call_query_span();
        const auto rem2 = mem.template read<4>(Access::rem_reload, rem_ptr);
        const auto page_off = mem.template read<4>(Access::page_off_read, mem.ebp_off(0xcu));
        auto step = mem.compute_step(page_off, rem2);
        const auto va_old = mem.template read<4>(Access::va_upd_read, va_ptr);
        mem.template write<4>(Access::va_upd_write, va_ptr, mem.add_flags(va_old, step));
        const auto rem_old = mem.template read<4>(Access::rem_upd_read, rem_ptr);
        mem.template write<4>(Access::rem_upd_write, rem_ptr, mem.sub_flags(rem_old, step));
        const auto out_chunk = mem.template read<4>(Access::out_chunk_ptr_read, mem.ebp_off(0x10u));
        const bool want_out = mem.test_out_and_pop_regs(out_chunk);
        if (want_out) {
            mem.mark_chunk_written();
            mem.template write<4>(Access::out_chunk_write, out_chunk, step);
        } else {
            mem.mark_chunk_null();
        }
        mem.epilogue_and_return();
    }
};

} // namespace halo2::native_sound_dsp_image_next_physical_page
