#pragma once
// Pure TU1.5 lazy HUD storage bump allocation (1F5EA0).
#include <cstdint>

namespace halo2::native_final_startup_alloc_hud_storage {

inline constexpr std::uint32_t hud_storage_ptr_addr = 0x52be70u;
inline constexpr std::uint32_t heap_cursor_addr = 0x4f2954u;
inline constexpr std::uint32_t heap_base_addr = 0x4f2950u;
inline constexpr std::uint32_t heap_guard_addr = 0x4f295cu;
inline constexpr std::uint32_t alloc_bytes = 0x1f40u;
inline constexpr std::uint32_t check_heap_target = 0x166a80u;

enum class Access : unsigned {
    existing_ptr_read,
    cursor_read,
    base_read,
    cursor_write,
    local_size_write,
    hud_ptr_write,
};

struct Runtime {
    template<class Mem>
    static void run(Mem &mem) {
        mem.push_ecx();
        const auto cur_ptr = mem.template read<4>(Access::existing_ptr_read, hud_storage_ptr_addr);
        if (mem.ptr_is_zero(cur_ptr)) {
            mem.mark_allocated();
            const auto cur = mem.template read<4>(Access::cursor_read, heap_cursor_addr);
            const auto base = mem.template read<4>(Access::base_read, heap_base_addr);
            const auto blk = mem.push_esi_bump_push_edi(cur, base);
            mem.template write<4>(Access::cursor_write, heap_cursor_addr, mem.current_eax());
            mem.prep_check_heap();
            mem.template write<4>(Access::local_size_write, mem.esp_off(0xcu), alloc_bytes);
            mem.call_check_heap();
            mem.pop_edi();
            mem.template write<4>(Access::hud_ptr_write, hud_storage_ptr_addr, blk);
            mem.pop_esi();
        } else {
            mem.mark_already_allocated();
        }
        mem.epilogue_and_return();
    }
};

} // namespace halo2::native_final_startup_alloc_hud_storage
