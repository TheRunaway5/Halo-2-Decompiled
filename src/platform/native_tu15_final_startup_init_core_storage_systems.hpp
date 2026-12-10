#pragma once
// Pure TU1.5 core storage startup orchestrator (1CB130).
#include <cstdint>

namespace halo2::native_final_startup_init_core_storage {

inline constexpr std::uint32_t heap_cursor_addr = 0x4f2954u;
inline constexpr std::uint32_t heap_base_addr = 0x4f2950u;
inline constexpr std::uint32_t heap_guard_addr = 0x4f295cu;
inline constexpr std::uint32_t core_flag_ptr_addr = 0x52be44u;
inline constexpr std::uint32_t check_heap_target = 0x166a80u;
inline constexpr std::uint32_t hud_storage_target = 0x1f5ea0u;
inline constexpr std::uint32_t cinematic_data_target = 0x22cdc0u;
inline constexpr std::uint32_t script_data_target = 0x1d6ee0u;
inline constexpr std::uint32_t alloc_pool_target = 0x149630u;
inline constexpr std::uint32_t init_pool_target = 0x149680u;

enum class Access : unsigned {
    cursor_read,
    base_read,
    cursor_write,
    local_size_write,
    core_ptr_write,
    core_flag_zero_write,
};

struct Runtime {
    template<class Mem>
    static void run(Mem &mem) {
        mem.push_ecx();
        const auto cursor = mem.template read<4>(Access::cursor_read, heap_cursor_addr);
        const auto base = mem.template read<4>(Access::base_read, heap_base_addr);
        const auto block = mem.push_esi_edi_compute_block(cursor, base);
        mem.template write<4>(Access::cursor_write, heap_cursor_addr, mem.current_eax());
        mem.prepare_heap_check();
        mem.template write<4>(Access::local_size_write, mem.esp_off(0xcu), 4u);
        mem.call_check_heap();
        mem.template write<4>(Access::core_ptr_write, core_flag_ptr_addr, block);
        mem.template write<4>(Access::core_flag_zero_write, block, 0u);
        mem.call_subsystems_and_return();
    }
};

} // namespace halo2::native_final_startup_init_core_storage
