#pragma once
// Native TU1.5 AI prop periodic tick update (209F40).
// Pure systems logic: computes three tick-rate periods from game-time globals
// (0x51DF54), dispatches periodic sweeps on period1 (20A0B0, 20A160, 20A630)
// and period2 offset 10 (20A780, 20A9E0), walks the active AI props array
// (0x52BE7C) to update entries whose (slot + tick) % period3 == 0 with byte+2
// sign bit set (20B620), and tail-calls 20A0B0.
#include <cstddef>
#include <cstdint>

namespace halo2::native_ai_prop_tick_update {

inline constexpr std::uint32_t game_time_globals_ptr = 0x51df54u;
inline constexpr std::uint32_t ai_globals_ptr = 0x5020a8u;
inline constexpr std::uint32_t ai_props_array_ptr = 0x52be7cu;
inline constexpr std::uint32_t period2_scale_const = 0x46a11cu;
inline constexpr std::uint32_t period3_scale_const = 0x46a0ccu;
inline constexpr std::uint32_t frame_size = 0x28u;
inline constexpr std::uint32_t phase2_remainder_target = 0x0au;
inline constexpr std::uint32_t invalid_index = 0xffffffffu;

struct GameTimeGlobals {
    std::byte pad0[0x02];
    std::int16_t tick_rate;
    std::byte pad4[0x04];
    std::uint32_t current_tick;
};
static_assert(offsetof(GameTimeGlobals, tick_rate) == 0x02u);
static_assert(offsetof(GameTimeGlobals, current_tick) == 0x08u);

struct AiGlobals {
    std::byte pad0[0x01];
    std::uint8_t active;
};
static_assert(offsetof(AiGlobals, active) == 0x01u);

struct DataArray {
    std::byte pad0[0x20];
    std::uint32_t maximum_count;
    std::uint32_t datum_size;
    std::byte pad28[0x10];
    std::uint32_t count;
    std::byte pad3c[0x08];
    std::uint32_t data;
    std::uint32_t active_bits;
};
static_assert(offsetof(DataArray, maximum_count) == 0x20u);
static_assert(offsetof(DataArray, datum_size) == 0x24u);
static_assert(offsetof(DataArray, count) == 0x38u);
static_assert(offsetof(DataArray, data) == 0x44u);
static_assert(offsetof(DataArray, active_bits) == 0x48u);

struct AiPropEntry {
    std::int16_t salt;
    std::uint8_t flags_2;
};
static_assert(offsetof(AiPropEntry, salt) == 0x00u);
static_assert(offsetof(AiPropEntry, flags_2) == 0x02u);

enum class Access : unsigned {
    game_time_ptr,
    rate_p1_load,
    current_tick_load,
    saved_tick_store,
    p1_float_store,
    p1_fld_load,
    p1_int_store,
    rate_p2_load,
    p2_scale_load,
    p2_float_store,
    p2_fld_load,
    p2_int_store,
    rate_p3_load,
    p3_scale_load,
    p3_float_store,
    p3_fld_load,
    p3_int_store,
    p1_divisor_load,
    p2_divisor_load,
    globals_init_ptr,
    globals_init_active,
    array_ptr_global,
    uninit_index_local,
    uninit_array_local,
    globals_loop_ptr,
    globals_loop_active,
    array_count,
    active_bits_ptr,
    active_bits_word,
    array_max_count,
    datum_size,
    data_ptr,
    entry_salt,
    saved_tick_loop_load,
    p3_divisor_load,
    entry_flags2_load,
    count,
};

template<class Memory, class Frame>
void tick_ai_props(Memory &memory, Frame &frame) {
    using enum Access;
    frame.open_frame();
    const std::uint32_t game_time = memory.load32(game_time_ptr, game_time_globals_ptr);
    const std::uint32_t rate1 = memory.load16(rate_p1_load, game_time + offsetof(GameTimeGlobals, tick_rate));
    frame.push_ebx_ebp_esi();
    const std::uint32_t tick = memory.load32(current_tick_load, game_time + offsetof(GameTimeGlobals, current_tick));
    const std::uint32_t p1_f = frame.cvtsi_and_push_edi(rate1);
    memory.store32(saved_tick_store, frame.local(0x1cu), tick);
    memory.store32(p1_float_store, frame.local(0x10u), p1_f);
    const std::uint32_t p1_i = frame.x87_round_f32(memory.load32(p1_fld_load, frame.local(0x10u)));
    memory.store32(p1_int_store, frame.local(0x14u), p1_i);

    const std::uint32_t rate2 = memory.load16(rate_p2_load, game_time + offsetof(GameTimeGlobals, tick_rate));
    frame.cvtsi_rate(rate2);
    const std::uint32_t p2_f = frame.mul_xmm0(memory.load32(p2_scale_load, period2_scale_const));
    memory.store32(p2_float_store, frame.local(0x10u), p2_f);
    const std::uint32_t p2_i = frame.x87_round_f32(memory.load32(p2_fld_load, frame.local(0x10u)));
    memory.store32(p2_int_store, frame.local(0x18u), p2_i);

    const std::uint32_t rate3 = memory.load16(rate_p3_load, game_time + offsetof(GameTimeGlobals, tick_rate));
    frame.cvtsi_rate(rate3);
    const std::uint32_t p3_f = frame.mul_xmm0(memory.load32(p3_scale_load, period3_scale_const));
    memory.store32(p3_float_store, frame.local(0x10u), p3_f);
    const std::uint32_t p3_i = frame.x87_round_f32(memory.load32(p3_fld_load, frame.local(0x10u)));
    memory.store32(p3_int_store, frame.local(0x20u), p3_i);

    frame.prepare_signed_div(tick);
    const std::uint32_t div1 = memory.load32(p1_divisor_load, frame.local(0x14u));
    if (frame.phase1_due(div1)) {
        frame.call_phase1();
    }

    frame.prepare_signed_div(tick);
    const std::uint32_t div2 = memory.load32(p2_divisor_load, frame.local(0x18u));
    if (frame.phase2_due(div2)) {
        frame.call_phase2();
    }

    const std::uint32_t g0 = memory.load32(globals_init_ptr, ai_globals_ptr);
    const std::uint32_t active0 = memory.load8(globals_init_active, g0 + offsetof(AiGlobals, active));
    std::uint32_t array = 0u;
    std::uint32_t iter_index = 0u;
    if (frame.is_active_init(active0)) {
        array = memory.load32(array_ptr_global, ai_props_array_ptr);
        iter_index = frame.init_index_neg_one();
    } else {
        iter_index = memory.load32(uninit_index_local, frame.local(0x30u));
        array = memory.load32(uninit_array_local, frame.local(0x28u));
    }

    for (;;) {
        const std::uint32_t g_loop = memory.load32(globals_loop_ptr, ai_globals_ptr);
        const std::uint32_t active_loop = memory.load8(globals_loop_active, g_loop + offsetof(AiGlobals, active));
        if (!frame.clear_record_and_is_active_loop(active_loop)) {
            frame.finish_tail();
            return;
        }

        const std::uint32_t start_idx = frame.advance_index(iter_index);
        std::uint32_t record = 0u;
        std::uint32_t handle = 0u;
        bool valid_found = false;

        if (frame.index_nonnegative(start_idx)) {
            const std::uint32_t limit = memory.load32(array_count, array + offsetof(DataArray, count));
            if (frame.index_below_limit(start_idx, limit)) {
                const std::uint32_t bits = memory.load32(active_bits_ptr, array + offsetof(DataArray, active_bits));
                std::uint32_t idx = start_idx;
                bool bit_hit = false;
                for (;;) {
                    const std::uint32_t mask = frame.prepare_bit_mask(idx);
                    const std::uint32_t word_idx = frame.prepare_word_index(idx);
                    const std::uint32_t word = memory.load32(active_bits_word, bits + word_idx * 4u);
                    if (frame.bit_is_set(word, mask)) {
                        bit_hit = true;
                        break;
                    }
                    idx = frame.increment_scan_index(idx);
                    if (!frame.scan_continues(idx, limit)) break;
                }
                if (bit_hit && !frame.found_index_is_invalid(idx)) {
                    const std::uint32_t stride = memory.load32(datum_size, array + offsetof(DataArray, datum_size));
                    const std::uint32_t data = memory.load32(data_ptr, array + offsetof(DataArray, data));
                    record = frame.compute_entry_ptr(stride, idx, data);
                    const std::uint32_t salt = memory.load16(entry_salt, record + offsetof(AiPropEntry, salt));
                    iter_index = idx;
                    handle = frame.compose_handle(salt, idx, record);
                    valid_found = true;
                }
            }
        }

        if (!valid_found) {
            iter_index = memory.load32(array_max_count, array + offsetof(DataArray, maximum_count));
            handle = frame.mark_exhausted_handle();
        }

        handle = frame.mask_handle_low16(handle);
        if (!frame.record_is_nonnull(record)) {
            frame.finish_tail();
            return;
        }

        const std::uint32_t cur_tick = memory.load32(saved_tick_loop_load, frame.local(0x1cu));
        frame.prepare_slot_div(handle, cur_tick);
        const std::uint32_t div3 = memory.load32(p3_divisor_load, frame.local(0x20u));
        if (!frame.slot_period3_due(div3)) continue;

        const std::uint32_t flags2 = memory.load8(entry_flags2_load, record + offsetof(AiPropEntry, flags_2));
        if (!frame.flags2_sign_set(flags2)) continue;

        frame.call_prop_update(handle);
    }
}

} // namespace halo2::native_ai_prop_tick_update
