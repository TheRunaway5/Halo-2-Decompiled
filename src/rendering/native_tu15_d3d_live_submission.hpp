#pragma once

#include "rendering/native_tu15_d3d_submission_wait.hpp"

namespace halo2 {
enum class SourceD3dSubmissionRegister {
    write_combining_cache,
    push_cursor,
    dma_put,
    dma_get,
    graphics_status,
};

// The renderer or platform owner resolves each original device access against
// the same live command stream. Reads and writes are exactly one 32-bit
// device transaction, with no diagnostic read preceding a write. The fence
// must order the CPU stores made through the actual write-combining mapping.
class SourceD3dSubmissionOwner {
public:
    virtual ~SourceD3dSubmissionOwner() = default;
    virtual void fence_write_combining_stores() = 0;
    virtual std::uint32_t read_register(SourceD3dSubmissionRegister, std::uint32_t address) = 0;
    virtual void write_register(SourceD3dSubmissionRegister, std::uint32_t address,
                                std::uint32_t value) = 0;
};

namespace native_d3d_submission_wait_detail {
inline constexpr std::uint32_t device_binding = 0x411568u;
inline constexpr std::uint32_t write_combining_flush_mask = 0x10000u;

template<class State>
void flush_write_combining(State &state, SourceD3dSubmissionOwner &device) {
    using physics_step_detail::r;
    using Register = SourceD3dSubmissionRegister;
    auto &eax = state.gp[0];
    auto &ecx = state.gp[1];

    state.instruction_literal(flush_owner);
    eax = r(state.memory, device_binding);
    state.instruction_literal(0x404ec5u);
    eax = r(state.memory, eax + 0x1c28u);
    state.instruction_literal(0x404ecbu);
    device.fence_write_combining_stores();
    state.instruction_literal(0x404eceu);
    ecx = device.read_register(Register::write_combining_cache, eax + 0x100410u);
    state.instruction_literal(0x404ed4u);
    ecx = state.flags.logic(ecx | write_combining_flush_mask, 4);
    state.instruction_literal(0x404edau);
    device.write_register(Register::write_combining_cache, eax + 0x100410u, ecx);

    do {
        state.instruction_literal(0x404ee0u);
        const auto status = device.read_register(Register::write_combining_cache, eax + 0x100410u);
        state.flags.logic(status & write_combining_flush_mask, 4);
        state.instruction_literal(0x404eeau);
    } while (!state.flags.zf);

    state.instruction_literal(0x404eecu);
    state.pop();
}

// Called after the unparked 404D10 prefix has reached the flush CALL site.
template<class State>
void continue_with_live_device(State &state, SourceD3dSubmissionOwner &device) {
    using physics_step_detail::r;
    using physics_step_detail::w;
    using Register = SourceD3dSubmissionRegister;
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = state.gp;

    const auto return_slot = esp - 4u;
    w(state.memory, state.observe, flush_call, return_slot, 4, 0x404d2cu);
    esp = return_slot;
    flush_write_combining(state, device);

    state.instruction_literal(0x404d2cu);
    eax = r(state.memory, edx + 0x1c20u);
    state.instruction_literal(0x404d32u);
    esi = state.flags.logic(esi & 0x0fffffffu, 4);
    state.instruction_literal(0x404d38u);
    device.write_register(Register::push_cursor, eax + 0x40u, esi);
    state.instruction_literal(0x404d3bu);
    eax = r(state.memory, 0x40f0b0u);
    state.instruction_literal(0x404d40u);
    state.flags.logic(eax, 4);
    state.instruction_literal(0x404d42u);
    if (state.flags.zf) {
        state.instruction_literal(0x404db0u);
        esi = state.pop();
        state.instruction_literal(0x404db1u);
        state.pop();
        return;
    }

    state.instruction_literal(0x404d44u);
    ecx = r(state.memory, device_binding);
    state.instruction_literal(0x404d4au);
    eax = r(state.memory, ecx + 0x934u);
    for (;;) {
        state.instruction_literal(0x404d50u);
        ecx = device.read_register(Register::dma_put, eax + 0x3240u);
        state.instruction_literal(0x404d56u);
        const auto get = device.read_register(Register::dma_get, eax + 0x3244u);
        state.flags.minus(ecx, get, 4);
        state.instruction_literal(0x404d5cu);
        if (!state.flags.zf) continue;

        state.instruction_literal(0x404d5eu);
        esi = device.read_register(Register::graphics_status, eax + 0x400700u);
        state.instruction_literal(0x404d64u);
        ecx = state.flags.logic(0, 4);
        state.instruction_literal(0x404d66u);
        state.flags.logic(esi, 4);
        state.instruction_literal(0x404d68u);
        ecx = !state.flags.zf;
        state.instruction_literal(0x404d6bu);
        state.flags.logic(ecx, 4);
        state.instruction_literal(0x404d6du);
        if (state.flags.zf) break;
    }

    state.instruction_literal(0x404d6fu);
    const auto flags = state.flags.logic(r(state.memory, edx + 8u) | 0x2000u, 4);
    w(state.memory, state.observe, 0x404d6fu, edx + 8u, 4, flags);
    state.instruction_literal(0x404d76u);
    esi = state.pop();
    state.instruction_literal(0x404d77u);
    state.pop();
}
} // namespace native_d3d_submission_wait_detail
} // namespace halo2
