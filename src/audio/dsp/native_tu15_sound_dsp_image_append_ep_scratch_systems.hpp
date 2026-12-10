#pragma once
// Pure TU1.5 EP scratch metadata & 3-page GP append bridge (38F5F3).
#include <cstdint>

namespace halo2::native_sound_dsp_image_append_ep_scratch {

inline constexpr std::uint32_t append_pages_target = 0x38850au;
inline constexpr std::uint32_t frame_bytes = 0x30u;
inline constexpr std::uint32_t page_stride = 0x1000u;

enum class Access : unsigned {
    ep_tbl_0_read,
    ep_bdesc_0_read,
    ep_dsp_0_read,
    base_off_arg_read,
    dsp_438_write,
    ep_tbl_1_read,
    ep_bdesc_1_read,
    ep_dsp_1_read,
    dsp_43c_write,
    ep_tbl_2_read,
    loop_cnt_init_write,
    loop_bdesc_0_read,
    loop_va_read,
    desc_va_write,
    loop_bdesc_1_read,
    loop_phys_read,
    desc_phys_write,
    desc_size_write,
    loop_cnt_dec_read,
    loop_cnt_dec_write,
    gp_mgr_read,
};

struct Runtime {
    template<class Mem>
    static void run(Mem &mem) {
        const auto self = mem.prologue();
        const auto tbl0 = mem.template read<4>(Access::ep_tbl_0_read, self);
        const auto bd0 = mem.template read<4>(Access::ep_bdesc_0_read, tbl0 + 0x10u);
        const auto dsp0 = mem.template read<4>(Access::ep_dsp_0_read, bd0);
        mem.push_ebx_edi();
        auto base_off = mem.template read<4>(Access::base_off_arg_read, mem.ebp_off(8u));
        mem.template write<4>(Access::dsp_438_write, dsp0 + 0x438u, mem.shr2_eax(base_off));
        const auto tbl1 = mem.template read<4>(Access::ep_tbl_1_read, self);
        const auto bd1 = mem.template read<4>(Access::ep_bdesc_1_read, tbl1 + 0x10u);
        const auto dsp1 = mem.template read<4>(Access::ep_dsp_1_read, bd1);
        mem.template write<4>(Access::dsp_43c_write, dsp1 + 0x43cu, 0x600u);
        const auto tbl2 = mem.template read<4>(Access::ep_tbl_2_read, self);
        auto desc_cur = mem.init_desc_ptr();
        mem.template write<4>(Access::loop_cnt_init_write, mem.ebp_off(8u), 3u);
        for (;;) {
            const auto bda = mem.template read<4>(Access::loop_bdesc_0_read, tbl2 + 0x10u);
            const auto va0 = mem.template read<4>(Access::loop_va_read, bda);
            mem.template write<4>(Access::desc_va_write, desc_cur - 4u, mem.add_ebx(va0, base_off));
            const auto bdb = mem.template read<4>(Access::loop_bdesc_1_read, tbl2 + 0x10u);
            const auto ph0 = mem.template read<4>(Access::loop_phys_read, bdb + 4u);
            mem.template write<4>(Access::desc_phys_write, desc_cur, mem.add_ebx(ph0, base_off));
            mem.template write<4>(Access::desc_size_write, desc_cur + 4u, page_stride);
            mem.advance_page_and_desc(base_off, desc_cur);
            const auto cnt = mem.template read<4>(Access::loop_cnt_dec_read, mem.ebp_off(8u));
            const auto next_cnt = mem.dec_flags(cnt);
            mem.template write<4>(Access::loop_cnt_dec_write, mem.ebp_off(8u), next_cnt);
            if (!mem.loop_continue()) break;
        }
        (void)mem.template read<4>(Access::gp_mgr_read, self + 4u);
        mem.call_append_and_return();
    }
};

} // namespace halo2::native_sound_dsp_image_append_ep_scratch
