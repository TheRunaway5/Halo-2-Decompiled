#pragma once
#include <xmmintrin.h>

// Both inputs can carry distinct NaN payloads. Preserve the scalar destination
// operand and the three unchanged upper lanes across commutative operations.
namespace halo2::native_scalar_sse {
inline __m128 mul_scalar(__m128 lhs, __m128 rhs) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    asm volatile("mulss %1,%0" : "+x"(lhs) : "x"(rhs) : "memory");
    return lhs;
#else
    return _mm_mul_ss(lhs, rhs);
#endif
}
inline __m128 add_scalar(__m128 lhs, __m128 rhs) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    asm volatile("addss %1,%0" : "+x"(lhs) : "x"(rhs) : "memory");
    return lhs;
#else
    return _mm_add_ss(lhs, rhs);
#endif
}
} // namespace halo2::native_scalar_sse
