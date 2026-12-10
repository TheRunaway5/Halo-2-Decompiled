#pragma once
// Native TU1.5 renderer exposure/bloom state allocation and init (1FB90).
// Carves a 0x3FC-byte block from the startup bump allocator (0x4F2950/0x4F2954),
// updates the startup CRC at 0x4F295C via run_166a80, stores the pointer to
// 0x515EC0, and if non-null zeroes all 0xFF dwords via REP STOSD and sets five
// unit-scale floats (+0x180,+0x184,+0x188,+0x18C,+0x3F8) to 0x46A0D0 (1.0f).
#include <cstddef>
#include <cstdint>

namespace halo2::native_renderer_bloom_state_init {

inline constexpr std::uint32_t bump_base_global = 0x4f2950u;
inline constexpr std::uint32_t bump_offset_global = 0x4f2954u;
inline constexpr std::uint32_t bump_crc_global = 0x4f295cu;
inline constexpr std::uint32_t unit_one_global = 0x46a0d0u;
inline constexpr std::uint32_t bloom_state_ptr_global = 0x515ec0u;
inline constexpr std::uint32_t crc32_update_target = 0x166a80u;
inline constexpr std::uint32_t block_size_bytes = 0x3fcu;
inline constexpr std::uint32_t block_size_dwords = 0xffu;
inline constexpr std::uint32_t crc_input_len = 4u;
static_assert(block_size_dwords * 4u == block_size_bytes);

struct RendererBloomStateLayout {
    std::byte pad_00[0x180u];
    float scale_180; // +0x180
    float scale_184; // +0x184
    float scale_188; // +0x188
    float scale_18c; // +0x18C
    std::byte pad_190[0x268u];
    float scale_3f8; // +0x3F8
};
static_assert(sizeof(RendererBloomStateLayout) == block_size_bytes);
static_assert(offsetof(RendererBloomStateLayout, scale_180) == 0x180u);
static_assert(offsetof(RendererBloomStateLayout, scale_18c) == 0x18cu);
static_assert(offsetof(RendererBloomStateLayout, scale_3f8) == 0x3f8u);

inline std::uint32_t at(std::uint32_t base, std::uint32_t offset) { return base + offset; }

struct renderer_bloom_state_init {
    enum class Access : unsigned {
        bump_offset_read,
        bump_base_read,
        bump_offset_write,
        local_size_write,
        bloom_state_ptr_write,
        unit_one_read,
        block_zero_dword,
        scale_180_write,
        scale_184_write,
        scale_188_write,
        scale_18c_write,
        scale_3f8_write,
    };

    enum class Outcome : unsigned {
        null_block,
        initialized_forward,
        initialized_backward,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame) {
        using enum Access;

        frame.push_local_slot();
        const std::uint32_t offset = memory.load32(bump_offset_read, bump_offset_global);
        const std::uint32_t base = memory.load32(bump_base_read, bump_base_global);
        frame.push_esi();
        const std::uint32_t block = frame.compute_block(offset, base);
        const std::uint32_t next_off = frame.advance_offset(offset);
        frame.push_edi();
        memory.store32(bump_offset_write, bump_offset_global, next_off);

        frame.prepare_crc_call();
        memory.store32(local_size_write, frame.local_size_addr(), block_size_bytes);
        frame.call_crc32();

        const bool nonnull = frame.test_block_nonnull(block);
        memory.store32(bloom_state_ptr_write, bloom_state_ptr_global, block);
        if (!nonnull) {
            frame.finish();
            return Outcome::null_block;
        }

        const std::uint32_t one_bits = memory.load32(unit_one_read, unit_one_global);
        const bool backward = frame.direction_backward();
        std::uint32_t dst = frame.begin_block_zero(block);
        const std::uint32_t step = backward ? 0xfffffffcu : 4u;
        for (std::uint32_t left = block_size_dwords; left > 0u; --left) {
            memory.store32(block_zero_dword, dst, 0u);
            dst += step;
            frame.step_stosd(dst, left - 1u);
        }

        memory.store32(scale_180_write, at(block, offsetof(RendererBloomStateLayout, scale_180)), one_bits);
        memory.store32(scale_184_write, at(block, offsetof(RendererBloomStateLayout, scale_184)), one_bits);
        memory.store32(scale_188_write, at(block, offsetof(RendererBloomStateLayout, scale_188)), one_bits);
        memory.store32(scale_18c_write, at(block, offsetof(RendererBloomStateLayout, scale_18c)), one_bits);
        memory.store32(scale_3f8_write, at(block, offsetof(RendererBloomStateLayout, scale_3f8)), one_bits);
        frame.finish();
        return backward ? Outcome::initialized_backward : Outcome::initialized_forward;
    }
};

} // namespace halo2::native_renderer_bloom_state_init
