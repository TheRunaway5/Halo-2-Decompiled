#pragma once
// Native TU1.5 AI clump and prop timer decay + root sweeps (20A9E0).
// Pure systems logic: runs four sequential AI data-array passes:
//  1. Decays positive clump timers (+0x1E) by FISTP(tick_rate * [0x46A11C]).
//  2. Decays positive prop timers (+0x64) by FISTP(tick_rate * [0x46A11C]).
//  3. Walks active root clumps (+0x10 == -1) and calls 20ACC0(handle, -1).
//  4. Walks active root props (+0x6C == -1) and calls 20AEA0(slot_index).
#include <cstddef>
#include <cstdint>

namespace halo2::native_ai_clump_prop_timers {

inline constexpr std::uint32_t ai_globals_ptr = 0x5020a8u;
inline constexpr std::uint32_t ai_clumps_array_ptr = 0x52be80u;
inline constexpr std::uint32_t ai_props_array_ptr = 0x52be7cu;
inline constexpr std::uint32_t game_time_globals_ptr = 0x51df54u;
inline constexpr std::uint32_t decay_scale_const_addr = 0x46a11cu;

inline constexpr std::uint32_t frame_size = 0x30u;
inline constexpr std::uint32_t invalid_handle = 0xffffffffu;

struct AiGlobals {
    std::byte pad0[0x01];
    std::uint8_t enabled;
};
static_assert(offsetof(AiGlobals, enabled) == 0x01u);

struct DataArray {
    std::byte pad0[0x20];
    std::uint32_t maximum_count;
    std::uint32_t element_size;
    std::byte pad28[0x10];
    std::uint32_t count;
    std::byte pad3c[0x08];
    std::uint32_t data;
    std::uint32_t active_bits;
};
static_assert(offsetof(DataArray, maximum_count) == 0x20u);
static_assert(offsetof(DataArray, element_size) == 0x24u);
static_assert(offsetof(DataArray, count) == 0x38u);
static_assert(offsetof(DataArray, data) == 0x44u);
static_assert(offsetof(DataArray, active_bits) == 0x48u);

struct ClumpRecord {
    std::uint16_t salt;
    std::byte pad2[0x0e];
    std::uint32_t owner_handle;
    std::byte pad14[0x0a];
    std::int16_t timer;
};
static_assert(offsetof(ClumpRecord, salt) == 0x00u);
static_assert(offsetof(ClumpRecord, owner_handle) == 0x10u);
static_assert(offsetof(ClumpRecord, timer) == 0x1eu);

struct PropRecord {
    std::uint16_t salt;
    std::byte pad2[0x62];
    std::int16_t timer;
    std::byte pad66[0x06];
    std::uint32_t clump_handle;
};
static_assert(offsetof(PropRecord, salt) == 0x00u);
static_assert(offsetof(PropRecord, timer) == 0x64u);
static_assert(offsetof(PropRecord, clump_handle) == 0x6cu);

struct GameTimeGlobals {
    std::byte pad0[0x02];
    std::int16_t tick_rate;
};
static_assert(offsetof(GameTimeGlobals, tick_rate) == 0x02u);

enum class Access : unsigned {
    // Pass 1: Clump timer decay
    p1_globals_init,
    p1_enabled_init,
    p1_clumps_ptr_init,
    p1_clumps_local_store,
    p1_uninit_idx_load,
    p1_uninit_clumps_load,
    p1_decay_scale_load,
    p1_globals_loop,
    p1_enabled_loop,
    p1_count_load,
    p1_bits_ptr_load,
    p1_bits_word_load,
    p1_max_count_load,
    p1_stride_load,
    p1_data_load,
    p1_timer_cmp_load,
    p1_gametime_ptr,
    p1_tick_rate_load,
    p1_scaled_f32_store,
    p1_scaled_fld_load,
    p1_delta_i32_store,
    p1_delta_i16_load,
    p1_timer_read,
    p1_timer_write,
    // Pass 2: Prop timer decay
    p2_globals_init,
    p2_enabled_init,
    p2_props_ptr_init,
    p2_props_local_store,
    p2_idx_init_store,
    p2_globals_loop,
    p2_enabled_loop,
    p2_idx_load,
    p2_props_local_scan,
    p2_count_load,
    p2_bits_ptr_load,
    p2_bits_word_load,
    p2_clumps_restore_exh,
    p2_props_local_exh,
    p2_max_count_load,
    p2_idx_exh_store,
    p2_props_local_found,
    p2_stride_load,
    p2_data_load,
    p2_clumps_restore_found,
    p2_idx_found_store,
    p2_timer_cmp_load,
    p2_gametime_ptr,
    p2_tick_rate_load,
    p2_scaled_f32_store,
    p2_scaled_fld_load,
    p2_delta_i32_store,
    p2_delta_i16_load,
    p2_timer_read,
    p2_timer_write,
    // Pass 3: Root clumps -> 20ACC0
    p3_globals_init,
    p3_enabled_init,
    p3_clumps_ptr_init,
    p3_globals_loop,
    p3_enabled_loop,
    p3_count_load,
    p3_bits_ptr_load,
    p3_bits_word_load,
    p3_max_count_load,
    p3_stride_load,
    p3_data_load,
    p3_salt_load,
    p3_owner_load,
    // Pass 4: Root props -> 20AEA0
    p4_globals_init,
    p4_enabled_init,
    p4_props_ptr_init,
    p4_props_local_store,
    p4_idx_init_store,
    p4_globals_loop,
    p4_enabled_loop,
    p4_idx_load,
    p4_props_local_scan,
    p4_count_load,
    p4_bits_ptr_load,
    p4_bits_word_load,
    p4_props_local_exh,
    p4_max_count_load,
    p4_idx_exh_store,
    p4_props_local_found,
    p4_stride_load,
    p4_data_load,
    p4_salt_load,
    p4_idx_found_store,
    p4_clump_handle_load,
    count,
};

template<class Memory, class Frame>
void update_clump_and_prop_timers(Memory &memory, Frame &frame) {
    using enum Access;
    // Pass 1: Clump timer decay
    const std::uint32_t g1 = memory.load32(p1_globals_init, ai_globals_ptr);
    const std::uint32_t e1 = memory.load8(p1_enabled_init, g1 + offsetof(AiGlobals, enabled));
    frame.open_frame_and_save_regs(e1);
    std::uint32_t clumps_arr = 0u;
    if (frame.init_enabled()) {
        clumps_arr = memory.load32(p1_clumps_ptr_init, ai_clumps_array_ptr);
        memory.store32(p1_clumps_local_store, frame.local(0x30u), clumps_arr);
        frame.init_ebx_minus_one();
    } else {
        (void)memory.load32(p1_uninit_idx_load, frame.local(0x38u));
        clumps_arr = memory.load32(p1_uninit_clumps_load, frame.local(0x30u));
    }
    (void)memory.load32(p1_decay_scale_load, decay_scale_const_addr);

    for (;;) {
        const std::uint32_t g = memory.load32(p1_globals_loop, ai_globals_ptr);
        const std::uint32_t en = memory.load8(p1_enabled_loop, g + offsetof(AiGlobals, enabled));
        if (!frame.p1_enabled_check(en)) break;

        std::uint32_t entry = 0u;
        std::uint32_t idx = frame.p1_next_index();
        bool found = false;
        if (!frame.index_is_negative(idx)) {
            const std::uint32_t cnt = memory.load32(p1_count_load, clumps_arr + offsetof(DataArray, count));
            if (frame.index_lt_count(idx, cnt)) {
                const std::uint32_t bits = memory.load32(p1_bits_ptr_load, clumps_arr + offsetof(DataArray, active_bits));
                for (;;) {
                    const std::uint32_t w_addr = frame.p1_bit_word_addr(bits, idx);
                    const std::uint32_t word = memory.load32(p1_bits_word_load, w_addr);
                    if (frame.bit_set_ebx(word)) {
                        found = true;
                        break;
                    }
                    idx = frame.inc_and_cmp_count(idx, cnt);
                    if (!frame.scan_continues()) break;
                }
            }
        }
        if (found && !frame.found_is_invalid(idx)) {
            const std::uint32_t stride = memory.load32(p1_stride_load, clumps_arr + offsetof(DataArray, element_size));
            const std::uint32_t data = memory.load32(p1_data_load, clumps_arr + offsetof(DataArray, data));
            entry = frame.p1_entry_ptr(stride, data, idx);
        } else {
            (void)memory.load32(p1_max_count_load, clumps_arr + offsetof(DataArray, maximum_count));
        }

        if (!frame.p1_has_entry(entry)) break;
        const std::uint32_t timer = memory.load16(p1_timer_cmp_load, entry + offsetof(ClumpRecord, timer));
        if (!frame.timer_positive(timer)) continue;

        const std::uint32_t gt = memory.load32(p1_gametime_ptr, game_time_globals_ptr);
        const std::uint32_t rate = frame.sextend_rate_eax(
            memory.load16(p1_tick_rate_load, gt + offsetof(GameTimeGlobals, tick_rate)));
        memory.store32(p1_scaled_f32_store, frame.local(0x10u), frame.scale_rate_xmm1(rate));
        frame.x87_push_f32(memory.load32(p1_scaled_fld_load, frame.local(0x10u)));
        memory.store32(p1_delta_i32_store, frame.local(0x14u), frame.x87_spill_i32_pop());
        const std::uint32_t delta = memory.load16(p1_delta_i16_load, frame.local(0x14u));
        const std::uint32_t cur_t = memory.load16(p1_timer_read, entry + offsetof(ClumpRecord, timer));
        memory.store16(p1_timer_write, entry + offsetof(ClumpRecord, timer), frame.sub_u16(cur_t, delta));
    }

    // Pass 2: Prop timer decay
    const std::uint32_t g2 = memory.load32(p2_globals_init, ai_globals_ptr);
    const std::uint32_t e2 = memory.load8(p2_enabled_init, g2 + offsetof(AiGlobals, enabled));
    if (frame.pass_init_enabled(e2)) {
        const std::uint32_t pa = memory.load32(p2_props_ptr_init, ai_props_array_ptr);
        memory.store32(p2_props_local_store, frame.local(0x1cu), pa);
        memory.store32(p2_idx_init_store, frame.local(0x24u), invalid_handle);
    }

    for (;;) {
        const std::uint32_t g = memory.load32(p2_globals_loop, ai_globals_ptr);
        const std::uint32_t en = memory.load8(p2_enabled_loop, g + offsetof(AiGlobals, enabled));
        if (!frame.p2_enabled_check(en)) break;

        std::uint32_t entry = 0u;
        std::uint32_t idx = frame.inc_index(memory.load32(p2_idx_load, frame.local(0x24u)));
        bool scanned = false;
        bool found = false;
        if (!frame.index_is_negative_sf(idx)) {
            const std::uint32_t pa = memory.load32(p2_props_local_scan, frame.local(0x1cu));
            const std::uint32_t cnt = memory.load32(p2_count_load, pa + offsetof(DataArray, count));
            if (frame.index_lt_count(idx, cnt)) {
                const std::uint32_t bits = memory.load32(p2_bits_ptr_load, pa + offsetof(DataArray, active_bits));
                scanned = true;
                for (;;) {
                    const std::uint32_t w_addr = frame.p2_bit_word_addr(bits, idx);
                    const std::uint32_t word = memory.load32(p2_bits_word_load, w_addr);
                    if (frame.bit_set_ebp(word)) {
                        found = true;
                        break;
                    }
                    idx = frame.inc_and_cmp_count(idx, cnt);
                    if (!frame.scan_continues()) break;
                }
            }
        }
        if (found && !frame.found_is_invalid(idx)) {
            const std::uint32_t pa = memory.load32(p2_props_local_found, frame.local(0x1cu));
            const std::uint32_t stride = memory.load32(p2_stride_load, pa + offsetof(DataArray, element_size));
            const std::uint32_t data = memory.load32(p2_data_load, pa + offsetof(DataArray, data));
            const std::uint32_t scaled = frame.mul_stride_ecx(stride, idx);
            clumps_arr = memory.load32(p2_clumps_restore_found, frame.local(0x30u));
            entry = frame.p2_add_data_and_set_edi(scaled, data);
            memory.store32(p2_idx_found_store, frame.local(0x24u), idx);
        } else {
            if (scanned) {
                clumps_arr = memory.load32(p2_clumps_restore_exh, frame.local(0x30u));
            }
            const std::uint32_t pa = memory.load32(p2_props_local_exh, frame.local(0x1cu));
            const std::uint32_t max_c = memory.load32(p2_max_count_load, pa + offsetof(DataArray, maximum_count));
            memory.store32(p2_idx_exh_store, frame.local(0x24u), max_c);
        }

        if (!frame.p2_has_entry(entry)) break;
        const std::uint32_t timer = memory.load16(p2_timer_cmp_load, entry + offsetof(PropRecord, timer));
        if (!frame.timer_positive(timer)) continue;

        const std::uint32_t gt = memory.load32(p2_gametime_ptr, game_time_globals_ptr);
        const std::uint32_t rate = frame.sextend_rate_edx(
            memory.load16(p2_tick_rate_load, gt + offsetof(GameTimeGlobals, tick_rate)));
        memory.store32(p2_scaled_f32_store, frame.local(0x14u), frame.scale_rate_xmm1(rate));
        frame.x87_push_f32(memory.load32(p2_scaled_fld_load, frame.local(0x14u)));
        memory.store32(p2_delta_i32_store, frame.local(0x10u), frame.x87_spill_i32_pop());
        const std::uint32_t delta = memory.load16(p2_delta_i16_load, frame.local(0x10u));
        const std::uint32_t cur_t = memory.load16(p2_timer_read, entry + offsetof(PropRecord, timer));
        memory.store16(p2_timer_write, entry + offsetof(PropRecord, timer), frame.sub_u16(cur_t, delta));
    }

    // Pass 3: Root clumps -> 20ACC0
    const std::uint32_t g3 = memory.load32(p3_globals_init, ai_globals_ptr);
    const std::uint32_t e3 = memory.load8(p3_enabled_init, g3 + offsetof(AiGlobals, enabled));
    if (frame.pass_init_enabled(e3)) {
        clumps_arr = memory.load32(p3_clumps_ptr_init, ai_clumps_array_ptr);
        frame.init_ebx_minus_one();
    }

    for (;;) {
        const std::uint32_t g = memory.load32(p3_globals_loop, ai_globals_ptr);
        const std::uint32_t en = memory.load8(p3_enabled_loop, g + offsetof(AiGlobals, enabled));
        if (!frame.p3_enabled_check(en)) break;

        std::uint32_t entry = 0u;
        std::uint32_t handle = 0u;
        std::uint32_t idx = frame.p3_next_index();
        bool found = false;
        if (!frame.index_is_negative(idx)) {
            const std::uint32_t cnt = memory.load32(p3_count_load, clumps_arr + offsetof(DataArray, count));
            if (frame.index_lt_count(idx, cnt)) {
                const std::uint32_t bits = memory.load32(p3_bits_ptr_load, clumps_arr + offsetof(DataArray, active_bits));
                for (;;) {
                    const std::uint32_t w_addr = frame.p3_bit_word_addr(bits, idx);
                    const std::uint32_t word = memory.load32(p3_bits_word_load, w_addr);
                    if (frame.bit_set_ebx(word)) {
                        found = true;
                        break;
                    }
                    idx = frame.inc_and_cmp_count(idx, cnt);
                    if (!frame.scan_continues()) break;
                }
            }
        }
        if (found && !frame.found_is_invalid(idx)) {
            const std::uint32_t stride = memory.load32(p3_stride_load, clumps_arr + offsetof(DataArray, element_size));
            const std::uint32_t data = memory.load32(p3_data_load, clumps_arr + offsetof(DataArray, data));
            const std::uint32_t off = frame.mul_stride_ecx(stride, idx);
            const std::uint32_t salt = memory.load16(p3_salt_load, off + data + offsetof(ClumpRecord, salt));
            entry = frame.p3_build_handle_and_ptr(off, data, salt, idx, handle);
        } else {
            (void)memory.load32(p3_max_count_load, clumps_arr + offsetof(DataArray, maximum_count));
            frame.p3_exhausted_handle();
        }

        if (!frame.p3_has_entry(entry)) break;
        const std::uint32_t owner = memory.load32(p3_owner_load, entry + offsetof(ClumpRecord, owner_handle));
        if (!frame.owner_is_invalid(owner)) continue;
        frame.call_20acc0(handle);
    }

    // Pass 4: Root props -> 20AEA0
    const std::uint32_t g4 = memory.load32(p4_globals_init, ai_globals_ptr);
    const std::uint32_t e4 = memory.load8(p4_enabled_init, g4 + offsetof(AiGlobals, enabled));
    if (frame.pass_init_enabled(e4)) {
        const std::uint32_t pa = memory.load32(p4_props_ptr_init, ai_props_array_ptr);
        memory.store32(p4_props_local_store, frame.local(0x1cu), pa);
        memory.store32(p4_idx_init_store, frame.local(0x24u), invalid_handle);
    }

    for (;;) {
        const std::uint32_t g = memory.load32(p4_globals_loop, ai_globals_ptr);
        const std::uint32_t en = memory.load8(p4_enabled_loop, g + offsetof(AiGlobals, enabled));
        if (!frame.p4_enabled_check(en)) break;

        std::uint32_t entry = 0u;
        std::uint32_t idx = frame.inc_index(memory.load32(p4_idx_load, frame.local(0x24u)));
        bool found = false;
        if (!frame.index_is_negative_sf(idx)) {
            const std::uint32_t pa = memory.load32(p4_props_local_scan, frame.local(0x1cu));
            const std::uint32_t cnt = memory.load32(p4_count_load, pa + offsetof(DataArray, count));
            if (frame.index_lt_count_edi(idx, cnt)) {
                const std::uint32_t bits = memory.load32(p4_bits_ptr_load, pa + offsetof(DataArray, active_bits));
                for (;;) {
                    const std::uint32_t w_addr = frame.p4_bit_word_addr(bits, idx);
                    const std::uint32_t word = memory.load32(p4_bits_word_load, w_addr);
                    if (frame.bit_set_ebx(word)) {
                        found = true;
                        break;
                    }
                    idx = frame.inc_and_cmp_count_edi(idx, cnt);
                    if (!frame.scan_continues()) break;
                }
            }
        }
        if (found && !frame.found_is_invalid(idx)) {
            const std::uint32_t pa = memory.load32(p4_props_local_found, frame.local(0x1cu));
            const std::uint32_t stride = memory.load32(p4_stride_load, pa + offsetof(DataArray, element_size));
            const std::uint32_t data = memory.load32(p4_data_load, pa + offsetof(DataArray, data));
            const std::uint32_t off = frame.mul_stride_edx(stride, idx);
            const std::uint32_t salt = memory.load16(p4_salt_load, off + data + offsetof(PropRecord, salt));
            entry = frame.p4_add_data_and_shift_salt(off, data, salt);
            memory.store32(p4_idx_found_store, frame.local(0x24u), idx);
            frame.p4_or_idx_into_handle(idx);
        } else {
            const std::uint32_t pa = memory.load32(p4_props_local_exh, frame.local(0x1cu));
            const std::uint32_t max_c = memory.load32(p4_max_count_load, pa + offsetof(DataArray, maximum_count));
            memory.store32(p4_idx_exh_store, frame.local(0x24u), max_c);
            frame.p4_exhausted_handle();
        }

        const std::uint32_t slot_arg = frame.p4_mask_slot_and_check_entry(entry);
        if (!frame.p4_has_entry()) break;
        const std::uint32_t clump_h = memory.load32(p4_clump_handle_load, entry + offsetof(PropRecord, clump_handle));
        if (!frame.clump_handle_is_invalid(clump_h)) continue;
        frame.call_20aea0(slot_arg);
    }

    frame.finish();
}

} // namespace halo2::native_ai_clump_prop_timers
