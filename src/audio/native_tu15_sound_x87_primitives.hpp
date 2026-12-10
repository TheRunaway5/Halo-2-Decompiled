#pragma once
// Exact x87 transcendental and spill primitives shared by native TU1.5 sound
// gain / attenuation owners (220000, 220200, 127CF0). Mirrors the host x87
// execution and C1 status capture of the TU1.5 runtime.
#include <bit>
#include <cstdint>
#include <stdexcept>

namespace halo2::native_sound_x87_detail {

inline long double fldl2e() {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    long double value;
    asm volatile("fldl2e" : "=t"(value));
    return value;
#else
    throw std::runtime_error("Required original x87 FLDL2E native implementation unavailable");
#endif
}

inline long double fldlg2() {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    long double value;
    asm volatile("fldlg2" : "=t"(value));
    return value;
#else
    throw std::runtime_error("Required original x87 FLDLG2 native implementation unavailable");
#endif
}

inline long double frndint(long double x, std::uint16_t &status) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    long double result;
    asm volatile("frndint\n\tfnstsw %1" : "=t"(result), "=m"(status) : "0"(x));
    return result;
#else
    throw std::runtime_error("Required TU1.5 FRNDINT backend unavailable");
#endif
}

inline long double f2xm1(long double x, std::uint16_t &status) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    long double result;
    asm volatile("f2xm1\n\tfnstsw %1" : "=t"(result), "=m"(status) : "0"(x));
    return result;
#else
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
    throw std::runtime_error("Required TU1.5 FSCALE backend unavailable");
#endif
}

inline long double fyl2x(long double y, long double x, std::uint16_t &status) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    long double result;
    asm volatile("fyl2x\n\tfnstsw %1" : "=t"(result), "=m"(status) : "0"(x), "u"(y) : "st(1)");
    return result;
#else
    throw std::runtime_error("Required TU1.5 FYL2X backend unavailable");
#endif
}

inline std::uint32_t single_spill(long double x, std::uint16_t &status) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    float result;
    std::uint16_t actual;
    asm volatile("fldt %2\n\tfstps %0\n\tfnstsw %1"
                 : "=m"(result), "=m"(actual) : "m"(x) : "st");
    status = (status & ~0x200u) | (actual & 0x200u);
    return std::bit_cast<std::uint32_t>(result);
#else
    throw std::runtime_error("Required TU1.5 FSTP32 backend unavailable");
#endif
}

} // namespace halo2::native_sound_x87_detail
