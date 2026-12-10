#pragma once
// Pure TU1.5 DSP effect image decryption, relocation, and GP publication (388309).
#include <cstddef>
#include <cstdint>

namespace halo2::native_sound_dsp_image_load_effects {

struct DspEffectsTableHeaderLayout {
    std::uint32_t effect_count;
    std::uint32_t scratch_size_bytes;
};
static_assert(sizeof(DspEffectsTableHeaderLayout) == 0x8u);

struct DspEffectDescEntryLayout {
    std::uint32_t code_offset;
    std::uint32_t code_size;
    std::uint32_t state_offset;
    std::uint32_t param_offset;
    std::uint32_t io_offset;
    std::uint32_t reserved_14;
    std::uint32_t scratch_offset;
    std::uint32_t reserved_1c;
};
static_assert(sizeof(DspEffectDescEntryLayout) == 0x20u);

inline constexpr std::uint32_t pool_free_target = 0x387a9au;
inline constexpr std::uint32_t pool_alloc_target = 0x387a32u;
inline constexpr std::uint32_t resize_scratch_target = 0x38de81u;
inline constexpr std::uint32_t init_key_target = 0x38dfd2u;
inline constexpr std::uint32_t decrypt_buf_target = 0x38dfffu;
inline constexpr std::uint32_t pool_tag_dsbo = 0x626f5344u;
inline constexpr std::uint32_t err_out_of_memory = 0x8007000eu;
inline constexpr std::uint32_t frame_bytes = 0x1cu;

enum class Access : unsigned {
    mgr_tbl_read,
    tbl_buf_desc_read,
    dsp_base_read,
    dsp_hdr_0c_read,
    dsp_hdr_04_read,
    mgr_effects_read,
    eff_count_read,
    local_mgr_write,
    local_size_write,
    mgr_effects_zero_read,
    mgr_effects_zero_write,
    local_size_reload,
    mgr_effects_write,
    eff_scratch_read,
    mgr_tbl_reload,
    local_code_ptr_write,
    local_size_reload2,
    local_tbl_end_write,
    eff_count_reload,
    local_tbl_end_arg1_read,
    local_tbl_end_arg2_read,
    local_idx_zero_read,
    local_idx_zero_write,
    eff_count_cmp_read,
    local_tbl_end_reload,
    local_tbl_end_rewrite,
    loop_code_ptr_arg1_read,
    loop_entry_size_read,
    loop_code_ptr_arg2_read,
    loop_tbl_end_arg_read,
    loop_entry_size_reload,
    loop_code_ptr_read,
    loop_code_ptr_write,
    loop_mgr_read,
    loop_ep_hdr_read,
    loop_ep_base_read,
    loop_io_read,
    loop_io_write,
    loop_tbl_end_inc_read,
    loop_tbl_end_inc_write,
    loop_code_off_read,
    loop_code_off_write,
    loop_dsp_04_read,
    loop_state_off_read,
    loop_state_off_write,
    loop_mgr_tbl_read,
    loop_tbl_scratch_read,
    loop_scratch_off_read,
    loop_scratch_off_write,
    loop_idx_inc_read,
    loop_idx_inc_write,
    loop_idx_cmp_read,
    loop_count_cmp_read,
    loop_mgr_reload,
    copy_size_read,
    copy_dst_read,
    gp_req_write,
    gp_req_poll_read,
};

struct Runtime {
    template<class Mem>
    static void run(Mem &mem) {
        const auto mgr = mem.prologue();
        const auto tbl = mem.template read<4>(Access::mgr_tbl_read, mgr + 8u);
        const auto bdesc = mem.template read<4>(Access::tbl_buf_desc_read, tbl + 0x10u);
        const auto dsp_base = mem.template read<4>(Access::dsp_base_read, bdesc);
        const auto h0c = mem.template read<4>(Access::dsp_hdr_0c_read, dsp_base + 0x80cu);
        const auto h04 = mem.template read<4>(Access::dsp_hdr_04_read, dsp_base + 0x804u);
        const auto sum = mem.add_eax(h0c, h04);
        const auto old_eff = mem.template read<4>(Access::mgr_effects_read, mgr + 0x20u);
        const auto eff_hdr = mem.set_esi_eff_hdr(dsp_base, sum);
        const auto cnt = mem.template read<4>(Access::eff_count_read, eff_hdr);
        auto eff_bytes = mem.compute_eff_bytes_and_test_old(cnt, old_eff);
        mem.template write<4>(Access::local_mgr_write, mem.ebp_off(0xffffffecu), mgr);
        mem.template write<4>(Access::local_size_write, mem.ebp_off(0xfffffff0u), eff_bytes);
        if (old_eff != 0u) {
            mem.mark_freed_old_effects();
            mem.call_free_effects(old_eff);
            const auto z = mem.template read<4>(Access::mgr_effects_zero_read, mgr + 0x20u);
            mem.template write<4>(Access::mgr_effects_zero_write, mgr + 0x20u, mem.and_zero(z));
            eff_bytes = mem.template read<4>(Access::local_size_reload, mem.ebp_off(0xfffffff0u));
        } else {
            mem.mark_no_old_effects();
        }
        const auto new_eff = mem.call_alloc_effects(eff_bytes);
        mem.template write<4>(Access::mgr_effects_write, mgr + 0x20u, new_eff);
        if (new_eff == 0u) {
            mem.mark_alloc_failed();
            mem.set_oom();
            mem.epilogue_and_return();
            return;
        }
        const auto scratch_sz = mem.template read<4>(Access::eff_scratch_read, eff_hdr + 4u);
        mem.push_arg(0x388370u, scratch_sz);
        (void)mem.template read<4>(Access::mgr_tbl_reload, mgr + 8u);
        if (mem.call_resize_scratch_failed()) {
            mem.mark_resize_failed();
            mem.epilogue_and_return();
            return;
        }
        mem.template write<4>(Access::local_code_ptr_write, mem.ebp_off(0xfffffffcu), mem.set_eax_code_base(dsp_base));
        const auto sz2 = mem.template read<4>(Access::local_size_reload2, mem.ebp_off(0xfffffff0u));
        mem.template write<4>(Access::local_tbl_end_write, mem.ebp_off(0xfffffff8u), mem.add_eax(sz2, eff_hdr));
        mem.call_init_key();
        const auto cnt2 = mem.template read<4>(Access::eff_count_reload, eff_hdr);
        mem.push_arg(0x38839fu, 0u);
        const auto te1 = mem.template read<4>(Access::local_tbl_end_arg1_read, mem.ebp_off(0xfffffff8u));
        mem.push_arg(0x3883a1u, te1);
        mem.push_arg(0x3883a7u, mem.shl3_eax(cnt2));
        const auto te2 = mem.template read<4>(Access::local_tbl_end_arg2_read, mem.ebp_off(0xfffffff8u));
        mem.push_arg(0x3883a8u, te2);
        if (mem.call_decrypt_check_hr(0x3883afu, 0x3883b4u)) {
            mem.mark_header_decrypt_failed();
            mem.epilogue_and_return();
            return;
        }
        const auto iz = mem.template read<4>(Access::local_idx_zero_read, mem.ebp_off(0xfffffff4u));
        mem.template write<4>(Access::local_idx_zero_write, mem.ebp_off(0xfffffff4u), mem.and_zero(iz));
        const auto cnt_cmp = mem.template read<4>(Access::eff_count_cmp_read, eff_hdr);
        if (mem.cmp_gt_zero(cnt_cmp)) {
            const auto te_r = mem.template read<4>(Access::local_tbl_end_reload, mem.ebp_off(0xfffffff8u));
            mem.template write<4>(Access::local_tbl_end_rewrite, mem.ebp_off(0xfffffff8u), te_r);
            auto entry = mem.set_edi_first_entry(eff_hdr);
            for (;;) {
                mem.push_arg(0x3883dcu, 0u);
                const auto cp1 = mem.template read<4>(Access::loop_code_ptr_arg1_read, mem.ebp_off(0xfffffffcu));
                mem.push_arg(0x3883deu, cp1);
                const auto esz = mem.template read<4>(Access::loop_entry_size_read, entry + 4u);
                mem.push_arg(0x3883e1u, esz);
                const auto cp2 = mem.template read<4>(Access::loop_code_ptr_arg2_read, mem.ebp_off(0xfffffffcu));
                mem.push_arg(0x3883e4u, cp2);
                const auto te_l = mem.template read<4>(Access::loop_tbl_end_arg_read, mem.ebp_off(0xfffffff8u));
                mem.push_arg(0x3883e7u, te_l);
                if (mem.call_decrypt_check_hr(0x3883eau, 0x3883efu)) {
                    mem.mark_entry_decrypt_failed();
                    mem.epilogue_and_return();
                    return;
                }
                const auto esz2 = mem.template read<4>(Access::loop_entry_size_reload, entry + 4u);
                const auto cp_cur = mem.template read<4>(Access::loop_code_ptr_read, mem.ebp_off(0xfffffffcu));
                mem.template write<4>(Access::loop_code_ptr_write, mem.ebp_off(0xfffffffcu), mem.add_flags(cp_cur, esz2));
                const auto cur_mgr = mem.template read<4>(Access::loop_mgr_read, mem.ebp_off(0xffffffecu));
                const auto ep_hdr = mem.template read<4>(Access::loop_ep_hdr_read, cur_mgr + 0xcu);
                const auto ep_base = mem.template read<4>(Access::loop_ep_base_read, ep_hdr + 4u);
                const auto io_v = mem.template read<4>(Access::loop_io_read, entry + 0x10u);
                mem.template write<4>(Access::loop_io_write, entry + 0x10u, mem.add_flags(io_v, 0xfe836000u));
                const auto te_cur = mem.template read<4>(Access::loop_tbl_end_inc_read, mem.ebp_off(0xfffffff8u));
                mem.template write<4>(Access::loop_tbl_end_inc_write, mem.ebp_off(0xfffffff8u), mem.add_flags(te_cur, 8u));
                const auto code_delta = mem.sub_ecx(ep_base, 0x17c6818u);
                const auto coff = mem.template read<4>(Access::loop_code_off_read, entry);
                mem.template write<4>(Access::loop_code_off_write, entry, mem.add_flags(coff, code_delta));
                const auto d04 = mem.template read<4>(Access::loop_dsp_04_read, dsp_base + 0x804u);
                entry = mem.compute_state_delta_and_advance_edi(d04);
                const auto st_off = mem.template read<4>(Access::loop_state_off_read, entry - 0x18u);
                mem.template write<4>(Access::loop_state_off_write, entry - 0x18u, mem.add_flags(st_off, mem.current_ecx()));
                const auto cur_tbl = mem.template read<4>(Access::loop_mgr_tbl_read, cur_mgr + 8u);
                const auto scr_base = mem.template read<4>(Access::loop_tbl_scratch_read, cur_tbl + 0x14u);
                const auto scr_delta = mem.sub_eax(scr_base, 0xc000u);
                const auto scr_off = mem.template read<4>(Access::loop_scratch_off_read, entry - 8u);
                mem.template write<4>(Access::loop_scratch_off_write, entry - 8u, mem.add_flags(scr_off, scr_delta));
                const auto idx_cur = mem.template read<4>(Access::loop_idx_inc_read, mem.ebp_off(0xfffffff4u));
                mem.template write<4>(Access::loop_idx_inc_write, mem.ebp_off(0xfffffff4u), mem.inc_flags(idx_cur));
                const auto idx_now = mem.template read<4>(Access::loop_idx_cmp_read, mem.ebp_off(0xfffffff4u));
                const auto total = mem.template read<4>(Access::loop_count_cmp_read, eff_hdr);
                if (!mem.cmp_lt(idx_now, total)) break;
            }
            (void)mem.template read<4>(Access::loop_mgr_reload, mem.ebp_off(0xffffffecu));
            mem.mark_entries_relocated();
        } else {
            mem.mark_zero_entries();
        }
        const auto csz = mem.template read<4>(Access::copy_size_read, mem.ebp_off(0xfffffff0u));
        const auto cdst = mem.template read<4>(Access::copy_dst_read, mem.current_edi() + 0x20u);
        const auto req_addr = mem.copy_effects_and_prepare_req(csz, cdst);
        mem.deliver_publish_service_site();
        mem.template write<4>(Access::gp_req_write, req_addr, 3u);
        for (;;) {
            const auto req = mem.template read<4>(Access::gp_req_poll_read, req_addr);
            if (mem.cmp_zero(req)) break;
        }
        mem.mark_published_ok();
        mem.zero_eax();
        mem.epilogue_and_return();
    }
};

} // namespace halo2::native_sound_dsp_image_load_effects
