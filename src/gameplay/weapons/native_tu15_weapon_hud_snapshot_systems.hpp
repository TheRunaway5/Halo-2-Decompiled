#pragma once
// Native TU1.5 weapon HUD telemetry snapshot builder (1055F0).
// Resolves weapon object (objects_datum_array[weapon_datum & 0xFFFF]) and its
// weapon tag definition, zero-fills the 60-byte (0x0F dword) WeaponHudState
// output struct, copies heat/age/charge/overheat fields, iterates magazine
// slots (mag_count at weap_def+0x2C0, querying ammo via 0x1059C0), evaluates
// rocket/homing lock-on tracking state (0x10B330, 0xBCDF0, 0xBAD60, and game
// tick lock progress via x87 FISTP), and sets secondary-charge HUD flag (+0x10).
#include <cstddef>
#include <cstdint>

namespace halo2::native_weapon_hud_snapshot {

inline constexpr std::uint32_t objects_datum_array_global = 0x4ecbd0u;
inline constexpr std::uint32_t tag_instances_global = 0x4f0414u;
inline constexpr std::uint32_t game_time_globals_global = 0x51df54u;
inline constexpr std::uint32_t scale_byte_to_unit_global = 0x46a0c4u;
inline constexpr std::uint32_t lock_duration_scale_global = 0x46a0ccu;
inline constexpr std::uint32_t unit_one_global = 0x46a0d0u;

inline constexpr std::uint32_t magazine_ammo_query_target = 0x1059c0u;
inline constexpr std::uint32_t tracking_acquire_target = 0x10b330u;
inline constexpr std::uint32_t object_try_get_target = 0xbcdf0u;
inline constexpr std::uint32_t object_marker_query_target = 0xbad60u;

inline constexpr std::uint32_t stack_frame_bytes = 0x84u;
inline constexpr std::uint32_t stack_cleanup_bytes = 8u;
inline constexpr std::uint32_t hud_state_dwords = 0x0fu;
inline constexpr std::uint32_t mag_def_stride = 0x5cu;
inline constexpr std::uint32_t model_node_stride = 0x1cu;
inline constexpr std::uint32_t invalid_datum = 0xffffffffu;
inline constexpr std::uint32_t max_valid_mag_state = 6u;
inline constexpr std::uint16_t tracking_barrel_type = 5u;
inline constexpr std::uint16_t charge_barrel_type = 2u;

struct DatumArrayLayout {
    std::byte pad_00[0x44u];
    std::uint32_t data; // +0x44
};
static_assert(offsetof(DatumArrayLayout, data) == 0x44u);

struct ObjectHeaderEntryLayout {
    std::byte pad_00[0x08u];
    std::uint32_t object_ptr; // +0x08
};
static_assert(offsetof(ObjectHeaderEntryLayout, object_ptr) == 0x08u);
static_assert(sizeof(ObjectHeaderEntryLayout) == 0x0cu);

struct TagInstanceEntryLayout {
    std::byte pad_00[0x08u];
    std::uint32_t definition_ptr; // +0x08
    std::uint32_t pad_0c;
};
static_assert(offsetof(TagInstanceEntryLayout, definition_ptr) == 0x08u);
static_assert(sizeof(TagInstanceEntryLayout) == 0x10u);

struct GameTimeGlobalsLayout {
    std::uint16_t pad_00;
    std::int16_t ticks_per_second; // +0x02
};
static_assert(offsetof(GameTimeGlobalsLayout, ticks_per_second) == 0x02u);

struct WeaponObjectLayout {
    std::uint32_t tag_datum;        // +0x00
    std::byte pad_04[0x168u];
    std::uint8_t flags_16c;         // +0x16C
    std::byte pad_16d[1];
    std::uint8_t flags_16e;         // +0x16E
    std::byte pad_16f[6];
    std::uint8_t charge_byte_175;   // +0x175
    std::byte pad_176[1];
    std::uint8_t lock_node_177;     // +0x177
    std::byte pad_178[8];
    float heat;                     // +0x180
    float age;                      // +0x184
    std::byte pad_188[0x0cu];
    std::uint32_t lock_target;      // +0x194
    std::byte pad_198[0x74u];
    std::uint8_t barrel_state;      // +0x20C
    std::byte pad_20d[1];
    std::int16_t lock_ticks;        // +0x20E
    std::byte pad_210[0x14u];
    std::uint16_t mag0_state;       // +0x224 (stride 0x10 per mag)
    std::byte pad_226[6];
    std::uint16_t mag0_loaded;      // +0x22C (stride 0x10 per mag)
};
static_assert(offsetof(WeaponObjectLayout, flags_16c) == 0x16cu);
static_assert(offsetof(WeaponObjectLayout, charge_byte_175) == 0x175u);
static_assert(offsetof(WeaponObjectLayout, lock_node_177) == 0x177u);
static_assert(offsetof(WeaponObjectLayout, heat) == 0x180u);
static_assert(offsetof(WeaponObjectLayout, lock_target) == 0x194u);
static_assert(offsetof(WeaponObjectLayout, barrel_state) == 0x20cu);
static_assert(offsetof(WeaponObjectLayout, lock_ticks) == 0x20eu);
static_assert(offsetof(WeaponObjectLayout, mag0_state) == 0x224u);
static_assert(offsetof(WeaponObjectLayout, mag0_loaded) == 0x22cu);

struct WeaponDefLayout {
    std::byte pad_00[0x2c0u];
    std::uint32_t mag_count;      // +0x2C0
    std::uint32_t mag_data;       // +0x2C4
    std::uint32_t trigger_count;  // +0x2C8
    std::uint32_t trigger_data;   // +0x2CC
};
static_assert(offsetof(WeaponDefLayout, mag_count) == 0x2c0u);
static_assert(offsetof(WeaponDefLayout, trigger_data) == 0x2ccu);

struct WeaponHudStateLayout {
    float heat;                  // +0x00
    float age;                   // +0x04
    std::uint8_t flag_08;        // +0x08
    std::uint8_t flag_09;        // +0x09
    std::byte pad_0a[2];
    float charge_fraction;       // +0x0C
    std::uint8_t charged_ready;  // +0x10
    std::uint8_t tracking_ready; // +0x11
    std::uint8_t locking_on;     // +0x12
    std::uint8_t locked_on;      // +0x13
    float lock_progress;         // +0x14
    float lock_pos[3];           // +0x18..+0x23
    std::uint16_t mag_count;     // +0x24
    std::byte mag_entries[0x16u];// +0x26..+0x3B
};
static_assert(offsetof(WeaponHudStateLayout, charged_ready) == 0x10u);
static_assert(offsetof(WeaponHudStateLayout, lock_pos) == 0x18u);
static_assert(offsetof(WeaponHudStateLayout, mag_count) == 0x24u);
static_assert(sizeof(WeaponHudStateLayout) == hud_state_dwords * 4u);

inline std::uint32_t at(std::uint32_t base, std::uint32_t offset) { return base + offset; }

struct weapon_hud_snapshot {
    enum class Access : unsigned {
        weapon_datum_arg_read,
        out_state_arg_read,
        objects_array_read,
        objects_data_read,
        tag_instances_read,
        weapon_obj_ptr_read,
        weapon_tag_datum_read,
        weapon_def_ptr_read,
        hud_zero_write,
        heat_read,
        heat_write,
        age_read,
        age_write,
        charge_byte_read,
        scale_byte_read,
        charge_frac_write,
        flags_16c_read,
        flag_08_write,
        flags_16e_read,
        flag_09_write,
        mag_count_word_read,
        mag_count_word_write,
        mag_count_dword_read,
        local_entry_off_write,
        local_weap_obj_write,
        local_weap_def_write,
        local_mag_idx_init_write,
        mag_data_read,
        loop_objects_array_a_read,
        loop_objects_data_a_read,
        local_entry_off_a_read,
        loop_weap_obj_a_read,
        mag_state_a_read,
        local_flag_zero_write,
        local_flag_reload,
        mag_flag_26_write,
        mag_state_b_read,
        local_entry_off_b_read,
        mag_flag_27_write,
        loop_objects_array_b_read,
        loop_objects_data_b_read,
        loop_weap_obj_b_read,
        mag_loaded_read,
        mag_loaded_write,
        weapon_datum_mag_arg_read,
        mag_def_rounds_read,
        mag_rounds_write,
        local_weap_obj_reload,
        mag_ammo_out_write,
        local_mag_idx_read,
        mag_def_cap_read,
        mag_cap_write,
        local_weap_def_reload,
        mag_count_loop_read,
        local_mag_idx_write,
        local_entry_off_after_loop_read,
        trigger_count_a_read,
        trigger_data_a_read,
        barrel_type_a_read,
        mag0_loaded_track_read,
        barrel_state_a_read,
        weapon_datum_track_read,
        tracking_ready_write,
        lock_target_read,
        lock_node_read,
        target_tag_read,
        target_tags_ptr_read,
        target_def_ptr_read,
        target_model_tag_read,
        model_def_ptr_read,
        model_node_count_read,
        model_node_data_read,
        model_node_name_read,
        local_entry_off_marker_read,
        local_weap_obj_marker_read,
        marker_x_read,
        marker_y_read,
        hud_pos_x_write,
        marker_z_read,
        hud_pos_y_write,
        hud_pos_z_write,
        barrel_state_b_read,
        game_time_globals_read,
        ticks_per_sec_read,
        lock_scale_read,
        local_lock_flt_write,
        local_lock_flt_fld,
        local_lock_int_fistp,
        local_lock_int_cvtsi,
        locking_on_write,
        lock_ticks_read,
        unit_one_lock_read,
        lock_progress_write,
        locked_on_write,
        final_objects_array_read,
        final_objects_data_read,
        final_weap_obj_read,
        final_weap_tag_read,
        final_tags_ptr_read,
        final_weap_def_read,
        final_trigger_count_read,
        final_barrel_state_read,
        final_trigger_data_read,
        final_barrel_type_read,
        final_barrel_flag18_read,
        charged_ready_write,
    };

