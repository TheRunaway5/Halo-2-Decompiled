#pragma once
// Pure TU1.5 weather globals bump allocation (137870).
#include <cstdint>

namespace halo2::native_final_startup_alloc_weather {

inline constexpr std::uint32_t heap_cursor_addr = 0x4f2954u;
inline constexpr std::uint32_t heap_base_addr = 0x4f2950u;
inline constexpr std::uint32_t heap_guard_addr = 0x4f295cu;
inline constexpr std::uint32_t weather_globals_ptr_addr = 0x4f3010u;
inline constexpr std::uint32_t alloc_bytes = 0x204u;
inline constexpr std::uint32_t check_heap_target = 0x166a80u;

enum class Access : unsigned {
    cursor_read,
    base_read,
    cursor_write,
    local_size_write,
    weather_ptr_write,
};

struct Runtime {
    template<class Mem>
    static void run(Mem &mem) {
        mem.push_ecx();
        const auto cursor = mem.template read<4>(Access::cursor_read, heap_cursor_addr);
        const auto base = mem.template read<4>(Access::base_read, heap_base_addr);
        const auto block = mem.push_esi_compute_block_advance_push_edi(cursor, base, alloc_bytes);
        mem.template write<4>(Access::cursor_write, heap_cursor_addr, mem.current_eax());
        mem.prepare_heap_check();
        mem.template write<4>(Access::local_size_write, mem.esp_off(0xcu), alloc_bytes);
        mem.call_check_heap();
        mem.pop_edi();
        mem.template write<4>(Access::weather_ptr_write, weather_globals_ptr_addr, block);
        mem.epilogue_and_return();
    }
};

} // namespace halo2::native_final_startup_alloc_weather
