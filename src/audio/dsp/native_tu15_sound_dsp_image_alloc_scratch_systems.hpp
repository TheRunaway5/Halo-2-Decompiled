#pragma once
// Pure TU1.5 DSP scratch table & default program upload setup (388294).
#include <cstdint>

namespace halo2::native_sound_dsp_image_alloc_scratch {

inline constexpr std::uint32_t pool_tag_dsbo = 0x626f5344u;
inline constexpr std::uint32_t default_program_addr = 0x390c18u;
inline constexpr std::uint32_t default_program_bytes = 0x5ccu;
inline constexpr std::uint32_t reserved_scratch_pages = 0x204u;
inline constexpr std::uint32_t pool_alloc_target = 0x387a32u;
inline constexpr std::uint32_t init_table_target = 0x38dd0cu;
inline constexpr std::uint32_t build_table_target = 0x38dd54u;
inline constexpr std::uint32_t write_bytes_target = 0x38de59u;

enum class Access : unsigned {
    hdr0_read, hdr0_write, hdr4_read, hdr4_write,
    self_hdr_write, hdr_code_write, hdr_size_write,
    self_tbl_write, self_tbl_reload, self_hdr_reload,
    hdr_size_read, hdr_code_read,
};

struct Runtime {
    template<class Mem>
    static void run(Mem &mem) {
        const auto self = mem.prologue_and_alloc_hdr();
        auto hdr = mem.call_alloc(0x3882a2u, 0x3882a7u);
        if (hdr != 0u) {
            mem.mark_hdr_alloc_ok();
            const auto v0 = mem.template read<4>(Access::hdr0_read, hdr);
            mem.template write<4>(Access::hdr0_write, hdr, mem.and_zero(v0));
            const auto v4 = mem.template read<4>(Access::hdr4_read, hdr + 4u);
            mem.template write<4>(Access::hdr4_write, hdr + 4u, mem.and_zero(v4));
        } else {
            mem.mark_hdr_alloc_null();
            hdr = mem.zero_eax();
        }
        mem.push_table_alloc_prefix();
        mem.template write<4>(Access::self_hdr_write, self + 0xcu, hdr);
        mem.push_pool_tag();
        mem.template write<4>(Access::hdr_code_write, hdr, default_program_addr);
        mem.template write<4>(Access::hdr_size_write, hdr + 4u, default_program_bytes);
        auto tbl = mem.call_alloc(0x3882cbu, 0x3882d0u);
        if (tbl != 0u) {
            mem.mark_tbl_alloc_ok();
            tbl = mem.call_init_table(tbl);
        } else {
            mem.mark_tbl_alloc_null();
            tbl = mem.zero_eax();
        }
        mem.prep_build_table(tbl);
        mem.template write<4>(Access::self_tbl_write, self + 8u, tbl);
        mem.call_build_table();
        const auto cur_tbl = mem.template read<4>(Access::self_tbl_reload, self + 8u);
        if (mem.ptr_nonzero(cur_tbl)) {
            mem.mark_upload_called();
            const auto cur_hdr = mem.template read<4>(Access::self_hdr_reload, self + 0xcu);
            const auto sz = mem.template read<4>(Access::hdr_size_read, cur_hdr + 4u);
            mem.push_upload_arg(0x3882fau, sz);
            const auto code = mem.template read<4>(Access::hdr_code_read, cur_hdr);
            mem.push_upload_arg(0x3882fdu, code);
            mem.call_write_bytes();
        } else {
            mem.mark_upload_skipped();
        }
        mem.epilogue_and_return();
    }
};

} // namespace halo2::native_sound_dsp_image_alloc_scratch
