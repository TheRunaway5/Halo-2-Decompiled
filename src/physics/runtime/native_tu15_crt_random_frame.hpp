#pragma once

#include "halo2/detail/native_crt_image.hpp"
#include "halo2/detail/native_crt_random_seed.hpp"
#include "physics/runtime/native_tu15_object_tick.hpp"

namespace halo2::native_crt_random_frame {

namespace detail {
template<bool Multiply, class Flags>
std::uint32_t arithmetic(Flags& flags, std::uint32_t value) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    // The following source callback can read the physical flags, including
    // the bits left architecturally undefined by IMUL and multi-bit SHR.
    const auto previous = flags.bits();
    auto condition = ((previous & 0xd5u) << 8u) | ((previous >> 11u) & 1u);
    unsigned overflow;
    if constexpr (Multiply) {
        asm volatile("addb $127,%%al;sahf;imull %3,%2;seto %%dl;lahf;movzbl %%ah,%%eax"
                     : "+&a"(condition), "=&d"(overflow), "+&r"(value)
                     : "i"(native_crt_random_seed::multiplier) : "cc");
    } else {
        asm volatile("addb $127,%%al;sahf;shrl %3,%2;seto %%dl;lahf;movzbl %%ah,%%eax"
                     : "+&a"(condition), "=&d"(overflow), "+&r"(value)
                     : "i"(native_crt_random_seed::output_shift) : "cc");
    }
    flags.load((condition & 0xd5u) | ((overflow & 1u) << 11u));
    return value;
#else
    if constexpr (Multiply) return flags.product(value, native_crt_random_seed::multiplier);
    else return flags.right(value, native_crt_random_seed::output_shift, 4u, false);
#endif
}
} // namespace detail

template<bool Literal, SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15,
         class State, class ThreadContext>
void run(State& state, ThreadContext thread_context) {
    using namespace native_object_tick_detail::boundary;
    constexpr auto pc = native_crt_image::Addresses<Image>::crt;
    constexpr auto context_seed_offset = 0x14u;
    Port<State, true, Literal> port{state, nullptr, nullptr, {}};
    auto& g = port.gp;
    auto& flags = port.flags;

    port.call(pc(0x32c075u), pc(0x32c07au), pc(0x330179u), thread_context);
    port.at(pc(0x32c07au));
    g[ecx] = physics_step_detail::r(state.memory, g[eax] + context_seed_offset, 4u);
    port.at(pc(0x32c07du));
    g[ecx] = detail::arithmetic<true>(flags, g[ecx]);
    port.at(pc(0x32c083u));
    g[ecx] = flags.plus(g[ecx], native_crt_random_seed::increment, 4u);
    port.at(pc(0x32c089u));
    physics_step_detail::w(state.memory, state.observe, pc(0x32c089u), g[eax] + context_seed_offset, 4u, g[ecx]);
    port.at(pc(0x32c08cu));
    g[eax] = g[ecx];
    port.at(pc(0x32c08eu));
    g[eax] = detail::arithmetic<false>(flags, g[eax]);
    port.at(pc(0x32c091u));
    g[eax] = flags.logic(g[eax] & native_crt_random_seed::output_mask, 4u);
    port.ret(pc(0x32c096u), 0);
}

} // namespace halo2::native_crt_random_frame
