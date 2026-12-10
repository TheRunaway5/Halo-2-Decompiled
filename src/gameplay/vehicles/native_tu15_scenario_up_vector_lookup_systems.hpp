#pragma once
// Pure game logic for scenario up-vector lookup, 1AA2B0.
// Loads the default vec3 from [0x474C70], checks whether an active BSP is
// mounted at [0x4ECC20], validates ECX against [[0x4ECC1C]+0x160], and stores
// the resolved (or default) vec3 into [EAX].
#include <cstddef>
#include <cstdint>

namespace halo2::native_scenario_up_vector_lookup {

inline constexpr std::uint32_t active_bsp_ptr_global = 0x4ecc20u;
inline constexpr std::uint32_t default_vec3_ptr_global = 0x474c70u;
inline constexpr std::uint32_t bsp_globals_ptr_global = 0x4ecc1cu;

struct BspGlobals {
    std::uint8_t reserved_00[0x160];
    std::uint32_t vector_count;
    std::uint32_t vector_array_ptr;
};
static_assert(offsetof(BspGlobals, vector_count) == 0x160u);
static_assert(offsetof(BspGlobals, vector_array_ptr) == 0x164u);

namespace scenario_up_vector_lookup {

enum class Access : unsigned {
    active_bsp_ptr_read,
    default_vec3_ptr_read,
    default_x_read,
    default_y_read,
    default_z_read,
    bsp_globals_ptr_read,
    vector_count_read,
    vector_array_ptr_read,
    sample_x_read,
    sample_y_read,
    sample_z_read,
    out_x_write,
    out_y_write,
    out_z_write,
};

enum class Outcome : unsigned {
    no_active_bsp,
    negative_index,
    index_oob,
    resolved_vec3,
};

template<class Memory, class Frame>
Outcome run(Memory &memory, Frame &frame) {
    using enum Access;
    frame.push_ebx();
    const std::uint32_t active_bsp = memory.load32(active_bsp_ptr_read, active_bsp_ptr_global);
    const bool has_bsp = frame.test_nonzero(active_bsp);
    frame.push_esi_edi();

    const std::uint32_t def_ptr = memory.load32(default_vec3_ptr_read, default_vec3_ptr_global);
    std::uint32_t vx = memory.load32(default_x_read, def_ptr + 0x0u);
    std::uint32_t vy = memory.load32(default_y_read, def_ptr + 0x4u);
    std::uint32_t vz = memory.load32(default_z_read, def_ptr + 0x8u);

    Outcome outcome = Outcome::no_active_bsp;
    if (has_bsp) {
        const std::uint32_t idx = frame.index_reg();
        const bool is_neg = frame.test_index_negative(idx);
        const std::uint32_t bsp_globals = memory.load32(bsp_globals_ptr_read, bsp_globals_ptr_global);
        if (is_neg) {
            outcome = Outcome::negative_index;
        } else {
            const std::uint32_t count = memory.load32(
                vector_count_read, bsp_globals + offsetof(BspGlobals, vector_count));
            if (!frame.is_index_in_bounds(idx, count)) {
                outcome = Outcome::index_oob;
            } else {
                const std::uint32_t arr = memory.load32(
                    vector_array_ptr_read, bsp_globals + offsetof(BspGlobals, vector_array_ptr));
                const std::uint32_t elem = frame.compute_elem_ptr(arr, idx);
                vx = memory.load32(sample_x_read, elem + 0x0u);
                vy = memory.load32(sample_y_read, elem + 0x4u);
                vz = memory.load32(sample_z_read, elem + 0x8u);
                outcome = Outcome::resolved_vec3;
            }
        }
    }

    const std::uint32_t out_ptr = frame.set_out_ptr();
    memory.store32(out_x_write, out_ptr + 0x0u, vx);
    memory.store32(out_y_write, out_ptr + 0x4u, vy);
    memory.store32(out_z_write, out_ptr + 0x8u, vz);
    frame.finish();
    return outcome;
}

} // namespace scenario_up_vector_lookup
} // namespace halo2::native_scenario_up_vector_lookup
