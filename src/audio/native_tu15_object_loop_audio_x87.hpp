#pragma once
// Shared x87 transcendental helpers for TU1.5 object loop audio owners.
#include "gameplay/native_tu15_x87_helpers.hpp"
#include "physics/runtime/physics_step_internal.hpp"
#include <cstdint>
#include <stdexcept>

namespace halo2::native_object_loop_audio_x87 {

inline long double fldl2e() {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    long double value;
    asm volatile("fldl2e" : "=t"(value));
    return value;
#else
    throw std::runtime_error("Required TU1.5 FLDL2E backend unavailable");
#endif
}

inline long double fldlg2() {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    long double value;
    asm volatile("fldlg2" : "=t"(value));
    return value;
#else
    throw std::runtime_error("Required TU1.5 FLDLG2 backend unavailable");
#endif
}

inline long double fyl2x(long double y, long double x, std::uint16_t &status) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    long double result;
    asm volatile("fyl2x\n\tfnstsw %1" : "=t"(result), "=m"(status) : "0"(x), "u"(y) : "st(1)");
    return result;
#else
    (void)y; (void)x; (void)status;
    throw std::runtime_error("Required TU1.5 FYL2X backend unavailable");
#endif
}

inline long double f2xm1(long double x, std::uint16_t &status) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    long double result;
    asm volatile("f2xm1\n\tfnstsw %1" : "=t"(result), "=m"(status) : "0"(x));
    return result;
#else
    (void)x; (void)status;
    throw std::runtime_error("Required TU1.5 F2XM1 backend unavailable");
#endif
}

inline long double fscale(long double x, long double exponent, std::uint16_t &status) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    long double result;
    asm volatile("fldt %3\n\tfldt %2\n\tfscale\n\tfnstsw %1\n\tfstpt %0\n\tfstp %%st(0)"
        : "=m"(result), "=m"(status) : "m"(x), "m"(exponent) : "st", "st(1)");
    return result;
#else
    (void)x; (void)exponent; (void)status;
    throw std::runtime_error("Required TU1.5 FSCALE backend unavailable");
#endif
}

inline long double frndint(long double x, std::uint16_t &status) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    long double result;
    asm volatile("frndint\n\tfnstsw %1" : "=t"(result), "=m"(status) : "0"(x));
    return result;
#else
    (void)x; (void)status;
    throw std::runtime_error("Required TU1.5 FRNDINT backend unavailable");
#endif
}

} // namespace halo2::native_object_loop_audio_x87
