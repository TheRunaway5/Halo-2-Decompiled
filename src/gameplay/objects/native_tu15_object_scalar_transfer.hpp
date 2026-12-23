#pragma once

#include "halo2/physics_contact_runtime.hpp"
#include <bit>
#include <cstdint>
#include <cstdlib>
#include <emmintrin.h>
#include <type_traits>

namespace halo2::physics_world_runtime_detail { struct WorldState; }

namespace halo2::native_object_scalar_transfer {
using Word = std::uint32_t;
using Services = SourcePhysicsContactRuntimeServices;
inline constexpr Word first = 0x17c47cu, second = 0x17c497u, contrail = 0x17eb76u;
inline constexpr Word emitter = 0xbcb70u, parameters = 0x18fc9du, source_scale = 0x18d616u;

struct Function {
    Word object, name, output;
};
// At BCBAC the caller and the five saves have retired. The remaining
// branches still own every child, later argument read and output write.
struct Prepared {
    Function function;
    Word rows, body, flags;
};
using Parent = physics_world_runtime_detail::WorldState;
using Authored = void (*)(Parent &, const Prepared &);
void run_authored(Parent &, const Prepared &);
using AudioAuthored = void (*)(SourcePhysicsContactMemory &, const Services &, SourcePhysicsContactRuntimeAbi &,
                              const Prepared &);
void run_audio_authored(SourcePhysicsContactMemory &, const Services &, SourcePhysicsContactRuntimeAbi &,
                        const Prepared &);
struct Continuation {
    Authored run{};
    Prepared input{};
};
struct AudioContinuation {
    void (*resume)(const void *, SourcePhysicsContactRuntimeAbi &, const Prepared &){};
    Prepared input{};
};
struct Saved {
    Word ecx, ebx, ebp, esi, edi;
};
struct Query {
    Function function;
    Saved saved;
    Word stack, site;
    // 17C47C reads the owner between its second and third pushes.
    Word owner_address{};
    Continuation *continuation{};
    AudioContinuation *audio{};
};
struct Result {
    bool admitted{}, active{};
    Word body{}, value{};
};
// The emitter has already initialized its caller area. Keep its value
// arguments and answer together through the ordinary World entry.
struct Emitter {
    Function input;
    Result answer{};
};
struct Provider {
    inline static thread_local const Provider *current{};
    const void *context;
    Result (*run)(const void *, const SourcePhysicsContactMemory &, const Services &, Word *, Query) noexcept;
};
inline bool reference() {
    static const bool enabled = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_OBJECT_SCALAR_TRANSFER");
        return value && *value;
    }();
    return enabled;
}

inline void registers(auto &g, const Result &result) {
    // The 0xBCB99 byte store aliases the saved ECX. EDX is still the
    // object body and MOVZX/SHR left only the active byte in EAX.
    g[0] = Word(result.active);
    g[1] &= 0x00ffffffu;
    g[2] = result.body;
}

template<Word Site, class Frame>
Result attempt(Frame &frame, Function function, Word owner_address = 0) {
    static_assert(Site == first || Site == second || Site == contrail);
    const auto *provider = Provider::current;
    if (!provider || !frame.cursor || frame.trace || reference()) return {};
    if constexpr (requires { frame.watched; }) if (frame.watched) return {};
    auto &state = frame.s;
    if (state.observe || state.active_mmx || state.fp.count > 8 ||
        state.image != SourcePhysicsContactImage::TitleUpdate15) return {};
    const auto *live = state.live_instruction_cursor();
    if (!live || frame.cursor != live->position || !state.has_literal_service_sites(*live) ||
        (live->first_trace && *live->first_trace) || (live->second_trace && *live->second_trace)) return {};

    auto &g = frame.gp;
    const Saved saved{g[1], g[3], g[5], g[6], g[7]};
    Query query{function, saved, g[4], Site, owner_address};
    Continuation continuation;
    constexpr bool authored_marker =
        (Site == first || Site == contrail) && std::is_convertible_v<decltype(&state), Parent *>;
    if constexpr (authored_marker) {
        if (!state.fp.count && !state.fp.top && !(state.other_flags & 0x400u) &&
            (Site != contrail || (g[0] == function.object && g[1] == function.name)))
            query.continuation = &continuation;
    }
    const auto result = provider->run(provider->context, state.memory, state.services, frame.cursor, query);
    if (!result.admitted) return {};
    frame.previous = Site;
    if constexpr (authored_marker) {
        if (continuation.run) {
            // The native window has closed. As in Port::enter, a throwing
            // descendant publishes its own stopped state to the caller.
            state.gp = g;
            state.flags = frame.flags;
            continuation.run(state, continuation.input);
            g = state.gp;
            frame.flags = state.flags;
            return {true, bool(g[0] & 255u), result.body, 0};
        }
    }
    registers(g, result);
    state.xmm[4] = _mm_setzero_ps();
    if (result.active) state.xmm[0] = _mm_castsi128_ps(_mm_cvtsi32_si128(std::bit_cast<int>(result.value)));
    // Constant exits end with TEST zero, CMP-equal or XOR AL,AL.
    frame.flags.logic(0, 4);
    // These callers export the most recent child on a subsequent fault.
    state.gp = g;
    state.flags = frame.flags;
    return result;
}

// 18D5A0 and 18F9B0 keep their working state in an ABI packet. The
// publication root uses a fresh one, with its arguments already installed.
template<Word Site>
Result loop_scale(const SourcePhysicsContactMemory &memory, const Services &services,
                  SourcePhysicsContactRuntimeAbi &abi, const SourcePhysicsContactRecordObserver &observer,
                  Function function) noexcept(Site == emitter) {
    static_assert(Site == emitter || Site == parameters || Site == source_scale);
    const auto *provider = Provider::current;
    const auto *fp = abi.floating_point ? &*abi.floating_point : nullptr;
    if (!provider || reference() || observer || abi.active_mmx || abi.x87_depth > 8 || !fp ||
        (fp->x87_control_word & 0xe0ffu) != 0x7fu || (fp->mxcsr & 0xffff1f80u) != 0x1f80u) return {};
    auto &g = abi.gp;
    constexpr Word prepared = Site == emitter ? 16u : 0u;
    if (g[4] > 0xffffffffu - prepared) return {};
    const Saved saved{g[1], g[3], g[5], g[6], g[7]};
    Query query{function, saved, g[4] + prepared, Site};
    AudioContinuation next;
    if constexpr (Site != emitter) {
        if (!abi.x87_depth && !(abi.x87_status & 0x3800u) &&
            !(abi.eflags & 0x400u) && function.object == g[0] && function.name == g[2] &&
            function.output == g[1])
            query.audio = &next;
    }
    const auto result = provider->run(provider->context, memory, services, services.instruction_cursor.position, query);
    if (!result.admitted) return {};
    if constexpr (Site != emitter) {
        // The prefix window has closed. Every service from BCBAC onward
        // can install observers, replace stack words or stop the child.
        if (next.resume) {
            next.resume(provider->context, abi, next.input);
            return {true, bool(g[0] & 255u), result.body, 0};
        }
    }
    registers(g, result);
    g[4] += prepared;
    abi.xmm[4] = {};
    if (result.active) abi.xmm[0] = {result.value, 0, 0, 0};
    abi.eflags = (abi.eflags & ~0x8d5u) | 0x44u;
    return result;
}
} // namespace halo2::native_object_scalar_transfer
