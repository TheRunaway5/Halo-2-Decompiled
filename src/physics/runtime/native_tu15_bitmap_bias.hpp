#pragma once

#include "physics/runtime/native_tu15_world_leaves.hpp"
#include <bit>

namespace halo2::native_physical_pressure_detail {
inline constexpr std::uint32_t cache_manager = 0x4f2d34u;
inline constexpr std::uint32_t bitmap_bias = 0x4f2d4cu;
inline constexpr std::uint32_t retry_report = 0x4f2d4au;

// The cache scan can operate on resident native rows or interruptible
// Xbox memory. Both publish the same scale, including an intermediate
// unclamped write and the original XMM operands of the final compare.
template<class State, class Access> struct BitmapBias {
    State &s;
    Access &io;
    const std::uint32_t &capacity, &zero;

    __m128 scalar(std::uint32_t pc, std::uint32_t address) {
        return _mm_set_ss(std::bit_cast<float>(io.read(pc, address)));
    }

    bool increase_for_retry() {
        s.flags.scalar_compare(s.xmm[0], scalar(0x12ee3du, 0x46a2bcu), false);
        if (!s.flags.cf) return true;
        s.flags.minus(io.read(0x12ee4au, retry_report, 1), zero & 0xffu, 1);
        return !s.flags.zf;
    }

    bool adjust_bias() {
        auto &x = s.xmm;
        if (increase_for_retry()) {
            x[0] = scalar(0x12eecau, bitmap_bias);
            x[0] = native_world_leaves_detail::ordered_add_ss(x[0], scalar(0x12eed2u, 0x46a12cu));
            return true;
        }
        s.flags.scalar_compare(x[0], scalar(0x12ee52u, 0x46a140u), false);
        if (!s.flags.cf) {
            x[0] = scalar(0x12ee5bu, bitmap_bias);
            x[0] = native_world_leaves_detail::ordered_add_ss(x[0], scalar(0x12ee63u, 0x46a444u));
            return true;
        }
        x[2] = scalar(0x12ee6du, 0x46a0ccu);
        s.flags.scalar_compare(x[2], x[0], false);
        if (!s.flags.cf) {
            x[0] = scalar(0x12ee7au, bitmap_bias);
            x[0] = _mm_sub_ss(x[0], scalar(0x12ee82u, 0x46a12cu));
            return true;
        }
        x[2] = scalar(0x12ee8cu, 0x456914u);
        s.flags.scalar_compare(x[2], x[0], false);
        if (!s.flags.cf) {
            x[0] = scalar(0x12ee99u, bitmap_bias);
            x[0] = _mm_sub_ss(x[0], scalar(0x12eea1u, 0x46a444u));
            return true;
        }
        x[2] = scalar(0x12eeabu, 0x46a22cu);
        s.flags.scalar_compare(x[2], x[0], false);
        x[0] = scalar(0x12eeb6u, bitmap_bias);
        if (s.flags.cf) return false;
        x[0] = _mm_sub_ss(x[0], scalar(0x12eec0u, 0x46a18cu));
        return true;
    }

    void publish_bias() {
        auto &x = s.xmm;
        s.flags.minus(io.read(0x12ee29u, 0x474da1u, 1), zero & 0xffu, 1);
        if (!s.flags.zf) {
            s.flags.minus(capacity, zero, 4);
            if (!s.flags.zf && s.flags.sf == s.flags.of) {
                if (adjust_bias())
                    io.write(0x12eedau, bitmap_bias, std::bit_cast<std::uint32_t>(_mm_cvtss_f32(x[0])));
                s.flags.scalar_compare(x[1], x[0], false);
                if (s.flags.cf || s.flags.zf) {
                    x[1] = scalar(0x12eee7u, 0x46a11cu);
                    s.flags.scalar_compare(x[0], x[1], false);
                    if (s.flags.cf || s.flags.zf) return;
                }
            }
        }
        io.write(0x12eef4u, bitmap_bias, std::bit_cast<std::uint32_t>(_mm_cvtss_f32(x[1])));
    }
};
} // namespace halo2::native_physical_pressure_detail
