#pragma once
#include "halo2/source_objective_waypoint_tu15.hpp"
#include <xmmintrin.h>

namespace halo2::source_objective_waypoint_draw_tu15_detail {
template<class T>T read(const SourcePhysicsContactMemory& memory,std::uint32_t address) {
    T value;
    memory.read(address,std::as_writable_bytes(std::span(&value,1)));
    return value;
}

inline float add(float a,float b) {
    auto result=_mm_set_ss(a);
    asm volatile("addss %1,%0":"+x"(result):"x"(_mm_set_ss(b)));
    return _mm_cvtss_f32(result);
}

inline float subtract(float a,float b) {
    auto result=_mm_set_ss(a);
    asm volatile("subss %1,%0":"+x"(result):"x"(_mm_set_ss(b)));
    return _mm_cvtss_f32(result);
}

inline float multiply(float a,float b) {
    auto result=_mm_set_ss(a);
    asm volatile("mulss %1,%0":"+x"(result):"x"(_mm_set_ss(b)));
    return _mm_cvtss_f32(result);
}

inline float divide(float a,float b) {
    auto result=_mm_set_ss(a);
    asm volatile("divss %1,%0":"+x"(result):"x"(_mm_set_ss(b)));
    return _mm_cvtss_f32(result);
}

inline float from_int(int value) {
    return _mm_cvtss_f32(_mm_cvtsi32_ss(_mm_setzero_ps(),value));
}
}
