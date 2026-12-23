#pragma once
#include "rendering/models/native_tu15_prt_helpers.hpp"
#include <cstring>

namespace halo2::prt_projection_detail {
using prt_helpers_detail::read;
using prt_helpers_detail::store;
inline std::uint32_t signed_word(const SourcePhysicsContactMemory& memory, std::uint32_t at) {
    return std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(read(memory, at, 2)))));
}
inline __m128 scalar(std::uint32_t value) {
    return _mm_castsi128_ps(_mm_cvtsi32_si128(std::bit_cast<std::int32_t>(value)));
}
inline std::uint32_t bits(__m128 value) {
    return std::bit_cast<std::uint32_t>(_mm_cvtsi128_si32(_mm_castps_si128(value)));
}
// The source operand owns its NaN payload. Keep the SSE destination explicit
// even when register allocation would prefer swapping commutative operands.
inline __m128 add(__m128 a, __m128 b, bool packed) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    if (packed) asm("addps %1,%0" : "+x"(a) : "x"(b));
    else asm("addss %1,%0" : "+x"(a) : "x"(b));
    return a;
#else
    return packed ? _mm_add_ps(a, b) : _mm_add_ss(a, b);
#endif
}
inline __m128 multiply(__m128 a, __m128 b, bool packed) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    if (packed) asm("mulps %1,%0" : "+x"(a) : "x"(b));
    else asm("mulss %1,%0" : "+x"(a) : "x"(b));
    return a;
#else
    return packed ? _mm_mul_ps(a, b) : _mm_mul_ss(a, b);
#endif
}
struct Dot9 {
    __m128 sum{}, ninth{}, high{}, right_high{};
};
// Both nine-coefficient inputs must be ordinary for the whole dot product.
// Otherwise preserve the interleaved read/fault prefix, including the two
// scalar reads after the packed arithmetic. Upper lanes escape via the ABI.
inline Dot9 dot9(const SourcePhysicsContactMemory& memory,
    std::uint32_t left, std::uint32_t right) {
    const auto *left_page = memory.direct_page(left, 36);
    const auto *right_page = memory.direct_page(right, 36);
    const bool direct = left_page && right_page;
    std::array<std::byte, 32> a, b;
    const std::byte *lhs = a.data(), *rhs = b.data();
    if (direct) {
        lhs = left_page->bytes + (left & 4095u);
        rhs = right_page->bytes + (right & 4095u);
    } else {
        a.fill(std::byte{});
        b.fill(std::byte{});
        for (const auto offset : {0u, 16u, 8u, 24u}) {
            memory.read(left + offset, std::span(a).subspan(offset, 8));
            memory.read(right + offset, std::span(b).subspan(offset, 8));
        }
    }
    const auto ninth = [&](const std::byte* data, std::uint32_t address) {
        std::array<std::byte, 4> lane{};
        if (direct) std::memcpy(lane.data(), data + 32, 4);
        else memory.read(address + 32u, lane);
        return scalar(std::bit_cast<std::uint32_t>(lane));
    };
    Dot9 result;
    __m128 lo, right_lo;
    std::memcpy(&lo, lhs, 16); std::memcpy(&right_lo, rhs, 16);
    std::memcpy(&result.high, lhs + 16, 16); std::memcpy(&result.right_high, rhs + 16, 16);
    lo = multiply(lo, right_lo, true);
    result.high = multiply(result.high, result.right_high, true);
    result.sum = add(lo, result.high, true);
    result.ninth = ninth(lhs, left);
    result.high = _mm_movehl_ps(result.high, result.sum);
    result.ninth = multiply(result.ninth, ninth(rhs, right), false);
    result.sum = add(result.sum, result.high, true);
    result.ninth = add(result.ninth, result.sum, false);
    result.sum = _mm_shuffle_ps(result.sum, result.sum, 85);
    result.sum = add(result.sum, result.ninth, false);
    return result;
}

