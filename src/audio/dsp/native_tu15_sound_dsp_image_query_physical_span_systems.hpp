#pragma once
// Pure TU1.5 physical address and contiguous span query (38E668).
#include <cstdint>

namespace halo2::native_sound_dsp_image_query_physical_span {

inline constexpr std::uint32_t get_phys_iat_addr = 0x41b7bcu;
inline constexpr std::uint32_t page_bytes = 0x1000u;

enum class Access : unsigned {
    va_arg_read,
    get_phys_fn0_read,
    out_off_arg_read,
    va_arg_mask_read,
    local_phys_write,
    out_off_write,
    out_contig_cmp_read,
    len_cmp0_read,
    va_arg_loop_read,
    va_delta_write,
    va_delta_reload,
    get_phys_fn_loop_read,
    len_cmp_loop_read,
    len_cmp_post_read,
    len_clamp_read,
    out_contig_ptr_read,
    out_contig_write,
    local_phys_ret_read,
};

struct Runtime {
    template<class Mem>
    static void run(Mem &mem) {
        mem.prologue();
        const auto va = mem.template read<4>(Access::va_arg_read, mem.ebp_off(8u));
        mem.push_arg(0x38e66cu, va);
        const auto gp_fn = mem.template read<4>(Access::get_phys_fn0_read, get_phys_iat_addr);
        const auto base_phys = mem.call_get_phys(0x38e66fu, 0x38e675u, gp_fn);
        const auto out_off = mem.template read<4>(Access::out_off_arg_read, mem.ebp_off(0x10u));
        mem.save_base_phys_edx(base_phys);
        const auto va2 = mem.template read<4>(Access::va_arg_mask_read, mem.ebp_off(8u));
        const auto page_off = mem.mask_page_off_and_test_out(va2, out_off);
        mem.template write<4>(Access::local_phys_write, mem.ebp_off(0xfffffffcu), base_phys);
        if (out_off != 0u) {
            mem.mark_off_written();
            mem.template write<4>(Access::out_off_write, out_off, page_off);
        } else {
            mem.mark_off_null();
        }
        const auto out_contig_chk = mem.template read<4>(Access::out_contig_cmp_read, mem.ebp_off(0x14u));
        if (mem.cmp_nonzero(out_contig_chk)) {
            auto span = mem.init_span_probe(page_off);
            const auto max_len = mem.template read<4>(Access::len_cmp0_read, mem.ebp_off(0xcu));
            if (mem.span_lt(span, max_len)) {
                const auto va3 = mem.template read<4>(Access::va_arg_loop_read, mem.ebp_off(8u));
                auto delta = mem.init_contig_loop(va3, base_phys, span);
                mem.template write<4>(Access::va_delta_write, mem.ebp_off(8u), delta);
                for (;;) {
                    const auto next_va = mem.add_eax_ebx(delta);
                    mem.push_arg(0x38e6b4u, next_va);
                    const auto gp_fn2 = mem.template read<4>(Access::get_phys_fn_loop_read, get_phys_iat_addr);
                    const auto got_phys = mem.call_get_phys(0x38e6b5u, 0x38e6bbu, gp_fn2);
                    if (!mem.phys_eq_ebx(got_phys)) {
                        mem.mark_contig_break();
                        break;
                    }
                    span = mem.advance_contig_page();
                    const auto ml = mem.template read<4>(Access::len_cmp_loop_read, mem.ebp_off(0xcu));
                    if (!mem.span_lt(span, ml)) {
                        mem.mark_contig_reached_len();
                        break;
                    }
                    delta = mem.template read<4>(Access::va_delta_reload, mem.ebp_off(8u));
                }
                const auto ml2 = mem.template read<4>(Access::len_cmp_post_read, mem.ebp_off(0xcu));
                const bool lt_after = mem.cmp_span_pop_ebx(span, ml2);
                if (!lt_after) {
                    span = mem.template read<4>(Access::len_clamp_read, mem.ebp_off(0xcu));
                }
            } else {
                mem.mark_single_page();
                span = mem.template read<4>(Access::len_clamp_read, mem.ebp_off(0xcu));
            }
            const auto out_c = mem.template read<4>(Access::out_contig_ptr_read, mem.ebp_off(0x14u));
            mem.pop_edi();
            mem.template write<4>(Access::out_contig_write, out_c, span);
            mem.pop_esi();
        } else {
            mem.mark_contig_null();
        }
        (void)mem.template read<4>(Access::local_phys_ret_read, mem.ebp_off(0xfffffffcu));
        mem.epilogue_and_return();
    }
};

} // namespace halo2::native_sound_dsp_image_query_physical_span
