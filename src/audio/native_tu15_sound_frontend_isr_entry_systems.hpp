#pragma once
// Native TU1.5 sound frontend ISR entry thunk (38936C).
// Pure logic: loads the frontend context pointer from [ESP+8] into ECX and
// invokes the ISR service routine (3892D0).
#include <cstdint>

namespace halo2::native_sound_frontend_isr_entry {

inline constexpr std::uint32_t ctx_arg_offset = 8u;
inline constexpr std::uint32_t ret_pop_bytes = 8u;

namespace sound_frontend_isr_entry {

enum class Access : unsigned {
    arg_ctx_read,
};

enum class Outcome : unsigned {
    isr_dispatched,
};

template<class Memory, class Frame>
Outcome run(Memory &memory, Frame &frame) {
    using enum Access;
    const std::uint32_t ctx = memory.load32(arg_ctx_read, frame.esp_off(ctx_arg_offset));
    frame.call_isr_service(ctx);
    frame.finish(ret_pop_bytes);
    return Outcome::isr_dispatched;
}

} // namespace sound_frontend_isr_entry
} // namespace halo2::native_sound_frontend_isr_entry
