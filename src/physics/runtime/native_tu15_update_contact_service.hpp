#pragma once
#include "halo2/native_tu15_solver_hull_facet_select_kernel.hpp"
#include "physics/runtime/native_tu15_update_shape_base.hpp"

namespace halo2::native_update_common::actions {

// The LiveSupport copy shares the three-edge solver walk. Its callbacks
// and x87 register stack belong to WorldState, including every fault path.
template<Word Entry, class State, class Route>
struct ContactService : ShapeCalls<Entry, State, Route> {
    using Base = ShapeCalls<Entry, State, Route>;
    using Base::f; using Base::s; using Base::g; using Base::flags; using Base::pop; using Base::leave;
    using Base::x; using Base::load_vector; using Base::call; using Base::aligned_frame;

    struct QueryResult { Word object, index, status, fraction; };
    Word query() {
        g[esp] = flags.minus(g[esp], 20, 4);
        x[0] = f.scalar(0xcb3d3, 0x45695c);
        g[eax] = flags.logic(none, 4);
        g[ecx] = flags.logic(0, 4);
        const Word result = g[esp] + 4;
        f.store(0xcb3e0, result + offsetof(QueryResult, object), g[eax]);
        f.store(0xcb3e4, result + offsetof(QueryResult, index), g[eax]);
        f.store(0xcb3e8, result + offsetof(QueryResult, status), g[ecx]);
        f.store(0xcb3ec, result - 1, g[ecx], 1);
        g[eax] = result - 1;
        f.push(0xcb3f4, g[eax]);
        g[ecx] = result + offsetof(QueryResult, fraction);
        f.push(0xcb3f9, g[ecx]);
        g[edx] = result + offsetof(QueryResult, status);
        f.push(0xcb3fe, g[edx]);
        g[edx] = f.read(0xcb3ff, g[esp] + 36);
        g[eax] = result + offsetof(QueryResult, index);
        f.push(0xcb407, g[eax]);
        g[ecx] = result;
        f.push(0xcb40c, g[ecx]);
        f.push(0xcb40d, g[edx]);
        g[edx] = f.read(0xcb40e, g[esp] + 52);
        f.write_scalar(0xcb412, result + offsetof(QueryResult, fraction), x[0]);
        call(0xcb418, 0xcb090);
        {
            const Fields args(s.memory, g[esp] + 4, 32);
            g[eax] = f.field(0xcb41d, args, offsetof(QueryResult, object));
            g[ecx] = f.field(0xcb421, args, 28);
            s.set(edx, f.template field<2>(0xcb425, args, offsetof(QueryResult, index)), 2);
        }
        // The outputs may alias one another or a remaining argument.
        f.store(0xcb42a, g[ecx], g[eax]);
        g[eax] = f.read(0xcb42c, g[esp] + 36);
        f.store(0xcb430, g[eax], g[edx], 2);
        s.set(eax, f.read(0xcb433, g[esp] + 12, 2), 2);
        return f.finish(0xcb43b, 20, 16, Fields(s.memory, g[esp] + 20, 4));
    }

    Word inverse_mass() {
        f.push(0x186c30, g[ecx]);
        g[eax] = f.read(0x186c31, g[ecx] + 0x3c);
        const Fields body(s.memory, g[eax] + 0x2c, 4);
        x[0] = _mm_set_ss(fp::f(f.field(0x186c34, body, 0)));
        x[1] = _mm_setzero_ps();
        flags.scalar_compare(x[0], x[1], true);
        s.set(eax, flags.bits() | 2, 1, 8);
        flags.logic((g[eax] >> 8) & 0x44, 1);
        if (flags.pf) {
            f.reached(1);
            x[1] = f.scalar(0x186c45, 0x46a0d0);
            x[1] = _mm_div_ss(x[1], x[0]);
        } else f.reached(0);
        f.write_scalar(0x186c51, g[esp], x[1]);
        const Fields saved(s.memory, g[esp], 8);
        s.fp.push(fp::ext(fp::f(f.field(0x186c56, saved, 0))));
        g[ecx] = f.pop(0x186c59, saved);
        f.pop(0x186c5a, saved);
        return 0;
    }

    struct Edge { Word vertex, next, opposite, facet; };
    struct Facet { float normal[4], distance; Edge edges[3]; std::uint8_t visited; };
    static_assert(offsetof(Facet, edges) == 20 && offsetof(Facet, visited) == 68);

