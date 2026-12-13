#pragma once
// Shared native x87 inline-asm helpers for TU1.5 native adapters that retain
// original x87 spill C1 status, transcendental status (C1/C2), and integer
// multiply semantics.
#include <bit>
#include <cstdint>
#include <stdexcept>

namespace halo2::native_tu15_x87 {

inline std::uint32_t single_spill(long double x, std::uint16_t &status) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    float result;
    std::uint16_t actual;
    asm volatile("fldt %2\n\tfstps %0\n\tfnstsw %1"
        : "=m"(result), "=m"(actual) : "m"(x) : "st");
    status = std::uint16_t((status & ~0x200u) | (actual & 0x200u));
    return std::bit_cast<std::uint32_t>(result);
#else
    (void)x; (void)status;
    throw std::runtime_error("Required TU1.5 FSTP32 backend unavailable");
#endif
}

inline std::uint64_t double_spill(long double x, std::uint16_t &status) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    double result;
    std::uint16_t actual;
    asm volatile("fldt %2\n\tfstpl %0\n\tfnstsw %1"
        : "=m"(result), "=m"(actual) : "m"(x) : "st");
    status = std::uint16_t((status & ~0x200u) | (actual & 0x200u));
    return std::bit_cast<std::uint64_t>(result);
#else
    (void)x; (void)status;
    throw std::runtime_error("Required TU1.5 FSTP64 backend unavailable");
#endif
}

inline long double fpatan(long double y, long double x) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    long double result;
    asm volatile("fpatan" : "=t"(result) : "0"(x), "u"(y) : "st(1)");
    return result;
#else
    (void)y; (void)x;
    throw std::runtime_error("Required TU1.5 FPATAN backend unavailable");
#endif
}

inline long double fpatan(long double y, long double x, std::uint16_t &status) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    long double result;
    std::uint16_t actual;
    asm volatile("fpatan\n\tfnstsw %1" : "=t"(result), "=m"(actual) : "0"(x), "u"(y) : "st(1)");
    status = std::uint16_t((status & ~0x200u) | (actual & 0x200u));
    return result;
#else
    (void)y; (void)x; (void)status;
    throw std::runtime_error("Required TU1.5 FPATAN backend unavailable");
#endif
}

inline long double integer_multiply(long double x, std::int32_t integer, std::uint16_t &status) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    long double result;
    asm volatile("fimull %3\n\tfnstsw %1" : "=t"(result), "=m"(status) : "0"(x), "m"(integer));
    return result;
#else
    (void)x; (void)integer; (void)status;
    throw std::runtime_error("Required TU1.5 FIMUL32 backend unavailable");
#endif
}

inline long double fcos(long double x, std::uint16_t &status) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    long double result;
    asm volatile("fcos\n\tfnstsw %1" : "=t"(result), "=m"(status) : "0"(x));
    return result;
#else
    (void)x; (void)status;
    throw std::runtime_error("Required TU1.5 FCOS backend unavailable");
#endif
}

inline long double fsin(long double x, std::uint16_t &status) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    long double result;
    asm volatile("fsin\n\tfnstsw %1" : "=t"(result), "=m"(status) : "0"(x));
    return result;
#else
    (void)x; (void)status;
    throw std::runtime_error("Required TU1.5 FSIN backend unavailable");
#endif
}

inline std::uint32_t integer_spill(long double x, std::uint16_t &status) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    std::uint32_t result;
    std::uint16_t actual;
    asm volatile("fldt %2\n\tfistpl %0\n\tfnstsw %1"
        : "=m"(result), "=m"(actual) : "m"(x) : "st");
    status = std::uint16_t((status & ~0x200u) | (actual & 0x200u));
    return result;
#else
    (void)x; (void)status;
    throw std::runtime_error("Required TU1.5 FISTP32 backend unavailable");
#endif
}

inline long double root(long double x) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    long double out;
    asm volatile("fldt %1\n\tfsqrt\n\tfstpt %0" : "=m"(out) : "m"(x) : "st");
    return out;
#else
    (void)x;
    throw std::runtime_error("Required TU1.5 FSQRT backend unavailable");
#endif
}

} // namespace halo2::native_tu15_x87
