#pragma once

#include "gameplay/objects/native_tu15_object_scalar_transfer.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include <type_traits>

namespace halo2::native_light_scalar_transfer {
using Word = std::uint32_t;
using Function = native_object_scalar_transfer::Function;
using Services = SourcePhysicsContactRuntimeServices;
using FP = SourcePhysicsFactoryFloatingPoint;
using State = physics_world_runtime_detail::WorldState;
using Registers = std::array<Word, 8>;
using Flags = physics_contact_runtime_detail::Flags;
inline constexpr Word site = 0xc0756u;
struct Provider {
    inline static thread_local const Provider *current{};
    const void *context;
    bool (*run)(const void *, State &, Word *, const Registers &, const Flags &, Function, FP);
};

// C0756 uses the World's native light caller. Its callee preserves the
// high EAX bytes and the other registers and only pops its caller area.
// The real factory can write, recurse or throw, so the original caller
// must have published all four stack words and its complete prefix.
template<class Frame>
bool evaluate(Frame &frame, Function function) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    auto &state = frame.s;
    auto *cursor = frame.cursor;
    const auto *provider = Provider::current;
    if (!provider || frame.trace || !cursor || state.observe || state.active_mmx || state.fp.count ||
        state.image != SourcePhysicsContactImage::TitleUpdate15 || native_object_scalar_transfer::reference())
        return false;
    const auto *live = state.live_instruction_cursor();
    if (!live || cursor != live->position || !state.has_literal_service_sites(*live) ||
        (live->first_trace && *live->first_trace) || (live->second_trace && *live->second_trace)) return false;
    std::uint16_t control;
    asm volatile("fnstcw %0":"=m"(control));
    const FP fp{control, _mm_getcsr()};
    if ((control & 63u) != 63u || (fp.mxcsr & 0x1f80u) != 0x1f80u) return false;
    if constexpr (std::is_base_of_v<State, std::remove_cvref_t<decltype(state)>>) {
        if (!provider->run(provider->context, state, cursor, frame.gp, frame.flags, function, fp))
            return false;
        frame.gp = state.gp;
        frame.flags = state.flags;
        return true;
    }
#endif
    return false;
}
} // namespace halo2::native_light_scalar_transfer
