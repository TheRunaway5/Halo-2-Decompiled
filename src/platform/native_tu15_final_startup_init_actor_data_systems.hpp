#pragma once
// Pure TU1.5 actor datum table, firing-positions bump, and hash table init (1E7D90).
#include <cstdint>

namespace halo2::native_final_startup_init_actor_data {

inline constexpr std::uint32_t ai_alloc_ptr_addr = 0x51df2cu;
inline constexpr std::uint32_t heap_cursor_addr = 0x4f2954u;
inline constexpr std::uint32_t heap_base_addr = 0x4f2950u;
inline constexpr std::uint32_t heap_guard_addr = 0x4f295cu;
inline constexpr std::uint32_t actor_table_ptr_addr = 0x5020c8u;
inline constexpr std::uint32_t actor_aux_ptr_addr = 0x505e78u;
inline constexpr std::uint32_t actor_hash_ptr_addr = 0x56aeb0u;
inline constexpr std::uint32_t init_datum_target = 0x16e450u;
inline constexpr std::uint32_t check_heap_target = 0x166a80u;
inline constexpr std::uint32_t create_hash_target = 0x140c80u;

enum class Access : unsigned {
    alloc_ptr_read,
    vtable_ptr_read,
    alloc_fn_read,
    flags_read,
    flags_write,
    cursor_read,
    base_read,
    actor_table_ptr_write,
    cursor_write,
    local_size_write,
    hash_alloc_read,
    actor_aux_ptr_write,
    actor_hash_ptr_write,
};

struct Runtime {
    template<class Mem>
    static void run(Mem &mem) {
        mem.push_ecx();
        const auto alloc = mem.template read<4>(Access::alloc_ptr_read, ai_alloc_ptr_addr);
        const auto vtbl = mem.template read<4>(Access::vtable_ptr_read, alloc);
        mem.push_regs_and_size(alloc);
        const auto fn = mem.template read<4>(Access::alloc_fn_read, vtbl);
        const auto tbl = mem.call_alloc(fn);
        if (tbl != 0u) {
            mem.mark_actor_allocated();
            mem.init_actor_datum();
            const auto fl = mem.template read<1>(Access::flags_read, tbl + 0x2au);
            mem.template write<1>(Access::flags_write, tbl + 0x2au, mem.or_flag4(fl));
        } else {
            mem.mark_actor_null();
        }
        const auto cur = mem.template read<4>(Access::cursor_read, heap_cursor_addr);
        const auto base = mem.template read<4>(Access::base_read, heap_base_addr);
        mem.template write<4>(Access::actor_table_ptr_write, actor_table_ptr_addr, tbl);
        const auto blk = mem.bump_aux(cur, base);
        mem.template write<4>(Access::cursor_write, heap_cursor_addr, mem.current_eax());
        mem.prep_check_heap();
        mem.template write<4>(Access::local_size_write, mem.esp_off(0x10u), 0x640u);
        mem.call_check_heap();
        mem.push_hash_args_prefix();
        (void)mem.template read<4>(Access::hash_alloc_read, ai_alloc_ptr_addr);
        mem.push_hash_args_suffix();
        mem.template write<4>(Access::actor_aux_ptr_write, actor_aux_ptr_addr, blk);
        const auto hash = mem.call_create_hash();
        mem.pop_edi_esi();
        mem.template write<4>(Access::actor_hash_ptr_write, actor_hash_ptr_addr, hash);
        mem.epilogue_and_return();
    }
};

} // namespace halo2::native_final_startup_init_actor_data
