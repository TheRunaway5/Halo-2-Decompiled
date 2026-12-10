#pragma once
// Pure TU1.5 DSP scratch buffer memcpy helper (38DE59).
#include <cstdint>

namespace halo2::native_sound_dsp_image_write_scratch_bytes {

enum class Access : unsigned {
    buf_desc_read,
    len_arg_read,
    src_arg_read,
    dst_base_read,
    off_arg_read,
};

struct Runtime {
    template<class Mem>
    static void run(Mem &mem) {
        const auto self = mem.move_ecx_to_eax();
        const auto bdesc = mem.template read<4>(Access::buf_desc_read, self + 0x10u);
        const auto len = mem.template read<4>(Access::len_arg_read, mem.esp_off(0xcu));
        mem.push_esi();
        (void)mem.template read<4>(Access::src_arg_read, mem.esp_off(0xcu));
        mem.push_edi();
        const auto base = mem.template read<4>(Access::dst_base_read, bdesc);
        const auto off = mem.template read<4>(Access::off_arg_read, mem.esp_off(0xcu));
        mem.copy_bytes_and_return(base, off, len);
    }
};

} // namespace halo2::native_sound_dsp_image_write_scratch_bytes
