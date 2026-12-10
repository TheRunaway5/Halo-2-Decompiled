#pragma once

#include "physics/runtime/native_tu15_world_leaves.hpp"

namespace halo2::native_bsp_collision_bounds_detail {
namespace world = native_world_leaves_detail;
using namespace world;

inline constexpr std::uint32_t seed_pointer = 0x474d40u;
inline constexpr std::uint32_t bsp_collision_pointer = 0x4ecc10u;
inline constexpr std::uint32_t published_shape_pointer = 0x52be74u;
inline constexpr std::uint32_t shape_vtable = 0x462110u;
inline constexpr std::uint32_t half_literal = 0x46a0ccu;
inline constexpr std::uint32_t vertex_stride = 0x10u;
inline constexpr std::uint32_t vertices_per_group = 4u;
inline constexpr Function owner{0x1f7000u, 0x1f729eu, 0x48f0u, 0x48f0u};

struct AxisAccess {
    std::uint32_t compare_minimum;
    std::uint32_t load_minimum;
    std::uint32_t load_maximum;
};

// The original makes two ordered comparisons and preserves the existing
// extrema on ties and unordered values. In particular a signed zero in the
// seed is retained when a vertex supplies zero of the opposite sign.
template<class State>
void include_axis(Port<State> &io, std::uint32_t address, AxisAccess sites,
                  __m128 &minimum, __m128 &maximum) {
    auto &candidate = io.s.xmm[0];
    const auto load = [&](std::uint32_t site) {
        return scalar(physics_step_detail::f(io.read(site, address, 4)));
    };
    io.flags.scalar_compare(minimum, load(sites.compare_minimum), false);
    if (!io.flags.cf && !io.flags.zf) minimum = load(sites.load_minimum);
    candidate = load(sites.load_maximum);
    io.flags.scalar_compare(candidate, maximum, false);
    if (!io.flags.cf && !io.flags.zf) maximum = candidate;
}

struct VertexAccess {
    AxisAccess x, y, z;
};

inline constexpr VertexAccess grouped_access[] = {
    {{0x1f70a0u, 0x1f70a6u, 0x1f70abu}, {0x1f70b8u, 0x1f70beu, 0x1f70c3u}, {0x1f70d0u, 0x1f70d5u, 0x1f70d9u}},
    {{0x1f70e5u, 0x1f70ebu, 0x1f70f0u}, {0x1f70fdu, 0x1f7103u, 0x1f7108u}, {0x1f7115u, 0x1f711au, 0x1f711eu}},
    {{0x1f712au, 0x1f7130u, 0x1f7135u}, {0x1f7142u, 0x1f7148u, 0x1f714du}, {0x1f7159u, 0x1f7160u, 0x1f7165u}},
    {{0x1f7172u, 0x1f7178u, 0x1f717du}, {0x1f718au, 0x1f7190u, 0x1f7195u}, {0x1f71a2u, 0x1f71a9u, 0x1f71aeu}},
};
inline constexpr VertexAccess tail_access{
    {0x1f71e0u, 0x1f71e5u, 0x1f71e9u}, {0x1f71f5u, 0x1f71fbu, 0x1f7200u}, {0x1f720cu, 0x1f7213u, 0x1f7218u}};

template<class State>
void include_vertex(Port<State> &io, std::uint32_t address, VertexAccess sites) {
    auto &lanes = io.s.xmm;
    include_axis(io, address, sites.x, lanes[7], lanes[4]);
    include_axis(io, address + 4u, sites.y, lanes[6], lanes[3]);
    include_axis(io, address + 8u, sites.z, lanes[5], lanes[2]);
}

template<class State>
void build_shape(Port<State> &io) {
    auto &registers = io.gp;
    auto &lanes = io.s.xmm;
    auto &stack = registers[esp];
    const auto shape = registers[eax];
    const auto read_word = [&](std::uint32_t site, std::uint32_t address) { return io.read(site, address, 4); };
    const auto store_word = [&](std::uint32_t site, std::uint32_t address, std::uint32_t value) {
        io.store(site, address, 4, value);
    };
    const auto load_scalar = [&](std::uint32_t site, std::uint32_t address) {
        return scalar(physics_step_detail::f(read_word(site, address)));
    };
    const auto store_scalar = [&](std::uint32_t site, std::uint32_t address, __m128 value) {
        store_word(site, address, physics_step_detail::u(_mm_cvtss_f32(value)));
    };

    // Initialize the Havok shape header and seed the three min/max pairs
    // from the engine's existing bounds template.
    stack = io.flags.minus(stack, 0x18u, 4);
    const auto seed = registers[ecx] = read_word(0x1f7003u, seed_pointer);
    io.push(0x1f7009u, registers[ebx]);
    io.store(0x1f700au, shape + 6u, 2, 1u);
    store_word(0x1f7010u, shape, shape_vtable);
    registers[ebx] = io.flags.logic(0u, 4);
    store_word(0x1f7018u, shape + 8u, 0u);
    registers[edx] = read_word(0x1f701bu, seed);
    store_word(0x1f701du, stack + 4u, registers[edx]);
    registers[edx] = read_word(0x1f7021u, seed + 4u);
    lanes[7] = load_scalar(0x1f7024u, stack + 4u);
    store_word(0x1f702au, stack + 8u, registers[edx]);
    registers[edx] = read_word(0x1f702eu, seed + 8u);
    lanes[4] = load_scalar(0x1f7031u, stack + 8u);
    store_word(0x1f7037u, stack + 12u, registers[edx]);
    registers[edx] = read_word(0x1f703bu, seed + 12u);
    lanes[6] = load_scalar(0x1f703eu, stack + 12u);
    io.push(0x1f7044u, registers[ebp]);
    const auto collision = registers[ebp] = read_word(0x1f7045u, bsp_collision_pointer);
    store_word(0x1f704bu, stack + 0x14u, registers[edx]);
    registers[edx] = read_word(0x1f704fu, seed + 16u);
    registers[ecx] = read_word(0x1f7052u, seed + 20u);
    lanes[3] = load_scalar(0x1f7055u, stack + 0x14u);
    io.push(0x1f705bu, registers[esi]);
    io.push(0x1f705cu, registers[edi]);
    const auto count = registers[edi] = read_word(0x1f705du, collision + 0x38u);
    io.flags.minus(count, vertices_per_group, 4);
    store_word(0x1f7063u, stack + 0x20u, registers[edx]);
    lanes[5] = load_scalar(0x1f7067u, stack + 0x20u);
    store_word(0x1f706du, stack + 0x24u, registers[ecx]);
    lanes[2] = load_scalar(0x1f7071u, stack + 0x24u);
    store_word(0x1f7077u, published_shape_pointer, shape);

    // Scan full groups, then the remaining zero to three vertices. The two
    // scans use distinct access sites in the source observer.
    const auto signed_count = std::bit_cast<std::int32_t>(count);
    std::uint32_t scanned = 0;
    if (signed_count >= static_cast<std::int32_t>(vertices_per_group)) {
        const auto vertices = registers[edx] = read_word(0x1f7082u, collision + 0x3cu);
        auto groups = count / vertices_per_group;
        scanned = groups * vertices_per_group;
        registers[ebx] = scanned;
        registers[esi] = groups;
        registers[ecx] = vertices + 8u;
        registers[edx] = vertices + 24u;
        for (; groups; --groups) {
            const auto first = registers[ecx] - 8u;
            include_vertex(io, first, grouped_access[0]);
            include_vertex(io, first + vertex_stride, grouped_access[1]);
            include_vertex(io, first + 2u * vertex_stride, grouped_access[2]);
            include_vertex(io, first + 3u * vertex_stride, grouped_access[3]);
            registers[ecx] += vertices_per_group * vertex_stride;
            registers[edx] += vertices_per_group * vertex_stride;
            registers[esi] = groups - 1u;
        }
    }
    io.flags.minus(scanned, count, 4);
    if (signed_count > static_cast<std::int32_t>(scanned)) {
        const auto vertices = registers[esi] = read_word(0x1f71cbu, collision + 0x3cu);
        registers[ecx] = vertices + scanned * vertex_stride;
        registers[edx] = registers[edi] = count - scanned;
        for (; registers[edx]; --registers[edx], registers[ecx] += vertex_stride)
            include_vertex(io, registers[ecx], tail_access);
    }

    // The stored vectors are (maximum + minimum) / 2 and
    // (maximum - minimum) / 2, with zero fourth components.
    lanes[0] = load_scalar(0x1f722bu, half_literal);
    const auto center = [&](unsigned maximum, unsigned minimum, unsigned offset, std::uint32_t site) {
        lanes[1] = native_tu15_leaves::ordered_mul_ss(ordered_add_ss(lanes[maximum], lanes[minimum]), lanes[0]);
        store_scalar(site, shape + offset, lanes[1]);
    };
    const auto scale_extent = [&](unsigned lane) {
        lanes[lane] = native_tu15_leaves::ordered_mul_ss(lanes[lane], lanes[0]);
    };
    center(4u, 7u, 0x10u, 0x1f723eu);
    center(3u, 6u, 0x14u, 0x1f724eu);
    center(2u, 5u, 0x18u, 0x1f725eu);
    lanes[1] = _mm_setzero_ps();
    registers[edi] = io.pop(0x1f7266u);
    store_word(0x1f7267u, shape + 0x1cu, 0u);
    lanes[4] = _mm_sub_ss(lanes[4], lanes[7]);
    registers[esi] = io.pop(0x1f7270u);
    scale_extent(4u);
    store_scalar(0x1f7275u, shape + 0x20u, lanes[4]);
    lanes[3] = _mm_sub_ss(lanes[3], lanes[6]);
    scale_extent(3u);
    store_scalar(0x1f7282u, shape + 0x24u, lanes[3]);
    lanes[2] = _mm_sub_ss(lanes[2], lanes[5]);
    scale_extent(2u);
    registers[ebp] = io.pop(0x1f728fu);
    store_scalar(0x1f7290u, shape + 0x28u, lanes[2]);
    store_word(0x1f7295u, shape + 0x2cu, 0u);
    registers[ebx] = io.pop(0x1f729au);
    stack = io.flags.plus(stack, 0x18u, 4);
    io.ret(0x1f729eu, 0u);
    io.publish(0x1f729eu);
}

template<class State>
bool bridge(State &state) {
    if (state.image != SourcePhysicsContactImage::TitleUpdate15) return false;
    Publication publication;
    const std::span functions{&owner, 1u};
    if (state.services.instruction) {
        if (!admitted(state, functions, publication)) return false;
    } else if (!state.selected_observation_pcs) {
        publication.remapped = functions;
    }
    Port<State> io(state, publication, nullptr);
    try {
        build_shape(io);
    } catch (...) {
        io.abandon();
        throw;
    }
    return true;
}

} // namespace halo2::native_bsp_collision_bounds_detail
