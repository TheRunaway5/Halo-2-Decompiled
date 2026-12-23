#pragma once
#include "physics/runtime/native_tu15_frame_inputs.hpp"
#include "physics/runtime/native_tu15_soa_support_world_systems.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include "halo2/native_tu15_geometry_leaf_kernel.hpp"

namespace halo2::native_frame_swept_support {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
using Word = std::uint32_t;
using State = physics_world_runtime_detail::WorldState;
using native_frame_inputs::Bytes;
using native_frame_inputs::Inputs;
using native_frame_inputs::load;
namespace geometry = native_geometry_leaf_detail;
namespace soa = native_soa_support_world;
using Vector = geometry::Vector;

inline bool reference() {
    static const bool disabled = [] {
        for (const auto *key : {"HALO2_REFERENCE_SWEPT_SUPPORT_WORLD", "HALO2_REFERENCE_SOA_SUPPORT_WORLD",
                                "HALO2_REFERENCE_BOX_SHAPE_SUPPORT", "HALO2_REFERENCE_OBJECT_QUERIES",
                                "HALO2_REFERENCE_PHYSICS_WORLD_LEAVES", "HALO2_VERIFY_PHYSICS_WORLD_LEAVES"})
            if (std::getenv(key)) return true;
        return false;
    }();
    return disabled;
}

inline bool slot(const Inputs &input, Word table, Word offset, Word expected) {
    if (table > ~0u - offset) return false;
    const auto word = input.view(table + offset, 4);
    return !word.empty() && load<Word>(word) == expected;
}

// The original mask dispatch is data in the selected image. Verify the
// actual routes before replacing its lookup by the typed lane search.
inline constexpr std::array<std::uint8_t,15> mask_path{0,0,1,6,2,6,6,6,3,6,6,6,6,4,5};
inline bool routes(const Inputs &input) {
    constexpr std::array<Word,7> destinations{
        0x3078dd,0x307904,0x30791c,0x307925,0x3078bf,0x3078e6,0x3078b0
    };
    const auto codes = input.view(soa::mask_codes + 1, 14);
    if (!codes.empty()) {
        if (std::memcmp(codes.data(), mask_path.data() + 1, 14)) return false;
    } else for (Word i = 1; i <= 14; ++i) {
        const auto code = input.view(soa::mask_codes + i, 1);
        if (code.empty() || load<std::uint8_t>(code) != mask_path[i]) return false;
    }
    const auto table = input.view(soa::mask_destinations, sizeof destinations);
    if (!table.empty()) return !std::memcmp(table.data(), destinations.data(), sizeof destinations);
    for (Word i = 0; i < destinations.size(); ++i)
        if (!slot(input, soa::mask_destinations, 4 * i, destinations[i])) return false;
    return true;
}

inline Word compare(Word left, Word right) {
    std::uint16_t status;
    asm volatile("flds %1; fcomps %2; fnstsw %%ax" : "=a"(status) :
                 "m"(left), "m"(right) : "st", "memory");
    return status;
}
inline Word reload(Word bits) {
    Word result;
    asm volatile("flds %1; fstps %0" : "=m"(result) : "m"(bits) : "st", "memory");
    return result;
}
inline __m128 dot(__m128 product, __m128 &xy) {
    const auto add = [](__m128 a, __m128 b) {
        asm volatile("addss %1,%0" : "+x"(a) : "x"(b) : "memory");
        return a;
    };
    xy = add(_mm_shuffle_ps(product, product, 0x55), product);
    return add(_mm_shuffle_ps(product, product, 0xaa), xy);
}
struct Lanes {
    Vector dots;
    bool greater(soa::Compare, unsigned left, unsigned right) const {
        return !(compare(dots[left], dots[right]) & 0x4100u);
    }
};

struct Result {
    Vector point;
    Word value, extra;
};
struct Request {
    Word base, direction, destination;
    __m128 axis;
};

// One 2E5DB0 support call, including the delegated child and the caller's
// original spill layout. All source data and virtual targets are checked
// before entering a callback-free write window. The point and direction
// are kept in native values even when the old stack residues are required.
struct Shape {
    Word self{}, method{}, threshold{};
    Vector offset{}, first{}, second{}, mask{};
    Bytes groups{};