    void begin() {
        aligned_frame(20);
        f.push(0x314b29, g[ebx]);
        f.push(0x314b2a, g[esi]);
        f.push(0x314b2b, g[edi]);
        call(0x314b2c, 0x314870);
        g[esi] = f.read(0x314b31, g[ebp] + 8);
        g[ebx] = flags.logic(0, 4);
        f.store(0x314b36, g[esp] + 24, 0, 1);
    }
    bool continue_walk() {
        s.set(eax, f.read(0x314b40, g[esp] + 24, 1), 1);
        return !flags.logic(g[eax], 1);
    }
    void begin_edges() {
        f.store(0x314b4c, g[esi] + offsetof(Facet, visited), 3, 1);
        g[edi] = flags.logic(0, 4);
        g[ecx] = g[esi] + offsetof(Facet, edges);
    }
    bool current_edge_is_distinct() { return flags.minus(g[ecx], g[ebx], 4) != 0; }
    void status(Word mask) {
        s.set(eax, s.fp.word(), 2);
        flags.logic((g[eax] >> 8) & mask, 1);
    }
    void compare(Word pc, Word address) {
        s.fp.comparison(fp::ext(fp::f(f.read(pc, address))), 1);
    }
    bool edge_projection_eligible() {
        g[eax] = f.read(0x314b5d, g[ecx] + offsetof(Edge, vertex));
        x[2] = load_vector(0x314b5f, g[eax]);
        g[eax] = f.read(0x314b62, g[ecx] + offsetof(Edge, next));
        g[edx] = f.read(0x314b65, g[eax] + offsetof(Edge, vertex));
        x[1] = load_vector(0x314b67, g[esi]);
        x[0] = load_vector(0x314b6a, g[edx]);
        // Dot the vertex with the cross product of edge and normal.
        x[0] = native_packed_sse::subtract(x[0], x[2]);
        x[3] = _mm_shuffle_ps(x[1], x[1], 201);
        x[4] = _mm_shuffle_ps(x[0], x[0], 210);
        x[4] = native_packed_sse::multiply(x[4], x[3]);
        x[3] = _mm_shuffle_ps(x[1], x[1], 210);
        x[1] = _mm_shuffle_ps(x[0], x[0], 201);
        x[1] = native_packed_sse::multiply(x[1], x[3]);
        x[0] = native_packed_sse::subtract(x[1], x[4]);
        x[0] = native_packed_sse::multiply(x[0], x[2]);
        x[1] = native_packed_sse::broadcast<1>(x[0]);
        g[eax] = g[esp] + 28;
        x[1] = add_ss(x[1], x[0]);
        x[2] = add_ss(native_packed_sse::broadcast<2>(x[0]), x[1]);
        f.write_scalar(0x314bb5, g[eax], x[2]);
        s.fp.push(fp::ext(fp::f(f.read(0x314bb9, g[esp] + 28))));
        compare(0x314bbd, 0x46a30c);
        status(5);
        return !flags.pf;
    }
    bool prefer_neighbor() {
        g[eax] = f.read(0x314bca, g[ebp] + 8);
        s.fp.push(fp::ext(fp::f(f.read(0x314bcd, g[eax] + offsetof(Facet, distance)))));
        g[edx] = f.read(0x314bd0, g[ecx] + offsetof(Edge, opposite));
        compare(0x314bd3, 0x46a0e8);
        g[edx] = f.read(0x314bd9, g[edx] + offsetof(Edge, facet));
        status(0x41);
        if (!flags.zf) return true;
        g[eax] = f.read(0x314be3, g[ebp] + 8);
        s.fp.push(fp::ext(fp::f(f.read(0x314be6, g[eax] + offsetof(Facet, distance)))));
        s.fp.st(0) = fp::mul(s.fp.st(0), fp::ext(fp::f(f.read(0x314be9, 0x46a194))));
        compare(0x314bef, g[edx] + offsetof(Facet, distance));
        status(0x41);
        return !flags.zf;
    }
    void adopt_neighbor() {
        f.reached(1);
        s.set(eax, f.read(0x314c08, g[edx] + offsetof(Facet, visited), 1), 1);
        g[ecx] = flags.shift(g[edi], 4, 4);
        g[ebx] = f.read(0x314c10, g[esi] + offsetof(Facet, edges) + g[ecx] + offsetof(Edge, opposite));
        flags.minus(g[eax], 3, 1);
        g[esi] = g[edx];
        f.store(0x314c18, g[esp] + 24, flags.zf, 1);
    }
    void advance_edge() {
        f.reached(0);
        g[edi] = flags.increment(g[edi], 4, false);
        g[ecx] = flags.plus(g[ecx], sizeof(Edge), 4);
    }
    bool edge_remaining() { return flags.minus(g[edi], 3, 4) != 0; }
    void finish() {
        const Fields saved(s.memory, g[esp], 12);
        g[edi] = f.pop(0x314c26, saved);
        g[eax] = g[esi];
        g[esi] = f.pop(0x314c29, saved);
        g[ebx] = f.pop(0x314c2a, saved);
        g[esp] = g[ebp];
        leave(0x314c2d, 4, ebp);
    }
    Word run() {
        if constexpr (Entry == 0xcb3d0) return query();
        else if constexpr (Entry == 0x186c30) return inverse_mass();
        else {
            static_assert(Entry == 0x314b20);
            native_tu15_solver_hull_facet_select_kernel(*this);
            return 0;
        }
    }
};
} // namespace halo2::native_update_common::actions
