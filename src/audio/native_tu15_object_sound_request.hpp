#pragma once

#include "audio/native_tu15_object_sound_transfer.hpp"
#include "halo2/source_runtime_write_protection.hpp"
#include <array>
#include <exception>

namespace halo2::native_object_sound_transfer {

// AX and ECX are register inputs. The four preserved registers are
// written by the frame owner before the shared 18F9B0 body starts.
struct EmitterInput {
    Word loop, destination, entry_sp;
};
void build_emitter(Memory &, Abi &, SourcePhysicsFactoryFloatingPoint, const Services &, EmitterInput);

using RequestWords = std::array<Word, 8>;
struct RequestPrefix {
    const RequestWords &words;
    Word entry_sp;
    SourceRuntimeNativeWriteWindow &stack;
    void *reservation;
    void (*release)(void *) noexcept;
    void store(Word address, Word value, unsigned width = 4u) const noexcept {
        if (!stack.store(address, std::as_bytes(std::span(&value, 1)).first(width))) std::terminate();
    }
};
void submit_request(Memory &, Abi &, SourcePhysicsFactoryFloatingPoint, const Services &, RequestPrefix);

// Bound only around 18EE50. The two register calls can use the existing
// emitter and location kernels. Only 18D7FA can submit a mixer request.
enum class FrameCall { emitter, location };
struct RequestProvider {
    inline static thread_local const RequestProvider *current{};
    const void *context;
    std::optional<bool> (*submit)(const void *, Memory &, const Services &, Abi &, const RequestWords &);
    bool (*frame)(const void *, Memory &, const Services &, Abi &, FrameCall);
};
inline bool frame_call(Memory &memory, const Services &services, Abi &abi, const Observer &observe, FrameCall call) {
    const auto *provider = RequestProvider::current;
    return provider && !observe && provider->frame(provider->context, memory, services, abi, call);
}
// AL includes the live mixer's completion override. An empty result
// leaves the caller and its stack untouched.
inline std::optional<bool> submit(Memory &memory, const Services &services, Abi &abi, const Observer &observe,
                                  const RequestWords &words) {
    const auto *provider = RequestProvider::current;
    if (!provider || observe) return {};
    return provider->submit(provider->context, memory, services, abi, words);
}
} // namespace halo2::native_object_sound_transfer
