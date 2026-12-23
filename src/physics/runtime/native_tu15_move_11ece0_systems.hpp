#pragma once

#include "physics/runtime/native_tu15_basis_matrix_systems.hpp"
#include <cstddef>
#include <cstdint>

namespace halo2::native_move_11ece0::logic {
using Word = std::uint32_t;
namespace sse = native_basis_matrix::sse;
using native_object_update::none;
using native_object_update::widen16;

// Floating fields retain their IEEE bits, including signaling NaNs. All
// arithmetic is scalar SSE with the TU1.5 operand and rounding order.
struct Point { Word x, y, z; };
struct Matrix { Word scale; Point forward, left, up, position; };
struct Volume {
    Word name;
    std::int16_t object_name;
    std::uint16_t reserved;
    Word node_name;
    Point forward, up, position, extent;
    std::byte trailing[8];
};
static_assert(sizeof(Matrix) == 0x34 && offsetof(Matrix, position) == 0x28);
static_assert(sizeof(Volume) == 0x44 && offsetof(Volume, object_name) == 4 &&
              offsetof(Volume, node_name) == 8 && offsetof(Volume, forward) == 0xc &&
              offsetof(Volume, up) == 0x18 && offsetof(Volume, position) == 0x24 &&
              offsetof(Volume, extent) == 0x30);

inline constexpr Word scenario = 0x4ecc20, volume_table = 0x10c;
inline constexpr Word named_objects = 0x4eaba0, name_count = 0x280;
inline constexpr Word tags = 0x4f0414, tag_data = 8, model_tag = 0x38;
inline constexpr Word object_point = 0x30, node_offset = 0x116;

enum class Basis { local, attached };
enum class Outcome { missing_object, missing_node, local, attached };

// An unbound trigger is already in world space. Bound triggers resolve a
// named object and a node, then compose the local basis with that node's
// current transform. Both the name table and the model can contain NONE.
template<class World, class Find, class Compose, class BasisService>
Word volume_matrix(World &world, Find find, Compose compose, BasisService basis) {
    const auto name = world.attachment_name();
    if (name == none) {
        if (auto resume = world.build_basis(Basis::local, basis)) return resume;
        return world.complete(Outcome::local);
    }
    if (name >= name_count) return world.complete(Outcome::missing_object);
    const auto object = world.named_object(name);
    if (object == none) return world.complete(Outcome::missing_object);
    if (auto resume = world.find_node(object, find)) return resume;
    if (world.node() == none) return world.complete(Outcome::missing_node);
    if (auto resume = world.build_basis(Basis::attached, basis)) return resume;
    if (auto resume = world.compose_node(compose)) return resume;
    return world.complete(Outcome::attached);
}

struct Projection {
    Point local;
    // The products on the final axis and the translated X value are also
    // live at the boundary, even for a point behind the first plane.
    Word x, up_x, up_y;
    bool positive;
};

// Project into the open, positive octant of a volume. The first comparison
// precedes the last two projections. Both still execute when that comparison
// rejects the point. Preserve their rounding and exception flags.
template<class Input, class Compare>
Projection project(const Input &input, Compare &compare, Word scale) {
    using sse::add;
    using sse::multiply;
    const auto one = input.one();
    auto delta = input.point();
    delta.x = sse::subtract(delta.x, input.matrix(offsetof(Matrix, position.x)));
    delta.y = sse::subtract(delta.y, input.matrix(offsetof(Matrix, position.y)));
    delta.z = sse::subtract(delta.z, input.matrix(offsetof(Matrix, position.z)));
    if (compare.different(scale, one)) {
        const auto reciprocal = sse::divide(one, scale);
        delta.x = multiply(reciprocal, delta.x);
        delta.y = multiply(reciprocal, delta.y);
        delta.z = multiply(reciprocal, delta.z);
    }

    const auto fz = input.matrix(offsetof(Matrix, forward.z));
    const auto fy = input.matrix(offsetof(Matrix, forward.y));
    const auto ly = input.matrix(offsetof(Matrix, left.y));
    const auto forward_y = multiply(fy, delta.y);
    const auto forward_zy = add(multiply(fz, delta.z), forward_y);
    const auto fx = input.matrix(offsetof(Matrix, forward.x));
    const auto left_y = multiply(ly, delta.y);
    const auto forward = add(forward_zy, multiply(fx, delta.x));
    const bool ahead = compare.above(forward, 0);

    const auto left_zy = add(multiply(input.matrix(offsetof(Matrix, left.z)), delta.z), left_y);
    const auto left = add(left_zy, multiply(input.matrix(offsetof(Matrix, left.x)), delta.x));
    const auto up_z = multiply(input.matrix(offsetof(Matrix, up.z)), delta.z);
    const auto up_y = multiply(input.matrix(offsetof(Matrix, up.y)), delta.y);
    const auto ux = input.matrix(offsetof(Matrix, up.x));
    const auto up_zy = add(up_z, up_y);
    const auto up_x = multiply(ux, delta.x);
    const auto up = add(up_zy, up_x);
    return {{forward, left, up}, delta.x, up_x, up_y,
            ahead && compare.above(left, 0) && compare.above(up, 0)};
}

// Use short-circuit comparisons. A later extent may be unreadable and
// must not be consumed when an earlier plane excludes the point.
template<class World>
bool inside(World &world, const Projection &p) {
    if (!p.positive || !world.above(world.extent(0), p.local.x) ||
        !world.above(world.extent(1), p.local.y)) return false;
    const auto inside_top = world.above(world.extent(2), p.local.z);
    world.tested_top();
    return inside_top;
}
} // namespace halo2::native_move_11ece0::logic
