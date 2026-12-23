#pragma once
#include "audio/native_tu15_object_sound_transfer.hpp"
#include <xmmintrin.h>

namespace halo2::native_frame_audio_root {
using native_object_sound_transfer::Word;
using native_object_sound_transfer::Memory;
using native_object_sound_transfer::Services;
using native_object_sound_transfer::Abi;
using native_object_sound_transfer::Observer;
struct Request { Word object, loop_row; };
struct Distance { Word resume, structure, portal, point; };
using Vectors = __m128[8];
enum class Answer { checked, inactive, located };
struct Provider {
    inline static thread_local const Provider *current{};
    const void *context;
    Answer (*invoke)(const void *, Memory &, const Services &, Abi &, Request);
    bool (*distance)(const void *, Memory &, const Services &, Abi &, Vectors &, Distance){};
};
inline Answer resolve(Memory &memory, const Services &services, Abi &abi, const Observer &observe, Request input) {
    const auto *route = Provider::current;
    if (!route || observe) return Answer::checked;
    return route->invoke(route->context, memory, services, abi, input);
}
} // namespace halo2::native_frame_audio_root
