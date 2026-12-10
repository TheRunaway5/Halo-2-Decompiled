#pragma once
// Pure TU1.5 DSP effects image download and state snapshot (388576).
#include <cstdint>

namespace halo2::native_sound_dsp_image_download_effects {

inline constexpr std::uint32_t write_bytes_target = 0x38de59u;
inline constexpr std::uint32_t load_effects_target = 0x388309u;

enum class Access : unsigned {
    local_self_write,
    arg_image_read,
    mgr_tbl_read,
    tbl_bdesc_read,
    dsp_base_read,
    img_800_read, dsp_800_write,
    img_804_read, dsp_804_write,
    img_808_read, dsp_808_write,
    img_80c_read, dsp_80c_write,
    img_814_read, dsp_814_write,
    arg_size_read,
    mgr_tbl_reload,
    local_self_reload,
    arg_out_read,
    mgr_effects_read,
    out_effects_write,
};

struct Runtime {
    template<class Mem>
    static void run(Mem &mem) {
        const auto self = mem.prologue();
        mem.template write<4>(Access::local_self_write, mem.ebp_off(0xfffffffcu), self);
        const auto img = mem.template read<4>(Access::arg_image_read, mem.ebp_off(8u));
        const auto tbl = mem.template read<4>(Access::mgr_tbl_read, self + 8u);
        const auto bdesc = mem.template read<4>(Access::tbl_bdesc_read, tbl + 0x10u);
        const auto dsp_base = mem.template read<4>(Access::dsp_base_read, bdesc);
        const auto hdr = mem.zero_dsp_header(dsp_base);
        const auto w0 = mem.template read<4>(Access::img_800_read, img + 0x800u);
        mem.template write<4>(Access::dsp_800_write, hdr + 0x0u, w0);
        const auto w1 = mem.template read<4>(Access::img_804_read, img + 0x804u);
        mem.template write<4>(Access::dsp_804_write, hdr + 0x4u, w1);
        const auto w2 = mem.template read<4>(Access::img_808_read, img + 0x808u);
        mem.template write<4>(Access::dsp_808_write, hdr + 0x8u, w2);
        const auto w3 = mem.template read<4>(Access::img_80c_read, img + 0x80cu);
        mem.template write<4>(Access::dsp_80c_write, hdr + 0xcu, w3);
        const auto w5 = mem.template read<4>(Access::img_814_read, img + 0x814u);
        mem.template write<4>(Access::dsp_814_write, hdr + 0x14u, w5);
        const auto sz = mem.template read<4>(Access::arg_size_read, mem.ebp_off(0xcu));
        (void)mem.template read<4>(Access::mgr_tbl_reload, self + 8u);
        mem.call_write_bytes(sz, img);
        const auto self2 = mem.template read<4>(Access::local_self_reload, mem.ebp_off(0xfffffffcu));
        if (mem.call_load_effects_ok(self2, img)) {
            const auto out = mem.template read<4>(Access::arg_out_read, mem.ebp_off(0x10u));
            if (mem.ptr_nonzero(out)) {
                mem.mark_succeeded_with_out();
                const auto eff = mem.template read<4>(Access::mgr_effects_read, self2 + 0x20u);
                mem.template write<4>(Access::out_effects_write, out, eff);
            } else {
                mem.mark_succeeded_null_out();
            }
            mem.copy_header_snapshot();
        } else {
            mem.mark_load_failed();
        }
        mem.epilogue_and_return();
    }
};

} // namespace halo2::native_sound_dsp_image_download_effects
