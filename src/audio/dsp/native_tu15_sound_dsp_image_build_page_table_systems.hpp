#pragma once
// Pure TU1.5 DSP scratch page table population and MMIO commit (38DD54).
#include <cstdint>

namespace halo2::native_sound_dsp_image_build_page_table {

inline constexpr std::uint32_t buf_desc_table_base = 0x391360u;
inline constexpr std::uint32_t pt_desc_table_base = 0x391370u;
inline constexpr std::uint32_t gp_pt_phys_mmio = 0xfe802040u;
inline constexpr std::uint32_t gp_pt_count_mmio = 0xfe8020d4u;
inline constexpr std::uint32_t ep_pt_phys_mmio = 0xfe802048u;
inline constexpr std::uint32_t ep_pt_count_mmio = 0xfe8020dcu;
inline constexpr std::uint32_t next_phys_page_target = 0x38e6dfu;
inline constexpr std::uint32_t frame_bytes = 0xcu;

enum class Access : unsigned {
    arg_reserved_read,
    kind_cmp_read,
    arg_idx_zero_read,
    arg_idx_zero_write,
    buf_desc_write,
    pt_desc_write,
    pt_bytes_read,
    total_pages_write,
    reserved_write,
    pt_va_read,
    buf_bytes_read,
    local_chunk_zero_read,
    local_chunk_zero_write,
    local_rem_write,
    buf_va_read,
    local_va_write,
    loop_idx_read,
    pte_hi_zero_read,
    pte_hi_zero_write,
    pte_lo_write,
    total_pages_reload,
    loop_idx_write,
    kind_final_read,
    pt_desc_reload,
    pt_phys_read,
    total_pages_gp_read,
    reserved_gp_read,
    total_pages_ep_read,
};

struct Runtime {
    template<class Mem>
    static void run(Mem &mem) {
        mem.prologue_begin();
        const auto reserved = mem.template read<4>(Access::arg_reserved_read, mem.ebp_off(8u));
        const auto self = mem.prologue_finish();
        const auto kind = mem.template read<4>(Access::kind_cmp_read, self + 8u);
        mem.cmp_kind_and_push_edi(kind);
        const auto z_arg = mem.template read<4>(Access::arg_idx_zero_read, mem.ebp_off(8u));
        mem.template write<4>(Access::arg_idx_zero_write, mem.ebp_off(8u), mem.and_zero(z_arg));
        const auto buf_desc = mem.compute_buf_desc();
        mem.template write<4>(Access::buf_desc_write, self + 0x10u, buf_desc);
        const auto pt_desc = mem.compute_pt_desc();
        mem.template write<4>(Access::pt_desc_write, self + 0xcu, pt_desc);
        const auto pt_bytes = mem.template read<4>(Access::pt_bytes_read, pt_desc + 8u);
        const auto total_pages = mem.shr3_zext16_edx(pt_bytes);
        mem.template write<4>(Access::total_pages_write, self, total_pages);
        mem.template write<4>(Access::reserved_write, self + 4u, reserved);
        const auto pt_va = mem.template read<4>(Access::pt_va_read, pt_desc);
        const auto buf_bytes = mem.template read<4>(Access::buf_bytes_read, buf_desc + 8u);
        const auto cz = mem.template read<4>(Access::local_chunk_zero_read, mem.ebp_off(0xfffffffcu));
        mem.template write<4>(Access::local_chunk_zero_write, mem.ebp_off(0xfffffffcu), mem.and_zero(cz));
        mem.template write<4>(Access::local_rem_write, mem.ebp_off(0xfffffff8u), buf_bytes);
        const auto buf_va = mem.template read<4>(Access::buf_va_read, buf_desc);
        mem.template write<4>(Access::local_va_write, mem.ebp_off(0xfffffff4u), buf_va);
        if (mem.sub_nonzero(total_pages, reserved)) {
            mem.mark_loop_entered();
            for (;;) {
                const auto phys = mem.call_next_phys_page();
                const auto idx = mem.template read<4>(Access::loop_idx_read, mem.ebp_off(8u));
                const auto hi_old = mem.template read<4>(Access::pte_hi_zero_read, pt_va + idx * 8u + 4u);
                mem.template write<4>(Access::pte_hi_zero_write, pt_va + idx * 8u + 4u, mem.and_zero(hi_old));
                mem.template write<4>(Access::pte_lo_write, pt_va + idx * 8u, phys);
                const auto tot = mem.template read<4>(Access::total_pages_reload, self);
                const auto next_idx = mem.inc_and_cmp(idx, tot, reserved);
                mem.template write<4>(Access::loop_idx_write, mem.ebp_off(8u), next_idx);
                if (!mem.loop_continue()) break;
            }
        } else {
            mem.mark_loop_skipped();
        }
        const auto kind2 = mem.template read<4>(Access::kind_final_read, self + 8u);
        const bool is_ep = mem.cmp_zero(kind2);
        const auto ptd = mem.template read<4>(Access::pt_desc_reload, self + 0xcu);
        const auto pt_phys = mem.template read<4>(Access::pt_phys_read, ptd + 4u);
        if (!is_ep) {
            mem.mark_gp_mmio();
            mem.dsp_write(0x38dde3u, gp_pt_phys_mmio, pt_phys);
            const auto t = mem.template read<4>(Access::total_pages_gp_read, self);
            const auto r = mem.template read<4>(Access::reserved_gp_read, self + 4u);
            mem.dsp_write(0x38ddedu, gp_pt_count_mmio, mem.sub_eax(t, r));
        } else {
            mem.mark_ep_mmio();
            mem.dsp_write(0x38ddf4u, ep_pt_phys_mmio, pt_phys);
            const auto t = mem.template read<4>(Access::total_pages_ep_read, self);
            mem.dsp_write(0x38ddfbu, ep_pt_count_mmio, t);
        }
        mem.epilogue_and_return();
    }
};

} // namespace halo2::native_sound_dsp_image_build_page_table
