#pragma once
// Native TU1.5 state context startup allocation (1E7710).
// Carves a 0xE4-byte (0x39 dwords) state context block from the startup bump
// allocator (0x4F2950/0x4F2954), registers it via 0x166A80, zeroes the block
// using REP STOSD, and stores the block pointer at 0x5020C4.
#include <cstdint>

namespace halo2::native_state_context_startup {

inline constexpr std::uint32_t bump_base_global = 0x4f2950u;
inline constexpr std::uint32_t bump_offset_global = 0x4f2954u;
inline constexpr std::uint32_t bump_descriptor_addr = 0x4f295cu;
inline constexpr std::uint32_t state_context_global = 0x5020c4u;
inline constexpr std::uint32_t record_alloc_target = 0x166a80u;
inline constexpr std::uint32_t context_size_bytes = 0xe4u;
inline constexpr std::uint32_t context_size_dwords = 0x39u;
inline constexpr std::uint32_t context_alignment = 4u;
static_assert(context_size_dwords * 4u == context_size_bytes);

struct state_context_startup {
    enum class Access : unsigned {
        bump_offset_read,
        bump_base_read,
        bump_offset_write,
        local_size_write,
        context_zero_dword,
        state_context_write,
    };

    enum class Outcome : unsigned {
        cleared_forward,
        cleared_backward,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame) {
        using enum Access;

        frame.push_local_slot();
        const std::uint32_t offset = memory.load32(bump_offset_read, bump_offset_global);
        const std::uint32_t base = memory.load32(bump_base_read, bump_base_global);
        frame.push_esi();
        const std::uint32_t block = frame.compute_block_ptr(offset, base);
        const std::uint32_t next_offset = frame.advance_offset(offset);
        frame.push_edi();
        memory.store32(bump_offset_write, bump_offset_global, next_offset);

        frame.prepare_record_call();
        memory.store32(local_size_write, frame.local_size_addr(), context_size_bytes);
        frame.call_record_alloc();

        const bool backward = frame.direction_backward();
        frame.begin_rep_stosd(block);
        std::uint32_t dst = block;
        const std::uint32_t step = backward ? 0xfffffffcu : 4u;
        for (std::uint32_t left = context_size_dwords; left > 0u; --left) {
            memory.store32(context_zero_dword, dst, 0u);
            dst += step;
            frame.step_rep_stosd(dst, left - 1u);
        }

        frame.pop_edi();
        memory.store32(state_context_write, state_context_global, block);
        frame.finish();
        return backward ? Outcome::cleared_backward : Outcome::cleared_forward;
    }
};

} // namespace halo2::native_state_context_startup
