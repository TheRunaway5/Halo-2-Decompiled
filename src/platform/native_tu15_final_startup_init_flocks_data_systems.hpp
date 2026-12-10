#pragma once
// Pure TU1.5 startup datum-table allocation group (265E80).
#include <cstddef>
#include <cstdint>

namespace halo2::native_final_startup_init_flocks_data {

struct DatumHeaderFlagsLayout {
    std::uint8_t pad_00[0x2a];
    std::uint8_t flags;
};
static_assert(offsetof(DatumHeaderFlagsLayout, flags) == 0x2au);

inline constexpr std::uint32_t alloc_ptr_addr = 0x51df2cu;
inline constexpr std::uint32_t init_datum_target = 0x16e450u;

enum class Access : unsigned {
    a0_read, v0_read, fn0_read, fl0_read, fl0_write, a1_read, v1_read, t0_ptr_write, fn1_read, fl1_read, fl1_write, a2_read, v2_read, t1_ptr_write, fn2_read, fl2_read, fl2_write, t2_ptr_write,
};

struct Runtime {
    template<class Mem>
    static void run(Mem &mem) {
        auto alloc = mem.template read<4>(Access::a0_read, alloc_ptr_addr);
        auto vtbl = mem.template read<4>(Access::v0_read, alloc);
        mem.push_prologue_and_size0(alloc);
        auto fn = mem.template read<4>(Access::fn0_read, vtbl);
        auto tbl = mem.call_alloc(0x265e92u, 0x265e94u, fn);
        if (tbl != 0u) {
            mem.mark_hit(0u);
            mem.init_datum(0x265e9au, 0x265e9bu, 0x265ea0u, 0x265eadu, 0x265eb2u, 0x466bd0u, 0xc4u, 0x100u);
            const auto fl = mem.template read<1>(Access::fl0_read, tbl + 0x2au);
            mem.template write<1>(Access::fl0_write, tbl + 0x2au, mem.or_flag4(fl));
        } else {
            mem.mark_null(0u);
        }
        alloc = mem.template read<4>(Access::a1_read, alloc_ptr_addr);
        vtbl = mem.template read<4>(Access::v1_read, alloc);
        mem.push_const(0x265ebeu, 0xf0ccu);
        mem.template write<4>(Access::t0_ptr_write, 0x50eef4u, tbl);
        mem.save_edi(alloc);
        fn = mem.template read<4>(Access::fn1_read, vtbl);
        tbl = mem.call_alloc(0x265ecbu, 0x265ecdu, fn);
        if (tbl != 0u) {
            mem.mark_hit(1u);
            mem.init_datum(0x265ed3u, 0x265ed4u, 0x265ed9u, 0x265ee6u, 0x265eebu, 0x466bc4u, 0x3cu, 0x400u);
            const auto fl = mem.template read<1>(Access::fl1_read, tbl + 0x2au);
            mem.template write<1>(Access::fl1_write, tbl + 0x2au, mem.or_flag4(fl));
        } else {
            mem.mark_null(1u);
        }
        alloc = mem.template read<4>(Access::a2_read, alloc_ptr_addr);
        vtbl = mem.template read<4>(Access::v2_read, alloc);
        mem.push_const(0x265ef7u, 0x726cu);
        mem.template write<4>(Access::t1_ptr_write, 0x50eef0u, tbl);
        mem.save_edi(alloc);
        fn = mem.template read<4>(Access::fn2_read, vtbl);
        tbl = mem.call_alloc(0x265f04u, 0x265f06u, fn);
        if (tbl != 0u) {
            mem.mark_hit(2u);
            mem.init_datum(0x265f0cu, 0x265f0du, 0x265f12u, 0x265f1fu, 0x265f24u, 0x466bb8u, 0x124u, 0x64u);
            const auto fl = mem.template read<1>(Access::fl2_read, tbl + 0x2au);
            mem.template write<1>(Access::fl2_write, tbl + 0x2au, mem.or_flag4(fl));
        } else {
            mem.mark_null(2u);
        }
        mem.pop_edi();
        mem.template write<4>(Access::t2_ptr_write, 0x50eeecu, tbl);
        mem.epilogue_and_return();
    }
};

} // namespace halo2::native_final_startup_init_flocks_data
