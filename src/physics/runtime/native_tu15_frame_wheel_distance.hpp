#pragma once

#include "physics/runtime/native_tu15_aim_clusters_systems.hpp"
#include "physics/runtime/native_tu15_frame_inputs.hpp"
#include <array>
#include <bit>
#include <cstdlib>

namespace halo2::native_frame_vehicle_contact::distance {
using Word = std::uint32_t;
using native_frame_inputs::load;
namespace sse = native_aim_clusters::sse;

inline bool disabled() {
    static const bool value = [] {
        for (const auto *key : {"HALO2_REFERENCE_FRAME_WHEEL_DISTANCE", "HALO2_REFERENCE_FRAME_WHEEL_CHILDREN",
                "HALO2_REFERENCE_FRAME_WORLD_OBSERVED", "HALO2_REFERENCE_FRAME_WORLD_QUERIES",
                "HALO2_REFERENCE_WORLD_OBJECT_BITMAP_SCAN", "HALO2_REFERENCE_WORLD_OBJECT_ROW_VECTOR",
                "HALO2_REFERENCE_WORLD_OBJECT_DISTANCE", "HALO2_REFERENCE_SCALAR_VECTOR_READS",
                "HALO2_REFERENCE_SCALAR_STACK_POPS", "HALO2_REFERENCE_EMPTY_FP_TRANSFER",
                "HALO2_REFERENCE_FRAME_WORDS", "HALO2_REFERENCE_PHYSICS_WORLD_LEAVES",
                "HALO2_VERIFY_PHYSICS_WORLD_LEAVES"})
            if (std::getenv(key)) return true;
        return false;
    }();
    return value;
}

// 20FC01 always selects entry 1 in the 231004 table. Capture one bitmap
// word and its live points only if every source is ordinary and disjoint
// from the five pending stores and the instruction cursor. The original
// scan handles larger sets, changed targets, aliases and access faults.
struct Scan {
    static constexpr Word selector = 1;
    using Point = std::array<Word,3>;
    Word initial, count, row, ecx, edx;
    Point origin;
    std::array<Point,32> points;
    unsigned size{};

    template<class Fields>
    bool collect(Fields &fields, Word source, Word c, Word d) {
        initial = fields.get(0x455dc4u);
        const Word table = fields.get(0x4f54f4u);
        count = fields.get(table + 0x38u);
        ecx = c;
        edx = d;
        if (!fields.valid) return false;
        if (std::int32_t(count) <= 0) {
            row = 0;
            return true;
        }
        if (count > 32) return false;
        row = count;
        const Word bitmap = fields.get(table + 0x48u);
        Word occupied = fields.get(bitmap) & (~Word{} >> (32u - count));
        // A final clear bit exits at 230F9A with ECX = (count-1) >> 5.
        ecx = 0;
        edx = bitmap;
        if (!occupied) return fields.valid;
        const Word stride = fields.get(table + 0x24u);
        const Word base = fields.get(table + 0x44u);
        while (occupied) {
            const Word slot = std::countr_zero(occupied);
            occupied &= occupied - 1;
            const Word address = base + slot * stride;
            if (!address) return false;
            const auto player = fields.template get<std::uint16_t>(address + 40u);
            if (!fields.valid) return false;
            if (player == 0xffffu) {
                if (slot + 1 == count) {
                    ecx = address | 0xffffu;
                    edx = base;
                }
                continue;
            }
            if (!size) {
                if (fields.template get<std::uint16_t>(0x474c24u) == 0xffffu ||
                    fields.get(0x231038u + 4 * selector) != 0x23100bu) return false;
                const auto bytes = fields.mem.view(source,12);
                if (bytes.empty()) return false;
                origin = load<Point>(bytes);
            }
            const Word index = Word(std::int32_t(std::int16_t(player)));
            const Word record = 0x4f64a4u + index * 0x358u;
            const auto position = fields.mem.view(record + 184u,12);
            if (position.empty()) return false;
            points[size++] = load<Point>(position);
            if (slot + 1 == count) {
                ecx = record;
                edx = selector;
            }
        }
        return fields.valid;
    }

    template<class Frame>
    Word evaluate(Frame &frame, Word source) const {
        auto &x = frame.s.xmm;
        Word best = initial;
        for (unsigned i = 0; i < size; ++i) {
            const auto &p = points[i];
            const Word dx = sse::subtract(p[0],origin[0]);
            const Word dy = sse::subtract(p[1],origin[1]);
            const Word dz = sse::subtract(p[2],origin[2]);
            // Preserve both source operand order and the COMISS/JA
            // replacement on equality or unordered inputs at 231025.
            const Word xx = sse::multiply(dx,dx);
            const Word zz = sse::multiply(dz,dz);
            const Word zx = sse::add(zz,xx);
            const Word yy = sse::multiply(dy,dy);
            const Word squared = sse::add(zx,yy);
            if (sse::not_above(squared,best)) best = squared;
            x[1] = sse::scalar(squared);
            x[2] = sse::scalar(yy);
            x[3] = sse::scalar(dy);
            x[4] = sse::scalar(xx);
        }
        x[0] = sse::scalar(best);
        auto &g = frame.gp;
        g[0] = row;
        g[1] = ecx;
        g[2] = edx;
        g[3] = source;
        frame.flags.minus(row,count,4);
        frame.s.fp.status = frame.s.fp.word();
        frame.publish(0x230f9fu);
        return best;
    }
};
} // namespace halo2::native_frame_vehicle_contact::distance
