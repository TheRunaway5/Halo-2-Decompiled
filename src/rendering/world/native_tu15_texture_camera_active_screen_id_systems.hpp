#pragma once
// Pure TU1.5 UI active screen ID lookup (14AA8C).
#include <cstddef>
#include <cstdint>

namespace halo2::native_texture_camera_active_screen_id {

struct UiScreenNodeLayout {
    std::uint8_t pad_00[0x70];
    std::uint32_t screen_id;
};
static_assert(offsetof(UiScreenNodeLayout, screen_id) == 0x70u);

inline constexpr std::uint32_t ui_root_screen_ptr_addr = 0x55c5f0u;
inline constexpr std::uint32_t find_top_screen_target = 0x23590bu;

enum class Access : unsigned {
    root_ptr_read,
    screen_id_read,
};

struct Runtime {
    template<class Mem>
    static void run(Mem &mem) {
        const auto root = mem.template read<4>(Access::root_ptr_read, ui_root_screen_ptr_addr);
        mem.save_esi_init_none();
        if (mem.ptr_nonzero(root)) {
            const auto top = mem.call_find_top_screen();
            if (mem.ptr_nonzero(top)) {
                mem.mark_screen_found();
                (void)mem.template read<4>(Access::screen_id_read, top + offsetof(UiScreenNodeLayout, screen_id));
            } else {
                mem.mark_screen_null();
            }
        } else {
            mem.mark_root_null();
        }
        mem.return_esi();
    }
};

} // namespace halo2::native_texture_camera_active_screen_id
