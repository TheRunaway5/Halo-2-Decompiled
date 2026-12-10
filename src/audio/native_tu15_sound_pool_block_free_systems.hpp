#pragma once
// Native TU1.5 sound pool/slop tagged block free router (387A9A).
// Reads the 4-byte allocation tag immediately preceding ptr ([ptr - 4]):
// - 'pool' (0x6C6F6F70): frees (ptr - 4) via 0x3879B3.
// - 'slop' (0x706F6C73): if global slab allocator [0x3911EC] != 0, frees ptr
//   into it via run_38a8a4 (ECX = allocator, arg0 = ptr).
// - otherwise: no-op (stdcall RET 4).
#include <cstdint>

namespace halo2::native_sound_pool_block_free {

inline constexpr std::uint32_t tag_pool = 0x6c6f6f70u;
inline constexpr std::uint32_t tag_slop = 0x706f6c73u;
inline constexpr std::uint32_t slab_allocator_global = 0x3911ecu;
inline constexpr std::uint32_t pool_free_target = 0x3879b3u;
inline constexpr std::uint32_t slab_free_target = 0x38a8a4u;
inline constexpr std::uint32_t header_prefix_bytes = 4u;
inline constexpr std::uint32_t stack_cleanup_bytes = 4u;

struct sound_pool_block_free {
    enum class Access : unsigned {
        ptr_arg_read,
        tag_read,
        slab_allocator_read,
    };

    enum class Outcome : unsigned {
        freed_pool,
        freed_slop,
        slop_no_allocator,
        unknown_tag_ignored,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame) {
        using enum Access;

        const std::uint32_t ptr = memory.load32(ptr_arg_read, frame.esp_off(4u));
        const std::uint32_t hdr = frame.compute_header_ptr(ptr, header_prefix_bytes);
        const std::uint32_t tag = memory.load32(tag_read, hdr);

        if (frame.tag_equals(tag, tag_pool)) {
            frame.call_pool_free(hdr, pool_free_target);
            frame.finish(stack_cleanup_bytes);
            return Outcome::freed_pool;
        }
        if (frame.tag_equals(tag, tag_slop)) {
            const std::uint32_t alloc = memory.load32(slab_allocator_read, slab_allocator_global);
            if (frame.test_allocator_nonnull(alloc)) {
                frame.call_slab_free(ptr, slab_free_target);
                frame.finish(stack_cleanup_bytes);
                return Outcome::freed_slop;
            }
            frame.finish(stack_cleanup_bytes);
            return Outcome::slop_no_allocator;
        }

        frame.finish(stack_cleanup_bytes);
        return Outcome::unknown_tag_ignored;
    }
};

} // namespace halo2::native_sound_pool_block_free
