#pragma once
// Native TU1.5 Havok powered chain applicator (2FC630).
// Installs an SEH frame (0x37EB68), constructs a stack-local callback wrapper
// {vtable = 0x41CA30, float[+4] = FLT_MAX (0x7F7FFFFF), dword[+8] = arg4},
// invokes direct child run_2fbec0 with (arg2, arg1, arg3, &wrapper), unwinds
// SEH, and returns (RET 16).
#include <cstddef>
#include <cstdint>

namespace halo2::native_havok_powered_chain_apply {

inline constexpr std::uint32_t seh_handler_addr = 0x37eb68u;
inline constexpr std::uint32_t chain_vtable_addr = 0x41ca30u;
inline constexpr std::uint32_t flt_max_bits = 0x7f7fffffu;
inline constexpr std::uint32_t chain_dispatch_target = 0x2fbec0u;

inline constexpr std::uint32_t local_alloc_bytes = 0x0cu;
inline constexpr std::uint32_t epilogue_pop_bytes = 0x18u;
inline constexpr std::uint32_t stack_cleanup_bytes = 16u;

struct LocalChainLayout {
    std::uint32_t vtable;  // +0x00
    float max_impulse;     // +0x04
    std::uint32_t payload; // +0x08
};
static_assert(offsetof(LocalChainLayout, vtable) == 0x00u);
static_assert(offsetof(LocalChainLayout, max_impulse) == 0x04u);
static_assert(offsetof(LocalChainLayout, payload) == 0x08u);

struct havok_powered_chain_apply {
    enum class Access : unsigned {
        fs_prev_read,
        fs_install_write,
        arg4_read,
        local_limit_write,
        local_vtable_write,
        local_payload_write,
        arg3_read,
        arg1_read,
        arg2_read,
        seh_state_write,
        saved_seh_read,
        fs_restore_write,
    };

    enum class Outcome : unsigned {
        applied,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame) {
        using enum Access;

        frame.push_seh_prologue(seh_handler_addr);
        const std::uint32_t prev_seh = memory.load32(fs_prev_read, frame.fs_base());
        const std::uint32_t new_seh = frame.push_prev_seh(prev_seh);
        memory.store32(fs_install_write, frame.fs_base(), new_seh);
        frame.alloc_local(local_alloc_bytes);

        const std::uint32_t arg4 = memory.load32(arg4_read, frame.esp_off(0x28u));
        memory.store32(local_limit_write, frame.esp_off(offsetof(LocalChainLayout, max_impulse)), flt_max_bits);
        memory.store32(local_vtable_write, frame.esp_off(offsetof(LocalChainLayout, vtable)), chain_vtable_addr);
        memory.store32(local_payload_write, frame.esp_off(offsetof(LocalChainLayout, payload)), arg4);

        const std::uint32_t arg3 = memory.load32(arg3_read, frame.esp_off(0x24u));
        frame.push_local_ptr();
        const std::uint32_t arg1 = memory.load32(arg1_read, frame.esp_off(0x20u));
        frame.push_arg3(arg3);
        const std::uint32_t arg2 = memory.load32(arg2_read, frame.esp_off(0x28u));
        frame.push_arg1_arg2(arg1, arg2);
        memory.store32(seh_state_write, frame.esp_off(0x24u), 0u);
        frame.call_chain_dispatch();

        const std::uint32_t saved_seh = memory.load32(saved_seh_read, frame.esp_off(0x0cu));
        memory.store32(fs_restore_write, frame.fs_base(), saved_seh);
        frame.finish(epilogue_pop_bytes, stack_cleanup_bytes);
        return Outcome::applied;
    }
};

} // namespace halo2::native_havok_powered_chain_apply
