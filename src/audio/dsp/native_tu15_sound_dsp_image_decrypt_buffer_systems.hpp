#pragma once
// Pure TU1.5 DSP byte-stream LFSR buffer decryptor (38DFFF).
#include <cstdint>

namespace halo2::native_sound_dsp_image_decrypt_buffer {

inline constexpr std::uint32_t init_key_target = 0x38dfd2u;
inline constexpr std::uint32_t lfsr_step_target = 0x38df59u;
inline constexpr std::uint32_t frame_bytes = 0x10u;

enum class Access : unsigned {
    has_hdr_read,
    src_hdr_read,
    hdr_src_byte_read,
    hdr_key_byte_read,
    hdr_iv_byte_write,
    iv_ptr_hdr_read,
    iv_lo_copy_read,
    iv_lo_copy_write,
    iv_hi_copy_read,
    iv_hi_copy_write,
    iv_ptr_nohdr_read,
    iv_in_lo_read,
    iv_in_hi_read,
    iv_local_lo_write,
    iv_local_hi_write,
    seed_hi_arg_read,
    seed_lo_arg_read,
    has_hdr_recheck_read,
    src_adv_read,
    src_adv_write,
    len_dec_read,
    len_dec_write,
    len_check_read,
    src_diff_read,
    dst_diff_read,
    diff_store_write,
    loop_dst_read,
    loop_key_byte_read,
    loop_iv_byte_read,
    loop_diff_read,
    loop_src_byte_read,
    loop_tmp_write,
    loop_rand_byte_read,
    loop_tmp_reload,
    loop_len_cmp_read,
    loop_dst_byte_write,
};

struct Runtime {
    template<class Mem>
    static void run(Mem &mem) {
        mem.prologue_and_init_key();
        const auto has_hdr = mem.template read<4>(Access::has_hdr_read, mem.ebp_off(0x18u));
        if (mem.cmp_nonzero_edi(has_hdr)) {
            const auto src = mem.template read<4>(Access::src_hdr_read, mem.ebp_off(0xcu));
            const auto diff = mem.prep_hdr_xor(src);
            std::uint32_t idx = 0u;
            for (;;) {
                const auto key_addr = mem.set_eax_key_byte(idx);
                const auto sb = mem.template read<1>(Access::hdr_src_byte_read, diff + key_addr);
                const auto kb = mem.template read<1>(Access::hdr_key_byte_read, key_addr);
                const auto xb = mem.xor_dl_and_inc(sb, kb);
                idx = mem.current_ecx();
                mem.template write<1>(Access::hdr_iv_byte_write, mem.ebp_off(0xffffffefu) + idx, xb);
                if (!mem.hdr_loop_continue()) break;
            }
            const auto iv_ptr = mem.template read<4>(Access::iv_ptr_hdr_read, mem.ebp_off(8u));
            if (mem.cmp_nonzero_edi(iv_ptr)) {
                mem.mark_hdr_with_iv_out();
                const auto lo = mem.template read<4>(Access::iv_lo_copy_read, mem.ebp_off(0xfffffff0u));
                mem.template write<4>(Access::iv_lo_copy_write, iv_ptr, lo);
                const auto hi = mem.template read<4>(Access::iv_hi_copy_read, mem.ebp_off(0xfffffff4u));
                mem.template write<4>(Access::iv_hi_copy_write, iv_ptr + 4u, hi);
            } else {
                mem.mark_hdr_null_iv_out();
            }
        } else {
            const auto iv_ptr = mem.template read<4>(Access::iv_ptr_nohdr_read, mem.ebp_off(8u));
            if (!mem.cmp_nonzero_edi(iv_ptr)) {
                mem.mark_nohdr_null_iv_error();
                mem.set_eax_neg1();
                mem.epilogue_and_return();
                return;
            }
            mem.mark_nohdr_iv_loaded();
            const auto lo = mem.template read<4>(Access::iv_in_lo_read, iv_ptr);
            const auto hi = mem.template read<4>(Access::iv_in_hi_read, iv_ptr + 4u);
            mem.template write<4>(Access::iv_local_lo_write, mem.ebp_off(0xfffffff0u), lo);
            mem.template write<4>(Access::iv_local_hi_write, mem.ebp_off(0xfffffff4u), hi);
        }
        mem.push_reseed_zeros();
        const auto s_hi = mem.template read<4>(Access::seed_hi_arg_read, mem.ebp_off(0xfffffffcu));
        mem.push_arg(0x38e061u, s_hi);
        const auto s_lo = mem.template read<4>(Access::seed_lo_arg_read, mem.ebp_off(0xfffffff8u));
        mem.push_arg(0x38e064u, s_lo);
        mem.call_lfsr_reseed();
        const auto has_hdr2 = mem.template read<4>(Access::has_hdr_recheck_read, mem.ebp_off(0x18u));
        if (mem.cmp_nonzero_edi(has_hdr2)) {
            const auto s_old = mem.template read<4>(Access::src_adv_read, mem.ebp_off(0xcu));
            mem.template write<4>(Access::src_adv_write, mem.ebp_off(0xcu), mem.add_flags(s_old, 8u));
            const auto l_old = mem.template read<4>(Access::len_dec_read, mem.ebp_off(0x10u));
            mem.template write<4>(Access::len_dec_write, mem.ebp_off(0x10u), mem.sub_flags(l_old, 8u));
        }
        const auto rem_len = mem.template read<4>(Access::len_check_read, mem.ebp_off(0x10u));
        if (mem.cmp_gt_edi(rem_len)) {
            mem.mark_bytes_decrypted();
            const auto src_b = mem.template read<4>(Access::src_diff_read, mem.ebp_off(0xcu));
            const auto dst_b = mem.template read<4>(Access::dst_diff_read, mem.ebp_off(0x14u));
            const auto sd = mem.sub_eax_push_ebx(src_b, dst_b);
            mem.template write<4>(Access::diff_store_write, mem.ebp_off(0x18u), sd);
            for (;;) {
                const auto dst = mem.template read<4>(Access::loop_dst_read, mem.ebp_off(0x14u));
                const auto slot = mem.mask_edi_7();
                const auto kb = mem.template read<1>(Access::loop_key_byte_read, mem.ebp_off(0xfffffff8u) + slot);
                const auto ivb = mem.template read<1>(Access::loop_iv_byte_read, mem.ebp_off(0xfffffff0u) + slot);
                const auto prod_lo = mem.imul_al_bl(ivb, kb);
                const auto dst_pos = mem.set_esi_dst_pos(dst);
                const auto sd_cur = mem.template read<4>(Access::loop_diff_read, mem.ebp_off(0x18u));
                const auto sb = mem.template read<1>(Access::loop_src_byte_read, sd_cur + dst_pos);
                const auto sub_b = mem.sub_cl_al_and_push_step(sb, prod_lo);
                mem.template write<1>(Access::loop_tmp_write, mem.ebp_off(0xbu), sub_b);
                mem.call_lfsr_byte();
                const auto rb = mem.template read<1>(Access::loop_rand_byte_read, mem.ebp_off(0xfu));
                mem.xor_bl(rb);
                const auto tb = mem.template read<1>(Access::loop_tmp_reload, mem.ebp_off(0xbu));
                const auto out_b = mem.xor_bl_and_inc_edi(tb);
                const auto total_len = mem.template read<4>(Access::loop_len_cmp_read, mem.ebp_off(0x10u));
                const bool more = mem.cmp_edi_lt(total_len);
                mem.template write<1>(Access::loop_dst_byte_write, dst_pos, out_b);
                if (!more) break;
            }
            mem.pop_ebx();
        } else {
            mem.mark_zero_length();
        }
        mem.zero_eax();
        mem.epilogue_and_return();
    }
};

} // namespace halo2::native_sound_dsp_image_decrypt_buffer
