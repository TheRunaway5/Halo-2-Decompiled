#pragma once
// Pure TU1.5 EP DSP program image table selector (38F544).
#include <cstdint>

namespace halo2::native_sound_dsp_image_select_ep_program {

enum class Access : unsigned {
    id_read,
    out_ptr_0_read, out_ptr_0_write, out_sz_0_read, out_sz_0_write,
    out_ptr_1_read, out_ptr_1_write, out_sz_1_read, out_sz_1_write,
    out_ptr_2_read, out_ptr_2_write, out_sz_2_read, out_sz_2_write,
    out_ptr_3_read, out_ptr_3_write, out_sz_3_read, out_sz_3_write,
    out_ptr_4_read, out_ptr_4_write, out_sz_4_read, out_sz_4_write,
    out_ptr_5d_read,
    out_ptr_5_write, out_sz_5_read, out_sz_5_write,
    out_ptr_d_write, out_sz_d_read, out_sz_d_write,
};

struct Runtime {
    template<class Mem>
    static void run(Mem &mem) {
        mem.prologue();
        const auto id = mem.template read<4>(Access::id_read, mem.ebp_off(8u));
        if (mem.sub_zero_is_zero(id)) {
            mem.mark_prog(0u);
            const auto p = mem.template read<4>(Access::out_ptr_0_read, mem.ebp_off(0xcu));
            mem.template write<4>(Access::out_ptr_0_write, p, 0x574180u);
            const auto s = mem.template read<4>(Access::out_sz_0_read, mem.ebp_off(0x10u));
            mem.template write<4>(Access::out_sz_0_write, s, 0x2f2u);
        } else if (mem.dec_is_zero()) {
            mem.mark_prog(1u);
            const auto p = mem.template read<4>(Access::out_ptr_1_read, mem.ebp_off(0xcu));
            mem.template write<4>(Access::out_ptr_1_write, p, 0x574d48u);
            const auto s = mem.template read<4>(Access::out_sz_1_read, mem.ebp_off(0x10u));
            mem.template write<4>(Access::out_sz_1_write, s, 0x862u);
        } else if (mem.dec_is_zero()) {
            mem.mark_prog(2u);
            const auto p = mem.template read<4>(Access::out_ptr_2_read, mem.ebp_off(0xcu));
            mem.template write<4>(Access::out_ptr_2_write, p, 0x576ed0u);
            const auto s = mem.template read<4>(Access::out_sz_2_read, mem.ebp_off(0x10u));
            mem.template write<4>(Access::out_sz_2_write, s, 0x652u);
        } else if (mem.dec_is_zero()) {
            mem.mark_prog(3u);
            const auto p = mem.template read<4>(Access::out_ptr_3_read, mem.ebp_off(0xcu));
            mem.template write<4>(Access::out_ptr_3_write, p, 0x578818u);
            const auto s = mem.template read<4>(Access::out_sz_3_read, mem.ebp_off(0x10u));
            mem.template write<4>(Access::out_sz_3_write, s, 0x6d3u);
        } else if (mem.dec_is_zero()) {
            mem.mark_prog(4u);
            const auto p = mem.template read<4>(Access::out_ptr_4_read, mem.ebp_off(0xcu));
            mem.template write<4>(Access::out_ptr_4_write, p, 0x57a368u);
            const auto s = mem.template read<4>(Access::out_sz_4_read, mem.ebp_off(0x10u));
            mem.template write<4>(Access::out_sz_4_write, s, 0xbcu);
        } else {
            const bool is_5 = mem.dec_is_zero();
            const auto p = mem.template read<4>(Access::out_ptr_5d_read, mem.ebp_off(0xcu));
            if (is_5) {
                mem.mark_prog(5u);
                mem.template write<4>(Access::out_ptr_5_write, p, 0x57a658u);
                const auto s = mem.template read<4>(Access::out_sz_5_read, mem.ebp_off(0x10u));
                mem.template write<4>(Access::out_sz_5_write, s, 0xc9u);
            } else {
                mem.mark_prog(6u);
                mem.template write<4>(Access::out_ptr_d_write, p, 0u);
                const auto s = mem.template read<4>(Access::out_sz_d_read, mem.ebp_off(0x10u));
                mem.template write<4>(Access::out_sz_d_write, s, 0u);
            }
        }
        mem.epilogue_and_return();
    }
};

} // namespace halo2::native_sound_dsp_image_select_ep_program
