#pragma once
// Pure TU1.5 startup datum-table allocation group (261A10).
#include <cstddef>
#include <cstdint>

namespace halo2::native_final_startup_init_clump_data {

struct DatumHeaderFlagsLayout {
    std::uint8_t pad_00[0x2a];
    std::uint8_t flags;
};
static_assert(offsetof(DatumHeaderFlagsLayout, flags) == 0x2au);

inline constexpr std::uint32_t alloc_ptr_addr = 0x51df2cu;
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
        auto tbl = mem.call_alloc(0x261a22u, 0x261a24u, fn);
        if (tbl != 0u) {
            mem.mark_hit(0u);
            mem.init_datum(0x261a2au, 0x261a2bu, 0x261a30u, 0x261a3du, 0x261a42u, 0x466ba8u, 0xd4u, 0x28u);
            const auto fl = mem.template read<1>(Access::fl0_read, tbl + 0x2au);
            mem.template write<1>(Access::fl0_write, tbl + 0x2au, mem.or_flag4(fl));
        } else {
            mem.mark_null(0u);
        }
        alloc = mem.template read<4>(Access::a1_read, alloc_ptr_addr);
        vtbl = mem.template read<4>(Access::v1_read, alloc);
        mem.push_const(0x261a4eu, 0x5c8u);
        mem.template write<4>(Access::t0_ptr_write, 0x50eee0u, tbl);
        mem.save_edi(alloc);
        fn = mem.template read<4>(Access::fn1_read, vtbl);
        tbl = mem.call_alloc(0x261a5bu, 0x261a5du, fn);
        if (tbl != 0u) {
            mem.mark_hit(1u);
            mem.init_datum(0x261a63u, 0x261a64u, 0x261a69u, 0x261a76u, 0x261a7bu, 0x466b90u, 0x8cu, 0xau);
            const auto fl = mem.template read<1>(Access::fl1_read, tbl + 0x2au);
            mem.template write<1>(Access::fl1_write, tbl + 0x2au, mem.or_flag4(fl));
        } else {
            mem.mark_null(1u);
        }
        mem.pop_edi();
        mem.template write<4>(Access::t1_ptr_write, 0x50eedcu, tbl);
        mem.epilogue_and_return();
    }
};

} // namespace halo2::native_final_startup_init_clump_data