    bool prepare_hull(const Inputs &in, Word child) {
        if (child > ~0u - 0x37) return false;
        const auto source = in.view(child + 0x30, 8);
        if (source.empty()) return false;
        const Word list = load<Word>(source), count = load<Word>(source, 4);
        if ((list & 15) || !count || count > 32 || !routes(in)) return false;
        groups = in.view(list, count * soa::group_stride);
        return !groups.empty();
    }

    bool prepare(const Inputs &in, Word shape, bool need_center) {
        if (reference() || (shape & 15)) return false;
        const auto object = in.view(shape, 0x34);
        const auto zero = in.view(0x46a0e8, 4);
        if (object.empty() || zero.empty()) return false;
        const auto table = load<Word>(object);
        if (!slot(in, table, 0x30, 0x2e5db0) ||
            (need_center && (!slot(in, table, 0x38, 0x2e5da0) || !slot(in, table, 0x3c, 0x1cb030))))
            return false;
        self = shape;
        threshold = load<Word>(zero);
        offset = load<Vector>(object, 16);
        const auto child = load<Word>(object, 0x30);
        const auto head = in.view(child, 4);
        if (head.empty()) return false;
        const auto child_table = load<Word>(head);
        if (child_table > ~0u - 0x30) return false;
        const auto target = in.view(child_table + 0x30, 4);
        if (target.empty()) return false;
        method = load<Word>(target);
        if (method == 0x3077f0) {
            return (!need_center || slot(in, child_table, 0x38, 0x3077c0)) && prepare_hull(in, child);
        }
        if ((child & 15) || child > ~0u - 16) return false;
        if (method == 0x2e7d90) {
            if (need_center && !slot(in, child_table, 0x38, 0x2e7e10)) return false;
            const auto ends = in.view(child + 16, 32);
            if (ends.empty()) return false;
            first = load<Vector>(ends);
            second = load<Vector>(ends, 16);
            return true;
        }
        if (method != 0x306790 || (need_center && !slot(in, child_table, 0x38, 0x306750))) return false;
        const auto extent = in.view(child + 16, 16), sign = in.view(0x461960, 16);
        if (extent.empty() || sign.empty()) return false;
        first = load<Vector>(extent);
        mask = load<Vector>(sign);
        return true;
    }

    template<class Output> Vector center(Output out, Word address) const {
        if (method == 0x3077f0) {
            Vector value{load<Word>(groups), load<Word>(groups, 16), load<Word>(groups, 32), 0};
            out.words(address, value[0], value[1], value[2], value[3]);
            return value;
        }
        const auto value = method == 0x2e7d90 ? second : first;
        out.vector(address, value);
        return value;
    }

