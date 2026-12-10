#pragma once
// Native TU1.5 campaign completion player weapon & grenade snapshot (155190).
// Copies baseline loadout slots, matches active players by 12-byte identifier,
// selects primary/secondary/backpack weapons and grenade counts per unit.
#include <cstddef>
#include <cstdint>

namespace halo2::native_campaign_completion_snapshot_weapons {

struct UnitWeaponStateLayout {
    std::uint8_t pad0[0x1fc];
    std::int16_t dual_or_active_flag;
    std::uint8_t pad1[0x212 - 0x1fe];
    std::int8_t primary_slot_index;
    std::int8_t secondary_slot_index;
    std::uint8_t pad2[0x218 - 0x214];
    std::uint32_t weapon_handles[4];
    std::uint32_t weapon_timestamps[4];
    std::uint8_t pad3[0x23e - 0x238];
    std::uint8_t frag_grenades;
    std::uint8_t plasma_grenades;
};
static_assert(offsetof(UnitWeaponStateLayout, dual_or_active_flag) == 0x1fcu);
static_assert(offsetof(UnitWeaponStateLayout, primary_slot_index) == 0x212u);
static_assert(offsetof(UnitWeaponStateLayout, secondary_slot_index) == 0x213u);
static_assert(offsetof(UnitWeaponStateLayout, weapon_handles) == 0x218u);
static_assert(offsetof(UnitWeaponStateLayout, weapon_timestamps) == 0x228u);
static_assert(offsetof(UnitWeaponStateLayout, frag_grenades) == 0x23eu);
static_assert(offsetof(UnitWeaponStateLayout, plasma_grenades) == 0x23fu);

struct WeaponSnapshotSlotLayout {
    std::uint8_t valid;
    std::uint8_t pad0[1];
    std::uint16_t primary_weapon;
    std::uint8_t pad1[0xa - 0x4];
    std::uint16_t backpack_weapon;
    std::uint8_t pad2[0x12 - 0xc];
    std::uint16_t secondary_weapon;
    std::uint8_t pad3[0x1a - 0x14];
    std::uint8_t frag_grenades;
    std::uint8_t plasma_grenades;
};
static_assert(offsetof(WeaponSnapshotSlotLayout, primary_weapon) == 0x2u);
static_assert(offsetof(WeaponSnapshotSlotLayout, backpack_weapon) == 0xau);
static_assert(offsetof(WeaponSnapshotSlotLayout, secondary_weapon) == 0x12u);
static_assert(offsetof(WeaponSnapshotSlotLayout, frag_grenades) == 0x1au);
static_assert(offsetof(WeaponSnapshotSlotLayout, plasma_grenades) == 0x1bu);

inline constexpr std::uint32_t kGameGlobalsPtr = 0x4f3218u;
inline constexpr std::uint32_t kScenarioGlobalsPtr = 0x4ecc20u;
inline constexpr std::uint32_t kPlayerDatumTablePtr = 0x4f54f4u;
inline constexpr std::uint32_t kObjectDatumTablePtr = 0x4ecbd0u;
inline constexpr std::uint32_t kGameTimePtr = 0x51df54u;

struct campaign_completion_snapshot_weapons {
    enum class Access : unsigned {
        arg_dest_read,
        game_globals_read,
        alt_flag_clear_write,
        baseline_copy_read,
        baseline_copy_write,
        scenario_ptr_read,
        scenario_count_read,
        scenario_sub_read,
        scenario_type_read,
        alt_flag_set_write,
        iter_init_write,
        iter_read,
        player_tbl_scan_read,
        player_count_read,
        player_bmp_ptr_read,
        player_bmp_word_read,
        player_tbl_entry_read,
        player_stride_read,
        player_data_ptr_read,
        iter_store_write,
        dest_arg_scan_read,
        matched_slot_clear_write,
        cmpsb_src_read,
        cmpsb_dst_read,
        alt_flag_read,
        dest_arg_match_read,
        matched_slot_write,
        matched_slot_check_read,
        unit_handle_read,
        obj_tbl_read,
        obj_data_ptr_read,
        unit_ptr_read,
        unit_flag_read,
        sec_init_write,
        back_init_write,
        game_time_ptr_read,
        game_time_ticks_read,
        ts0_read,
        pass_init_write,
        age0_write,
        h0_read,
        pass_check0_read,
        age0_reload_read,
        ts1_read,
        h1_read,
        pass_check1_read,
        ts2_read,
        h2_read,
        pass_check2_read,
        ts3_read,
        h3_read,
        pass_check3_read,
        pass_store_check_read,
        pass0_best_write,
        pass1_best_write,
        pass_next_write,
        back_reload_read,
        obj_data_ptr2_read,
        unit_ptr2_read,
        prim_idx_read,
        prim_handle_read,
        obj_data_ptr3_read,
        unit_ptr3_read,
        prim_save_write,
        sec_idx_read,
        sec_handle_read,
        sec_save_write,
        prim_reload_read,
        slot_for_prim_call_read,
        slot_for_prim_zero_read,
        prim_zero_write,
        sec_reload_read,
        slot_for_sec_read,
        slot_after_sec_call_read,
        sec_zero_write,
        slot_after_back_call_read,
        back_zero_write,
        frag_read,
        frag_write,
        plasma_read,
        plasma_write,
        valid_write,
        clear_d0_write,
        clear_d1_write,
        clear_d2_write,
        clear_d3_write,
        clear_d4_write,
        clear_d5_write,
        clear_d6_write,
    };

