#pragma once
// Pure TU1.5 script datum table allocation and init (1D6EE0).
#include <cstddef>
#include <cstdint>

namespace halo2::native_final_startup_init_script_data {

struct DatumHeaderFlagsLayout {
    std::uint8_t pad_00[0x2a];
    std::uint8_t flags;
};
static_assert(offsetof(DatumHeaderFlagsLayout, flags) == 0x2au);

inline constexpr std::uint32_t main_alloc_ptr_addr = 0x474cb8u;
inline constexpr std::uint32_t script_table_ptr_addr = 0x52be5cu;
inline constexpr std::uint32_t alloc_bytes = 0x1409bu;
inline constexpr std::uint32_t table_name_addr = 0x461adcu;
inline constexpr std::uint32_t init_datum_target = 0x16e450u;

enum class Access : unsigned {
    alloc_ptr_read,
    vtable_ptr_read,
    alloc_fn_read,
    flags_read,
    flags_write,
    table_ptr_write,
};

struct Runtime {
    template<class Mem>
    static void run(Mem &mem) {
        const auto alloc = mem.template read<4>(Access::alloc_ptr_read, main_alloc_ptr_addr);
        const auto vtbl = mem.template read<4>(Access::vtable_ptr_read, alloc);
        mem.push_prologue_and_size(alloc);
        const auto fn = mem.template read<4>(Access::alloc_fn_read, vtbl);
        const auto tbl = mem.call_alloc(fn);
        if (tbl != 0u) {
            mem.mark_allocated();
            mem.init_datum();
            const auto fl = mem.template read<1>(Access::flags_read, tbl + 0x2au);
            mem.template write<1>(Access::flags_write, tbl + 0x2au, mem.or_flag4(fl));
            mem.pop_ebx();
        } else {
            mem.mark_null_alloc();
        }
        mem.pop_edi();
        mem.template write<4>(Access::table_ptr_write, script_table_ptr_addr, tbl);
        mem.epilogue_and_return();
    }
};

} // namespace halo2::native_final_startup_init_script_data
