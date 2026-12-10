#pragma once
// Pure native logic for DirectSound MCPX KDPC callback thunk (0x0038918C).
#include <cstddef>
#include <cstdint>

namespace halo2::native_sound_frontend_dpc_callback_entry {

inline constexpr std::uint32_t kRunDpcWorkTarget = 0x3890f0u;

struct DpcCallbackArgs {
    std::uint32_t return_addr;
    std::uint32_t dpc_ptr;
    std::uint32_t deferred_context;
    std::uint32_t system_arg1;
    std::uint32_t system_arg2;
};
static_assert(offsetof(DpcCallbackArgs, deferred_context) == 0x8u);

namespace sound_frontend_dpc_callback_entry {

enum class Access : unsigned {
    arg_context_r,
};

enum class Outcome : unsigned {
    dispatched,
};

template<class Memory, class Control>
Outcome run(Memory &memory, Control &control) {
    const std::uint32_t apu = memory.load32(Access::arg_context_r, control.esp() + std::uint32_t(offsetof(DpcCallbackArgs, deferred_context)));
    control.call_work_loop(apu);
    control.finish();
    return Outcome::dispatched;
}

} // namespace sound_frontend_dpc_callback_entry
} // namespace halo2::native_sound_frontend_dpc_callback_entry
