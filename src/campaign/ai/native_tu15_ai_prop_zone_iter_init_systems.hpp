#pragma once
// Native TU1.5 AI prop zone-iterator initializer (20D180).
// Pure systems logic: resolves a prop's squad chain (following squad redirect
// links when squad.flags bit 5 is set), populates a ZoneIterator struct
// (prop_index, current_zone=-1, next_index, bsp_index, area_flags, filter
// bytes, squad_ptr), checks squad area list for type-2 entries when area_flags
// has bit 2 set and bit 0 clear, or falls back to scenario BSP zones when no
// squad is bound.
#include <cstddef>
#include <cstdint>

namespace halo2::native_ai_prop_zone_iter_init {

inline constexpr std::uint32_t ai_props_array_ptr = 0x52be7cu;
inline constexpr std::uint32_t scenario_ptr = 0x4ecc20u;

inline constexpr std::uint32_t prop_stride = 0x98u;
inline constexpr std::uint32_t squad_stride = 0x7cu;
inline constexpr std::uint32_t squad_def_stride = 0x74u;
inline constexpr std::uint32_t bsp_entry_stride = 0x38u;
inline constexpr std::uint32_t invalid_handle = 0xffffffffu;
inline constexpr std::uint8_t squad_redirect_bit = 0x20u;
inline constexpr std::uint8_t area_flag_bit2 = 0x04u;
inline constexpr std::uint8_t area_flag_bit0 = 0x01u;
inline constexpr std::uint16_t area_ref_type_two = 2u;

struct DataArray {
    std::byte pad0[0x44];
    std::uint32_t data;
};
static_assert(offsetof(DataArray, data) == 0x44u);

struct ScenarioHeader {
    std::byte pad0[0x164];
    std::uint32_t squad_defs;
    std::byte pad168[0x04];
    std::uint32_t structure_bsps;
    std::byte pad170[0xd4];
    std::uint32_t squads;
};
static_assert(offsetof(ScenarioHeader, squad_defs) == 0x164u);
static_assert(offsetof(ScenarioHeader, structure_bsps) == 0x16cu);
static_assert(offsetof(ScenarioHeader, squads) == 0x244u);

struct PropRecord {
    std::byte pad0[0x2a];
    std::int16_t squad_index;
    std::byte pad2c[0x34];
    std::uint8_t condition_triggered;
    std::byte pad61[0x37];
};
static_assert(offsetof(PropRecord, squad_index) == 0x2au);
static_assert(offsetof(PropRecord, condition_triggered) == 0x60u);
static_assert(sizeof(PropRecord) == prop_stride);

struct SquadRecord {
    std::byte pad0[0x24];
    std::uint8_t flags;
    std::byte pad25[0x29];
    std::uint16_t redirect_prop;
    std::byte pad50[0x04];
    std::int32_t group_a_count;
    std::uint32_t group_a_ptr;
    std::int32_t group_b_count;
    std::uint32_t group_b_ptr;
    std::byte pad64[0x18];
};
static_assert(offsetof(SquadRecord, flags) == 0x24u);
static_assert(offsetof(SquadRecord, redirect_prop) == 0x4eu);
static_assert(offsetof(SquadRecord, group_a_count) == 0x54u);
static_assert(offsetof(SquadRecord, group_a_ptr) == 0x58u);
static_assert(offsetof(SquadRecord, group_b_count) == 0x5cu);
static_assert(offsetof(SquadRecord, group_b_ptr) == 0x60u);
static_assert(sizeof(SquadRecord) == squad_stride);

struct SquadDefRecord {
    std::byte pad0[0x38];
    std::uint16_t bsp_index;
    std::byte pad3a[0x3a];
};
static_assert(offsetof(SquadDefRecord, bsp_index) == 0x38u);
static_assert(sizeof(SquadDefRecord) == squad_def_stride);

struct BspEntry {
    std::byte pad0[0x30];
    std::int32_t zone_count;
    std::byte pad34[0x04];
};
static_assert(offsetof(BspEntry, zone_count) == 0x30u);
static_assert(sizeof(BspEntry) == bsp_entry_stride);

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
static_assert(offsetof(ZoneIterator, reserved_b) == 0x0bu);
static_assert(offsetof(ZoneIterator, mode_two_flag) == 0x0cu);
static_assert(offsetof(ZoneIterator, squad_ptr) == 0x10u);

enum class Access : unsigned {
    invalid_next_idx_store,
    props_array_load,
    props_data_load,
    prop_squad_idx_load,
    scenario_chain_load,
    scenario_squads_load,
    squad_flags_load,
    squad_redirect_load,
    iter_squad_ptr_store,
    iter_cur_zone_store,
    iter_next_idx_init_store,
    iter_prop_idx_store,
    arg_area_flags_byte_load,
    iter_bsp_invalid_store,
    prop_triggered_load,
    squad_area_count_load,
    squad_areas_a_ptr_load,
    squad_areas_b_ptr_load,
    area_ref_type_load,
    arg_area_flags_or_read,
    arg_area_flags_or_write,
    scenario_nosquad_load,
    scenario_sqdefs_load,
    sqdef_bsp_load,
    iter_bsp_sqdef_store,
    sqdef_bsp_cmp_load,
    iter_next_idx_invalid_store,
    scenario_bsps_load,
    iter_bsp_reload,
    bsp_zone_count_load,
    iter_next_idx_bsp_store,
    arg_area_flags_word_load,
    iter_area_flags_store,
    arg_mode_word_load,
    iter_res_b_store,
    iter_mode1_init_store,
    iter_mode2_init_store,
    iter_mode2_set_store,
    iter_mode1_set_store,
    count,
};

template<class Memory, class Frame>
void init_prop_zone_iterator(Memory &memory, Frame &frame) {
    using enum Access;
    const std::uint32_t iter = frame.iter_ptr();
    if (!frame.save_ebx_and_validate_prop()) {
        memory.store16(invalid_next_idx_store, iter + offsetof(ZoneIterator, next_index), frame.bx_word());
        frame.finish_invalid();
        return;
    }

    const std::uint32_t props_arr = memory.load32(props_array_load, ai_props_array_ptr);
    frame.save_ebp();
    const std::uint32_t props_data = memory.load32(props_data_load, props_arr + offsetof(DataArray, data));
    frame.save_edi();

    std::uint32_t prop_idx = frame.dx_word();
    std::uint32_t prop_ptr = 0u;
    std::uint32_t squad_ptr = 0u;
    for (;;) {
        const std::uint32_t poff = frame.scale_prop_idx(prop_idx);
        const std::uint32_t sq_idx = memory.load16(
            prop_squad_idx_load, poff + props_data + offsetof(PropRecord, squad_index));
        prop_ptr = frame.add_prop_base(poff, props_data);
        if (!frame.prop_has_squad(sq_idx)) {
            squad_ptr = frame.zero_eax();
            break;
        }
        const std::uint32_t sc = memory.load32(scenario_chain_load, scenario_ptr);
        const std::uint32_t sq_off = frame.sextend_and_scale_squad(sq_idx);
        const std::uint32_t squads = memory.load32(scenario_squads_load, sc + offsetof(ScenarioHeader, squads));
        squad_ptr = frame.add_squad_base(sq_off, squads);
        if (!frame.squad_nonnull()) break;
        const std::uint32_t sfl = memory.load8(squad_flags_load, squad_ptr + offsetof(SquadRecord, flags));
        if (!frame.squad_has_redirect(sfl)) break;
        frame.zero_edi();
        const std::uint32_t redir = memory.load16(
            squad_redirect_load, squad_ptr + offsetof(SquadRecord, redirect_prop));
        if (!frame.redirect_valid(redir)) break;
        prop_idx = frame.follow_redirect(redir);
    }

    frame.test_squad_ptr(squad_ptr);
    memory.store32(iter_squad_ptr_store, iter + offsetof(ZoneIterator, squad_ptr), squad_ptr);
    memory.store16(iter_cur_zone_store, iter + offsetof(ZoneIterator, current_zone), frame.bx_word());
    memory.store16(iter_next_idx_init_store, iter + offsetof(ZoneIterator, next_index), 0u);
    memory.store16(iter_prop_idx_store, iter + offsetof(ZoneIterator, prop_index), prop_idx);

    if (frame.has_resolved_squad()) {
        const std::uint32_t af = memory.load8(arg_area_flags_byte_load, frame.local(0x10u));
        frame.test_area_flag2(af);
        memory.store16(iter_bsp_invalid_store, iter + offsetof(ZoneIterator, bsp_index), frame.bx_word());
        if (frame.need_type2_area_scan(af)) {
            const std::uint32_t trig = memory.load8(
                prop_triggered_load, prop_ptr + offsetof(PropRecord, condition_triggered));
            const std::uint32_t cnt_ptr = frame.select_area_count_ptr(trig, squad_ptr);
            const std::uint32_t area_cnt = memory.load32(squad_area_count_load, cnt_ptr);
            bool found_type2 = false;
            if (frame.area_count_positive(area_cnt)) {
                std::uint32_t i = 0u;
                for (;;) {
                    const std::uint32_t i_sext = frame.test_trig_and_sextend_i(trig, i);
                    const std::uint32_t arr_ptr = frame.use_group_a()
                        ? memory.load32(squad_areas_a_ptr_load, squad_ptr + offsetof(SquadRecord, group_a_ptr))
                        : memory.load32(squad_areas_b_ptr_load, squad_ptr + offsetof(SquadRecord, group_b_ptr));
                    const std::uint32_t entry_type = memory.load16(area_ref_type_load, arr_ptr + i_sext * 8u);
                    if (frame.area_type_is_two(entry_type, arr_ptr + i_sext * 8u)) {
                        found_type2 = true;
                        break;
                    }
                    i = frame.inc_area_i(i, area_cnt);
                    if (!frame.area_loop_continue()) break;
                }
            }
            if (!found_type2) {
                const std::uint32_t old_af = memory.load32(arg_area_flags_or_read, frame.local(0x10u));
                memory.store32(arg_area_flags_or_write, frame.local(0x10u), frame.or_area_flag0(old_af));
            }
        }
    } else {
        const std::uint32_t sc = memory.load32(scenario_nosquad_load, scenario_ptr);
        const std::uint32_t sqdefs = memory.load32(scenario_sqdefs_load, sc + offsetof(ScenarioHeader, squad_defs));
        const std::uint32_t sd_off = frame.scale_sqdef(prop_idx);
        const std::uint32_t bsp_i = memory.load16(
            sqdef_bsp_load, sd_off + sqdefs + offsetof(SquadDefRecord, bsp_index));
        const std::uint32_t sqdef = frame.add_sqdef_base(sd_off, sqdefs);
        memory.store16(iter_bsp_sqdef_store, iter + offsetof(ZoneIterator, bsp_index), bsp_i);
        const std::uint32_t bsp_chk = memory.load16(sqdef_bsp_cmp_load, sqdef + offsetof(SquadDefRecord, bsp_index));
        if (!frame.sqdef_bsp_valid(bsp_chk)) {
            memory.store16(iter_next_idx_invalid_store, iter + offsetof(ZoneIterator, next_index), frame.bx_word());
        } else {
            const std::uint32_t bsps = memory.load32(scenario_bsps_load, sc + offsetof(ScenarioHeader, structure_bsps));
            const std::uint32_t b_idx = memory.load16(iter_bsp_reload, iter + offsetof(ZoneIterator, bsp_index));
            const std::uint32_t b_off = frame.scale_bsp(b_idx);
            const std::uint32_t zcnt = memory.load32(
                bsp_zone_count_load, b_off + bsps + offsetof(BspEntry, zone_count));
            memory.store16(iter_next_idx_bsp_store, iter + offsetof(ZoneIterator, next_index),
                frame.compute_next_idx_from_zone_count(zcnt));
        }
    }

    const std::uint32_t final_af = memory.load16(arg_area_flags_word_load, frame.local(0x10u));
    memory.store16(iter_area_flags_store, iter + offsetof(ZoneIterator, area_flags), final_af);
    const std::uint32_t mode = memory.load16(arg_mode_word_load, frame.local(0x14u));
    frame.cmp_mode_two_and_pop_edi(mode);
    memory.store8(iter_res_b_store, iter + offsetof(ZoneIterator, reserved_b), 0u);
    memory.store8(iter_mode1_init_store, iter + offsetof(ZoneIterator, mode_one_flag), 0u);
    memory.store8(iter_mode2_init_store, iter + offsetof(ZoneIterator, mode_two_flag), 0u);
    frame.pop_ebp();
    if (frame.mode_is_two()) {
        memory.store8(iter_mode2_set_store, iter + offsetof(ZoneIterator, mode_two_flag), 1u);
        frame.finish_mode_two();
        return;
    }
    if (frame.mode_is_one(mode)) {
        memory.store8(iter_mode1_set_store, iter + offsetof(ZoneIterator, mode_one_flag), mode & 0xffu);
    }
    frame.finish_common();
}

} // namespace halo2::native_ai_prop_zone_iter_init
