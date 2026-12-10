#pragma once
// Native TU1.5 AI prop/clump data-array sweeps (20A0B0, 20A630, 20A780).
// Pure systems logic: checks the global AI active flag (0x5020A8+1), iterates
// active entries in the target AI data array (0x52BE7C or 0x52BE80), filters
// each entry by its predicate (byte +3 bit 0 for 20A0B0; dword +0x10 == -1 for
// 20A630 and 20A780), and invokes the per-entry update handler.
#include <cstddef>
#include <cstdint>

namespace halo2::native_ai_prop_sweeps {

inline constexpr std::uint32_t ai_globals_ptr = 0x5020a8u;
inline constexpr std::uint32_t ai_props_array_ptr = 0x52be7cu;
inline constexpr std::uint32_t ai_clumps_array_ptr = 0x52be80u;
inline constexpr std::uint32_t frame_size = 0x14u;
inline constexpr std::uint32_t invalid_index = 0xffffffffu;
inline constexpr std::uint8_t prop_flagged_bit = 0x01u;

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

struct AiEntry {
    std::int16_t salt;
    std::uint8_t flags_2;
    std::uint8_t flags_3;
    std::byte pad04[0x0c];
    std::uint32_t owner_handle;
};
static_assert(offsetof(AiEntry, salt) == 0x00u);
static_assert(offsetof(AiEntry, flags_3) == 0x03u);
static_assert(offsetof(AiEntry, owner_handle) == 0x10u);

enum class Access : unsigned {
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
    entry_filter,
    count,
};

template<bool FlaggedPropMode, std::uint32_t ArrayGlobal, class Memory, class Frame>
void sweep_active_entries(Memory &memory, Frame &frame) {
    using enum Access;
    const std::uint32_t g0 = memory.load32(globals_init_ptr, ai_globals_ptr);
    const std::uint32_t active0 = memory.load8(globals_init_active, g0 + offsetof(AiGlobals, active));
    frame.open_frame_and_test(active0);
    std::uint32_t array = 0u;
    std::uint32_t iter_index = 0u;
    if (frame.is_active_init()) {
        array = memory.load32(array_ptr_global, ArrayGlobal);
        iter_index = frame.init_index_neg_one();
    } else {
        iter_index = memory.load32(uninit_index_local, frame.local(0x1cu));
        array = memory.load32(uninit_array_local, frame.local(0x14u));
    }

    for (;;) {
        const std::uint32_t g_loop = memory.load32(globals_loop_ptr, ai_globals_ptr);
        const std::uint32_t active_loop = memory.load8(globals_loop_active, g_loop + offsetof(AiGlobals, active));
        frame.clear_record_and_test_active(active_loop);
        if (!frame.is_active_loop()) {
            frame.finish();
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
                    const std::uint32_t salt = memory.load16(entry_salt, record + offsetof(AiEntry, salt));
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

        if constexpr (FlaggedPropMode) {
            handle = frame.mask_handle_low16(handle);
        }
        if (!frame.record_is_nonnull(record)) {
            frame.finish();
            return;
        }

        if constexpr (FlaggedPropMode) {
            const std::uint32_t flags3 = memory.load8(entry_filter, record + offsetof(AiEntry, flags_3));
            if (!frame.entry_passes_filter(flags3)) continue;
        } else {
            const std::uint32_t owner_h = memory.load32(entry_filter, record + offsetof(AiEntry, owner_handle));
            if (!frame.entry_passes_filter(owner_h)) continue;
        }
        frame.call_update(handle);
    }
}

} // namespace halo2::native_ai_prop_sweeps
