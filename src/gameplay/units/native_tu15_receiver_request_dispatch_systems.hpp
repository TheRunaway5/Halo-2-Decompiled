#pragma once
// Native TU1.5 receiver render-queue callback trampoline (48E30).
// Marks renderer dirty flag at 0x47361C, resets global renderer state 0x492368
// via 0x16AF0, unpacks (arg0, arg1, callback) from the request payload pointer,
// and invokes the indirect callback.
#include <cstddef>
#include <cstdint>

namespace halo2::native_receiver_request_dispatch {

inline constexpr std::uint32_t global_renderer_state_addr = 0x492368u;
inline constexpr std::uint32_t renderer_dirty_flag_global = 0x47361cu;
inline constexpr std::uint32_t renderer_state_reset_target = 0x16af0u;
inline constexpr std::uint32_t dirty_flag_set = 1u;

struct ReceiverCallbackPayloadLayout {
    std::uint32_t arg0;        // +0x00
    std::uint32_t arg1;        // +0x04
    std::uint32_t callback_pc; // +0x08
};
static_assert(offsetof(ReceiverCallbackPayloadLayout, arg0) == 0x0u);
static_assert(offsetof(ReceiverCallbackPayloadLayout, arg1) == 0x4u);
static_assert(offsetof(ReceiverCallbackPayloadLayout, callback_pc) == 0x8u);

inline std::uint32_t at(std::uint32_t base, std::uint32_t offset) { return base + offset; }

struct receiver_request_dispatch {
    enum class Access : unsigned {
        dirty_flag_write,
        payload_ptr_arg,
        payload_arg1_read,
        payload_arg0_read,
        payload_callback_read,
    };

    enum class Outcome : unsigned {
        dispatched,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame) {
        using enum Access;

        frame.prepare_renderer_state();
        memory.store8(dirty_flag_write, renderer_dirty_flag_global, dirty_flag_set);
        frame.call_renderer_reset();

        const std::uint32_t payload = memory.load32(payload_ptr_arg, frame.payload_arg_addr());
        const std::uint32_t arg1 =
            memory.load32(payload_arg1_read, at(payload, offsetof(ReceiverCallbackPayloadLayout, arg1)));
        const std::uint32_t arg0 =
            memory.load32(payload_arg0_read, at(payload, offsetof(ReceiverCallbackPayloadLayout, arg0)));
        frame.push_callback_args(arg0, arg1);
        const std::uint32_t callback =
            memory.load32(payload_callback_read, at(payload, offsetof(ReceiverCallbackPayloadLayout, callback_pc)));
        frame.call_indirect_callback(callback);
        frame.close_frame();
        return Outcome::dispatched;
    }
};

} // namespace halo2::native_receiver_request_dispatch
