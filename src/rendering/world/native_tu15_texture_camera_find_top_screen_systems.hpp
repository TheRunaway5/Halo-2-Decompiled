#pragma once
// Pure TU1.5 UI screen linked-list tail finder (23590B).
#include <cstddef>
#include <cstdint>

namespace halo2::native_texture_camera_find_top_screen {

struct UiScreenLinkLayout {
    std::uint32_t vtable_or_type;
    std::uint32_t state_flags;
    std::uint32_t reserved_08[2];
    std::uint32_t next_screen_ptr;
};
static_assert(offsetof(UiScreenLinkLayout, state_flags) == 0x4u);
static_assert(offsetof(UiScreenLinkLayout, next_screen_ptr) == 0x10u);

enum class Access : unsigned {
    first_next_read,
    loop_next_read,
    root_state_read,
};

struct Runtime {
    template<class Mem>
    static void run(Mem &mem) {
        const auto root = mem.root_screen();
        auto cur = mem.template read<4>(Access::first_next_read, root + offsetof(UiScreenLinkLayout, next_screen_ptr));
        if (mem.ptr_nonzero(cur)) {
            unsigned steps = 0u;
            for (;;) {
                const auto nxt = mem.template read<4>(Access::loop_next_read, cur + offsetof(UiScreenLinkLayout, next_screen_ptr));
                if (!mem.ptr_nonzero(nxt)) break;
                cur = mem.advance_eax(nxt);
                ++steps;
                if (!mem.ptr_nonzero(cur)) break;
            }
            if (mem.ptr_nonzero(cur)) {
                if (steps == 0u) mem.mark_walk_single();
                else mem.mark_walk_multi();
                mem.return_result();
                return;
            }
        }
        const auto st = mem.template read<4>(Access::root_state_read, root + offsetof(UiScreenLinkLayout, state_flags));
        if (mem.state_is_zero(st)) {
            mem.mark_root_active();
            mem.set_eax_root(root);
        } else {
            mem.mark_root_inactive();
        }
        mem.return_result();
    }
};

} // namespace halo2::native_texture_camera_find_top_screen