struct Caller {
    std::uint32_t descriptor, source, stack, saved_bx, saved_si, saved_di, saved_bp;
};
struct Projection {
    std::uint32_t last_source{}, last_rows{};
    Dot9 last_dot;
    bool projected{};
    std::uint32_t last_scalar{};
};
// Complete23C80 row/component traversal. Stack scratch remains published so
// output aliases and ordered-store observers see the original transaction.
template<class Descriptor, class Read, class Store, class Dot>
inline Projection project_with(const Caller& caller, Descriptor descriptor,
    Read frame_read, Store put, Dot dot) {
    const auto order = descriptor(0u);
    const auto coefficients = order * order;
    put(caller.stack - 0x48u, caller.saved_bx, 0x23c89u);
    const auto components = descriptor(4u);
    put(caller.stack - 0x4cu, caller.saved_si, 0x23c8eu);
    put(caller.stack - 0x50u, caller.saved_di, 0x23c90u);
    Projection result{coefficients, caller.source, {}, false};
    if (std::int32_t(descriptor(2u)) <= 0) return result;
    put(caller.stack - 0x54u, caller.saved_bp, 0x23ca3u);
    const auto frame = caller.stack - 0x54u;
    const auto frame_store = [&](std::uint32_t offset, std::uint32_t value, std::uint32_t site) {
        put(frame + offset, value, site);
    };
    const auto channel_bytes = coefficients * 4u;
    const auto component_bytes = channel_bytes * 3u;
    const auto row_bytes = (components + 1u) * component_bytes;
    frame_store(0x50, component_bytes, 0x23cb2u);
    frame_store(0x2c, caller.source + component_bytes, 0x23cb8u);
    frame_store(0x24, caller.source + channel_bytes * 2u, 0x23cbfu);
    frame_store(0x20, caller.source + channel_bytes, 0x23cc6u);
    frame_store(0x1c, caller.source, 0x23cd3u);
    frame_store(0x30, caller.source + channel_bytes * 4u, 0x23cdau);
    frame_store(0x28, caller.source + channel_bytes * 5u, 0x23cdeu);
    for (std::uint32_t row = 0;;) {
        constexpr std::array left_slots{0x1cu, 0x20u, 0x24u};
        constexpr std::array prepare_sites{0x23ce6u, 0x23d3fu, 0x23d98u};
        constexpr std::array dot_sites{0x23d35u, 0x23d8eu, 0x23de7u};
        for (unsigned channel = 0; channel < 3; ++channel) {
            frame_store(0x18, frame_read(left_slots[channel]), prepare_sites[channel]);
            const auto left = frame_read(0x18);
            const auto right = frame_read(0x58 + channel * 4);
            result.last_dot = dot(left, right);
            frame_store(0x34 + channel * 4, bits(result.last_dot.sum), dot_sites[channel]);
        }
        auto current_components = descriptor(4u);
        auto output = frame_read(0x64);
        constexpr std::array main_sites{0x23e02u, 0x23e18u, 0x23e2fu};
        for (unsigned channel = 0; channel < 3; ++channel) {
            if (channel) current_components = descriptor(4u);
            const auto sample = scalar(frame_read(0x34 + channel * 4));
            result.last_scalar = bits(sample);
            put(output + ((3u * current_components + 4u) * row) * 4u + channel * 4u,
                bits(sample), main_sites[channel]);
        }
        current_components = descriptor(4u);
        output += ((3u * current_components + 4u) * row) * 4u + 16u;
        if (std::int32_t(current_components) > 0) {
            const auto initial_red = frame_read(0x2c);
            const auto initial_blue = frame_read(0x28);
            frame_store(0x10, initial_red, 0x23e58u);
            const auto initial_green = frame_read(0x30);
            frame_store(0x18, initial_blue, 0x23e60u);
            frame_store(0x14, initial_green, 0x23e64u);
            for (std::uint32_t component = 0;;) {
                constexpr std::array component_left{0x10u, 0x14u, 0x18u};
                constexpr std::array component_prepare{0x23e74u, 0x23ecdu, 0x23f26u};
                constexpr std::array component_dots{0x23ec3u, 0x23f1cu, 0x23f75u};
                for (unsigned channel = 0; channel < 3; ++channel) {
                    frame_store(0x40, frame_read(component_left[channel]), component_prepare[channel]);
                    const auto left = frame_read(0x40);
                    const auto right = frame_read(0x58 + channel * 4);
                    result.last_dot = dot(left, right);
                    frame_store(0x44 + channel * 4, bits(result.last_dot.sum), component_dots[channel]);
                }
                put(output + component * 4u, frame_read(0x44), 0x23f81u);
                current_components = descriptor(4u);
                put(output + (current_components + component) * 4u,
                    frame_read(0x48), 0x23f92u);
                current_components = descriptor(4u);
                const auto last_value = frame_read(0x4c);
                result.last_scalar = last_value;
                const auto advance = frame_read(0x50);
                put(output + (component + 2u * current_components) * 4u,
                    last_value, 0x23fa8u);
                frame_store(0x10, frame_read(0x10) + advance, 0x23fadu);
                frame_store(0x14, frame_read(0x14) + advance, 0x23fb1u);
                const auto next_blue = frame_read(0x18) + advance;
                current_components = descriptor(4u);
                ++component;
                frame_store(0x18, next_blue, 0x23fc2u);
                if (std::int32_t(component) >= std::int32_t(current_components)) break;
            }
        }
        const auto next_green = frame_read(0x20) + row_bytes;
        const auto current_red = frame_read(0x1c);
        const auto current_blue = frame_read(0x24);
        const auto current_component_blue = frame_read(0x28);
        frame_store(0x20, next_green, 0x23fdeu);
        const auto current_component_green = frame_read(0x30);
        frame_store(0x1c, current_red + row_bytes, 0x23feau);
        const auto current_component_red = frame_read(0x2c);
        frame_store(0x30, current_component_green + row_bytes, 0x23ff2u);
        result.last_rows = descriptor(2u);
        ++row;
        result.last_source = current_blue + row_bytes;
        frame_store(0x24, result.last_source, 0x24003u);
        frame_store(0x28, current_component_blue + row_bytes, 0x24007u);
        frame_store(0x2c, current_component_red + row_bytes, 0x2400bu);
        if (std::int32_t(row) >= std::int32_t(result.last_rows)) break;
    }
    result.projected = true;
    return result;
}
inline Projection project(SourcePhysicsContactMemory& memory, const Caller& caller,
    const SourcePhysicsContactRecordObserver& observe) {
    return project_with(caller,
        [&](auto offset) { return signed_word(memory,caller.descriptor+offset); },
        [&](auto offset) { return read(memory,caller.stack-0x54u+offset); },
        [&](auto at,auto value,auto site) { store(memory,at,value,4,site,observe); },
        [&](auto left,auto right) { return dot9(memory,left,right); });
}

