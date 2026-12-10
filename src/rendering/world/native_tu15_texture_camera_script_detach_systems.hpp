#pragma once
// Pure TU1.5 HaloScript texture_camera_off wrapper (2ACC70).
#include <cstdint>

namespace halo2::native_texture_camera_script_detach {

inline constexpr std::uint32_t state_addr = 0x4c6190u;
inline constexpr std::uint32_t state_dwords = 0xcu;
inline constexpr std::uint32_t active_flag_addr = 0x515edcu;
inline constexpr std::uint32_t invalid_datum = 0xffffffffu;
inline constexpr std::uint32_t hs_return_target = 0x211da0u;

enum class Access : unsigned {
    thread_id_read,
    object_index_write,
    active_flag_write,
};

struct Runtime {
    template<class Mem>
    static void run(Mem &mem) {
        mem.save_edi_and_zero_state();
        (void)mem.template read<4>(Access::thread_id_read, mem.esp_off(0xcu));
        mem.template write<4>(Access::object_index_write, state_addr, invalid_datum);
        mem.template write<1>(Access::active_flag_write, active_flag_addr, 0u);
        mem.call_hs_return_and_exit();
    }
};

} // namespace halo2::native_texture_camera_script_detach
