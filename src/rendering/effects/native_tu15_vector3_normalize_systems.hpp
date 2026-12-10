#pragma once
// Native TU1.5 3D vector normalization (4EFA0).
// Computes x^2 + y^2 + z^2 in scalar SSE, tests whether the squared length is
// nonzero (or NaN, matching LAHF / TEST AH, 0x44 / JNP), and when so divides
// 1.0f by sqrt(len_sq) in x87 and scales all three vector components in place.
#include <cstdint>

namespace halo2::native_vector3_normalize {

inline constexpr std::uint32_t zero_constant = 0x46a0e8u;
inline constexpr std::uint32_t one_constant = 0x46a0d0u;

enum class Access {
    load_y,
    load_z,
    load_x,
    load_zero,
    spill_squared_length,
    reload_squared_length,
    load_one,
    scale_load_x,
    scale_store_x,
    scale_load_y,
    scale_store_y,
    scale_load_z,
    scale_store_z,
    count,
};

template<class Memory, class Frame>
void normalize(Memory &memory, Frame &frame, std::uint32_t vector) {
    using enum Access;
    frame.open_frame();
    const auto y = memory.load32(load_y, vector + 4u);
    const auto z = memory.load32(load_z, vector + 8u);
    const auto x = memory.load32(load_x, vector);

    const auto squared_length = frame.squared_length(x, y, z);
    frame.test_squared_length(memory.load32(load_zero, zero_constant));
    memory.store32(spill_squared_length, frame.scratch_slot(), squared_length);
    frame.publish_return(vector);

    if (frame.needs_scale()) {
        frame.load_length_root(memory.load32(reload_squared_length, frame.scratch_slot()));
        frame.invert_length(memory.load32(load_one, one_constant));

        frame.duplicate_scale_x();
        const auto scaled_x = frame.scale_component(memory.load32(scale_load_x, vector));
        memory.store32(scale_store_x, vector, scaled_x);
        frame.pop_component();

        frame.duplicate_scale_y();
        const auto scaled_y = frame.scale_component(memory.load32(scale_load_y, vector + 4u));
        memory.store32(scale_store_y, vector + 4u, scaled_y);
        frame.pop_component();

        const auto scaled_z = frame.scale_component(memory.load32(scale_load_z, vector + 8u));
        memory.store32(scale_store_z, vector + 8u, scaled_z);
        frame.pop_component();
    }
    frame.finish();
}

} // namespace halo2::native_vector3_normalize
