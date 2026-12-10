#pragma once
// Pure TU1.5 DSP scratch page append thunk (38850A).
#include <cstdint>

namespace halo2::native_sound_dsp_image_append_scratch_pages {

inline constexpr std::uint32_t map_pages_target = 0x38de07u;

enum class Access : unsigned { arg2_read, scratch_tbl_read, arg1_read };

struct Runtime {
    template<class Mem>
    static void run(Mem &mem) {
        const auto self = mem.push_this();
        const auto arg2 = mem.template read<4>(Access::arg2_read, mem.esp_off(0xcu));
        mem.push_arg(0x38850bu, arg2);
        (void)mem.template read<4>(Access::scratch_tbl_read, self + 8u);
        const auto arg1 = mem.template read<4>(Access::arg1_read, mem.esp_off(0xcu));
        mem.push_arg(0x388512u, arg1);
        mem.call_map_and_return();
    }
};

} // namespace halo2::native_sound_dsp_image_append_scratch_pages
