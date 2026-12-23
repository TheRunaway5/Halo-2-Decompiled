#pragma once
// Pure native domain logic for sampling a random unit direction vector from the lookup table (148DE0).
#include <cstddef>
#include <cstdint>

namespace halo2::native_effect_particle_frame_sample_unit_direction_table {

inline constexpr std::uint32_t kLcgMultiplier = 0x19660du;
inline constexpr std::uint32_t kLcgIncrement = 0x3c6ef35fu;
inline constexpr std::uint32_t kDirectionTableCount = 0x402u;
inline constexpr std::uint32_t kDirectionTableAddr = 0x44b8e8u;

struct Vec3Bits {
    std::uint32_t x;
    std::uint32_t y;
    std::uint32_t z;
};
static_assert(offsetof(Vec3Bits, x) == 0x0u);
static_assert(offsetof(Vec3Bits, y) == 0x4u);
static_assert(offsetof(Vec3Bits, z) == 0x8u);
static_assert(sizeof(Vec3Bits) == 0xcu);

namespace effect_particle_frame_sample_unit_direction_table {

enum class Access : unsigned {
    rng_seed_r,
    rng_seed_w,
    table_x_r,
    out_x_w,
    table_y_r,
    out_y_w,
    table_z_r,
    out_z_w,
};

enum class Outcome : unsigned {
    sampled,
};

template<class Memory, class Adapter>
Outcome run(Memory &memory, Adapter &adapter) {
    const std::uint32_t seed_ptr = adapter.seed_ptr();
    const std::uint32_t seed = memory.load32(Access::rng_seed_r, seed_ptr);
    const std::uint32_t next_seed = adapter.advance_lcg(seed);
    memory.store32(Access::rng_seed_w, seed_ptr, next_seed);
    const std::uint32_t entry_ptr = adapter.compute_entry_ptr(next_seed);
    adapter.begin_copy();
    const std::uint32_t x = memory.load32(Access::table_x_r, entry_ptr + offsetof(Vec3Bits, x));
    const std::uint32_t out_ptr = adapter.select_out_ptr();
    memory.store32(Access::out_x_w, out_ptr + offsetof(Vec3Bits, x), x);
    const std::uint32_t y = memory.load32(Access::table_y_r, entry_ptr + offsetof(Vec3Bits, y));
    memory.store32(Access::out_y_w, out_ptr + offsetof(Vec3Bits, y), y);
    const std::uint32_t z = memory.load32(Access::table_z_r, entry_ptr + offsetof(Vec3Bits, z));
    memory.store32(Access::out_z_w, out_ptr + offsetof(Vec3Bits, z), z);
    adapter.finish();
    return Outcome::sampled;
}

} // namespace effect_particle_frame_sample_unit_direction_table
} // namespace halo2::native_effect_particle_frame_sample_unit_direction_table