    enum class Outcome : unsigned {
        no_mags_no_tracking,
        mags_populated_only,
        tracking_acquire_ready,
        tracking_locking_with_marker,
        tracking_locked_on,
        secondary_charge_ready,
        backward_zero_fill,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame) {
        using enum Access;

        frame.sub_stack();
        const std::uint32_t weapon_datum = memory.load32(weapon_datum_arg_read, frame.esp_off(0x88u));
        frame.mask_datum_push_ebx_ebp(weapon_datum);
        const std::uint32_t out_state = memory.load32(out_state_arg_read, frame.esp_off(0x94u));
        const std::uint32_t triple = frame.push_esi_triple(weapon_datum);
        const std::uint32_t obj_arr = memory.load32(objects_array_read, objects_datum_array_global);
        const std::uint32_t obj_data = memory.load32(objects_data_read, at(obj_arr, offsetof(DatumArrayLayout, data)));
        const std::uint32_t tags = memory.load32(tag_instances_read, tag_instances_global);
        const std::uint32_t entry_off = frame.shift_triple(triple);
        const std::uint32_t weap_obj = memory.load32(
            weapon_obj_ptr_read, obj_data + entry_off + offsetof(ObjectHeaderEntryLayout, object_ptr));
        const std::uint32_t weap_tag = memory.load32(
            weapon_tag_datum_read, at(weap_obj, offsetof(WeaponObjectLayout, tag_datum)));
        const std::uint32_t tag_off = frame.compute_tag_off_edx(weap_tag);
        const std::uint32_t weap_def = memory.load32(
            weapon_def_ptr_read, tags + tag_off + offsetof(TagInstanceEntryLayout, definition_ptr));

        const bool backward = frame.direction_backward();
        std::uint32_t z_dst = frame.begin_hud_zero(out_state);
        const std::uint32_t z_step = backward ? 0xfffffffcu : 4u;
        for (std::uint32_t left = hud_state_dwords; left > 0u; --left) {
            memory.store32(hud_zero_write, z_dst, 0u);
            z_dst += z_step;
            frame.step_stosd(z_dst, left - 1u);
        }

        const std::uint32_t heat = memory.load32(heat_read, at(weap_obj, offsetof(WeaponObjectLayout, heat)));
        memory.store32(heat_write, at(out_state, offsetof(WeaponHudStateLayout, heat)), heat);
        const std::uint32_t age = memory.load32(age_read, at(weap_obj, offsetof(WeaponObjectLayout, age)));
        memory.store32(age_write, at(out_state, offsetof(WeaponHudStateLayout, age)), age);

        const std::uint32_t chg_b = memory.load8(
            charge_byte_read, at(weap_obj, offsetof(WeaponObjectLayout, charge_byte_175)));
        const std::uint32_t sc_b = memory.load32(scale_byte_read, scale_byte_to_unit_global);
        const std::uint32_t chg_f = frame.compute_charge_fraction(chg_b, sc_b);
        memory.store32(charge_frac_write, at(out_state, offsetof(WeaponHudStateLayout, charge_fraction)), chg_f);

        const std::uint32_t f16c = memory.load8(flags_16c_read, at(weap_obj, offsetof(WeaponObjectLayout, flags_16c)));
        memory.store8(flag_08_write, at(out_state, offsetof(WeaponHudStateLayout, flag_08)), frame.bit1_eax(f16c));
        const std::uint32_t f16e = memory.load8(flags_16e_read, at(weap_obj, offsetof(WeaponObjectLayout, flags_16e)));
        memory.store8(flag_09_write, at(out_state, offsetof(WeaponHudStateLayout, flag_09)), frame.bit1_ecx(f16e));

        const std::uint32_t mag_cnt_w = memory.load16(
            mag_count_word_read, at(weap_def, offsetof(WeaponDefLayout, mag_count)));
        memory.store16(mag_count_word_write, at(out_state, offsetof(WeaponHudStateLayout, mag_count)), mag_cnt_w & 0xffffu);
        const std::uint32_t mag_cnt = memory.load32(
            mag_count_dword_read, at(weap_def, offsetof(WeaponDefLayout, mag_count)));
        const bool has_mags = frame.test_mag_count_positive(mag_cnt);

        memory.store32(local_entry_off_write, frame.esp_off(0x14u), entry_off);
        memory.store32(local_weap_obj_write, frame.esp_off(0x18u), weap_obj);
        memory.store32(local_weap_def_write, frame.esp_off(0x1cu), weap_def);
        memory.store32(local_mag_idx_init_write, frame.esp_off(0x20u), 0u);

        std::uint32_t cur_weap_obj = weap_obj;
        std::uint32_t cur_weap_def = weap_def;
        std::uint32_t cur_entry_off = entry_off;
        bool populated_mags = false;

        if (has_mags) {
            populated_mags = true;
            std::uint32_t mag_idx = 0u;
            for (;;) {
                const std::uint32_t mag_data = memory.load32(
                    mag_data_read, at(cur_weap_def, offsetof(WeaponDefLayout, mag_data)));
                const std::uint32_t arr_a = memory.load32(loop_objects_array_a_read, objects_datum_array_global);
                const std::uint32_t dat_a = memory.load32(
                    loop_objects_data_a_read, at(arr_a, offsetof(DatumArrayLayout, data)));
                const std::uint32_t mag_def = frame.compute_mag_def(mag_idx, mag_data);
                const std::uint32_t ent_a = memory.load32(local_entry_off_a_read, frame.esp_off(0x14u));
                const std::uint32_t obj_a = memory.load32(
                    loop_weap_obj_a_read, dat_a + ent_a + offsetof(ObjectHeaderEntryLayout, object_ptr));
                const std::uint32_t slot_off = frame.shift_mag_slot(mag_idx);
                const std::uint32_t st_a = memory.load16(
                    mag_state_a_read, obj_a + slot_off + offsetof(WeaponObjectLayout, mag0_state));
                const bool st_pos = frame.test_mag_state_positive(st_a);
                memory.store8(local_flag_zero_write, frame.esp_off(0x13u), 0u);

                std::uint32_t flag26 = 0u;
                if (st_pos && frame.test_mag_state_le_max(st_a)) {
                    flag26 = 1u;
                } else {
                    flag26 = memory.load8(local_flag_reload, frame.esp_off(0x13u));
                }
                const std::uint32_t row_off = frame.compute_mag_row5(mag_idx);
                memory.store8(mag_flag_26_write, out_state + row_off * 2u + 0x26u, flag26 & 0xffu);

                const std::uint32_t st_b = memory.load16(
                    mag_state_b_read, cur_weap_obj + slot_off + offsetof(WeaponObjectLayout, mag0_state));
                const bool st_zero = frame.cmp_mag_state_zero(st_b);
                const std::uint32_t ent_b = memory.load32(local_entry_off_b_read, frame.esp_off(0x14u));
                const std::uint32_t row_base = frame.compute_mag_row_ptr(out_state, row_off, st_zero);
                memory.store8(mag_flag_27_write, row_base + 0x27u, st_zero ? 1u : 0u);

                const std::uint32_t arr_b = memory.load32(loop_objects_array_b_read, objects_datum_array_global);
                const std::uint32_t dat_b = memory.load32(
                    loop_objects_data_b_read, at(arr_b, offsetof(DatumArrayLayout, data)));
                const std::uint32_t obj_b = memory.load32(
                    loop_weap_obj_b_read, dat_b + ent_b + offsetof(ObjectHeaderEntryLayout, object_ptr));
                const std::uint32_t loaded = memory.load16(
                    mag_loaded_read, obj_b + slot_off + offsetof(WeaponObjectLayout, mag0_loaded));
                const std::uint32_t load_off = frame.compute_mag_loaded_off(mag_idx);
                memory.store16(mag_loaded_write, out_state + load_off * 2u, loaded & 0xffffu);

                const std::uint32_t w_arg = memory.load32(weapon_datum_mag_arg_read, frame.esp_off(0x98u));
                const std::uint32_t def_rds = memory.load16(mag_def_rounds_read, mag_def + 0x0au);
                frame.push_ammo_args(w_arg);
                memory.store16(mag_rounds_write, row_base + 0x2au, def_rds & 0xffffu);
                const std::uint32_t ammo_res = frame.call_magazine_ammo_query();

                cur_weap_obj = memory.load32(local_weap_obj_reload, frame.esp_off(0x18u));
                memory.store16(mag_ammo_out_write, row_base + 0x2cu, ammo_res & 0xffffu);
                const std::uint32_t cur_i = memory.load32(local_mag_idx_read, frame.esp_off(0x20u));
                const std::uint32_t def_cap = memory.load16(mag_def_cap_read, mag_def + 0x0cu);
                const std::uint32_t next_i = frame.inc_mag_idx(cur_i);
                memory.store16(mag_cap_write, row_base + 0x2eu, def_cap & 0xffffu);
                cur_weap_def = memory.load32(local_weap_def_reload, frame.esp_off(0x1cu));
                const std::uint32_t cnt_chk = memory.load32(
                    mag_count_loop_read, at(cur_weap_def, offsetof(WeaponDefLayout, mag_count)));
                memory.store32(local_mag_idx_write, frame.esp_off(0x20u), next_i);
                if (!frame.more_mags(next_i, cnt_chk)) {
                    break;
                }
                mag_idx = next_i;
            }
            cur_entry_off = memory.load32(local_entry_off_after_loop_read, frame.esp_off(0x14u));
        }

        // Homing/tracking lock-on telemetry
        bool did_track_acquire = false;
        bool did_locking = false;
        bool did_locked = false;

        const std::uint32_t trig_cnt = memory.load32(
            trigger_count_a_read, at(cur_weap_def, offsetof(WeaponDefLayout, trigger_count)));
        if (frame.test_positive(trig_cnt)) {
            const std::uint32_t trig_dat = memory.load32(
                trigger_data_a_read, at(cur_weap_def, offsetof(WeaponDefLayout, trigger_data)));
            const std::uint32_t btype = memory.load16(barrel_type_a_read, trig_dat + 6u);
            if (frame.eq16(btype, tracking_barrel_type)) {
                const std::uint32_t loaded0 = memory.load16(
                    mag0_loaded_track_read, at(cur_weap_obj, offsetof(WeaponObjectLayout, mag0_loaded)));
                if (frame.gt16_zero(loaded0)) {
                    const std::uint32_t bstate = memory.load8(
                        barrel_state_a_read, at(cur_weap_obj, offsetof(WeaponObjectLayout, barrel_state)));
                    if (frame.byte_is_zero(bstate)) {
                        const std::uint32_t w_arg = memory.load32(weapon_datum_track_read, frame.esp_off(0x98u));
                        if (frame.call_tracking_acquire(w_arg)) {
                            memory.store8(
                                tracking_ready_write, at(out_state, offsetof(WeaponHudStateLayout, tracking_ready)), 1u);
                            did_track_acquire = true;
                        }
                    } else if (frame.is_lock_state_5_or_6(bstate)) {
                        const std::uint32_t lock_tgt = memory.load32(
                            lock_target_read, at(cur_weap_obj, offsetof(WeaponObjectLayout, lock_target)));
                        if (frame.neq32(lock_tgt, invalid_datum)) {
                            const std::uint32_t tgt_obj = frame.call_try_get_object(lock_tgt);
                            if (frame.test_nonnull(tgt_obj)) {
                                const std::uint32_t node_b = memory.load8(
                                    lock_node_read, at(cur_weap_obj, offsetof(WeaponObjectLayout, lock_node_177)));
                                if (frame.neq8(node_b, 0xffu)) {
                                    const std::uint32_t t_tag = memory.load32(target_tag_read, tgt_obj);
                                    const std::uint32_t t_tags = memory.load32(target_tags_ptr_read, tag_instances_global);
                                    const std::uint32_t t_off = frame.compute_tag_off_eax(t_tag);
                                    const std::uint32_t t_def = memory.load32(
                                        target_def_ptr_read, t_tags + t_off + offsetof(TagInstanceEntryLayout, definition_ptr));
                                    const std::uint32_t m_tag = memory.load32(target_model_tag_read, t_def + 0x38u);
                                    if (frame.neq32(m_tag, invalid_datum)) {
                                        const std::uint32_t m_off = frame.compute_tag_off_eax_test_node(m_tag, node_b);
                                        const std::uint32_t m_def = memory.load32(
                                            model_def_ptr_read, t_tags + m_off + offsetof(TagInstanceEntryLayout, definition_ptr));
                                        if (frame.node_nonnegative()) {
                                            const std::uint32_t n_cnt = memory.load32(model_node_count_read, m_def + 0x68u);
                                            const std::uint32_t node_i = frame.widen8_ecx(node_b);
                                            if (frame.signed_lt(node_i, n_cnt)) {
                                                const std::uint32_t n_dat = memory.load32(model_node_data_read, m_def + 0x6cu);
                                                const std::uint32_t n_off = frame.mul_node_stride(node_i);
                                                const std::uint32_t n_name = memory.load32(model_node_name_read, n_dat + n_off);
                                                const std::uint32_t m_cnt = frame.call_marker_query(lock_tgt, n_name);
                                                const bool one_marker = frame.eq16(m_cnt, 1u);
                                                cur_entry_off = memory.load32(local_entry_off_marker_read, frame.esp_off(0x14u));
                                                cur_weap_obj = memory.load32(local_weap_obj_marker_read, frame.esp_off(0x18u));
                                                if (one_marker) {
                                                    const std::uint32_t mx = memory.load32(marker_x_read, frame.esp_off(0x84u));
                                                    const std::uint32_t my = memory.load32(marker_y_read, frame.esp_off(0x88u));
                                                    frame.set_eax_lock_pos(out_state);
                                                    memory.store32(hud_pos_x_write, out_state + 0x18u, mx);
                                                    const std::uint32_t mz = memory.load32(marker_z_read, frame.esp_off(0x8cu));
                                                    memory.store32(hud_pos_y_write, out_state + 0x1cu, my);
                                                    memory.store32(hud_pos_z_write, out_state + 0x20u, mz);
                                                }
                                            }
                                        }
                                    }
                                }
                            }
                        }

                        const std::uint32_t bstate_b = memory.load8(
                            barrel_state_b_read, at(cur_weap_obj, offsetof(WeaponObjectLayout, barrel_state)));
                        if (frame.eq8(bstate_b, 5u)) {
                            const std::uint32_t gt = memory.load32(game_time_globals_read, game_time_globals_global);
                            const std::uint32_t tps = memory.load16(
                                ticks_per_sec_read, at(gt, offsetof(GameTimeGlobalsLayout, ticks_per_second)));
                            const std::uint32_t lsc = memory.load32(lock_scale_read, lock_duration_scale_global);
                            const std::uint32_t lflt = frame.scale_tps(tps, lsc);
                            memory.store32(local_lock_flt_write, frame.esp_off(0x1cu), lflt);
                            const std::uint32_t fld_v = memory.load32(local_lock_flt_fld, frame.esp_off(0x1cu));
                            const std::uint32_t fist_v = frame.x87_spill_int(fld_v);
                            memory.store32(local_lock_int_fistp, frame.esp_off(0x20u), fist_v);
                            const std::uint32_t max_t = memory.load32(local_lock_int_cvtsi, frame.esp_off(0x20u));
                            memory.store8(locking_on_write, at(out_state, offsetof(WeaponHudStateLayout, locking_on)), 1u);
                            const std::uint32_t cur_t = memory.load16(
                                lock_ticks_read, at(cur_weap_obj, offsetof(WeaponObjectLayout, lock_ticks)));
                            const std::uint32_t one_bits = memory.load32(unit_one_lock_read, unit_one_global);
                            const std::uint32_t prog = frame.compute_lock_progress(max_t, cur_t, one_bits);
                            memory.store32(
                                lock_progress_write, at(out_state, offsetof(WeaponHudStateLayout, lock_progress)), prog);
                            did_locking = true;
                        } else {
                            memory.store8(locked_on_write, at(out_state, offsetof(WeaponHudStateLayout, locked_on)), 1u);
                            did_locked = true;
                        }
                    }
                }
            }
        }

        // Secondary charge-ready check
        bool did_charge = false;
        const std::uint32_t f_arr = memory.load32(final_objects_array_read, objects_datum_array_global);
        const std::uint32_t f_dat = memory.load32(
            final_objects_data_read, at(f_arr, offsetof(DatumArrayLayout, data)));
        const std::uint32_t f_obj = memory.load32(
            final_weap_obj_read, f_dat + cur_entry_off + offsetof(ObjectHeaderEntryLayout, object_ptr));
        const std::uint32_t f_tag = memory.load32(
            final_weap_tag_read, at(f_obj, offsetof(WeaponObjectLayout, tag_datum)));
        const std::uint32_t f_tags = memory.load32(final_tags_ptr_read, tag_instances_global);
        const std::uint32_t f_toff = frame.compute_tag_off_ecx(f_tag);
        const std::uint32_t f_def = memory.load32(
            final_weap_def_read, f_tags + f_toff + offsetof(TagInstanceEntryLayout, definition_ptr));
        const std::uint32_t f_tcnt = memory.load32(
            final_trigger_count_read, at(f_def, offsetof(WeaponDefLayout, trigger_count)));
        if (frame.test_positive(f_tcnt)) {
            const std::uint32_t f_bst = memory.load8(
                final_barrel_state_read, at(f_obj, offsetof(WeaponObjectLayout, barrel_state)));
            const std::uint32_t f_tdat = memory.load32(
                final_trigger_data_read, at(f_def, offsetof(WeaponDefLayout, trigger_data)));
            if (frame.check_charge_barrel_state(f_bst)) {
                const std::uint32_t f_btype = memory.load16(final_barrel_type_read, f_tdat + 6u);
                if (frame.eq16(f_btype, charge_barrel_type)) {
                    const std::uint32_t f_fl18 = memory.load16(final_barrel_flag18_read, f_tdat + 0x18u);
                    if (frame.eq16(f_fl18, 1u)) {
                        memory.store8(
                            charged_ready_write, at(out_state, offsetof(WeaponHudStateLayout, charged_ready)), 1u);
                        did_charge = true;
                    }
                }
            }
        }

        frame.finish();

        if (backward) return Outcome::backward_zero_fill;
        if (did_charge) return Outcome::secondary_charge_ready;
        if (did_locking) return Outcome::tracking_locking_with_marker;
        if (did_locked) return Outcome::tracking_locked_on;
        if (did_track_acquire) return Outcome::tracking_acquire_ready;
        if (populated_mags) return Outcome::mags_populated_only;
        return Outcome::no_mags_no_tracking;
    }
};

} // namespace halo2::native_weapon_hud_snapshot
