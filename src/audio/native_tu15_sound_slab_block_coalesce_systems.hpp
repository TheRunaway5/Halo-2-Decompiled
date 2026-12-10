#pragma once
// Native TU1.5 sound slab block coalescer (38A768).
// Merges the second free slab block (arg1) into the first (arg0): adds
// [arg1 + 8] into [arg0 + 8], unlinks arg1 from the slab list via 0x383D40,
// and returns arg0 in EAX (stdcall RET 8).
#include <cstddef>
#include <cstdint>

namespace halo2::native_sound_slab_block_coalesce {

inline constexpr std::uint32_t list_unlink_target = 0x383d40u;
inline constexpr std::uint32_t stack_cleanup_bytes = 8u;

struct SlabBlockLayout {
    std::uint32_t next; // +0x00
    std::uint32_t prev; // +0x04
    std::uint32_t size; // +0x08
};
static_assert(offsetof(SlabBlockLayout, size) == 0x08u);

inline std::uint32_t at(std::uint32_t base, std::uint32_t offset) { return base + offset; }

struct sound_slab_block_coalesce {
    enum class Access : unsigned {
        second_arg_read,
        second_size_read,
        first_arg_read,
        first_size_read,
        first_size_write,
    };

    enum class Outcome : unsigned {
        coalesced,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame) {
        using enum Access;

        const std::uint32_t second = memory.load32(second_arg_read, frame.esp_off(8u));
        const std::uint32_t second_sz = memory.load32(
            second_size_read, at(second, offsetof(SlabBlockLayout, size)));
        frame.push_esi();
        const std::uint32_t first = memory.load32(first_arg_read, frame.esp_off(8u));
        const std::uint32_t first_sz = memory.load32(
            first_size_read, at(first, offsetof(SlabBlockLayout, size)));
        const std::uint32_t merged_sz = frame.add_sizes(first_sz, second_sz);
        memory.store32(first_size_write, at(first, offsetof(SlabBlockLayout, size)), merged_sz);
        frame.call_unlink(second, list_unlink_target);
        frame.finish(first, stack_cleanup_bytes);
        return Outcome::coalesced;
    }
};

} // namespace halo2::native_sound_slab_block_coalesce
