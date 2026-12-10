#pragma once
// Pure TU1.5 texture camera global state reset (255C0).
#include <cstddef>
#include <cstdint>

namespace halo2::native_texture_camera_reset_state {

struct TextureCameraStateLayout {
    std::uint32_t object_index;
    char marker_name[0x20];
    std::uint32_t marker_id;
    float fov_radians;
    std::uint32_t reserved_2c;
};
static_assert(offsetof(TextureCameraStateLayout, object_index) == 0x0u);
static_assert(offsetof(TextureCameraStateLayout, marker_id) == 0x24u);
static_assert(offsetof(TextureCameraStateLayout, fov_radians) == 0x28u);
static_assert(sizeof(TextureCameraStateLayout) == 0x30u);

inline constexpr std::uint32_t state_addr = 0x4c6190u;
inline constexpr std::uint32_t state_dwords = sizeof(TextureCameraStateLayout) / 4u;
inline constexpr std::uint32_t active_flag_addr = 0x515edcu;
inline constexpr std::uint32_t invalid_datum = 0xffffffffu;

enum class Access : unsigned {
    object_index_write,
    active_flag_write,
};

struct Runtime {
    template<class Mem>
    static void run(Mem &mem) {
        mem.save_edi_and_zero_state();
        mem.template write<4>(Access::object_index_write, state_addr, invalid_datum);
        mem.template write<1>(Access::active_flag_write, active_flag_addr, 0u);
        mem.restore_and_return();
    }
};

} // namespace halo2::native_texture_camera_reset_state
