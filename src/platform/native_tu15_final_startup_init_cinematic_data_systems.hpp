#pragma once
// Pure TU1.5 startup datum-table allocation group (22CDC0).
#include <cstddef>
#include <cstdint>

namespace halo2::native_final_startup_init_cinematic_data {

struct DatumHeaderFlagsLayout {
    std::uint8_t pad_00[0x2a];
    std::uint8_t flags;
};
static_assert(offsetof(DatumHeaderFlagsLayout, flags) == 0x2au);

inline constexpr std::uint32_t alloc_ptr_addr = 0x474cb8u;
inline constexpr std::uint32_t init_datum_target = 0x16e450u;

enum class Access : unsigned {
    a0_read, v0_read, fn0_read, fl0_read, fl0_write, a1_read, v1_read, t0_ptr_write, fn1_read, fl1_read, fl1_write, t1_ptr_write,
};

struct Runtime {
    template<class Mem>
    static void run(Mem &mem) {
        auto alloc = mem.template read<4>(Access::a0_read, alloc_ptr_addr);
        auto vtbl = mem.template read<4>(Access::v0_read, alloc);
        mem.push_prologue_and_size0(alloc);
        auto fn = mem.template read<4>(Access::fn0_read, vtbl);
        auto tbl = mem.call_alloc(0x22cdd2u, 0x22cdd4u, fn);
        if (tbl != 0u) {
            mem.mark_hit(0u);
            mem.init_datum(0x22cddau, 0x22cddbu, 0x22cde0u, 0x22cdedu, 0x22cdf2u, 0x4638a4u, 0xa0u, 0x20u);
            const auto fl = mem.template read<1>(Access::fl0_read, tbl + 0x2au);
            mem.template write<1>(Access::fl0_write, tbl + 0x2au, mem.or_flag4(fl));
        } else {
            mem.mark_null(0u);
        }
        alloc = mem.template read<4>(Access::a1_read, alloc_ptr_addr);
        vtbl = mem.template read<4>(Access::v1_read, alloc);
        mem.push_const(0x22cdfeu, 0x850u);
        mem.template write<4>(Access::t0_ptr_write, 0x52d68cu, tbl);
        mem.save_edi(alloc);
        fn = mem.template read<4>(Access::fn1_read, vtbl);
        tbl = mem.call_alloc(0x22ce0bu, 0x22ce0du, fn);
        if (tbl != 0u) {
            mem.mark_hit(1u);
            mem.init_datum(0x22ce13u, 0x22ce14u, 0x22ce19u, 0x22ce26u, 0x22ce2bu, 0x463894u, 0x40u, 0x20u);
            const auto fl = mem.template read<1>(Access::fl1_read, tbl + 0x2au);
            mem.template write<1>(Access::fl1_write, tbl + 0x2au, mem.or_flag4(fl));
        } else {
            mem.mark_null(1u);
        }
        mem.pop_edi();
        mem.template write<4>(Access::t1_ptr_write, 0x52d690u, tbl);
        mem.epilogue_and_return();
    }
};

} // namespace halo2::native_final_startup_init_cinematic_data