    enum class Outcome : unsigned {
        no_matched_players,
        cleared_no_unit,
        direct_slot_weapons,
        recency_loop_weapons,
    };

    template<class Memory, class Port>
    static Outcome run(Memory &memory, Port &port) {
        using enum Access;
        port.enter_frame();
        const std::uint32_t dest_arg = memory.load32(arg_dest_read, port.esp() + 0x2cu);
        const std::uint32_t globals = memory.load32(game_globals_read, kGameGlobalsPtr);
        port.save_callee_and_init(dest_arg, globals);
        memory.store8(alt_flag_clear_write, port.esp() + 0x13u, 0u);
        port.prepare_baseline_loop();
        const std::uint32_t step4 = port.df_set() ? 0xfffffffcu : 4u;
        for (std::uint32_t i = 0u; i < 0x10u; ++i) {
            std::uint32_t src = 0u, dst = 0u;
            port.begin_baseline_copy(src, dst);
            for (std::uint32_t j = 0u; j < 0xeu; ++j) {
                const std::uint32_t w = memory.load32(baseline_copy_read, src);
                memory.store32(baseline_copy_write, dst, w);
                port.step_movsd(src, dst, step4);
            }
        }
        const std::uint32_t scen = memory.load32(scenario_ptr_read, kScenarioGlobalsPtr);
        const std::uint32_t scen_cnt = memory.load32(scenario_count_read, scen + 0x100u);
        if (port.check_scen_positive(scen_cnt)) {
            const std::uint32_t sub = memory.load32(scenario_sub_read, scen + 0x104u);
            const std::uint16_t stype = std::uint16_t(memory.load16(scenario_type_read, sub + 0x2cu));
            if (port.check_scen_type_eq1(stype)) {
                memory.store8(alt_flag_set_write, port.esp() + 0x13u, 1u);
            }
        }
        memory.store32(iter_init_write, port.esp() + 0x34u, 0xffffffffu);

        Outcome outcome = Outcome::no_matched_players;
        const std::uint32_t step1 = port.df_set() ? 0xffffffffu : 1u;
        for (;;) {
            const std::uint32_t prev_iter = memory.load32(iter_read, port.esp() + 0x34u);
            std::uint32_t idx = port.inc_iter(prev_iter);
            if (!port.iter_nonnegative()) break;
            const std::uint32_t ptbl = memory.load32(player_tbl_scan_read, kPlayerDatumTablePtr);
            const std::uint32_t pcnt = memory.load32(player_count_read, ptbl + 0x38u);
            if (!port.check_below(idx, pcnt)) break;
            const std::uint32_t pbmp = memory.load32(player_bmp_ptr_read, ptbl + 0x48u);
            bool found = false;
            for (;;) {
                const std::uint32_t word_off = port.prepare_pbit(idx);
                const std::uint32_t bits = memory.load32(player_bmp_word_read, pbmp + word_off);
                if (port.pbit_set(bits)) {
                    found = true;
                    break;
                }
                if (!port.inc_pidx(idx, pcnt)) break;
            }
            if (!found) break;
            if (!port.check_idx_valid(idx)) break;
            const std::uint32_t ptbl2 = memory.load32(player_tbl_entry_read, kPlayerDatumTablePtr);
            const std::uint32_t pstride = memory.load32(player_stride_read, ptbl2 + 0x24u);
            const std::uint32_t pdata = memory.load32(player_data_ptr_read, ptbl2 + 0x44u);
            const std::uint32_t pentry = port.compute_pentry(pstride, idx, pdata);
            memory.store32(iter_store_write, port.esp() + 0x34u, idx);
            if (pentry == 0u) break;

            const std::uint32_t base_opt = memory.load32(dest_arg_scan_read, port.esp() + 0x3cu);
            port.begin_match_scan(base_opt);
            memory.store32(matched_slot_clear_write, port.esp() + 0x14u, 0u);
            std::uint32_t scan_off = 0u;
            std::uint32_t scan_ptr = port.add_scan_base(base_opt);
            for (std::uint32_t k = 0u; k < 16u; ++k) {
                std::uint32_t src = 0u, dst = 0u;
                port.prepare_cmpsb(pentry, scan_ptr, src, dst);
                for (std::uint32_t b = 0u; b < 0xcu; ++b) {
                    const std::uint8_t sb = std::uint8_t(memory.load8(cmpsb_src_read, src));
                    const std::uint8_t db = std::uint8_t(memory.load8(cmpsb_dst_read, dst));
                    if (!port.step_cmpsb(sb, db, src, dst, step1)) break;
                }
                if (port.cmpsb_matched()) {
                    const std::uint8_t alt = std::uint8_t(memory.load8(alt_flag_read, port.esp() + 0x13u));
                    port.test_alt_flag(alt);
                    const std::uint32_t base_opt2 = memory.load32(dest_arg_match_read, port.esp() + 0x3cu);
                    const std::uint32_t slot = port.compute_matched_slot(base_opt2, scan_off);
                    memory.store32(matched_slot_write, port.esp() + 0x14u, slot);
                }
                port.advance_match_scan(scan_off, scan_ptr);
            }

            const std::uint32_t slot = memory.load32(matched_slot_check_read, port.esp() + 0x14u);
            if (!port.check_slot_nonnull(slot)) continue;

            const std::uint32_t unit_handle = memory.load32(unit_handle_read, pentry + 0x2cu);
            if (!port.check_unit_handle(unit_handle)) {
                outcome = Outcome::cleared_no_unit;
                port.zero_ecx();
                memory.store32(clear_d0_write, slot + 0x0u, 0u);
                memory.store32(clear_d1_write, slot + 0x4u, 0u);
                memory.store32(clear_d2_write, slot + 0x8u, 0u);
                memory.store32(clear_d3_write, slot + 0xcu, 0u);
                memory.store32(clear_d4_write, slot + 0x10u, 0u);
                memory.store32(clear_d5_write, slot + 0x14u, 0u);
                memory.store32(clear_d6_write, slot + 0x18u, 0u);
                continue;
            }

            const std::uint32_t otbl = memory.load32(obj_tbl_read, kObjectDatumTablePtr);
            const std::uint32_t odata = memory.load32(obj_data_ptr_read, otbl + 0x44u);
            const std::uint32_t slot_off = port.compute_obj_off(unit_handle);
            const std::uint32_t unit_ptr = memory.load32(unit_ptr_read, odata + slot_off + 8u);
            const std::uint16_t uflag = std::uint16_t(memory.load16(unit_flag_read, unit_ptr + offsetof(UnitWeaponStateLayout, dual_or_active_flag)));
            const bool is_neg1 = port.cmp_unit_flag_neg1(uflag);
            memory.store32(sec_init_write, port.esp() + 0x1cu, 0xffffffffu);
            memory.store32(back_init_write, port.esp() + 0x24u, 0xffffffffu);

            std::uint32_t prim_weapon = 0xffffffffu;
            std::uint32_t back_weapon = 0xffffffffu;
            if (!is_neg1) {
                outcome = Outcome::recency_loop_weapons;
                const std::uint32_t gt = memory.load32(game_time_ptr_read, kGameTimePtr);
                const std::uint32_t now = memory.load32(game_time_ticks_read, gt + 8u);
                const std::uint32_t ts0 = memory.load32(ts0_read, unit_ptr + 0x228u);
                const std::uint32_t age0 = port.compute_age0(now, ts0);
                memory.store32(pass_init_write, port.esp() + 0x18u, 0u);
                memory.store32(age0_write, port.esp() + 0x20u, age0);
                for (std::uint32_t pass = 0u; pass < 2u; ++pass) {
                    const std::uint32_t h0 = memory.load32(h0_read, unit_ptr + 0x218u);
                    if (port.check_h0_valid(h0)) {
                        const std::uint32_t p0 = memory.load32(pass_check0_read, port.esp() + 0x18u);
                        if (port.allow_cand0(p0, h0)) {
                            const std::uint32_t a0 = memory.load32(age0_reload_read, port.esp() + 0x20u);
                            port.update_best0(a0, h0);
                        }
                    }
                    const std::uint32_t ts1 = memory.load32(ts1_read, unit_ptr + 0x22cu);
                    const std::uint32_t age1 = port.compute_age_sub(now, ts1);
                    const std::uint32_t h1 = memory.load32(h1_read, unit_ptr + 0x21cu);
                    if (port.check_h_valid(h1)) {
                        const std::uint32_t p1 = memory.load32(pass_check1_read, port.esp() + 0x18u);
                        if (port.allow_cand_n(p1, h1)) {
                            port.update_best_n(age1, h1);
                        }
                    }
                    const std::uint32_t ts2 = memory.load32(ts2_read, unit_ptr + 0x230u);
                    const std::uint32_t age2 = port.compute_age_sub(now, ts2);
                    const std::uint32_t h2 = memory.load32(h2_read, unit_ptr + 0x220u);
                    if (port.check_h_valid(h2)) {
                        const std::uint32_t p2 = memory.load32(pass_check2_read, port.esp() + 0x18u);
                        if (port.allow_cand_n(p2, h2)) {
                            port.update_best_n(age2, h2);
                        }
                    }
                    const std::uint32_t ts3 = memory.load32(ts3_read, unit_ptr + 0x234u);
                    const std::uint32_t age3 = port.compute_age_sub(now, ts3);
                    const std::uint32_t h3 = memory.load32(h3_read, unit_ptr + 0x224u);
                    if (port.check_h_valid(h3)) {
                        const std::uint32_t p3 = memory.load32(pass_check3_read, port.esp() + 0x18u);
                        if (port.allow_cand_n(p3, h3)) {
                            port.update_best_final(age3, h3);
                        }
                    }
                    const std::uint32_t cur_pass = memory.load32(pass_store_check_read, port.esp() + 0x18u);
                    if (port.is_pass_zero(cur_pass)) {
                        const std::uint32_t best = port.best_handle();
                        memory.store32(pass0_best_write, port.esp() + 0x18u, best);
                        prim_weapon = port.set_prim_edi(best);
                    } else {
                        memory.store32(pass1_best_write, port.esp() + 0x24u, port.best_handle());
                    }
                    const std::uint32_t next_pass = port.inc_pass_and_cmp(cur_pass);
                    memory.store32(pass_next_write, port.esp() + 0x18u, next_pass);
                }
                back_weapon = memory.load32(back_reload_read, port.esp() + 0x24u);
            } else {
                outcome = Outcome::direct_slot_weapons;
                const std::uint32_t odata2 = memory.load32(obj_data_ptr2_read, otbl + 0x44u);
                const std::uint32_t uptr2 = memory.load32(unit_ptr2_read, odata2 + slot_off + 8u);
                const std::uint8_t pidx_b = std::uint8_t(memory.load8(prim_idx_read, uptr2 + 0x212u));
                std::uint32_t p_hdl = 0xffffffffu;
                std::uint32_t p_off = 0u;
                if (port.check_slot_idx_ebx(pidx_b, p_off)) {
                    p_hdl = memory.load32(prim_handle_read, uptr2 + 0x218u + p_off);
                }
                const std::uint32_t odata3 = memory.load32(obj_data_ptr3_read, otbl + 0x44u);
                const std::uint32_t uptr3 = memory.load32(unit_ptr3_read, odata3 + slot_off + 8u);
                memory.store32(prim_save_write, port.esp() + 0x18u, p_hdl);
                const std::uint8_t sidx_b = std::uint8_t(memory.load8(sec_idx_read, uptr3 + 0x213u));
                std::uint32_t s_hdl = 0xffffffffu;
                std::uint32_t s_off = 0u;
                if (port.check_slot_idx_edx(sidx_b, s_off)) {
                    s_hdl = memory.load32(sec_handle_read, uptr3 + 0x218u + s_off);
                }
                port.prepare_ce340(unit_handle);
                memory.store32(sec_save_write, port.esp() + 0x1cu, s_hdl);
                back_weapon = port.call_ce340();
                prim_weapon = memory.load32(prim_reload_read, port.esp() + 0x18u);
                port.set_back_ebp(back_weapon);
            }

            if (port.check_weapon_valid(prim_weapon)) {
                const std::uint32_t s_ptr = memory.load32(slot_for_prim_call_read, port.esp() + 0x14u);
                port.call_pack_weapon(s_ptr + 2u, prim_weapon, 0x155446u, 0x15544bu);
            } else {
                const std::uint32_t s_ptr = memory.load32(slot_for_prim_zero_read, port.esp() + 0x14u);
                memory.store16(prim_zero_write, s_ptr + 2u, 0u);
            }

            const std::uint32_t sec_weapon = memory.load32(sec_reload_read, port.esp() + 0x1cu);
            const bool sec_valid = port.check_sec_weapon(sec_weapon);
            std::uint32_t slot_cur = memory.load32(slot_for_sec_read, port.esp() + 0x14u);
            if (sec_valid) {
                port.call_pack_weapon_lea(slot_cur + 0x12u, sec_weapon, 0x155469u, 0x15546eu);
                slot_cur = memory.load32(slot_after_sec_call_read, port.esp() + 0x14u);
            } else {
                memory.store16(sec_zero_write, slot_cur + 0x12u, 0u);
            }

            if (port.check_weapon_valid(back_weapon)) {
                port.call_pack_weapon_lea(slot_cur + 0xau, back_weapon, 0x155484u, 0x155489u);
                slot_cur = memory.load32(slot_after_back_call_read, port.esp() + 0x14u);
            } else {
                memory.store16(back_zero_write, slot_cur + 0xau, 0u);
            }

            const std::uint8_t frags = std::uint8_t(memory.load8(frag_read, unit_ptr + 0x23eu));
            memory.store8(frag_write, slot_cur + 0x1au, frags);
            const std::uint8_t plasmas = std::uint8_t(memory.load8(plasma_read, unit_ptr + 0x23fu));
            memory.store8(plasma_write, slot_cur + 0x1bu, plasmas);
            memory.store8(valid_write, slot_cur, 1u);
        }
        port.leave_frame();
        return outcome;
    }
};

} // namespace halo2::native_campaign_completion_snapshot_weapons
