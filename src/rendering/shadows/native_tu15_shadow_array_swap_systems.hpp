#pragma once
// Native TU1.5 shadow sort array swap, entered at 166C30
// (source_shadow_array_swap_tu15_generated.cpp): swaps two entries at signed
// 16-bit indices across the four parallel shadow-sorting arrays stored in a
// shadow sort descriptor (primary 32-bit keys at +0x0C, primary 16-bit indices
// at +0x08, secondary 32-bit keys at +0x10, secondary 16-bit indices at +0x14).
//
//   shadow_array_swap::swap   166C30(AX = first, CX = second, EDX = descriptor)
#include "physics/runtime/native_tu15_object_tick_systems.hpp"
#include <cstddef>
#include <cstdint>

namespace halo2::native_shadow_array_swap {
using native_object_update::at;
using native_object_update::widen16;

struct ShadowSortDescriptorLayout {
    std::uint8_t pad0[0x8u];
    std::uint32_t primary_indices;
    std::uint32_t primary_keys;
    std::uint32_t secondary_keys;
    std::uint32_t secondary_indices;
};
static_assert(offsetof(ShadowSortDescriptorLayout, primary_indices) == 0x8u);
static_assert(offsetof(ShadowSortDescriptorLayout, primary_keys) == 0xcu);
static_assert(offsetof(ShadowSortDescriptorLayout, secondary_keys) == 0x10u);
static_assert(offsetof(ShadowSortDescriptorLayout, secondary_indices) == 0x14u);

namespace shadow_array_swap {
enum class Access {
    primary_keys_ptr_a,
    primary_key_second_read,
    primary_key_first_read,
    primary_key_first_write,
    primary_keys_ptr_b,
    primary_key_second_write,
    primary_indices_ptr_a,
    primary_index_first_read,
    primary_index_second_read,
    primary_index_first_write,
    primary_indices_ptr_b,
    primary_index_second_write,
    secondary_keys_ptr_a,
    secondary_key_first_read,
    secondary_key_second_read,
    secondary_key_first_write,
    secondary_keys_ptr_b,
    secondary_key_second_write,
    secondary_indices_ptr_a,
    secondary_index_first_read,
    secondary_index_second_read,
    secondary_index_first_write,
    secondary_indices_ptr_b,
    secondary_index_second_write,
};

enum class Outcome { swapped };

template<class Memory, class Frame>
Outcome swap(Memory &memory, Frame &frame, std::uint32_t descriptor, std::uint16_t first_raw, std::uint16_t second_raw) {
    using enum Access;
    const std::uint32_t first = widen16(first_raw);
    const std::uint32_t second = widen16(second_raw);

    const std::uint32_t pk_a = memory.load32(primary_keys_ptr_a, at(descriptor, offsetof(ShadowSortDescriptorLayout, primary_keys)));
    frame.widened_indices(first, second);
    const std::uint32_t pk_second = memory.load32(primary_key_second_read, pk_a + second * 4u);
    frame.save_edi();
    const std::uint32_t pk_first = memory.load32(primary_key_first_read, pk_a + first * 4u);
    memory.store32(primary_key_first_write, pk_a + first * 4u, pk_second);
    const std::uint32_t pk_b = memory.load32(primary_keys_ptr_b, at(descriptor, offsetof(ShadowSortDescriptorLayout, primary_keys)));
    memory.store32(primary_key_second_write, pk_b + second * 4u, pk_first);

    const std::uint32_t pi_a = memory.load32(primary_indices_ptr_a, at(descriptor, offsetof(ShadowSortDescriptorLayout, primary_indices)));
    const std::uint16_t pi_first = memory.load16(primary_index_first_read, pi_a + first * 2u);
    const std::uint16_t pi_second = memory.load16(primary_index_second_read, pi_a + second * 2u);
    memory.store16(primary_index_first_write, pi_a + first * 2u, pi_second);
    const std::uint32_t pi_b = memory.load32(primary_indices_ptr_b, at(descriptor, offsetof(ShadowSortDescriptorLayout, primary_indices)));
    memory.store16(primary_index_second_write, pi_b + second * 2u, pi_first);

    const std::uint32_t sk_a = memory.load32(secondary_keys_ptr_a, at(descriptor, offsetof(ShadowSortDescriptorLayout, secondary_keys)));
    const std::uint32_t sk_first = memory.load32(secondary_key_first_read, sk_a + first * 4u);
    const std::uint32_t sk_second = memory.load32(secondary_key_second_read, sk_a + second * 4u);
    memory.store32(secondary_key_first_write, sk_a + first * 4u, sk_second);
    const std::uint32_t sk_b = memory.load32(secondary_keys_ptr_b, at(descriptor, offsetof(ShadowSortDescriptorLayout, secondary_keys)));
    memory.store32(secondary_key_second_write, sk_b + second * 4u, sk_first);

    const std::uint32_t si_a = memory.load32(secondary_indices_ptr_a, at(descriptor, offsetof(ShadowSortDescriptorLayout, secondary_indices)));
    const std::uint16_t si_first = memory.load16(secondary_index_first_read, si_a + first * 2u);
    const std::uint16_t si_second = memory.load16(secondary_index_second_read, si_a + second * 2u);
    memory.store16(secondary_index_first_write, si_a + first * 2u, si_second);
    const std::uint32_t si_b = memory.load32(secondary_indices_ptr_b, at(descriptor, offsetof(ShadowSortDescriptorLayout, secondary_indices)));
    memory.store16(secondary_index_second_write, si_b + second * 2u, si_first);

    return Outcome::swapped;
}
} // namespace shadow_array_swap
} // namespace halo2::native_shadow_array_swap
