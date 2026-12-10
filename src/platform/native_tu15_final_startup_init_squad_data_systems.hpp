#pragma once
// Pure TU1.5 squad and squad-group datum table init (208BF0).
#include <cstdint>

namespace halo2::native_final_startup_init_squad_data {

inline constexpr std::uint32_t ai_alloc_ptr_addr = 0x51df2cu;
inline constexpr std::uint32_t squad_sentinel_base_addr = 0x56aeb8u;
inline constexpr std::uint32_t squad_table_ptr_addr = 0x52be7cu;
inline constexpr std::uint32_t squad_group_table_ptr_addr = 0x52be80u;
inline constexpr std::uint32_t init_datum_target = 0x16e450u;

enum class Access : unsigned {
    a0_read,
    s0_write, s1_write, s2_write, s3_write, s4_write,
    v0_read, fn0_read, fl0_read, fl0_write,
    a1_read, v1_read, t0_ptr_write, fn1_read, fl1_read, fl1_write,
    t1_ptr_write,
};

struct Runtime {
    template<class Mem>
    static void run(Mem &mem) {
        auto alloc = mem.template read<4>(Access::a0_read, ai_alloc_ptr_addr);
        mem.set_eax_none();
        mem.template write<4>(Access::s0_write, squad_sentinel_base_addr + 0x0u, 0xffffffffu);
        mem.template write<4>(Access::s1_write, squad_sentinel_base_addr + 0x4u, 0xffffffffu);
        mem.push_ebx();
        mem.template write<4>(Access::s2_write, squad_sentinel_base_addr + 0x8u, 0xffffffffu);
        mem.push_esi();
        mem.template write<4>(Access::s3_write, squad_sentinel_base_addr + 0xcu, 0xffffffffu);
        mem.push_edi();
        mem.template write<4>(Access::s4_write, squad_sentinel_base_addr + 0x10u, 0xffffffffu);
        auto vtbl = mem.template read<4>(Access::v0_read, alloc);
        mem.push_const_and_save_edi(0x208c17u, 0xc760u, alloc);
        auto fn = mem.template read<4>(Access::fn0_read, vtbl);
        auto tbl = mem.call_alloc(0x208c1eu, 0x208c20u, fn);
        if (tbl != 0u) {
            mem.mark_t0_hit();
            mem.init_datum(0x208c26u, 0x208c27u, 0x208c2cu, 0x208c39u, 0x208c3eu, 0x462208u, 0x98u, 0x14fu);
            const auto fl = mem.template read<1>(Access::fl0_read, tbl + 0x2au);
            mem.template write<1>(Access::fl0_write, tbl + 0x2au, mem.or_flag4(fl));
        } else {
            mem.mark_t0_null();
        }
        alloc = mem.template read<4>(Access::a1_read, ai_alloc_ptr_addr);
        vtbl = mem.template read<4>(Access::v1_read, alloc);
        mem.push_const(0x208c4au, 0x163cu);
        mem.template write<4>(Access::t0_ptr_write, squad_table_ptr_addr, tbl);
        mem.save_edi(alloc);
        fn = mem.template read<4>(Access::fn1_read, vtbl);
        tbl = mem.call_alloc(0x208c57u, 0x208c59u, fn);
        if (tbl != 0u) {
            mem.mark_t1_hit();
            mem.init_datum(0x208c5fu, 0x208c60u, 0x208c65u, 0x208c72u, 0x208c77u, 0x4621fcu, 0x38u, 0x64u);
            const auto fl = mem.template read<1>(Access::fl1_read, tbl + 0x2au);
            mem.template write<1>(Access::fl1_write, tbl + 0x2au, mem.or_flag4(fl));
        } else {
            mem.mark_t1_null();
        }
        mem.pop_edi();
        mem.template write<4>(Access::t1_ptr_write, squad_group_table_ptr_addr, tbl);
        mem.epilogue_and_return();
    }
};

} // namespace halo2::native_final_startup_init_squad_data
