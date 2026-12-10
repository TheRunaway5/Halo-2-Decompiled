#pragma once
// Native TU1.5 profile binding slot update applier (55E30).
// If [device + 4] is active, invokes 33CE8D([device + 0x10], slot, preset);
// on non-negative HRESULT, copies the 16-byte preset into [device + 0x14 + slot*16].
#include <cstddef>
#include <cstdint>

namespace halo2::native_profile_binding_apply_slot_update {

struct InputDeviceBindingBlock {
    std::byte pad0[0x4];
    std::uint8_t active;
    std::byte pad1[0xb];
    std::uint32_t host_ptr;
    std::byte slots[0x40];
};
static_assert(offsetof(InputDeviceBindingBlock, active) == 0x4u);
static_assert(offsetof(InputDeviceBindingBlock, host_ptr) == 0x10u);
static_assert(offsetof(InputDeviceBindingBlock, slots) == 0x14u);

struct BindingPreset16 {
    std::uint32_t w0;
    std::uint32_t w1;
    std::uint32_t w2;
    std::uint32_t w3;
};
static_assert(sizeof(BindingPreset16) == 0x10u);

struct profile_binding_apply_slot_update {
    static constexpr std::uint32_t invoke_thunk_target = 0x33ce8du;

    enum class Access : unsigned {
        device_active_read,
        device_host_read,
        preset_w0_read,
        slot_w0_write,
        preset_w1_read,
        slot_w1_write,
        preset_w2_read,
        slot_w2_write,
        preset_w3_read,
        slot_w3_write,
    };

    enum class Outcome : unsigned {
        inactive,
        invoke_failed,
        copied_state,
    };

    template<class Memory, class Port>
    static Outcome run(Memory &memory, Port &port) {
        using enum Access;
        const std::uint32_t slot = port.push_edi_and_save_slot();
        const std::uint32_t dev = port.ebx_val();
        const std::uint32_t preset = port.esi_val();

        const std::uint8_t active = memory.load8(
            device_active_read, dev + std::uint32_t(offsetof(InputDeviceBindingBlock, active)));
        if (!port.is_nonzero8(active)) {
            port.finish();
            return Outcome::inactive;
        }

        const std::uint32_t host = memory.load32(
            device_host_read, dev + std::uint32_t(offsetof(InputDeviceBindingBlock, host_ptr)));
        const std::uint32_t hr = port.call_invoke(preset, slot, host, invoke_thunk_target);
        if (port.is_negative32(hr)) {
            port.finish();
            return Outcome::invoke_failed;
        }

        const std::uint32_t w0 = memory.load32(preset_w0_read, preset + 0u);
        const std::uint32_t dst = port.compute_slot_dest(
            dev + std::uint32_t(offsetof(InputDeviceBindingBlock, slots)), slot);
        memory.store32(slot_w0_write, dst + 0u, w0);
        const std::uint32_t w1 = memory.load32(preset_w1_read, preset + 4u);
        memory.store32(slot_w1_write, dst + 4u, w1);
        const std::uint32_t w2 = memory.load32(preset_w2_read, preset + 8u);
        memory.store32(slot_w2_write, dst + 8u, w2);
        const std::uint32_t w3 = memory.load32(preset_w3_read, preset + 12u);
        memory.store32(slot_w3_write, dst + 12u, w3);
        port.finish();
        return Outcome::copied_state;
    }
};
} // namespace halo2::native_profile_binding_apply_slot_update