template<class State> void bridge(State& state) {
    const Caller caller{state.gp[0], state.gp[2], state.gp[4], state.gp[3], state.gp[6], state.gp[7], state.gp[5]};
    Projection result;
    if constexpr (requires { state.memory.try_projection(caller,result); }) {
        if (state.observe || !state.memory.try_projection(caller,result))
            result = project(state.memory, caller, state.observe);
    } else result = project(state.memory, caller, state.observe);
    state.gp[1] = result.last_source;
    state.gp[2] = result.last_rows;
    if (result.projected) {
        state.gp[5] = read(state.memory, caller.stack - 0x54u);
        //23F7B/23E22 reload the last channel's low scalar after projection.
        state.xmm[0] = scalar(result.last_scalar);
        state.xmm[1] = result.last_dot.ninth;
        state.xmm[2] = result.last_dot.high;
        state.xmm[3] = result.last_dot.right_high;
    }
    state.gp[7] = read(state.memory, caller.stack - 0x50u);
    state.gp[6] = read(state.memory, caller.stack - 0x4cu);
    state.gp[3] = read(state.memory, caller.stack - 0x48u);
    state.flags.plus(caller.stack - 0x44u, 0x44u, 4);
    (void)read(state.memory, caller.stack);
    state.gp[4] = caller.stack + 20u;
}
}
