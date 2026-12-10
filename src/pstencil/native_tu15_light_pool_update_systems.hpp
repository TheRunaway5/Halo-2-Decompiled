#pragma once
// Native TU1.5 dynamic light pool frame updater, entered at C3430
// (native_light_update_tu15_generated.cpp): iterates every active dynamic
// light in [0x4ECBDC] (stride 0x110), updates each via C2CB0, detaches lights
// whose attached object (+0x4C/+0x58) has object-header flag bit 2 set
// (optionally removing from cluster list 0x4ECBE0 via 1D30F0 and clearing
// flag 0x08, then calling C4D30), expires timed lights (flag 0x10) when
// (current_tick - creation_tick) > tick_rate * tag_duration (+0xB0) via C5290,
// and advances through the active bitmask.
//
//   light_pool_update::update   C3430() -> void
#include "physics/runtime/native_tu15_object_tick_systems.hpp"
#include <cstddef>
#include <cstdint>

namespace halo2::native_light_pool_update {
using native_object_update::at;
using native_object_update::widen16;

inline constexpr std::uint32_t game_time_globals_addr = 0x51df54u;
inline constexpr std::uint32_t light_data_array_global = 0x4ecbdcu;
inline constexpr std::uint32_t light_cluster_ref_global = 0x4ecbe0u;
inline constexpr std::uint32_t object_headers_global = 0x4ecbd0u;
inline constexpr std::uint32_t tag_instances_global = 0x4f0414u;
inline constexpr std::uint32_t tag_instance_def_offset = 0x8u;
inline constexpr std::uint32_t object_header_flags_offset = 0x2u;
inline constexpr std::uint32_t light_entry_stride = 0x110u;
inline constexpr std::uint32_t invalid_datum = 0xffffffffu;
inline constexpr std::uint32_t stack_frame_bytes = 0xcu;

inline constexpr std::uint32_t datum_first_target = 0x16ea60u;
inline constexpr std::uint32_t light_update_target = 0xc2cb0u;
inline constexpr std::uint32_t cluster_unlink_target = 0x1d30f0u;
inline constexpr std::uint32_t light_detach_target = 0xc4d30u;
inline constexpr std::uint32_t light_expire_target = 0xc5290u;

inline constexpr std::uint8_t light_flag_in_cluster = 0x02u;
inline constexpr std::uint8_t light_flag_attached = 0x08u;
inline constexpr std::uint8_t light_flag_clear_attached_mask = 0xf7u;
inline constexpr std::uint8_t light_flag_timed = 0x10u;

struct GameTimeGlobalsLayout {
    std::uint8_t pad0[0x2u];
    std::int16_t ticks_per_second;
    std::uint8_t pad1[0x4u];
    std::uint32_t current_tick;
};
static_assert(offsetof(GameTimeGlobalsLayout, ticks_per_second) == 0x2u);
static_assert(offsetof(GameTimeGlobalsLayout, current_tick) == 0x8u);

struct DatumArrayLayout {
    std::uint8_t pad0[0x24u];
    std::uint32_t datum_size;
    std::uint8_t pad1[0x10u];
    std::uint32_t max_count;
    std::uint8_t pad2[0x8u];
    std::uint32_t data_base;
    std::uint32_t active_bitmask_ptr;
};
static_assert(offsetof(DatumArrayLayout, datum_size) == 0x24u);
static_assert(offsetof(DatumArrayLayout, max_count) == 0x38u);
static_assert(offsetof(DatumArrayLayout, data_base) == 0x44u);
static_assert(offsetof(DatumArrayLayout, active_bitmask_ptr) == 0x48u);

struct LightDatumLayout {
    std::int16_t salt;
    std::uint8_t flags;
    std::uint8_t pad0;
    std::uint32_t tag_datum;
    std::uint8_t pad1[0x8u];
    std::uint32_t cluster_link_anchor;
    std::uint32_t creation_tick;
    std::uint8_t pad2[0x34u];
    std::uint32_t primary_object_datum;
    std::uint8_t pad3[0x8u];
    std::uint32_t secondary_object_datum;
};
static_assert(offsetof(LightDatumLayout, salt) == 0x0u);
static_assert(offsetof(LightDatumLayout, flags) == 0x2u);
static_assert(offsetof(LightDatumLayout, tag_datum) == 0x4u);
static_assert(offsetof(LightDatumLayout, cluster_link_anchor) == 0x10u);
static_assert(offsetof(LightDatumLayout, creation_tick) == 0x14u);
static_assert(offsetof(LightDatumLayout, primary_object_datum) == 0x4cu);
static_assert(offsetof(LightDatumLayout, secondary_object_datum) == 0x58u);

struct LightTagDefinitionLayout {
    std::uint8_t pad0[0xb0u];
    std::uint32_t duration_seconds_bits;
};
static_assert(offsetof(LightTagDefinitionLayout, duration_seconds_bits) == 0xb0u);

namespace light_pool_update {
enum class Access {
    game_time_init,
    current_tick_init,
    light_array_init,
    save_current_tick,
    first_datum_size,
    first_data_base,
    first_salt,
    light_array_loop,
    loop_data_base,
    tag_instances_ptr,
    light_tag_datum,
    light_tag_def_ptr,
    save_slot_idx,
    save_tag_def_ptr,
    attach_flags_test,
    primary_object_datum,
    secondary_object_datum,
    object_headers_ptr,
    object_headers_data,
    object_header_flags,
    light_array_detach,
    detach_data_base,
    detach_flags_load,
    detach_flags_rmw_read,
    detach_flags_rmw_write,
    reload_slot_idx,
    timed_flags_test,
    creation_tick,
    reload_current_tick,
    game_time_expire,
    ticks_per_second,
    reload_tag_def_ptr,
    tag_duration_bits,
    light_array_iter,
    iter_max_count,
    iter_bitmask_ptr,
    iter_bitmask_word,
    next_datum_size,
    next_data_base,
    next_salt,
};

template<class Memory, class Frame>
void update(Memory &memory, Frame &frame) {
    using enum Access;
    frame.open_frame();
    const std::uint32_t time_globals = memory.load32(game_time_init, game_time_globals_addr);
    const std::uint32_t current_tick = memory.load32(current_tick_init, at(time_globals, offsetof(GameTimeGlobalsLayout, current_tick)));
    frame.push_ebx_esi();
    std::uint32_t light_array = memory.load32(light_array_init, light_data_array_global);
    memory.store32(save_current_tick, frame.tick_slot_init(), current_tick);

    const std::uint32_t first_idx = frame.find_first_slot(light_array);
    std::uint32_t datum = frame.init_datum_invalid();
    if (frame.is_valid_index(first_idx)) {
        frame.mark_first_slot_found();
        const std::uint32_t dsize = memory.load32(first_datum_size, at(light_array, offsetof(DatumArrayLayout, datum_size)));
        const std::uint32_t dbase = memory.load32(first_data_base, at(light_array, offsetof(DatumArrayLayout, data_base)));
        const std::uint32_t elem_off = frame.mul_first_slot(dsize, first_idx);
        const std::uint32_t salt = widen16(memory.load16(first_salt, elem_off + dbase));
        datum = frame.pack_first_datum(salt, first_idx);
    } else {
        frame.mark_first_slot_none();
    }

    if (frame.is_invalid_datum(datum)) {
        frame.mark_first_datum_invalid();
        frame.epilogue_no_loop();
        return;
    }

    frame.push_ebp_edi();
    bool first_iter = true;
    for (;;) {
        if (!first_iter) {
            light_array = memory.load32(light_array_loop, light_data_array_global);
        }
        first_iter = false;

        const std::uint32_t data_base = memory.load32(loop_data_base, at(light_array, offsetof(DatumArrayLayout, data_base)));
        const std::uint32_t instances = memory.load32(tag_instances_ptr, tag_instances_global);
        const std::uint32_t slot_idx = frame.extract_slot_index(datum);
        const std::uint32_t slot_off = frame.mul_light_stride(slot_idx);
        const std::uint32_t tag_datum = memory.load32(light_tag_datum, data_base + slot_off + offsetof(LightDatumLayout, tag_datum));
        const std::uint32_t light_ptr = frame.advance_light_ptr(data_base, slot_off);
        const std::uint32_t tag_off = frame.light_tag_offset(tag_datum);
        const std::uint32_t tag_def = memory.load32(light_tag_def_ptr, tag_off + instances + tag_instance_def_offset);

        frame.push_light_datum_for_update(datum);
        memory.store32(save_slot_idx, frame.saved_slot_push_addr(), slot_idx);
        memory.store32(save_tag_def_ptr, frame.saved_tag_push_addr(), tag_def);
        frame.call_light_update();

        std::uint32_t cur_slot_idx = slot_idx;
        const std::uint32_t attach_flags = memory.load8(attach_flags_test, at(light_ptr, offsetof(LightDatumLayout, flags)));
        if (frame.test_attach_flag(attach_flags)) {
            std::uint32_t obj_datum = memory.load32(primary_object_datum, at(light_ptr, offsetof(LightDatumLayout, primary_object_datum)));
            bool have_obj = !frame.is_invalid_datum(obj_datum);
            if (have_obj) {
                frame.mark_attach_primary_valid();
            } else {
                obj_datum = memory.load32(secondary_object_datum, at(light_ptr, offsetof(LightDatumLayout, secondary_object_datum)));
                have_obj = !frame.is_invalid_datum(obj_datum);
                if (have_obj) {
                    frame.mark_attach_secondary_valid();
                } else {
                    frame.mark_attach_both_none();
                }
            }
            if (have_obj) {
                const std::uint32_t obj_slot = frame.object_header_slot(obj_datum);
                const std::uint32_t obj_headers = memory.load32(object_headers_ptr, object_headers_global);
                const std::uint32_t obj_data = memory.load32(object_headers_data, at(obj_headers, offsetof(DatumArrayLayout, data_base)));
                const std::uint32_t obj_flags = memory.load8(object_header_flags, obj_data + obj_slot + object_header_flags_offset);
                if (frame.test_object_detached(obj_flags)) {
                    const std::uint32_t arr2 = memory.load32(light_array_detach, light_data_array_global);
                    const std::uint32_t base2 = memory.load32(detach_data_base, at(arr2, offsetof(DatumArrayLayout, data_base)));
                    const std::uint32_t lflags = memory.load8(detach_flags_load, base2 + slot_off + offsetof(LightDatumLayout, flags));
                    const std::uint32_t light_ptr2 = frame.advance_detach_ptr(base2, slot_off);
                    if (frame.test_cluster_flag(lflags)) {
                        frame.mark_detach_with_cluster();
                        frame.call_cluster_unlink(at(light_ptr2, offsetof(LightDatumLayout, cluster_link_anchor)), datum);
                        const std::uint32_t old_f = memory.load8(detach_flags_rmw_read, at(light_ptr2, offsetof(LightDatumLayout, flags)));
                        const std::uint32_t new_f = frame.clear_attach_bit(old_f);
                        memory.store8(detach_flags_rmw_write, at(light_ptr2, offsetof(LightDatumLayout, flags)), new_f);
                    } else {
                        frame.mark_detach_without_cluster();
                    }
                    frame.call_light_detach(datum);
                    cur_slot_idx = memory.load32(reload_slot_idx, frame.saved_slot_loop_addr());
                } else {
                    frame.mark_attach_obj_visible();
                }
            }
        } else {
            frame.mark_attach_flag_clear();
        }

        const std::uint32_t timed_flags = memory.load8(timed_flags_test, at(light_ptr, offsetof(LightDatumLayout, flags)));
        if (frame.test_timed_flag(timed_flags)) {
            const std::uint32_t created = memory.load32(creation_tick, at(light_ptr, offsetof(LightDatumLayout, creation_tick)));
            const std::uint32_t now = memory.load32(reload_current_tick, frame.saved_tick_loop_addr());
            const std::uint32_t tg = memory.load32(game_time_expire, game_time_globals_addr);
            const std::uint32_t elapsed = frame.sub_elapsed_ticks(now, created);
            const std::uint32_t tps = widen16(memory.load16(ticks_per_second, at(tg, offsetof(GameTimeGlobalsLayout, ticks_per_second))));
            frame.convert_elapsed_to_xmm0(elapsed);
            const std::uint32_t reloaded_tag = memory.load32(reload_tag_def_ptr, frame.saved_tag_loop_addr());
            frame.convert_tps_to_xmm1(tps);
            const std::uint32_t dur_bits = memory.load32(tag_duration_bits, at(reloaded_tag, offsetof(LightTagDefinitionLayout, duration_seconds_bits)));
            if (frame.is_expired(dur_bits)) {
                frame.mark_timed_expired();
                frame.call_light_expire(datum);
            } else {
                frame.mark_timed_not_expired();
            }
        } else {
            frame.mark_timed_flag_clear();
        }

        std::uint32_t scan_idx;
        if (frame.is_invalid_datum(datum)) {
            frame.mark_datum_none_reset();
            scan_idx = frame.zero_scan_index();
        } else {
            scan_idx = frame.next_scan_index(cur_slot_idx);
        }

        const std::uint32_t iter_arr = memory.load32(light_array_iter, light_data_array_global);
        std::uint32_t found_slot = frame.init_next_slot_invalid();
        if (frame.test_scan_non_negative(scan_idx)) {
            const std::uint32_t max_cnt = memory.load32(iter_max_count, at(iter_arr, offsetof(DatumArrayLayout, max_count)));
            if (frame.cmp_scan_lt_max(scan_idx, max_cnt)) {
                const std::uint32_t bitmask = memory.load32(iter_bitmask_ptr, at(iter_arr, offsetof(DatumArrayLayout, active_bitmask_ptr)));
                for (;;) {
                    const std::uint32_t word_off = frame.prepare_bitmask_probe(scan_idx);
                    const std::uint32_t word = memory.load32(iter_bitmask_word, bitmask + word_off);
                    if (frame.test_bitmask_word(word)) {
                        frame.mark_iter_scan_hit();
                        found_slot = frame.accept_found_slot(scan_idx);
                        break;
                    }
                    frame.mark_iter_scan_skip();
                    scan_idx = frame.inc_scan_index(scan_idx);
                    if (!frame.cmp_scan_lt_max(scan_idx, max_cnt)) {
                        frame.mark_iter_scan_exhausted();
                        break;
                    }
                }
            } else {
                frame.mark_iter_at_limit();
            }
        } else {
            frame.mark_iter_start_negative();
        }

        std::uint32_t next_datum = frame.init_next_datum_invalid();
        if (frame.is_valid_index(found_slot)) {
            const std::uint32_t dsize = memory.load32(next_datum_size, at(iter_arr, offsetof(DatumArrayLayout, datum_size)));
            const std::uint32_t dbase = memory.load32(next_data_base, at(iter_arr, offsetof(DatumArrayLayout, data_base)));
            const std::uint32_t elem_off = frame.mul_next_slot(dsize, found_slot);
            const std::uint32_t salt = widen16(memory.load16(next_salt, elem_off + dbase));
            next_datum = frame.pack_next_datum(salt, found_slot);
        }

        datum = frame.commit_next_datum(next_datum);
        if (frame.should_exit_loop()) {
            frame.mark_iter_done();
            break;
        }
        frame.mark_iter_continue();
    }

    frame.epilogue_after_loop();
}
} // namespace light_pool_update
} // namespace halo2::native_light_pool_update
