#pragma once
// Native TU1.5 sound cache chunk busy/in-use predicate (21F3B0).
// Looks up a 16-byte chunk slot in [0x50EBDC]+0x44 and returns 0 in AL only
// when pin_count (+0x04) == 0, pending_flag (+0x05) == 0, and ready_flag (+0x02)
// != 0; otherwise returns 1 in AL.
#include <cstddef>
#include <cstdint>

namespace halo2::native_sound_chunk_busy {

inline constexpr std::uint32_t chunk_array_global = 0x50ebdcu;
inline constexpr std::uint32_t array_data_offset = 0x44u;
inline constexpr std::uint32_t entry_stride_shift = 4u;
inline constexpr std::uint32_t stack_cleanup_bytes = 4u;

struct SoundChunkEntryLayout {
    std::byte pad_00[0x02u];
    std::uint8_t ready_flag;   // +0x02
    std::byte pad_03;
    std::uint8_t pin_count;    // +0x04
    std::uint8_t pending_flag; // +0x05
    std::byte pad_06[0x0au];
};
static_assert(offsetof(SoundChunkEntryLayout, ready_flag) == 0x02u);
static_assert(offsetof(SoundChunkEntryLayout, pin_count) == 0x04u);
static_assert(offsetof(SoundChunkEntryLayout, pending_flag) == 0x05u);
static_assert(sizeof(SoundChunkEntryLayout) == 0x10u);

inline std::uint32_t at(std::uint32_t base, std::uint32_t offset) { return base + offset; }

struct sound_chunk_busy {
    enum class Access : unsigned {
        datum_arg_read,
        chunk_array_ptr,
        chunk_data_ptr,
        pin_count_read,
        pending_flag_read,
        ready_flag_read,
    };

    enum class Outcome : unsigned {
        pinned_nonzero,
        pending_nonzero,
        ready_available,
        not_ready_busy,
    };

    template<class Memory, class Frame>
    static Outcome check(Memory &memory, Frame &frame) {
        using enum Access;

        const std::uint32_t datum = memory.load32(datum_arg_read, frame.esp_offset(0x4u));
        const std::uint32_t arr = memory.load32(chunk_array_ptr, chunk_array_global);
        const std::uint32_t data = memory.load32(chunk_data_ptr, at(arr, array_data_offset));
        const std::uint32_t slot_off = frame.compute_slot_offset(datum);
        const std::uint32_t pin = memory.load8(
            pin_count_read, at(slot_off + data, offsetof(SoundChunkEntryLayout, pin_count)));
        const std::uint32_t entry = frame.add_entry_base(slot_off, data);

        if (frame.test_byte_nonzero(pin)) {
            frame.return_one();
            return Outcome::pinned_nonzero;
        }
        const std::uint32_t pending = memory.load8(
            pending_flag_read, at(entry, offsetof(SoundChunkEntryLayout, pending_flag)));
        if (frame.test_byte_nonzero(pending)) {
            frame.return_one();
            return Outcome::pending_nonzero;
        }
        const std::uint32_t ready = memory.load8(
            ready_flag_read, at(entry, offsetof(SoundChunkEntryLayout, ready_flag)));
        if (frame.clear_al_and_test_ready(ready)) {
            frame.return_zero();
            return Outcome::ready_available;
        }
        frame.return_one();
        return Outcome::not_ready_busy;
    }
};

} // namespace halo2::native_sound_chunk_busy
