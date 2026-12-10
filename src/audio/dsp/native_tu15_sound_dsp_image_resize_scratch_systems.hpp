#pragma once
// Pure TU1.5 DSP scratch memory reallocation & page-table remap (38DE81).
#include <cstdint>

namespace halo2::native_sound_dsp_image_resize_scratch {

inline constexpr std::uint32_t gp_pt_va_addr = 0x391430u;
inline constexpr std::uint32_t lock_range_iat_addr = 0x41b7c0u;
inline constexpr std::uint32_t get_phys_iat_addr = 0x41b7bcu;
inline constexpr std::uint32_t gp_pt_count_mmio = 0xfe8020d4u;
inline constexpr std::uint32_t alloc_contig_target = 0x38796cu;
inline constexpr std::uint32_t free_pool_target = 0x3879b3u;
inline constexpr std::uint32_t pool_tag_dsda = 0x61645344u;
inline constexpr std::uint32_t err_out_of_memory = 0x8007000eu;
inline constexpr std::uint32_t frame_bytes = 0x1cu;

enum class Access : unsigned {
    rem_read,
    total_read,
    size_arg_read,
    local_used_write,
    pt_va_read,
    local_pt_va_write,
    local_pages_write,
    cur_bytes_read,
    new_bytes_write,
    new_va_write,
    lock_fn_read,
    size_arg_lock_read,
    local_pages_reload,
    local_pt_va_reload,
    local_used_reload,
    arg_off_zero_read,
    arg_off_zero_write,
    local_loop_cnt_write,
    cur_va_loop_read,
    arg_off_loop_read,
    get_phys_fn_read,
    pte_hi_zero_read,
    pte_hi_zero_write,
    arg_off_inc_read,
    arg_off_inc_write,
    pte_lo_write,
    loop_cnt_dec_read,
    loop_cnt_dec_write,
    total_final_read,
    rem_final_read,
    pages_final_read,
    old_bytes_cmp_read,
    old_bytes_arg_read,
    old_va_arg_read,
    old_va_free_cmp_read,
    old_va_free_arg_read,
};

struct Runtime {
    template<class Mem>
    static void run(Mem &mem) {
        const auto self = mem.prologue();
        const auto rem = mem.template read<4>(Access::rem_read, self + 4u);
        const auto total = mem.template read<4>(Access::total_read, self);
        const auto req_sz = mem.template read<4>(Access::size_arg_read, mem.ebp_off(8u));
        mem.template write<4>(Access::local_used_write, mem.ebp_off(0xfffffff4u), mem.sub_eax(total, rem));
        const auto pt_va = mem.template read<4>(Access::pt_va_read, gp_pt_va_addr);
        mem.template write<4>(Access::local_pt_va_write, mem.ebp_off(0xfffffffcu), pt_va);
        const auto pages = mem.compute_pages_cmp_rem_push(req_sz, rem);
        mem.template write<4>(Access::local_pages_write, mem.ebp_off(0xfffffff8u), pages);
        if (mem.pages_exceed_rem()) {
            mem.mark_exceeds_capacity();
            mem.set_oom();
            mem.epilogue_and_return();
            return;
        }
        const auto cur_bytes = mem.template read<4>(Access::cur_bytes_read, self + 0x1cu);
        if (!mem.cur_below_req(cur_bytes, req_sz)) {
            mem.mark_already_large_enough();
            mem.zero_eax();
            mem.epilogue_and_return();
            return;
        }
        mem.copy_old_block_and_push_alloc(self, req_sz);
        mem.template write<4>(Access::new_bytes_write, self + 0x1cu, req_sz);
        const auto new_va = mem.call_alloc_contig();
        mem.template write<4>(Access::new_va_write, self + 0x14u, new_va);
        if (new_va == 0u) {
            mem.mark_alloc_failed();
            mem.set_oom();
            mem.epilogue_and_return();
            return;
        }
        const auto lock_fn = mem.template read<4>(Access::lock_fn_read, lock_range_iat_addr);
        mem.push_arg(0x38dee4u, 0u);
        const auto req2 = mem.template read<4>(Access::size_arg_lock_read, mem.ebp_off(8u));
        mem.push_arg(0x38dee6u, req2);
        mem.push_arg(0x38dee9u, new_va);
        mem.call_lock(0x38deeau, 0x38deecu, lock_fn);
        const auto pages2 = mem.template read<4>(Access::local_pages_reload, mem.ebp_off(0xfffffff8u));
        if (mem.test_positive(pages2)) {
            mem.mark_pages_mapped();
            const auto ptv = mem.template read<4>(Access::local_pt_va_reload, mem.ebp_off(0xfffffffcu));
            const auto used = mem.template read<4>(Access::local_used_reload, mem.ebp_off(0xfffffff4u));
            const auto z0 = mem.template read<4>(Access::arg_off_zero_read, mem.ebp_off(8u));
            mem.template write<4>(Access::arg_off_zero_write, mem.ebp_off(8u), mem.and_zero(z0));
            auto pte = mem.set_esi_pte(ptv, used);
            mem.template write<4>(Access::local_loop_cnt_write, mem.ebp_off(0xfffffffcu), pages2);
            for (;;) {
                const auto va_c = mem.template read<4>(Access::cur_va_loop_read, self + 0x14u);
                const auto off_c = mem.template read<4>(Access::arg_off_loop_read, mem.ebp_off(8u));
                mem.push_arg(0x38df09u, mem.add_eax(va_c, off_c));
                const auto gp_fn = mem.template read<4>(Access::get_phys_fn_read, get_phys_iat_addr);
                const auto phys = mem.call_get_phys(gp_fn);
                const auto hi = mem.template read<4>(Access::pte_hi_zero_read, pte + 4u);
                mem.template write<4>(Access::pte_hi_zero_write, pte + 4u, mem.and_zero(hi));
                const auto off_old = mem.template read<4>(Access::arg_off_inc_read, mem.ebp_off(8u));
                mem.template write<4>(Access::arg_off_inc_write, mem.ebp_off(8u), mem.add_flags(off_old, 0x1000u));
                mem.template write<4>(Access::pte_lo_write, pte, phys);
                pte = mem.add_esi_8();
                const auto lc = mem.template read<4>(Access::loop_cnt_dec_read, mem.ebp_off(0xfffffffcu));
                const auto next_lc = mem.dec_flags(lc);
                mem.template write<4>(Access::loop_cnt_dec_write, mem.ebp_off(0xfffffffcu), next_lc);
                if (!mem.loop_continue()) break;
            }
        } else {
            mem.mark_zero_pages();
        }
        const auto tot_f = mem.template read<4>(Access::total_final_read, self);
        const auto rem_f = mem.template read<4>(Access::rem_final_read, self + 4u);
        const auto pg_f = mem.template read<4>(Access::pages_final_read, mem.ebp_off(0xfffffff8u));
        const auto final_cnt = mem.compute_final_cnt(tot_f, rem_f, pg_f);
        const auto old_b = mem.template read<4>(Access::old_bytes_cmp_read, mem.ebp_off(0xffffffecu));
        const bool has_old = mem.cmp_nonzero(old_b);
        mem.dsp_write(0x38df31u, gp_pt_count_mmio, final_cnt);
        if (has_old) {
            mem.push_arg(0x38df38u, 1u);
            const auto ob2 = mem.template read<4>(Access::old_bytes_arg_read, mem.ebp_off(0xffffffecu));
            mem.push_arg(0x38df3au, ob2);
            const auto ova = mem.template read<4>(Access::old_va_arg_read, mem.ebp_off(0xffffffe4u));
            mem.push_arg(0x38df3du, ova);
            mem.call_lock(0x38df40u, 0x38df42u, lock_fn);
            const auto ova2 = mem.template read<4>(Access::old_va_free_cmp_read, mem.ebp_off(0xffffffe4u));
            if (mem.cmp_nonzero(ova2)) {
                mem.mark_freed_old();
                const auto ova3 = mem.template read<4>(Access::old_va_free_arg_read, mem.ebp_off(0xffffffe4u));
                mem.call_free_old(ova3);
            } else {
                mem.mark_old_va_null();
            }
        } else {
            mem.mark_no_old_block();
        }
        mem.zero_eax();
        mem.epilogue_and_return();
    }
};

} // namespace halo2::native_sound_dsp_image_resize_scratch
