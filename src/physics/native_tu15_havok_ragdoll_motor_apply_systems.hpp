#pragma once
// Native TU1.5 Havok ragdoll/constraint motor applicator (2FC570).
// Installs an SEH frame (0x37EB48), constructs a stack-local callback wrapper
// {vtable = 0x41CA40, byte[+4] = 0, dword[+8] = arg4}, invokes 0x2FC3E0 with
// (arg2, arg1, arg3, &wrapper), unwinds SEH, and returns (RET 16).
#include <cstddef>
#include <cstdint>

namespace halo2::native_havok_ragdoll_motor_apply {

inline constexpr std::uint32_t seh_handler_addr = 0x37eb48u;
inline constexpr std::uint32_t motor_vtable_addr = 0x41ca40u;
inline constexpr std::uint32_t motor_dispatch_target = 0x2fc3e0u;

inline constexpr std::uint32_t local_alloc_bytes = 0x0cu;
inline constexpr std::uint32_t epilogue_pop_bytes = 0x28u;
inline constexpr std::uint32_t stack_cleanup_bytes = 16u;

struct LocalMotorLayout {
    std::uint32_t vtable;  // +0x00
    std::uint8_t active;   // +0x04
    std::byte pad_05[0x03u];
    std::uint32_t payload; // +0x08
};
static_assert(offsetof(LocalMotorLayout, vtable) == 0x00u);
static_assert(offsetof(LocalMotorLayout, active) == 0x04u);
static_assert(offsetof(LocalMotorLayout, payload) == 0x08u);

struct havok_ragdoll_motor_apply {
    enum class Access : unsigned {
        fs_prev_read,
        fs_install_write,
        arg4_read,
        local_active_write,
        local_vtable_write,
        local_payload_write,
        arg1_read,
        arg2_read,
        seh_state_write,
        arg3_read,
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
        const std::uint32_t zero = frame.zero_eax();
        memory.store8(local_active_write, frame.esp_off(offsetof(LocalMotorLayout, active)), zero);
        memory.store32(local_vtable_write, frame.esp_off(offsetof(LocalMotorLayout, vtable)), motor_vtable_addr);
        memory.store32(local_payload_write, frame.esp_off(offsetof(LocalMotorLayout, payload)), arg4);

        const std::uint32_t arg1 = memory.load32(arg1_read, frame.esp_off(0x1cu));
        frame.push_local_ptr();
        const std::uint32_t arg2 = memory.load32(arg2_read, frame.esp_off(0x24u));
        memory.store32(seh_state_write, frame.esp_off(0x18u), zero);
        const std::uint32_t arg3 = memory.load32(arg3_read, frame.esp_off(0x28u));
        frame.push_args_and_call(arg3, arg1, arg2, motor_dispatch_target);

        const std::uint32_t saved_seh = memory.load32(saved_seh_read, frame.esp_off(0x1cu));
        memory.store32(fs_restore_write, frame.fs_base(), saved_seh);
        frame.finish(epilogue_pop_bytes, stack_cleanup_bytes);
        return Outcome::applied;
    }
};

} // namespace halo2::native_havok_ragdoll_motor_apply
