#pragma once
// Native TU1.5 renderer tail state block allocation and init (20E90).
// Carves a 0x24-byte block from the startup bump allocator (0x4F2950/0x4F2954),
// updates the startup CRC at 0x4F295C via run_166a80, publishes the pointer to
// 0x515EC4, and initializes all float/flag fields with 0x46A0DC and 0/1 flags.
#include <cstddef>
#include <cstdint>

namespace halo2::native_renderer_tail_state_init {

inline constexpr std::uint32_t bump_base_global = 0x4f2950u;
inline constexpr std::uint32_t bump_offset_global = 0x4f2954u;
inline constexpr std::uint32_t bump_crc_global = 0x4f295cu;
inline constexpr std::uint32_t default_scalar_global = 0x46a0dcu;
inline constexpr std::uint32_t tail_state_ptr_global = 0x515ec4u;
inline constexpr std::uint32_t crc32_update_target = 0x166a80u;
inline constexpr std::uint32_t block_size_bytes = 0x24u;
inline constexpr std::uint32_t crc_input_len = 4u;

struct RendererTailStateLayout {
    std::uint8_t flag_00;  // +0x00
    std::uint8_t flag_01;  // +0x01
    std::byte pad_02[2];
    float param_04;        // +0x04
    float param_08;        // +0x08
    float param_0c;        // +0x0C
    float param_10;        // +0x10
    float param_14;        // +0x14
    std::uint8_t flag_18;  // +0x18
    std::uint8_t flag_19;  // +0x19
    std::uint8_t flag_1a;  // +0x1A
    std::byte pad_1b[1];
    float param_1c;        // +0x1C
    float param_20;        // +0x20
};
static_assert(sizeof(RendererTailStateLayout) == block_size_bytes);
static_assert(offsetof(RendererTailStateLayout, param_04) == 0x04u);
static_assert(offsetof(RendererTailStateLayout, flag_18) == 0x18u);
static_assert(offsetof(RendererTailStateLayout, flag_1a) == 0x1au);
static_assert(offsetof(RendererTailStateLayout, param_1c) == 0x1cu);
static_assert(offsetof(RendererTailStateLayout, param_20) == 0x20u);

inline std::uint32_t at(std::uint32_t base, std::uint32_t offset) { return base + offset; }

struct renderer_tail_state_init {
    enum class Access : unsigned {
        bump_offset_read,
        bump_base_read,
        bump_offset_write,
        local_size_write,
        default_scalar_read,
        tail_state_ptr_write,
        flag_00_write,
        flag_01_write,
        param_04_write,
        param_08_write,
        param_0c_write,
        param_10_write,
        param_14_write,
        flag_18_write,
        flag_19_write,
        param_1c_write,
        param_20_write,
        flag_1a_write,
    };

    enum class Outcome : unsigned {
        initialized,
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

        const std::uint32_t scalar_bits = memory.load32(default_scalar_read, default_scalar_global);
        frame.clear_al_pop_edi();
        memory.store32(tail_state_ptr_write, tail_state_ptr_global, block);
        memory.store8(flag_00_write, at(block, offsetof(RendererTailStateLayout, flag_00)), 0u);
        memory.store8(flag_01_write, at(block, offsetof(RendererTailStateLayout, flag_01)), 0u);
        memory.store32(param_04_write, at(block, offsetof(RendererTailStateLayout, param_04)), scalar_bits);
        memory.store32(param_08_write, at(block, offsetof(RendererTailStateLayout, param_08)), scalar_bits);
        memory.store32(param_0c_write, at(block, offsetof(RendererTailStateLayout, param_0c)), scalar_bits);
        memory.store32(param_10_write, at(block, offsetof(RendererTailStateLayout, param_10)), scalar_bits);
        memory.store32(param_14_write, at(block, offsetof(RendererTailStateLayout, param_14)), scalar_bits);
        memory.store8(flag_18_write, at(block, offsetof(RendererTailStateLayout, flag_18)), 1u);
        memory.store8(flag_19_write, at(block, offsetof(RendererTailStateLayout, flag_19)), 0u);
        memory.store32(param_1c_write, at(block, offsetof(RendererTailStateLayout, param_1c)), scalar_bits);
        memory.store32(param_20_write, at(block, offsetof(RendererTailStateLayout, param_20)), scalar_bits);
        memory.store8(flag_1a_write, at(block, offsetof(RendererTailStateLayout, flag_1a)), 0u);
        frame.finish();
        return Outcome::initialized;
    }
};

} // namespace halo2::native_renderer_tail_state_init