    template<bool Wrapped = true, class Output> Result search(State &s, Output out, Request q) const {
        // Without 2E5DB0's intermediate frame, the aligned scan is 32
        // bytes higher. Preserve the solver's own EDI, ESI and EBX.
        const auto base = q.base + (Wrapped ? 0 : 32);
        const auto bits = geometry::words(q.axis);
        if constexpr (Wrapped) out.words(base - 80, q.destination, self, q.direction, soa::initial_best);
        else out.words(base - 80, s.gp[7], s.gp[6], s.gp[3], soa::initial_best);
        out.field(base - 68, bits[0]);
        out.field(base - 68, bits[1]);
        out.field(base - 68, bits[2]);
        const auto x = _mm_shuffle_ps(q.axis, q.axis, 0);
        const auto y = _mm_shuffle_ps(q.axis, q.axis, 0x55);
        const auto z = _mm_shuffle_ps(q.axis, q.axis, 0xaa);
        if constexpr (!Wrapped) {
            s.xmm[1] = z;
            s.xmm[2] = y;
            s.xmm[3] = x;
        }
        auto best = _mm_set1_ps(std::bit_cast<float>(soa::initial_best));
        Word vertex = 0;
        for (Word at = 0; at < groups.size(); at += soa::group_stride) {
            const auto product = [&](unsigned axis, __m128 scale) {
                return geometry::multiply(scale, geometry::lanes(load<Vector>(groups, at + axis * 16)));
            };
            const auto dz = product(2, z);
            s.xmm[6] = product(1, y);
            s.xmm[7] = product(0, x);
            const auto dots = geometry::add(geometry::add(s.xmm[7], s.xmm[6]), dz);
            if constexpr (!Wrapped) s.xmm[0] = dots;
            s.xmm[5] = _mm_cmplt_ps(best, dots);
            const auto improved = unsigned(_mm_movemask_ps(s.xmm[5]));
            Lanes row{geometry::words(dots)};
            out.vector(base - 64, row.dots);
            if (!improved) continue;
            const auto path = improved == 15 ? soa::Search::all : soa::Search(mask_path[improved]);
            const auto lane = soa::scan_lane(row, path);
            vertex = at / soa::group_stride * 4 + lane;
            const auto maximum = reload(row.dots[lane]);
            out.field(base - 68, maximum);
            best = _mm_set1_ps(std::bit_cast<float>(maximum));
            if constexpr (!Wrapped) s.xmm[0] = best;
        }
        s.xmm[4] = best;
        const auto start = (vertex >> 2) * soa::group_stride + (vertex & 3) * 4;
        const Vector point{load<Word>(groups, start), load<Word>(groups, start + 16),
                           load<Word>(groups, start + 32), vertex | soa::feature_tag};
        out.words(q.destination, point[0], point[1], point[2], point[3]);
        return {point, point[3], vertex & 3};
    }

    template<class Output> Result point(State &s, Output out, Request q, Word extra) const {
        if (method == 0x3077f0) return search(s, out, q);
        if (method == 0x2e7d90) {
            __m128 delta = geometry::lanes(second), xy;
            asm volatile("subps %1,%0" : "+x"(delta) : "x"(geometry::lanes(first)) : "memory");
            s.xmm[4] = dot(geometry::multiply(delta, q.axis), xy);
            const auto distance = geometry::words(s.xmm[4])[0];
            out.field(q.base - 52, distance);
            const auto status = compare(distance, threshold);
            const auto select_second = (status & 0x500u) == 0 || (status & 0x500u) == 0x500u;
            auto vertex = select_second ? second : first;
            out.vector(q.destination, vertex);
            vertex[3] = select_second ? 0x3f000010u : 0x3f000000u;
            out.field(q.destination + 12, vertex[3]);
            return {vertex, vertex[3], extra};
        }
        out.vector(q.destination, first);
        auto corner = geometry::words(_mm_xor_ps(geometry::lanes(first),
            _mm_and_ps(q.axis, geometry::lanes(mask))));
        out.vector(q.destination, corner);
        corner[3] = (Word(_mm_movemask_ps(geometry::lanes(corner))) & 7) | soa::feature_tag;
        out.field(q.destination + 12, corner[3]);
        return {corner, q.destination, corner[3]};
    }

    template<class Output> Result support(State &s, Output out, Request q, Word extra) const {
        out.words(q.base - 48, q.base - 16, 0x2e5dccu, q.direction, q.destination);
        auto result = point(s, out, q, extra);
        s.xmm[1] = geometry::lanes(offset);
        s.xmm[0] = geometry::multiply(s.xmm[1], q.axis);
        s.xmm[3] = dot(s.xmm[0], s.xmm[2]);
        const auto distance = geometry::words(s.xmm[3])[0];
        out.field(q.base - 20, distance);
        const auto status = compare(distance, threshold);
        result.value = (result.value & 0xffff0000u) | status;
        if (!(status & 0x4100u)) {
            s.xmm[0] = geometry::add(geometry::lanes(result.point), s.xmm[1]);
            const auto original_tag = result.point[3];
            result.point = geometry::words(s.xmm[0]);
            out.vector(q.destination, result.point);
            result.point[3] = reload(original_tag);
            out.field(q.destination + 12, result.point[3]);
        }
        return result;
    }
};
#endif
} // namespace halo2::native_frame_swept_support
