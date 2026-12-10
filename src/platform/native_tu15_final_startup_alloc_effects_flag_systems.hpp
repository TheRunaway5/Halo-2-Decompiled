#pragma once
// Pure TU1.5 effects flag dword bump allocation (22C980).
#include <cstdint>

namespace halo2::native_final_startup_alloc_effects_flag {

inline constexpr std::uint32_t heap_cursor_addr = 0x4f2954u;
inline constexpr std::uint32_t heap_base_addr = 0x4f2950u;
inline constexpr std::uint32_t heap_guard_addr = 0x4f295cu;
inline constexpr std::uint32_t effects_flag_ptr_addr = 0x52d688u;
inline constexpr std::uint32_t check_heap_target = 0x166a80u;

enum class Access : unsigned { cursor_read, base_read, cursor_write, local_size_write, ptr_write };

struct Runtime {
    template<class Mem>
    static void run(Mem &mem) {
        mem.push_ecx();
        const auto cur = mem.template read<4>(Access::cursor_read, heap_cursor_addr);
        const auto base = mem.template read<4>(Access::base_read, heap_base_addr);
        const auto blk = mem.push_esi_edi_bump(cur, base);
        mem.template write<4>(Access::cursor_write, heap_cursor_addr, mem.current_eax());
        mem.prep_check_heap();
        mem.template write<4>(Access::local_size_write, mem.esp_off(0xcu), 4u);
        mem.call_check_heap();
        mem.pop_edi();
        mem.template write<4>(Access::ptr_write, effects_flag_ptr_addr, blk);
        mem.epilogue_and_return();
    }
};

} // namespace halo2::native_final_startup_alloc_effects_flag
