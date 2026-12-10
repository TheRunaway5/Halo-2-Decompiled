#pragma once
// Pure TU1.5 DSP scratch page-table entry append & MMIO update (38DE07).
#include <cstdint>

namespace halo2::native_sound_dsp_image_map_scratch_pages {

inline constexpr std::uint32_t gp_pt_va_addr = 0x391430u;
inline constexpr std::uint32_t gp_pt_count_mmio = 0xfe8020d4u;

enum class Access : unsigned {
    rem_read,
    total_read,
    count_arg_read,
    rem_write,
    pt_va_read,
    pages_arg_read,
    page_phys_read,
    pte_hi_read,
    pte_hi_write,
    pte_lo_write,
    total_reload,
    rem_reload,
    out_off_arg_read,
    out_off_write,
};

struct Runtime {
    template<class Mem>
    static void run(Mem &mem) {
        const auto self = mem.current_ecx();
        const auto rem = mem.template read<4>(Access::rem_read, self + 4u);
        const auto total = mem.template read<4>(Access::total_read, self);
        mem.push_edi();
        const auto count = mem.template read<4>(Access::count_arg_read, mem.esp_off(0xcu));
        const auto start_idx = mem.sub_start_and_rem(total, rem, count);
        mem.template write<4>(Access::rem_write, self + 4u, mem.current_edx());
        const auto pt_va = mem.template read<4>(Access::pt_va_read, gp_pt_va_addr);
        if (mem.count_positive()) {
            mem.mark_mapped_pages();
            mem.push_ebx_esi();
            const auto pages = mem.template read<4>(Access::pages_arg_read, mem.esp_off(0x10u));
            auto pte = mem.init_loop_ptrs(pt_va, start_idx, pages);
            auto cur_src = mem.current_esi();
            for (;;) {
                const auto phys = mem.template read<4>(Access::page_phys_read, cur_src);
                const auto hi = mem.template read<4>(Access::pte_hi_read, pte + 4u);
                mem.template write<4>(Access::pte_hi_write, pte + 4u, mem.and_zero(hi));
                mem.template write<4>(Access::pte_lo_write, pte, phys);
                if (!mem.advance_loop(pte, cur_src)) break;
            }
            mem.pop_esi_ebx();
        } else {
            mem.mark_zero_pages();
        }
        const auto tot2 = mem.template read<4>(Access::total_reload, self);
        const auto rem2 = mem.template read<4>(Access::rem_reload, self + 4u);
        const auto used = mem.sub_edx(tot2, rem2);
        const auto out_off = mem.template read<4>(Access::out_off_arg_read, mem.esp_off(0x10u));
        const auto byte_off = mem.shl12_eax(start_idx);
        mem.dsp_write(0x38de4du, gp_pt_count_mmio, used);
        mem.template write<4>(Access::out_off_write, out_off, byte_off);
        mem.epilogue_and_return();
    }
};

} // namespace halo2::native_sound_dsp_image_map_scratch_pages
