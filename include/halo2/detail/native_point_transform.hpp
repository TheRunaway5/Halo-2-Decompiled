#pragma once

#include <cstdint>

namespace halo2::native_point_transform {

inline constexpr unsigned size=3;
inline constexpr unsigned scale_offset=0;
inline constexpr auto unit_scale_address=0x46a0d0u;

struct BasisRow {
    std::uint32_t z,y,x,translation;
};

constexpr BasisRow basis(unsigned lane) {
    const auto offset=lane*4u;
    return {0x1cu+offset,0x10u+offset,4u+offset,0x28u+offset};
}

template<class Transform> void run(Transform &transform) {
    transform.open();
    if (transform.needs_scale()) {
        for (unsigned lane=0;lane<size;++lane)
            transform.scale(lane);
    }
    for (unsigned lane=0;lane<size;++lane)
        transform.output(lane,basis(lane));
    transform.finish();
}

} // namespace halo2::native_point_transform
