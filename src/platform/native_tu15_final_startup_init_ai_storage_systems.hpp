#pragma once
// Pure TU1.5 master AI storage startup orchestrator (1CFA40).
#include <cstddef>
#include <cstdint>

namespace halo2::native_final_startup_init_ai_storage {

struct DatumArrayHeaderLayout {
    std::uint8_t pad_00[0x2a];
    std::uint16_t flags;
};
static_assert(offsetof(DatumArrayHeaderLayout, flags) == 0x2au);

inline constexpr std::uint32_t heap_cursor_addr = 0x4f2954u;
inline constexpr std::uint32_t heap_base_addr = 0x4f2950u;
inline constexpr std::uint32_t heap_guard_addr = 0x4f295cu;
inline constexpr std::uint32_t ai_alloc_ptr_addr = 0x51df2cu;
inline constexpr std::uint32_t ai_globals_ptr_addr = 0x5020a8u;
inline constexpr std::uint32_t ai_queue_ptr_addr = 0x5020a4u;
inline constexpr std::uint32_t ai_sync_ptr_addr = 0x510facu;
inline constexpr std::uint32_t ai_table0_ptr_addr = 0x50eef8u;
inline constexpr std::uint32_t ai_table1_ptr_addr = 0x50eefcu;
inline constexpr std::uint32_t ai_sentinel_word_addr = 0x502240u;
inline constexpr std::uint32_t ai_table2_ptr_addr = 0x52d87cu;
inline constexpr std::uint32_t ai_extra_ptr_addr = 0x510fb0u;
inline constexpr std::uint32_t ai_table3_ptr_addr = 0x52d88cu;
inline constexpr std::uint32_t ai_tail_ptr_addr = 0x5112d4u;

inline constexpr std::uint32_t check_heap_target = 0x166a80u;
inline constexpr std::uint32_t init_datum_target = 0x16e450u;
inline constexpr std::uint32_t reset_ai_globals_target = 0x1d0250u;
inline constexpr std::uint32_t init_actors_target = 0x1e7d90u;
inline constexpr std::uint32_t init_dialogue_target = 0x297640u;
inline constexpr std::uint32_t init_flocks_target = 0x265e80u;
inline constexpr std::uint32_t init_squads_target = 0x208bf0u;
inline constexpr std::uint32_t init_clumps_target = 0x261a10u;
inline constexpr std::uint32_t init_props_target = 0x213c00u;
inline constexpr std::uint32_t init_directions_target = 0x29be40u;
inline constexpr std::uint32_t init_pathfinding_target = 0x1af970u;

enum class Access : unsigned {
    b0_cur_read, b0_base_read, b0_cur_write, b0_size_write,
    b1_cur_read, b1_base_read, b0_ptr_write, b1_cur_write, b1_size_write, b1_ptr_write,
    b2_cur_read, b2_base_read, b2_cur_write, b2_size_write,
    d0_alloc_read, d0_vtbl_read, b2_ptr_write, d0_fn_read, d0_flags_read, d0_flags_write,
    d1_alloc_read, d1_vtbl_read, d0_ptr_write, d1_fn_read, d1_flags_read, d1_flags_write,
    d2_alloc_read, d2_vtbl_read, d1_ptr_write, sentinel_write, d2_fn_read, d2_flags_read, d2_flags_write,
    d2_ptr_write,
    b3_cur_read, b3_base_read, b3_cur_write, b3_size_write, b3_ptr_write,
    d3_alloc_read, d3_vtbl_read, d3_fn_read, d3_flags_read, d3_flags_write,
    b4_cur_read, b4_base_read, d3_ptr_write, b4_cur_write, b4_size_write, b4_ptr_write,
};

struct Runtime {
    template<class Mem>
    static void run(Mem &mem) {
        mem.push_ecx();
        auto cur = mem.template read<4>(Access::b0_cur_read, heap_cursor_addr);
        auto base = mem.template read<4>(Access::b0_base_read, heap_base_addr);
        auto blk = mem.prologue_and_bump0(cur, base, 0x374u);
        mem.template write<4>(Access::b0_cur_write, heap_cursor_addr, mem.current_eax());
        mem.prep_check0();
        mem.template write<4>(Access::b0_size_write, mem.esp_off(0x10u), 0x374u);
        mem.call_check(0x1cfa72u, 0x1cfa77u);

        cur = mem.template read<4>(Access::b1_cur_read, heap_cursor_addr);
        base = mem.template read<4>(Access::b1_base_read, heap_base_addr);
        mem.template write<4>(Access::b0_ptr_write, ai_globals_ptr_addr, blk);
        blk = mem.bump_edx(cur, base, 0x38u);
        mem.template write<4>(Access::b1_cur_write, heap_cursor_addr, mem.current_eax());
        mem.prep_check(0x1cfa93u);
        mem.template write<4>(Access::b1_size_write, mem.esp_off(0x10u), 0x38u);
        mem.call_check(0x1cfaa4u, 0x1cfaa9u);
        mem.template write<4>(Access::b1_ptr_write, ai_queue_ptr_addr, blk);

        mem.call_stage1_subsystems();

        cur = mem.template read<4>(Access::b2_cur_read, heap_cursor_addr);
        base = mem.template read<4>(Access::b2_base_read, heap_base_addr);
        blk = mem.bump_ecx(cur, base, 0x20u);
        mem.template write<4>(Access::b2_cur_write, heap_cursor_addr, mem.current_eax());
        mem.prep_check(0x1cfadeu);
        mem.template write<4>(Access::b2_size_write, mem.esp_off(0x10u), 0x20u);
        mem.call_check(0x1cfaefu, 0x1cfaf4u);

        // Datum table 0 (0x690, 0x466bd8, 0x50, 0x14)
        auto alloc = mem.template read<4>(Access::d0_alloc_read, ai_alloc_ptr_addr);
        auto vtbl = mem.template read<4>(Access::d0_vtbl_read, alloc);
        mem.push_const(0x1cfafcu, 0x690u);
        mem.template write<4>(Access::b2_ptr_write, ai_sync_ptr_addr, blk);
        mem.save_alloc_to_ebx(alloc);
        auto fn = mem.template read<4>(Access::d0_fn_read, vtbl);
        auto tbl = mem.call_alloc(0x1cfb09u, 0x1cfb0bu, fn);
        if (tbl != 0u) {
            mem.mark_d0_hit();
            mem.init_datum(0x1cfb11u, 0x1cfb12u, 0x1cfb17u, 0x1cfb24u, 0x1cfb29u, 0x466bd8u, 0x50u, 0x14u);
            const auto fl = mem.template read<2>(Access::d0_flags_read, tbl + 0x2au);
            mem.template write<2>(Access::d0_flags_write, tbl + 0x2au, mem.or_word_edi(fl));
        } else {
            mem.mark_d0_null();
        }

        // Datum table 1 (0xf00, 0x466bf8, 0xbc, 0x14)
        alloc = mem.template read<4>(Access::d1_alloc_read, ai_alloc_ptr_addr);
        vtbl = mem.template read<4>(Access::d1_vtbl_read, alloc);
        mem.push_const(0x1cfb35u, 0xf00u);
        mem.template write<4>(Access::d0_ptr_write, ai_table0_ptr_addr, tbl);
        mem.save_alloc_to_ebx(alloc);
        fn = mem.template read<4>(Access::d1_fn_read, vtbl);
        tbl = mem.call_alloc(0x1cfb42u, 0x1cfb44u, fn);
        if (tbl != 0u) {
            mem.mark_d1_hit();
            mem.init_datum(0x1cfb4au, 0x1cfb4bu, 0x1cfb50u, 0x1cfb5du, 0x1cfb62u, 0x466bf8u, 0xbcu, 0x14u);
            const auto fl = mem.template read<2>(Access::d1_flags_read, tbl + 0x2au);
            mem.template write<2>(Access::d1_flags_write, tbl + 0x2au, mem.or_word_edi(fl));
        } else {
            mem.mark_d1_null();
        }

        // Datum table 2 (0x440c, 0x466be0, 0x484, 0xf)
        alloc = mem.template read<4>(Access::d2_alloc_read, ai_alloc_ptr_addr);
        vtbl = mem.template read<4>(Access::d2_vtbl_read, alloc);
        mem.push_const(0x1cfb6eu, 0x440cu);
        mem.template write<4>(Access::d1_ptr_write, ai_table1_ptr_addr, tbl);
        mem.template write<2>(Access::sentinel_write, ai_sentinel_word_addr, 0xffffu);
        mem.save_alloc_to_ebx(alloc);
        fn = mem.template read<4>(Access::d2_fn_read, vtbl);
        tbl = mem.call_alloc(0x1cfb84u, 0x1cfb86u, fn);
        if (tbl != 0u) {
            mem.mark_d2_hit();
            mem.init_datum(0x1cfb8cu, 0x1cfb8du, 0x1cfb92u, 0x1cfb9fu, 0x1cfba4u, 0x466be0u, 0x484u, 0xfu);
            const auto fl = mem.template read<2>(Access::d2_flags_read, tbl + 0x2au);
            mem.template write<2>(Access::d2_flags_write, tbl + 0x2au, mem.or_word_edi(fl));
        } else {
            mem.mark_d2_null();
        }
        mem.template write<4>(Access::d2_ptr_write, ai_table2_ptr_addr, tbl);

        mem.call_stage2_subsystems();

        cur = mem.template read<4>(Access::b3_cur_read, heap_cursor_addr);
        base = mem.template read<4>(Access::b3_base_read, heap_base_addr);
        blk = mem.bump_ecx(cur, base, 0x10u);
        mem.template write<4>(Access::b3_cur_write, heap_cursor_addr, mem.current_eax());
        mem.prep_check(0x1cfbceu);
        mem.template write<4>(Access::b3_size_write, mem.esp_off(0x10u), 0x10u);
        mem.call_check(0x1cfbdfu, 0x1cfbe4u);
        mem.template write<4>(Access::b3_ptr_write, ai_extra_ptr_addr, blk);

        mem.call_stage3_subsystems();

        // Datum table 3 (0x1e0, 0x466df8, 0x28, 0xa)
        alloc = mem.template read<4>(Access::d3_alloc_read, ai_alloc_ptr_addr);
        vtbl = mem.template read<4>(Access::d3_vtbl_read, alloc);
        mem.push_const(0x1cfbfcu, 0x1e0u);
        mem.save_alloc_to_ebx(alloc);
        fn = mem.template read<4>(Access::d3_fn_read, vtbl);
        tbl = mem.call_alloc(0x1cfc03u, 0x1cfc05u, fn);
        if (tbl != 0u) {
            mem.mark_d3_hit();
            mem.init_datum(0x1cfc0bu, 0x1cfc0cu, 0x1cfc11u, 0x1cfc1eu, 0x1cfc23u, 0x466df8u, 0x28u, 0xau);
            const auto fl = mem.template read<2>(Access::d3_flags_read, tbl + 0x2au);
            mem.template write<2>(Access::d3_flags_write, tbl + 0x2au, mem.or_word_edi(fl));
        } else {
            mem.mark_d3_null();
        }

        cur = mem.template read<4>(Access::b4_cur_read, heap_cursor_addr);
        base = mem.template read<4>(Access::b4_base_read, heap_base_addr);
        mem.template write<4>(Access::d3_ptr_write, ai_table3_ptr_addr, tbl);
        blk = mem.bump_ecx(cur, base, 0x24u);
        mem.template write<4>(Access::b4_cur_write, heap_cursor_addr, mem.current_eax());
        mem.prep_check(0x1cfc43u);
        mem.template write<4>(Access::b4_size_write, mem.esp_off(0x10u), 0x24u);
        mem.call_check(0x1cfc54u, 0x1cfc59u);
        mem.pop_edi();
        mem.template write<4>(Access::b4_ptr_write, ai_tail_ptr_addr, blk);
        mem.epilogue_and_return();
    }
};

} // namespace halo2::native_final_startup_init_ai_storage
