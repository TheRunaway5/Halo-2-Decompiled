#pragma once

#include <cstdint>

namespace halo2::native_tu15_observed_collision_ray_entry {

// The instruction observer can inspect the full flag word before the next
// TEST replaces it. Use the physical SHL flags on x86, including a zero count.
template<class Flags>
std::uint32_t shift_object_category(Flags &flags, std::uint32_t value, std::uint32_t count) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    const auto previous = flags.bits();
    auto seed = ((previous & 0xd5u) << 8u) | ((previous >> 11u) & 1u);
    unsigned overflow{};
    asm volatile("addb $127,%%al;sahf;shll %%cl,%2;seto %%dl;lahf;movzbl %%ah,%%eax"
                 : "+&a"(seed), "=&d"(overflow), "+&r"(value) : "c"(count) : "cc");
    flags.load((seed & 0xd5u) | ((overflow & 1u) << 11u));
    return value;
#else
    return flags.shift(value, count, 4u);
#endif
}

template<class Flags>
std::uint32_t shift_object_query_mask(Flags &flags, std::uint32_t value) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    const auto previous = flags.bits();
    auto seed = ((previous & 0xd5u) << 8u) | ((previous >> 11u) & 1u);
    unsigned overflow{};
    asm volatile("addb $127,%%al;sahf;shrl $4,%2;seto %%cl;lahf;movzbl %%ah,%%eax"
                 : "+&a"(seed), "=c"(overflow), "+&r"(value) :: "cc");
    flags.load((seed & 0xd5u) | ((overflow & 1u) << 11u));
    return value;
#else
    return flags.right(value, 4u, 4u, false);
#endif
}

} // namespace halo2::native_tu15_observed_collision_ray_entry
