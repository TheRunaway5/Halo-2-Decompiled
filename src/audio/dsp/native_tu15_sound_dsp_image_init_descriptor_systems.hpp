#pragma once
// Pure TU1.5 DSP image manager descriptor constructor (388275).
#include <cstddef>
#include <cstdint>

namespace halo2::native_sound_dsp_image_init_descriptor {

struct DspImageManagerLayout {
    std::uint32_t reserved_00[2];
    std::uint32_t scratch_table_ptr;
    std::uint32_t ep_image_ptr;
    std::uint32_t state_flags;
    std::uint32_t page_size;
    std::uint32_t buffer_size;
    std::uint32_t active_handle;
};
static_assert(offsetof(DspImageManagerLayout, scratch_table_ptr) == 0x8u);
static_assert(offsetof(DspImageManagerLayout, ep_image_ptr) == 0xcu);
static_assert(offsetof(DspImageManagerLayout, state_flags) == 0x10u);
static_assert(offsetof(DspImageManagerLayout, page_size) == 0x14u);
static_assert(offsetof(DspImageManagerLayout, buffer_size) == 0x18u);
static_assert(offsetof(DspImageManagerLayout, active_handle) == 0x1cu);

enum class Access : unsigned { f08_write, f0c_write, f14_write, f10_write, f18_write, f1c_write };

struct Runtime {
    template<class Mem>
    static void run(Mem &mem) {
        const auto self = mem.take_this_and_zero_ecx();
        mem.template write<4>(Access::f08_write, self + 8u, 0u);
        mem.template write<4>(Access::f0c_write, self + 0xcu, 0u);
        mem.template write<4>(Access::f14_write, self + 0x14u, 0x1000u);
        mem.template write<4>(Access::f10_write, self + 0x10u, 0u);
        mem.template write<4>(Access::f18_write, self + 0x18u, 0x8000u);
        mem.template write<4>(Access::f1c_write, self + 0x1cu, 0u);
        mem.return_self();
    }
};

} // namespace halo2::native_sound_dsp_image_init_descriptor
