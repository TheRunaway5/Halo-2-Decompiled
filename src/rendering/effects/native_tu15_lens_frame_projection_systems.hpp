#pragma once

#include "physics/runtime/native_tu15_aim_clusters_systems.hpp"
#include "rendering/effects/native_tu15_color_argb_pack_float.hpp"
#include <cstring>
#include <span>

namespace halo2::native_lens_frame_projection {
using Word = std::uint32_t;
namespace sse = native_aim_clusters::sse;
using sse::scalar;
using sse::bits;
using native_object_update::widen16;
using native_object_update::handle_index;
using native_object_update::none;
using enum native_object_tick_detail::boundary::Register;

// Preserve the destination's upper lanes and NaN payload. The flare
// decoder uses CVTSI2SS with live nonzero upper lanes.
inline __m128 mul_ss(__m128 a, __m128 b) {
    return _mm_move_ss(a, scalar(sse::multiply(bits(a), bits(b))));
}
inline __m128 add_ss(__m128 a, __m128 b) {
    return _mm_move_ss(a, scalar(sse::add(bits(a), bits(b))));
}
inline __m128 subtract(__m128 a, __m128 b) {
    return _mm_move_ss(a, scalar(sse::subtract(bits(a), bits(b))));
}

struct Point { Word x, y, z; };
struct Flare {
    Word tag;
    Point position;
    std::uint8_t direction[3], intensity;
    Word color;
};
static_assert(offsetof(Flare, direction) == 0x10 && offsetof(Flare, intensity) == 0x13 &&
              offsetof(Flare, color) == 0x14 && sizeof(Flare) == 24);
struct Bitmap {
    Word signature;
    std::int16_t width, height, depth, type;
    std::byte reserved[0x44];
    Word texture;
    std::byte unused[0x1c];
    std::int32_t valid_until;
};
static_assert(offsetof(Bitmap, width) == 4 && offsetof(Bitmap, type) == 10 &&
              offsetof(Bitmap, texture) == 0x50 && offsetof(Bitmap, valid_until) == 0x70);
struct Sampler {
    Word address_u, address_v, address_w, mag_filter, min_filter, mip_filter;
    Word mip_bias, max_mip, anisotropy, reserved, extra_u, extra_v;
    std::byte trailing[0x50];
};
static_assert(sizeof(Sampler) == 0x80 && offsetof(Sampler, mag_filter) == 12 &&
              offsetof(Sampler, extra_v) == 0x2c);
struct Sampling {
    Word address, filter;
    static Sampling decode(Word flags) {
        return {(flags & 1) ? 4u : 1u, (flags & 2) ? 1u : 2u};
    }
};
inline constexpr Word sampler_base = 0x40eeb0, dirty_samplers = 0x411570;
inline constexpr Word current_frame = 0x4f2d58, tag_table = 0x4f0414;
inline constexpr Word bitmap_defaults = 0x4922a0, textures = 0x52dfa8;
inline constexpr Word widths = 0x492314, heights = 0x492324, dimensions = 0x56e9b8;
inline constexpr Word one = 0x46a0d0, direction_scale = 0x46a268, byte_scale = 0x46a0c4;
inline constexpr Word view_origin = 0x4c65c0, view_forward = 0x4c65cc;
inline constexpr Word first_axis = 0x4c666c, second_axis = 0x4c6684;

// A read group ends before the next store, call or adapter access. A
// fragmented source or device overlay follows the original scalar order.
struct Group {
    std::span<const std::byte> data;
    void bind(const SourcePhysicsContactMemory &memory, Word base, std::size_t size) {
        if (size > (std::uint64_t{1} << 32) - base) return;
        const auto view = memory.try_read_view(base, size);
        if (view && view->size() == size) data = *view;
    }
    template<class T = Word> T load(unsigned offset) const {
        T result;
        std::memcpy(&result, data.data() + offset, sizeof result);
        return result;
    }
};

// Reuse the TU1.5 packer used by the flare update unit. The draw unit
// also borrows a contiguous RGB triplet for the three consecutive FLDs.
template<class State> struct Color : native_color_argb_pack_float_detail::Adapter<State> {
    using Base = native_color_argb_pack_float_detail::Adapter<State>;
    using Base::Base;
    Group rgb{};
    Word read(Word site, Word address, unsigned width) {
        if (site == 0x134a70) rgb.bind(this->s.memory, address, sizeof(Point));
        if (!rgb.data.empty()) {
            if (this->cursor) *this->cursor = site;
            const auto channel = rgb.load(site == 0x134a70 ? 0 : site == 0x134a72 ? 4 : 8);
            if (site == 0x134a75) rgb = {};
            return channel;
        }
        return Base::read(site, address, width);
    }
    void store(Word site, Word address, unsigned width, Word value) {
        if (this->s.observe) {
            this->s.gp = this->gp;
            this->s.flags = this->flags;
        }
        Base::store(site, address, width, value);
    }
    void pack() {
        this->load();
        native_object_tick_detail::boundary::Memory<Color> memory{*this};
        try {
            native_color_argb_pack_float::color_argb_pack_float::run(memory, *this);
        } catch (...) {
            // Preserve the prefix, including ESP if a spill or RET faults.
            this->s.gp = this->gp;
            this->s.flags = this->flags;
            throw;
        }
    }
};
} // namespace halo2::native_lens_frame_projection
