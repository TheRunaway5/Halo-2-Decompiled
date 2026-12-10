#pragma once
// Native TU1.5 AI prop zone-iterator advance (20D2D0).
// Pure systems logic: advances a ZoneIterator (initialized by 20D180) across
// three modes: (1) prop inline override list (when prop+0x80 != -1), (2) squad
// area-reference list (when iter.squad_ptr != nullptr, filtering by area_flags
// bitmask and scenario BSP/zone bounds), or (3) scenario BSP full zone list
// (when iter.squad_ptr == nullptr). Filters zones by mode_two_flag /
// mode_one_flag against zone.flags bit 0 and returns the next valid zone index
// (or 0xFFFF on exhaustion).
#include <cstddef>
#include <cstdint>

namespace halo2::native_ai_prop_zone_iter_next {

inline constexpr std::uint32_t ai_props_array_ptr = 0x52be7cu;
inline constexpr std::uint32_t scenario_ptr = 0x4ecc20u;

inline constexpr std::uint32_t frame_size = 0x08u;
inline constexpr std::uint32_t prop_stride = 0x98u;
inline constexpr std::uint32_t bsp_entry_stride = 0x38u;
inline constexpr std::uint32_t zone_stride = 0x88u;
inline constexpr std::uint32_t invalid_handle = 0xffffffffu;
inline constexpr std::uint16_t invalid_index16 = 0xffffu;

struct DataArray {
    std::byte pad0[0x44];
    std::uint32_t data;
};
static_assert(offsetof(DataArray, data) == 0x44u);

struct ScenarioHeader {
    std::byte pad0[0x168];
    std::int32_t structure_bsp_count;
    std::uint32_t structure_bsps;
};
static_assert(offsetof(ScenarioHeader, structure_bsp_count) == 0x168u);
static_assert(offsetof(ScenarioHeader, structure_bsps) == 0x16cu);

struct BspEntry {
    std::byte pad0[0x30];
    std::int32_t zone_count;
    std::uint32_t zones_ptr;
};
static_assert(offsetof(BspEntry, zone_count) == 0x30u);
static_assert(offsetof(BspEntry, zones_ptr) == 0x34u);
static_assert(sizeof(BspEntry) == bsp_entry_stride);

struct ZoneRecord {
    std::byte pad0[0x20];
    std::uint32_t flags;
    std::byte pad24[0x64];
};
static_assert(offsetof(ZoneRecord, flags) == 0x20u);
static_assert(sizeof(ZoneRecord) == zone_stride);

struct PropRecord {
    std::byte pad0[0x30];
    std::int8_t override_zone_count;
    std::byte pad31[0x01];
    std::uint16_t override_first_bsp;
    std::uint16_t override_first_zone;
    std::byte pad36[0x2a];
    std::uint8_t condition_triggered;
    std::byte pad61[0x1f];
    std::uint32_t override_handle;
    std::byte pad84[0x14];
};
static_assert(offsetof(PropRecord, override_zone_count) == 0x30u);
static_assert(offsetof(PropRecord, override_first_bsp) == 0x32u);
static_assert(offsetof(PropRecord, override_first_zone) == 0x34u);
static_assert(offsetof(PropRecord, condition_triggered) == 0x60u);
static_assert(offsetof(PropRecord, override_handle) == 0x80u);
static_assert(sizeof(PropRecord) == prop_stride);

struct SquadRecord {
    std::byte pad0[0x54];
    std::int32_t group_a_count;
    std::uint32_t group_a_ptr;
    std::int32_t group_b_count;
    std::uint32_t group_b_ptr;
};
static_assert(offsetof(SquadRecord, group_a_count) == 0x54u);
static_assert(offsetof(SquadRecord, group_a_ptr) == 0x58u);
static_assert(offsetof(SquadRecord, group_b_count) == 0x5cu);
static_assert(offsetof(SquadRecord, group_b_ptr) == 0x60u);

struct AreaRef {
    std::uint8_t type;
    std::byte pad1[0x03];
    std::int16_t bsp_index;
    std::int16_t zone_index;
};
static_assert(offsetof(AreaRef, type) == 0x00u);
static_assert(offsetof(AreaRef, bsp_index) == 0x04u);
static_assert(offsetof(AreaRef, zone_index) == 0x06u);
static_assert(sizeof(AreaRef) == 8u);

struct ZoneIterator {
    std::uint16_t prop_index;
    std::uint16_t current_zone;
    std::uint16_t next_index;
    std::uint16_t bsp_index;
    std::uint16_t area_flags;
    std::uint8_t mode_one_flag;
    std::uint8_t reserved_b;
    std::uint8_t mode_two_flag;
    std::byte padd[0x03];
    std::uint32_t squad_ptr;
};
static_assert(offsetof(ZoneIterator, prop_index) == 0x00u);
static_assert(offsetof(ZoneIterator, current_zone) == 0x02u);
static_assert(offsetof(ZoneIterator, next_index) == 0x04u);
static_assert(offsetof(ZoneIterator, bsp_index) == 0x06u);
static_assert(offsetof(ZoneIterator, area_flags) == 0x08u);
static_assert(offsetof(ZoneIterator, mode_one_flag) == 0x0au);
static_assert(offsetof(ZoneIterator, mode_two_flag) == 0x0cu);
static_assert(offsetof(ZoneIterator, squad_ptr) == 0x10u);

enum class Access : unsigned {
    iter_next_check_load,
    local_result_init_store,
    iter_prop_idx_load,
    props_array_load,
    props_data_load,
    prop_override_handle_load,
    local_prop_ptr_store,
    prop_override_cnt_check_load,
    ov_next_idx_load,
    ov_bsp_entry_load,
    ov_zone_entry_load,
    ov_scen_load,
    ov_scen_bsps_load,
    ov_bsp_zones_load,
    ov_prop_ptr_reload,
    ov_next_idx_inc_store,
    ov_cnt_cmp_load,
    ov_next_idx_end_store,
    ov_mode2_load,
    ov_zone_flags_load,
    ov_mode1_load,
    ov_next_idx_cont_load,
    ov_exhaust_res_load,
    ov_exhaust_cur_store,
    ov_hit_bsp_store,
    ov_hit_local_store,
    ov_hit_local_reload,
    ov_hit_cur_store,
    sq_ptr_load,
    sq_trig_init_load,
    sq_cnt_check_load,
    sq_cnt_ptr_store,
    sq_trig_loop_load,
    sq_areas_a_load,
    sq_areas_b_load,
    sq_next_idx_load,
    sq_cnt_ptr_reload,
    sq_next_idx_inc_store,
    sq_cnt_val_load,
    sq_next_idx_end_store,
    sq_area_type_load,
    sq_area_flags_load,
    sq_area_bsp_load,
    sq_scen_load,
    sq_scen_bsp_cnt_load,
    sq_scen_bsps_load,
    sq_area_zone_load,
    sq_bsp_zone_cnt_load,
    sq_mode2_load,
    sq_bsp_zones_load,
    sq_zone_flags_load,
    sq_mode1_load,
    sq_next_idx_cont_load,
    sq_exhaust_res_load,
    sq_exhaust_cur_store,
    sq_hit_bsp_store,
    shared_hit_local_store,
    shared_hit_local_reload,
    shared_hit_cur_store,
    fb_iter_bsp_load,
    fb_scen_load,
    fb_scen_bsps_load,
    fb_next_idx_load,
    fb_bsp_zone_cnt_load,
    fb_bsp_zones_load,
    fb_next_idx_inc_store,
    fb_scen_bsps_reload,
    fb_bsp_zone_cnt_cmp_load,
    fb_next_idx_end_store,
    fb_mode2_load,
    fb_zone_flags_load,
    fb_mode1_load,
    fb_next_idx_cont_load,
    fb_exhaust_res_load,
    fb_exhaust_cur_store,
    fb_oob_next_idx_store,
    fb_oob_local_store,
    final_res_load,
    final_cur_store,
    count,
};

template<class Memory, class Frame>
void advance_prop_zone_iterator(Memory &memory, Frame &frame) {
    using enum Access;
    frame.open_frame_and_init_minus1();
    const std::uint32_t iter = frame.iter_ptr();
    const std::uint32_t init_next = memory.load16(iter_next_check_load, iter + offsetof(ZoneIterator, next_index));
    frame.cmp_next_minus1(init_next);
    memory.store32(local_result_init_store, frame.local(0x00u), frame.ecx_val());
    if (frame.already_exhausted()) {
        const std::uint32_t r = memory.load32(final_res_load, frame.local(0x00u));
        memory.store16(final_cur_store, iter + offsetof(ZoneIterator, current_zone), r);
        frame.finish_no_pops();
        return;
    }

    const std::uint32_t prop_idx = memory.load16(iter_prop_idx_load, iter + offsetof(ZoneIterator, prop_index));
    const std::uint32_t poff = frame.scale_prop_and_save_3();
    const std::uint32_t props_arr = memory.load32(props_array_load, ai_props_array_ptr);
    frame.save_edi();
    const std::uint32_t props_data = memory.load32(props_data_load, props_arr + offsetof(DataArray, data));
    const std::uint32_t ov_handle = memory.load32(
        prop_override_handle_load, poff + props_data + offsetof(PropRecord, override_handle));
    const std::uint32_t prop = frame.add_prop_base_and_cmp_ov(poff, props_data, ov_handle);
    memory.store32(local_prop_ptr_store, frame.local(0x14u), prop);

    // Mode 1: Inline prop override zone list (prop+0x80 != -1).
    if (frame.has_override_handle()) {
        const std::uint32_t ov_cnt = memory.load8(
            prop_override_cnt_check_load, prop + offsetof(PropRecord, override_zone_count));
        if (!frame.override_count_nonneg(ov_cnt)) {
            frame.restore_4();
            const std::uint32_t r = memory.load32(final_res_load, frame.local(0x00u));
            memory.store16(final_cur_store, iter + offsetof(ZoneIterator, current_zone), r);
            frame.finish_no_pops();
            return;
        }

        std::uint32_t cur_prop = prop;
        for (;;) {
            const std::uint32_t idx = memory.load16(ov_next_idx_load, iter + offsetof(ZoneIterator, next_index));
            const std::uint32_t idx_s = frame.sextend_ov_idx(idx);
            const std::uint32_t b_i = memory.load16(
                ov_bsp_entry_load, cur_prop + idx_s * 4u + offsetof(PropRecord, override_first_bsp));
            const std::uint32_t z_i = memory.load16(
                ov_zone_entry_load, cur_prop + idx_s * 4u + offsetof(PropRecord, override_first_zone));
            const std::uint32_t sc = memory.load32(ov_scen_load, scenario_ptr);
            const std::uint32_t bsps = memory.load32(ov_scen_bsps_load, sc + offsetof(ScenarioHeader, structure_bsps));
            const auto [b_off, z_off] = frame.scale_ov_bsp_zone(b_i, z_i);
            const std::uint32_t zones = memory.load32(
                ov_bsp_zones_load, b_off + bsps + offsetof(BspEntry, zones_ptr));
            const std::uint32_t zone_ptr = frame.add_ov_zone_base(z_off, zones);
            cur_prop = memory.load32(ov_prop_ptr_reload, frame.local(0x14u));
            const std::uint32_t next_idx = frame.inc_ov_idx(idx);
            memory.store16(ov_next_idx_inc_store, iter + offsetof(ZoneIterator, next_index), next_idx);
            const std::uint32_t cnt_s = frame.sextend_ov_cnt(
                memory.load8(ov_cnt_cmp_load, cur_prop + offsetof(PropRecord, override_zone_count)));
            if (frame.ov_idx_reached_end(next_idx, cnt_s)) {
                memory.store16(ov_next_idx_end_store, iter + offsetof(ZoneIterator, next_index), invalid_index16);
            }

            bool hit = false;
            const std::uint32_t m2 = memory.load8(ov_mode2_load, iter + offsetof(ZoneIterator, mode_two_flag));
            if (frame.ov_mode2_accept(m2)) {
                hit = true;
            } else {
                const std::uint32_t zfl = memory.load32(ov_zone_flags_load, zone_ptr + offsetof(ZoneRecord, flags));
                const std::uint32_t m1 = memory.load8(ov_mode1_load, iter + offsetof(ZoneIterator, mode_one_flag));
                if (frame.ov_zone_flag_matches(zfl, m1)) {
                    hit = true;
                }
            }

            if (hit) {
                memory.store16(ov_hit_bsp_store, iter + offsetof(ZoneIterator, bsp_index), b_i);
                frame.pop_edi_for_ov_hit();
                memory.store32(ov_hit_local_store, frame.local(0x0cu), frame.ebp_val());
                const std::uint32_t r = memory.load32(ov_hit_local_reload, frame.local(0x0cu));
                frame.pop_3_for_ov_hit();
                memory.store16(ov_hit_cur_store, iter + offsetof(ZoneIterator, current_zone), r);
                frame.finish_ov_hit();
                return;
            }

            const std::uint32_t rem = memory.load16(ov_next_idx_cont_load, iter + offsetof(ZoneIterator, next_index));
            if (!frame.ov_loop_continue(rem)) {
                const std::uint32_t r = memory.load32(ov_exhaust_res_load, frame.local(0x10u));
                frame.restore_4_ov_exhaust();
                memory.store16(ov_exhaust_cur_store, iter + offsetof(ZoneIterator, current_zone), r);
                frame.finish_ov_exhaust();
                return;
            }
        }
    }

    // Mode 2: Squad area-reference list (iter.squad_ptr != nullptr).
    const std::uint32_t squad = memory.load32(sq_ptr_load, iter + offsetof(ZoneIterator, squad_ptr));
    if (frame.has_squad_ptr(squad)) {
        const std::uint32_t trig0 = memory.load8(sq_trig_init_load, prop + offsetof(PropRecord, condition_triggered));
        const std::uint32_t cnt_ptr = frame.select_sq_cnt_ptr(trig0, squad);
        const std::uint32_t cnt0 = memory.load32(sq_cnt_check_load, cnt_ptr);
        frame.cmp_sq_cnt_zero(cnt0);
        memory.store32(sq_cnt_ptr_store, frame.local(0x14u), cnt_ptr);
        if (!frame.sq_cnt_positive()) {
            frame.restore_4();
            const std::uint32_t r = memory.load32(final_res_load, frame.local(0x00u));
            memory.store16(final_cur_store, iter + offsetof(ZoneIterator, current_zone), r);
            frame.finish_no_pops();
            return;
        }

        for (;;) {
            const std::uint32_t trig = memory.load8(sq_trig_loop_load, prop + offsetof(PropRecord, condition_triggered));
            const std::uint32_t areas = frame.sq_use_group_a(trig)
                ? memory.load32(sq_areas_a_load, squad + offsetof(SquadRecord, group_a_ptr))
                : memory.load32(sq_areas_b_load, squad + offsetof(SquadRecord, group_b_ptr));
            frame.sq_clear_ecx_if_group_b();
            const std::uint32_t idx = memory.load16(sq_next_idx_load, iter + offsetof(ZoneIterator, next_index));
            const std::uint32_t area_ptr = frame.compute_area_ptr(areas, idx);
            const std::uint32_t cp = memory.load32(sq_cnt_ptr_reload, frame.local(0x14u));
            const std::uint32_t next_idx = frame.inc_sq_idx(idx);
            memory.store16(sq_next_idx_inc_store, iter + offsetof(ZoneIterator, next_index), next_idx);
            const std::uint32_t cur_cnt = memory.load32(sq_cnt_val_load, cp);
            if (frame.sq_idx_reached_end(next_idx, cur_cnt)) {
                memory.store16(sq_next_idx_end_store, iter + offsetof(ZoneIterator, next_index), invalid_index16);
            }

            const std::uint32_t atype = memory.load8(sq_area_type_load, area_ptr + offsetof(AreaRef, type));
            const std::uint32_t mask = frame.shift_area_type_bit(atype);
            const std::uint32_t af = frame.sextend_area_flags(
                memory.load16(sq_area_flags_load, iter + offsetof(ZoneIterator, area_flags)));
            if (frame.sq_area_flag_matches(af, mask)) {
                const std::uint32_t b_i = memory.load16(sq_area_bsp_load, area_ptr + offsetof(AreaRef, bsp_index));
                if (frame.sq_bsp_nonneg(b_i)) {
                    const std::uint32_t sc = memory.load32(sq_scen_load, scenario_ptr);
                    const std::uint32_t b_cnt = memory.load32(
                        sq_scen_bsp_cnt_load, sc + offsetof(ScenarioHeader, structure_bsp_count));
                    if (frame.sq_bsp_in_bounds(b_i, b_cnt)) {
                        const std::uint32_t b_off = frame.scale_sq_bsp(b_i);
                        const std::uint32_t bsps = memory.load32(
                            sq_scen_bsps_load, sc + offsetof(ScenarioHeader, structure_bsps));
                        const std::uint32_t bsp_ptr = frame.add_sq_bsp_base(b_off, bsps);
                        const std::uint32_t z_i = memory.load16(
                            sq_area_zone_load, area_ptr + offsetof(AreaRef, zone_index));
                        if (frame.sq_zone_nonneg(z_i)) {
                            const std::uint32_t z_cnt = memory.load32(
                                sq_bsp_zone_cnt_load, bsp_ptr + offsetof(BspEntry, zone_count));
                            if (frame.sq_zone_in_bounds(z_i, z_cnt)) {
                                const std::uint32_t m2 = memory.load8(
                                    sq_mode2_load, iter + offsetof(ZoneIterator, mode_two_flag));
                                bool hit = frame.sq_mode2_accept(m2);
                                if (!hit) {
                                    const std::uint32_t zones = memory.load32(
                                        sq_bsp_zones_load, bsp_ptr + offsetof(BspEntry, zones_ptr));
                                    const std::uint32_t z_off = frame.scale_sq_zone();
                                    const std::uint32_t zfl = memory.load32(
                                        sq_zone_flags_load, z_off + zones + offsetof(ZoneRecord, flags));
                                    const std::uint32_t m1 = memory.load8(
                                        sq_mode1_load, iter + offsetof(ZoneIterator, mode_one_flag));
                                    hit = frame.sq_zone_flag_matches(zfl, m1);
                                }
                                if (hit) {
                                    memory.store16(sq_hit_bsp_store, iter + offsetof(ZoneIterator, bsp_index), b_i);
                                    memory.store32(shared_hit_local_store, frame.local(0x10u), frame.edi_val());
                                    const std::uint32_t r = memory.load32(shared_hit_local_reload, frame.local(0x10u));
                                    frame.restore_4_shared_hit();
                                    memory.store16(shared_hit_cur_store, iter + offsetof(ZoneIterator, current_zone), r);
                                    frame.finish_shared_hit();
                                    return;
                                }
                            }
                        }
                    }
                }
            }

            const std::uint32_t rem = memory.load16(sq_next_idx_cont_load, iter + offsetof(ZoneIterator, next_index));
            if (!frame.sq_loop_continue(rem)) {
                const std::uint32_t r = memory.load32(sq_exhaust_res_load, frame.local(0x10u));
                frame.restore_4_sq_exhaust();
                memory.store16(sq_exhaust_cur_store, iter + offsetof(ZoneIterator, current_zone), r);
                frame.finish_sq_exhaust();
                return;
            }
        }
    }

    // Mode 3: Fallback scan across all zones of iter.bsp_index.
    const std::uint32_t fb_bsp = memory.load16(fb_iter_bsp_load, iter + offsetof(ZoneIterator, bsp_index));
    const std::uint32_t sc = memory.load32(fb_scen_load, scenario_ptr);
    const std::uint32_t b_off = frame.scale_fb_bsp(fb_bsp);
    for (;;) {
        const std::uint32_t bsps = memory.load32(fb_scen_bsps_load, sc + offsetof(ScenarioHeader, structure_bsps));
        const std::uint32_t z_i = memory.load16(fb_next_idx_load, iter + offsetof(ZoneIterator, next_index));
        const std::uint32_t bsp_ptr = frame.add_fb_bsp_base(bsps, b_off);
        if (!frame.fb_zone_nonneg(z_i)) {
            memory.store16(fb_oob_next_idx_store, iter + offsetof(ZoneIterator, next_index), frame.ecx_val());
            memory.store32(fb_oob_local_store, frame.local(0x10u), frame.ecx_val());
            frame.restore_4();
            const std::uint32_t r = memory.load32(final_res_load, frame.local(0x00u));
            memory.store16(final_cur_store, iter + offsetof(ZoneIterator, current_zone), r);
            frame.finish_no_pops();
            return;
        }
        const std::uint32_t z_cnt = memory.load32(fb_bsp_zone_cnt_load, bsp_ptr + offsetof(BspEntry, zone_count));
        if (!frame.fb_zone_lt_count(z_i, z_cnt)) {
            frame.set_ecx_minus1_fb_oob();
            memory.store16(fb_oob_next_idx_store, iter + offsetof(ZoneIterator, next_index), frame.ecx_val());
            memory.store32(fb_oob_local_store, frame.local(0x10u), frame.ecx_val());
            frame.restore_4();
            const std::uint32_t r = memory.load32(final_res_load, frame.local(0x00u));
            memory.store16(final_cur_store, iter + offsetof(ZoneIterator, current_zone), r);
            frame.finish_no_pops();
            return;
        }

        const std::uint32_t zones = memory.load32(fb_bsp_zones_load, bsp_ptr + offsetof(BspEntry, zones_ptr));
        const auto [zone_ptr, next_i] = frame.compute_fb_zone_and_next(zones, z_i);
        memory.store16(fb_next_idx_inc_store, iter + offsetof(ZoneIterator, next_index), next_i);
        const std::uint32_t next_s = frame.sextend_fb_next_and_save_zone(next_i, zone_ptr);
        const std::uint32_t bsps2 = memory.load32(fb_scen_bsps_reload, sc + offsetof(ScenarioHeader, structure_bsps));
        const std::uint32_t z_cnt2 = memory.load32(
            fb_bsp_zone_cnt_cmp_load, bsps2 + b_off + offsetof(BspEntry, zone_count));
        if (frame.fb_next_reached_end(next_s, z_cnt2)) {
            memory.store16(fb_next_idx_end_store, iter + offsetof(ZoneIterator, next_index), invalid_index16);
        }

        const std::uint32_t m2 = memory.load8(fb_mode2_load, iter + offsetof(ZoneIterator, mode_two_flag));
        bool hit = frame.fb_mode2_accept(m2);
        if (!hit) {
            const std::uint32_t zfl = memory.load32(fb_zone_flags_load, zone_ptr + offsetof(ZoneRecord, flags));
            const std::uint32_t m1 = memory.load8(fb_mode1_load, iter + offsetof(ZoneIterator, mode_one_flag));
            hit = frame.fb_zone_flag_matches(zfl, m1);
        }
        if (hit) {
            memory.store32(shared_hit_local_store, frame.local(0x10u), frame.edi_val());
            const std::uint32_t r = memory.load32(shared_hit_local_reload, frame.local(0x10u));
            frame.restore_4_shared_hit();
            memory.store16(shared_hit_cur_store, iter + offsetof(ZoneIterator, current_zone), r);
            frame.finish_shared_hit();
            return;
        }

        const std::uint32_t rem = memory.load16(fb_next_idx_cont_load, iter + offsetof(ZoneIterator, next_index));
        if (!frame.fb_loop_continue(rem)) {
            const std::uint32_t r = memory.load32(fb_exhaust_res_load, frame.local(0x10u));
            frame.restore_4_fb_exhaust();
            memory.store16(fb_exhaust_cur_store, iter + offsetof(ZoneIterator, current_zone), r);
            frame.finish_fb_exhaust();
            return;
        }
        frame.fb_reset_ecx_minus1();
    }
}

} // namespace halo2::native_ai_prop_zone_iter_next
