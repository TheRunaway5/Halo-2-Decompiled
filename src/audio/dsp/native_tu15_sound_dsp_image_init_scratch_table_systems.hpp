#pragma once
// Pure TU1.5 DSP scratch table object constructor (38DD0C).
#include <cstddef>
#include <cstdint>

namespace halo2::native_sound_dsp_image_init_scratch_table {

struct DspScratchTableLayout {
    std::uint32_t total_pages;
    std::uint32_t remaining_pages;
    std::uint32_t table_kind;
    std::uint32_t pt_desc_ptr;
    std::uint32_t buf_desc_ptr;
    std::uint32_t scratch_va;
    std::uint32_t scratch_phys;
    std::uint32_t scratch_bytes;
    std::uint32_t scratch_extra;
};
static_assert(offsetof(DspScratchTableLayout, table_kind) == 0x8u);
static_assert(offsetof(DspScratchTableLayout, scratch_va) == 0x14u);

enum class Access : unsigned { arg_kind_read, total_zero_read, total_zero_write, kind_write };

struct Runtime {
    template<class Mem>
    static void run(Mem &mem) {
        const auto kind = mem.template read<4>(Access::arg_kind_read, mem.esp_off(4u));
        const auto self = mem.current_ecx();
        const auto old_t = mem.template read<4>(Access::total_zero_read, self);
        mem.template write<4>(Access::total_zero_write, self, mem.and_zero(old_t));
        mem.push_edi();
        mem.template write<4>(Access::kind_write, self + 8u, kind);
        mem.zero_four_dwords_and_return(self);
    }
};

} // namespace halo2::native_sound_dsp_image_init_scratch_table
