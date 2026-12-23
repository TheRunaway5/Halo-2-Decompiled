#pragma once
#include "physics/runtime/physics_step_internal.hpp"
#include <cstddef>

namespace halo2::native_live_support {
// The glibc x86-64 implementation of fesetenv retains the current x87
// condition flags. A fault immediately after CB59E rounds a float and can
// leave C1 set on return to the host. Use the saved x87 environment at this
// public entry, including exceptional exits. The in-game ABI remains in
// WorldState. A caller with live physical registers keeps the usual scope.
#if defined(__linux__) && defined(__x86_64__) && defined(__GLIBC__) && \
    (defined(__GNUC__) || defined(__clang__))
struct FpScope {
    static_assert(sizeof(std::fenv_t)==32 && offsetof(std::fenv_t,__tags)==8 &&
                  offsetof(std::fenv_t,__mxcsr)==28);
    unsigned mx;
    std::fenv_t env;
    explicit FpScope(physics_step_detail::FP fp) : mx(_mm_getcsr()) {
        if ((fp.x87_control_word & 0x3f)!=0x3f || (fp.mxcsr & 0x1f80)!=0x1f80)
            throw std::runtime_error("Unmasked source physics step FP exception owner unavailable");
        if (std::fegetenv(&env)!=0)
            throw std::runtime_error("Original physics step FP environment unavailable");
        asm volatile("fldcw %0" :: "m"(fp.x87_control_word) : "memory");
        _mm_setcsr(fp.mxcsr);
    }
    ~FpScope() noexcept {
        // FLDENV restores tags, TOP, control/status and instruction/data
        // pointers, but no physical register data. Require an empty tag word
        // and masked incoming exceptions for this exact restoration.
        if (env.__tags==0xffff && (env.__control_word & 0x3f)==0x3f) {
            asm volatile("fldenv %0" :: "m"(env) : "memory", "st", "st(1)", "st(2)",
                         "st(3)", "st(4)", "st(5)", "st(6)", "st(7)");
        } else {
            std::fesetenv(&env);
        }
        _mm_setcsr(mx);
    }
    FpScope(const FpScope&)=delete;
    FpScope& operator=(const FpScope&)=delete;
};
#else
using FpScope=physics_step_detail::FpScope;
#endif
} // namespace halo2::native_live_support
