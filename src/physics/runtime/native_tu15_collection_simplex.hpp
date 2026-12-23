#pragma once
#include "physics/runtime/native_tu15_frame_pair_cache_kernel.hpp"

namespace halo2::native_collection_simplex {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
using native_frame_pair_cache::Word;
using native_frame_pair_cache::Inputs;
using native_frame_pair_cache::Output;
using native_frame_pair_cache::Bytes;
using native_frame_pair_cache::Vector;
using native_frame_pair_cache::load;
namespace geometry = native_frame_pair_cache::geometry;

// 3079C0 gathers a point from three four-lane coordinate rows. The
// bare hull uses these bits directly. Only 2E5E20 adds a sweep offset.
inline bool hull_point(const Inputs &in, Word shape, Word id, Vector &point) {
    if (shape > ~0u - 0x30) return false;
    const auto list = in.view(shape + 0x30, 4);
    if (list.empty()) return false;
    const auto start = std::uint64_t(load<Word>(list)) + (id >> 2) * 48 + (id & 3) * 4;
    if (start > ~0u - 35) return false;
    const auto xyz = in.view(Word(start), 36);
    if (xyz.empty()) return false;
    point = {load<Word>(xyz), load<Word>(xyz, 16), load<Word>(xyz, 32), 0x3f000000u | id};
    return true;
}

// 2E5E20 fetches tagged points from its child shape before adding the
// sweep. Resolve every child, feature ID and vector before the first
// write. In particular no borrowed memory survives a child dispatch.
struct SweptFeatures {
    Word method;
    Vector offset;
    std::array<Vector, 3> points, signs;
    std::array<Word, 3> tags;

    bool prepare(const Inputs &in, Word shape, Bytes ids, Word count) {
        if ((shape & 15) || count < 1 || count > points.size()) return false;
        const auto wrapper = in.view(shape, 0x34);
        if (wrapper.empty()) return false;
        offset = load<Vector>(wrapper, 16);
        const Word child = load<Word>(wrapper, 0x30);
        const auto object = in.view(child, 4);
        if (object.empty()) return false;
        const Word table = load<Word>(object);
        if (table > ~0u - 0x34) return false;
        const auto slot = in.view(table + 0x34, 4);
        if (slot.empty()) return false;
        method = load<Word>(slot);
        for (Word n = 0; n < count; ++n) {
            const Word id = load<std::uint16_t>(ids, 2 * n);
            tags[n] = 0x3f000000u | id;
            if (method == 0x3079c0) {
                if (!hull_point(in, child, id, points[n])) return false;
            } else if (method == 0x3070f0) {
                const auto start = std::uint64_t(child) + id + 16;
                if (start > ~0u || (start & 15)) return false;
                const auto endpoint = in.view(Word(start), 16);
                if (endpoint.empty()) return false;
                points[n] = load<Vector>(endpoint);
            } else if (method == 0x3067d0) {
                if ((child & 15) || child > ~0u - 16) return false;
                const auto extent = in.view(child + 16, 16);
                const auto sign = in.view(0x41d2f0 + id * 16, 16);
                if (extent.empty() || sign.empty()) return false;
                points[n] = load<Vector>(extent);
                signs[n] = load<Vector>(sign);
            } else return false;
        }
        return true;
    }

    // Match the child's stores and the wrapper's separate x87 tag
    // round trip. The next stage consumes typed points directly.
    void publish(Output out, Word base, Word count) {
        for (Word n = 0; n < count; ++n) {
            auto &p = points[n];
            const auto destination = base + 16 * n;
            if (method == 0x3079c0) {
                out.words(destination, p[0], p[1], p[2], p[3]);
            } else {
                if (method == 0x3067d0)
                    p = geometry::words(geometry::multiply(geometry::lanes(p), geometry::lanes(signs[n])));
                out.field(destination, p);
                p[3] = tags[n];
                out.field(destination + 12, p[3]);
            }
        }
        for (Word n = 0; n < count; ++n) {
            const auto destination = base + 16 * n;
            asm volatile("flds %0" :: "m"(tags[n]) : "memory", "st");
            const auto sum = geometry::add(geometry::lanes(points[n]), geometry::lanes(offset));
            points[n] = geometry::words(sum);
            out.field(destination, points[n]);
            Word restored;
            asm volatile("fstps %0" : "=m"(restored) :: "memory", "st");
            points[n][3] = restored;
            out.field(destination + 12, restored);
        }
    }
};
#endif
} // namespace halo2::native_collection_simplex
