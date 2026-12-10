#pragma once
// Native TU1.5 Havok 6x128-bit vector block copy (2F1DA0).
// Copies six consecutive 16-byte SIMD vectors (96 bytes total, offsets
// 0x00..0x50) from src ([ESP+4]) to dst (ECX) and returns dst in EAX.
#include <cstddef>
#include <cstdint>

namespace halo2::native_havok_copy_vec6 {

inline constexpr std::uint32_t vector_count = 6u;
inline constexpr std::uint32_t vector_stride = 0x10u;
inline constexpr std::uint32_t stack_cleanup_bytes = 4u;

struct havok_copy_vec6 {
    enum class Access : unsigned {
        src_arg_read,
        vec0_read,
        vec0_write,
        vec1_read,
        vec1_write,
        vec2_read,
        vec2_write,
        vec3_read,
        vec3_write,
        vec4_read,
        vec4_write,
        vec5_read,
        vec5_write,
    };

    enum class Outcome : unsigned {
        copied,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame, std::uint32_t dst) {
        using enum Access;
        frame.save_dst_in_eax(dst);
        const std::uint32_t src = memory.load32(src_arg_read, frame.esp_off(4u));

        const auto v0 = memory.load128(vec0_read, src + 0u * vector_stride);
        memory.store128(vec0_write, dst + 0u * vector_stride, v0);
        const auto v1 = memory.load128(vec1_read, src + 1u * vector_stride);
        memory.store128(vec1_write, dst + 1u * vector_stride, v1);
        const auto v2 = memory.load128(vec2_read, src + 2u * vector_stride);
        memory.store128(vec2_write, dst + 2u * vector_stride, v2);
        const auto v3 = memory.load128(vec3_read, src + 3u * vector_stride);
        memory.store128(vec3_write, dst + 3u * vector_stride, v3);
        const auto v4 = memory.load128(vec4_read, src + 4u * vector_stride);
        memory.store128(vec4_write, dst + 4u * vector_stride, v4);
        const auto v5 = memory.load128(vec5_read, src + 5u * vector_stride);
        memory.store128(vec5_write, dst + 5u * vector_stride, v5);

        frame.finish(stack_cleanup_bytes);
        return Outcome::copied;
    }
};

} // namespace halo2::native_havok_copy_vec6
