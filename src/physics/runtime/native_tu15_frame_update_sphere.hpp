#pragma once

#include "physics/runtime/native_tu15_frame_callbacks.hpp"
#include "physics/runtime/native_tu15_frame_query_ray.hpp"

namespace halo2::native_frame_callbacks {
// TU1.5 16D740. Project a sphere center onto the gathered surfaces,
// constrain the projection to the polygon edges and clip both ends of a
// diameter before averaging. The two independent sums share the caller's
// original storage. The gather and ray services receive those exact slots.
struct UpdateSphere : Boundary<fp::WorldState> {
    static constexpr Word scratch = 0xb964;
    void query();
    void gather();
    void project();
    void edge_vertices();
    void nearest_edge();
    void clamp_edge();
    bool offset_direction();
    void clip_normal();
    void clip_offset();
    void accumulate();
    void publish(bool primary);
    void unchanged();

    __m128 scalar(Word pc, Word address) const { return sse::scalar(read(pc, address)); }
    __m128 local(Word pc, Word offset) const { return scalar(pc, sp + offset); }
    void save_lane(Word pc, Word offset, __m128 lane) const { save(pc, offset, sse::bits(lane)); }
    static __m128 sum(__m128 a, __m128 b) {
        return _mm_move_ss(a, sse::scalar(sse::add(sse::bits(a), sse::bits(b))));
    }
    static __m128 difference(__m128 a, __m128 b) {
        return _mm_move_ss(a, sse::scalar(sse::subtract(sse::bits(a), sse::bits(b))));
    }
    static __m128 product(__m128 a, __m128 b) {
        return _mm_move_ss(a, sse::scalar(sse::multiply(sse::bits(a), sse::bits(b))));
    }
    static __m128 ratio(__m128 a, __m128 b) {
        return _mm_move_ss(a, sse::scalar(sse::divide(sse::bits(a), sse::bits(b))));
    }
    long double extended(Word pc, Word address) const {
        return fp::ext(fp::f(read(pc, address)));
    }
    void compare_abs(Word pc, Word limit) {
        s.fp.st(0) = std::fabs(s.fp.st(0));
        s.fp.push(extended(pc, limit));
        s.compare_and_pop(s.fp.st(1));
        s.fp.pop();
    }
    void square(Word pc, Word offset, Word second) {
        s.fp.push(extended(pc, sp + offset));
        s.fp.st(0) = fp::mul(s.fp.st(0), extended(second, sp + offset));
    }
    void add_square(Word pc, Word offset, Word second) {
        square(pc, offset, second);
        s.fp.st(1) = fp::add(s.fp.st(1), s.fp.st(0));
        s.fp.pop();
    }
    void load_endpoint();

};

inline void UpdateSphere::query() {
    auto& [value, field, data, saved, stack, out, surface, center] = gp;
    value = scratch;
    call(0x16d745);
    x[0] = local(0x16d74a, 0xb970);
    push(0x16d753, out);
    out = slot(0x16d754, 0xb980);
    set_byte(0, flags.logic(0, 1));
    flags.scalar_compare(x[0], scalar(0x16d75d, 0x46a0e8), false);
    push(0x16d764, center);
    center = slot(0x16d765, 0xb974);
    if (flags.cf || flags.zf) {
        // This also handles unordered radii. Keep the ordered copies for
        // partially overlapping input and output, and the original radius.
        field = read(0x16e25b, center);
        store(0x16e25d, out, field);
        data = read(0x16e260, center + 4);
        store(0x16e263, out + 4, data);
        field = read(0x16e266, center + 8);
        data = slot(0x16e269, 0xb988);
        store(0x16e270, out + 8, field);
        center = pop(0x16e273);
        store(0x16e274, data, sse::bits(x[0]));
        out = pop(0x16e278);
        release(scratch);
        finish(0x16e27f, 28);
        return;
    }
    gather();
    if (!positive()) return unchanged();
    x[5] = local(0x16d809, 0xb97c);
    x[0] = product(x[5], x[5]);
    push(0x16d819, saved);
    save_lane(0x16d81a, 0xd4, x[0]);
    surface = sp + 0x4d88;
    for (;;) {
        project();
        x[0] = local(0x16dd04, 0xd4);
        flags.scalar_compare(x[0], x[2], false);
        if (!flags.cf && !flags.zf) {
            if (offset_direction()) clip_offset();
            else clip_normal();
            accumulate();
        }
        value = slot(0x16e131, 0xa8);
        data = signed_half(half(0x16e138, sp + 0x170));
        value = increment(value);
        surface = plus(surface, 0x6c);
        equal(value, data);
        save(0x16e146, 0xa8, value);
        if (!less()) break;
        x[5] = local(0x16d82c, 0xb980);
    }
    value = slot(0x16e153, 0x88);
    test(value);
    saved = pop(0x16e15c);
    if (positive()) return publish(true);
    value = slot(0x16e1be, 0x8c);
    test(value);
    if (positive()) return publish(false);
    unchanged();
}

inline void UpdateSphere::gather() {
    auto& [value, field, data, saved, stack, out, surface, center] = gp;
    value = read(0x16d772, 0x474ce8);
    field = value;
    data = read(0x16d779, field);
    save(0x16d77b, 0x5c, data);
    data = read(0x16d77f, field + 4);
    field = read(0x16d782, field + 8);
    push(0x16d785, surface);
    save(0x16d786, 0x64, data);
    data = read(0x16d78a, value);
    save(0x16d78c, 0x68, field);
    field = read(0x16d790, value + 4);
    save(0x16d793, 0x50, data);
    data = read(0x16d797, value + 8);
    save(0x16d79a, 0x54, field);
    field = slot(0x16d79e, 0xb984);
    value = sp + 0x168;
    push(0x16d7ac, value);
    value = slot(0x16d7ad, 0xb980);
    push(0x16d7b4, field);
    field = slot(0x16d7b5, 0xb97c);
    save(0x16d7bc, 0x60, data);
    data = slot(0x16d7c0, 0xb988);
    push(0x16d7c7, data);
    surface = flags.logic(0, 4);
    push(0x16d7ca, surface);
    push(0x16d7cb, surface);
    push(0x16d7cc, value);
    push(0x16d7cd, center);
    push(0x16d7ce, field);
    save(0x16d7cf, 0xac, surface);
    save_lane(0x16d7d6, 0xa8, x[0]);
    save(0x16d7df, 0xa4, surface);
    save_lane(0x16d7e6, 0xb0, x[0]);
    call(0x16d7ef);
    equal(half(0x16d7f4, sp + 0x16c), Half(surface), 2);
    save(0x16d7fc, 0xa4, surface);
}

inline void UpdateSphere::project() {
    auto& [i, count, inside, saved, stack, vertex, plane, center] = gp;
    x[1] = scalar(0x16d840, center);
    x[1] = product(x[1], scalar(0x16d844, plane - 4));
    x[0] = scalar(0x16d849, center + 4);
    x[0] = product(x[0], scalar(0x16d84e, plane));
    x[2] = _mm_setzero_ps();
    x[7] = scalar(0x16d855, plane);
    i = read(0x16d859, plane + 20);
    equal(i, 8);
    x[1] = sum(x[1], x[0]);
    x[0] = scalar(0x16d863, plane + 4);
    x[0] = product(x[0], scalar(0x16d868, center + 8));
    x[1] = sum(x[1], x[0]);
    x[0] = scalar(0x16d871, 0x45695c);
    x[1] = difference(x[1], scalar(0x16d879, plane + 8));
    save_lane(0x16d87e, 0x60, x[0]);
    x[0] = difference(x[2], x[1]);
    x[6] = x[0];
    x[6] = product(x[6], scalar(0x16d88e, plane - 4));
    x[6] = sum(x[6], scalar(0x16d893, center));
    x[7] = product(x[7], x[0]);
    x[0] = product(x[0], scalar(0x16d89b, plane + 4));
    x[7] = sum(x[7], scalar(0x16d8a0, center + 4));
    x[0] = sum(x[0], scalar(0x16d8a5, center + 8));
    set_byte(2, 1);
    store(0x16d8ac, sp + 19, Byte(inside), 1);
    save_lane(0x16d8b0, 0xd8, x[1]);
    save_lane(0x16d8b9, 0x3c, x[6]);
    save_lane(0x16d8bf, 0x40, x[7]);
    save_lane(0x16d8c5, 0x44, x[0]);
    count = positive() ? 8 : i;
    i = flags.logic(0, 4);
    test(count);
    save(0x16d8d8, 20, count);
    if (positive()) {
        vertex = plane + 24;
        save(0x16d8e5, 0x98, vertex);
        do {
            edge_vertices();
            nearest_edge();
            vertex = slot(0x16dc98, 0x98);
            i = slot(0x16dc9f, 0xd0);
            count = slot(0x16dca6, 0x14);
            vertex = plus(vertex, 8);
            equal(i, count);
            save(0x16dcaf, 0x98, vertex);
        } while (less());
        set_byte(2, byte(0x16dcbc, sp + 19));
        test(Byte(inside), 1);
        center = slot(0x16dcc2, 0xb97c);
        vertex = slot(0x16dcc9, 0xb98c);
        x[5] = local(0x16dcd0, 0xb980);
        if (flags.zf) {
            x[2] = local(0x16dcfe, 0x60);
            return;
        }
    }
    i = slot(0x16dcdb, 0x3c);
    count = slot(0x16dcdf, 0x40);
    save(0x16dce3, 0xb8, i);
    i = slot(0x16dcea, 0x44);
    save(0x16dcee, 0xbc, count);
    save(0x16dcf5, 0xc0, i);
}

// Recover the dropped coordinate independently for each endpoint. Even
// the nearly parallel case still reads the original axis lookup and both
// projected coordinates before deciding whether division is required.
inline void UpdateSphere::edge_vertices() {
    auto& [v, u, next, value, stack, vertex, plane, axis] = gp;
    axis = signed_half(half(0x16d8f0, plane + 16));
    v = increment(v);
    value = read(0x16d8f5, vertex);
    s.fp.push(extended(0x16d8f8, plane - 4 + axis * 4));
    save(0x16d8fc, 0xd0, v);
    next = (v & 0x80000000u) ? none : 0;
    s.fp.st(0) = std::fabs(s.fp.st(0));
    s.quotient(read(0x16d906, plane + 20), true);
    v = byte(0x16d909, plane + 18);
    v = flags.shift((v + axis * 2) * 3, 1, 4);
    set_half(1, half(0x16d915, 0x44ac8c + v));
    set_half(0, half(0x16d91c, 0x44ac8e + v));
    u = flags.shift(signed_half(u), 2, 4);
    v = signed_half(v);
    save(0x16d92c, 0x70 + u, value);
    s.fp.push(extended(0x16d930, 0x46a0ec));
    value = read(0x16d936, vertex + 4);
    v = flags.shift(v, 2, 4);
    s.compare_and_pop(s.fp.st(1));
    s.fp.pop();
    save(0x16d940, 0x70 + v, value);
    if (!flags.cf && !flags.zf) x[0] = x[2];
    else {
        x[1] = scalar(0x16d94b, plane - 4 + u);
        x[1] = product(x[1], scalar(0x16d951, vertex));
        x[0] = scalar(0x16d956, plane + 8);
        x[0] = difference(x[0], x[1]);
        x[1] = scalar(0x16d95f, plane - 4 + v);
        x[1] = product(x[1], scalar(0x16d965, vertex + 4));
        x[0] = difference(x[0], x[1]);
        x[0] = ratio(x[0], scalar(0x16d96e, plane - 4 + axis * 4));
    }
    u = byte(0x16d974, plane + 18);
    value = read(0x16d978, plane + 24 + next * 8);
    save_lane(0x16d97c, 0x70 + axis * 4, x[0]);
    axis = signed_half(half(0x16d982, plane + 16));
    v = (u + axis * 2) * 3;
    s.fp.push(extended(0x16d98c, plane - 4 + axis * 4));
    v = flags.shift(v, 1, 4);
    set_half(1, half(0x16d992, 0x44ac8c + v));
    s.fp.st(0) = std::fabs(s.fp.st(0));
    set_half(0, half(0x16d99b, 0x44ac8e + v));
    u = flags.shift(signed_half(u), 2, 4);
    v = signed_half(v);
    save(0x16d9ab, 0x9c + u, value);
    s.fp.push(extended(0x16d9b2, 0x46a0ec));
    value = read(0x16d9b8, plane + 28 + next * 8);
    vertex = plane + 28 + next * 8;
    v = flags.shift(v, 2, 4);
    s.compare_and_pop(s.fp.st(1));
    s.fp.pop();
    save(0x16d9c7, 0x9c + v, value);
    if (flags.cf || flags.zf) {
        x[0] = scalar(0x16d9d0, plane - 4 + u);
        x[0] = product(x[0], scalar(0x16d9d6, plane + 24 + next * 8));
        x[2] = scalar(0x16d9dc, plane + 8);
        x[2] = difference(x[2], x[0]);
        x[0] = scalar(0x16d9e5, plane - 4 + v);
        x[0] = product(x[0], scalar(0x16d9eb, vertex));
        x[2] = difference(x[2], x[0]);
        x[2] = ratio(x[2], scalar(0x16d9f4, plane - 4 + axis * 4));
    }
    x[0] = local(0x16d9fa, 0x70);
    save_lane(0x16da00, 0x9c + axis * 4, x[2]);
}

// The sign of the cross product against the surface normal chooses the
// edge test. Preserve the scalar operand order, including the association
// of the three dot-product terms and NaN payload precedence.
inline void UpdateSphere::nearest_edge() {
    const auto& plane = gp[6];
    x[2] = local(0x16da09, 0x74);
    x[3] = local(0x16da0f, 0x9c);
    x[4] = local(0x16da18, 0xa0);
    x[1] = x[7];
    x[7] = local(0x16da24, 0x78);
    x[1] = difference(x[1], x[2]);
    x[4] = difference(x[4], x[2]);
    x[5] = x[6];
    x[6] = local(0x16da35, 0x44);
    x[6] = difference(x[6], x[7]);
    x[5] = difference(x[5], x[0]);
    x[3] = difference(x[3], x[0]);
    x[0] = local(0x16da47, 0xa4);
    x[0] = difference(x[0], x[7]);
    x[2] = product(x[4], x[6]);
    x[7] = product(x[0], x[1]);
    x[2] = difference(x[2], x[7]);
    save_lane(0x16da66, 0x124, x[2]);
    save_lane(0x16da6f, 0xec, x[1]);
    x[2] = product(x[0], x[5]);
    x[7] = product(x[6], x[3]);
    x[2] = difference(x[2], x[7]);
    x[1] = product(x[1], x[3]);
    x[7] = product(x[4], x[5]);
    x[1] = difference(x[1], x[7]);
    x[7] = scalar(0x16da99, plane + 4);
    x[7] = product(x[7], x[1]);
    x[1] = scalar(0x16daa2, plane);
    x[1] = product(x[1], x[2]);
    x[2] = _mm_setzero_ps();
    x[7] = sum(x[7], x[1]);
    x[1] = scalar(0x16dab1, plane - 4);
    x[1] = product(x[1], local(0x16dab6, 0x124));
    x[7] = sum(x[7], x[1]);
    flags.scalar_compare(x[2], x[7], false);
    save_lane(0x16dac6, 0x138, x[0]);
    if (!flags.cf && !flags.zf) {
        x[7] = local(0x16dad1, 0x40);
        x[6] = local(0x16dad7, 0x3c);
        store(0x16dadd, sp + 19, 0, 1);
        return;
    }
    x[1] = scalar(0x16dae7, plane + 4);
    x[2] = scalar(0x16daec, plane);
    x[7] = scalar(0x16daf0, plane - 4);
    x[2] = product(x[2], x[0]);
    x[0] = product(x[0], scalar(0x16daf9, plane - 4));
    x[1] = product(x[1], x[4]);
    x[1] = difference(x[1], x[2]);
    x[2] = scalar(0x16db06, plane + 4);
    x[2] = product(x[2], x[3]);
    x[0] = difference(x[0], x[2]);
    x[2] = scalar(0x16db13, plane);
    x[2] = product(x[2], x[3]);
    x[7] = product(x[7], x[4]);
    x[2] = difference(x[2], x[7]);
    x[7] = product(x[1], x[5]);
    x[5] = product(x[2], x[6]);
    x[6] = local(0x16db31, 0x3c);
    x[7] = sum(x[7], x[5]);
    x[5] = x[0];
    x[5] = product(x[5], local(0x16db3e, 0xec));
    x[7] = sum(x[7], x[5]);
    x[5] = difference(_mm_setzero_ps(), x[7]);
    x[7] = local(0x16db52, 0x40);
    x[1] = product(x[1], x[5]);
    x[2] = product(x[2], x[5]);
    x[2] = sum(x[2], local(0x16db60, 0x44));
    x[1] = sum(x[1], x[6]);
    x[0] = product(x[0], x[5]);
    x[5] = local(0x16db6e, 0x138);
    save_lane(0x16db77, 0xdc, x[1]);
    x[1] = difference(x[1], local(0x16db80, 0x70));
    x[0] = sum(x[0], x[7]);
    save_lane(0x16db8a, 0xe4, x[2]);
    x[2] = difference(x[2], local(0x16db93, 0x78));
    save_lane(0x16db99, 0xe0, x[0]);
    x[0] = difference(x[0], local(0x16dba2, 0x74));
    x[1] = product(x[1], x[3]);
    x[2] = product(x[2], x[5]);
    x[1] = sum(x[1], x[2]);
    x[2] = _mm_setzero_ps();
    x[0] = product(x[0], x[4]);
    x[1] = sum(x[1], x[0]);
    flags.scalar_compare(x[2], x[1], false);
    clamp_edge();
}

inline void UpdateSphere::clamp_edge() {
    auto& a = gp[0];
    auto& b = gp[1];
    auto& c = gp[2];
    if (!flags.cf) {
        a = slot(0x16dbc4, 0x70);
        b = slot(0x16dbc8, 0x74);
        c = slot(0x16dbcc, 0x78);
    } else {
        x[0] = product(x[4], x[4]);
        x[4] = product(x[3], x[3]);
        x[3] = x[5];
        x[0] = sum(x[0], x[4]);
        x[3] = product(x[3], x[5]);
        x[0] = sum(x[0], x[3]);
        flags.scalar_compare(x[1], x[0], false);
        if (!flags.cf) {
            a = slot(0x16dbf4, 0x9c);
            b = slot(0x16dbfb, 0xa0);
            c = slot(0x16dc02, 0xa4);
        } else {
            a = slot(0x16dc0b, 0xdc);
            b = slot(0x16dc12, 0xe0);
            c = slot(0x16dc19, 0xe4);
        }
    }
    save(0x16dc20, 0x84, c);
    x[3] = local(0x16dc27, 0x84);
    x[3] = difference(x[3], local(0x16dc30, 0x44));
    x[4] = x[3];
    save(0x16dc39, 0x7c, a);
    x[0] = local(0x16dc3d, 0x7c);
    save(0x16dc43, 0x80, b);
    x[1] = local(0x16dc4a, 0x80);
    x[0] = difference(x[0], x[6]);
    x[1] = difference(x[1], x[7]);
    x[4] = product(x[4], x[3]);
    x[0] = product(x[0], x[0]);
    x[3] = product(x[1], x[1]);
    x[1] = local(0x16dc6a, 0x60);
    x[0] = sum(x[0], x[4]);
    x[0] = sum(x[0], x[3]);
    flags.scalar_compare(x[1], x[0], false);
    if (!flags.cf && !flags.zf) {
        save_lane(0x16dc7d, 0x60, x[0]);
        save(0x16dc83, 0xb8, a);
        save(0x16dc8a, 0xbc, b);
        save(0x16dc91, 0xc0, c);
    }
}

// Select the surface normal near the plane or when the center-to-edge
// displacement is too small to normalize. Retain both extended-precision
// comparisons and the separate single-precision cutoff.
inline bool UpdateSphere::offset_direction() {
    s.fp.push(extended(0x16dd16, sp + 0xd8));
    set_byte(3, 1);
    compare_abs(0x16dd21, 0x46a18c);
    if (!flags.cf && !flags.zf && test(Byte(gp[2]), 1)) return false;
    constexpr Word loads[]{0x16dd35, 0x16dd42, 0x16dd50};
    constexpr Word subtracts[]{0x16dd3c, 0x16dd49, 0x16dd57};
    constexpr Word stores[]{0x16dd3e, 0x16dd4c, 0x16dd5a};
    for (Word i = 0; i != 3; ++i) {
        s.fp.push(extended(loads[i], sp + 0xb8 + i * 4));
        s.fp.st(0) = fp::sub(s.fp.st(0), extended(subtracts[i], gp[7] + i * 4));
        save(stores[i], 0x18 + i * 4, fp::u(fp::spill(s.fp.st(0))));
        s.fp.pop();
    }
    square(0x16dd5e, 0x18, 0x16dd62);
    add_square(0x16dd66, 0x20, 0x16dd6a);
    add_square(0x16dd70, 0x1c, 0x16dd74);
    s.fp.st(0) = fp::root(s.fp.st(0));
    save(0x16dd7c, 0x14, fp::u(fp::spill(s.fp.st(0))));
    compare_abs(0x16dd82, 0x46a0ec);
    if (!flags.cf && !flags.zf) return false;
    x[4] = local(0x16dd92, 0x14);
    flags.scalar_compare(x[4], scalar(0x16dd98, 0x46a18c), false);
    x[0] = scalar(0x16dd9f, 0x46a0d0);
    x[2] = local(0x16dda7, 0x1c);
    x[3] = local(0x16ddad, 0x20);
    x[0] = ratio(x[0], x[4]);
    x[1] = x[0];
    x[1] = product(x[1], local(0x16ddba, 0x18));
    x[2] = product(x[2], x[0]);
    x[3] = product(x[3], x[0]);
    save_lane(0x16ddc8, 0x18, x[1]);
    save_lane(0x16ddce, 0x1c, x[2]);
    save_lane(0x16ddd4, 0x20, x[3]);
    return !flags.cf && !flags.zf;
}

inline void UpdateSphere::load_endpoint() {
    save(0x16df04, 0x48, gp[2]);
    x[0] = local(0x16df08, 0x48);
    save(0x16df0e, 0x4c, gp[0]);
    x[1] = local(0x16df12, 0x4c);
    save(0x16df18, 0x50, gp[1]);
    x[2] = local(0x16df1c, 0x50);
}

inline void UpdateSphere::clip_normal() {
    auto& [value, field, data, mode, stack, out, plane, center] = gp;
    x[0] = scalar(0x16de45, plane - 4);
    x[0] = product(x[0], x[5]);
    save_lane(0x16de4e, 0xc4, x[0]);
    x[0] = scalar(0x16de57, plane);
    field = sp + 0x13c;
    push(0x16de62, field);
    data = sp + 0xc8;
    x[0] = product(x[0], x[5]);
    push(0x16de6e, data);
    save_lane(0x16de6f, 0xd0, x[0]);
    x[0] = scalar(0x16de78, plane + 4);
    push(0x16de7d, center);
    value = sp + 0x178;
    x[0] = product(x[0], x[5]);
    push(0x16de89, value);
    save_lane(0x16de8a, 0xdc, x[0]);
    call(0x16de93);
    if (test(Byte(value), 1)) {
        field = slot(0x16de9c, 0x150);
        data = slot(0x16dea3, 0x154);
        value = slot(0x16deaa, 0x158);
        save(0x16deb1, 0x24, field);
        x[3] = local(0x16deb5, 0x24);
        save(0x16debb, 0x28, data);
        x[4] = local(0x16debf, 0x28);
        save(0x16dec5, 0x2c, value);
    } else {
        x[0] = local(0x16decb, 0xcc);
        x[3] = scalar(0x16ded4, center);
        x[4] = scalar(0x16ded8, center + 4);
        x[0] = sum(x[0], scalar(0x16dedd, center + 8));
        x[3] = sum(x[3], local(0x16dee2, 0xc4));
        x[4] = sum(x[4], local(0x16deeb, 0xc8));
        save_lane(0x16def4, 0x2c, x[0]);
    }
    field = center;
    data = read(0x16defc, field);
    value = read(0x16defe, field + 4);
    field = read(0x16df01, field + 8);
    load_endpoint();
}

// The two clips share an output record. Rebuild the negative displacement
// from the actual stack slots, which may have changed during the first clip.
inline void UpdateSphere::clip_offset() {
    auto& [value, field, data, mode, stack, out, plane, center] = gp;
    data = sp + 0xf4;
    push(0x16dde3, data);
    value = sp + 0x34;
    push(0x16dde8, value);
    push(0x16dde9, center);
    field = sp + 0x178;
    x[1] = product(x[1], x[5]);
    x[2] = product(x[2], x[5]);
    x[3] = product(x[3], x[5]);
    push(0x16ddfd, field);
    set_byte(3, flags.logic(0, 1));
    save_lane(0x16de00, 0x40, x[1]);
    save_lane(0x16de06, 0x44, x[2]);
    save_lane(0x16de0c, 0x48, x[3]);
    {
        const native_frame_query_ray::Offer ray(s.memory,s.services,0x16de12,gp);
        call(0x16de12);
    }
    if (test(Byte(value), 1)) {
        data = slot(0x16de1f, 0x108);
        value = slot(0x16de26, 0x10c);
        field = slot(0x16de2d, 0x110);
        save(0x16de34, 0x24, data);
        save(0x16de38, 0x28, value);
        save(0x16de3c, 0x2c, field);
    } else {
        x[0] = scalar(0x16df27, center);
        x[0] = sum(x[0], local(0x16df2b, 0x30));
        save_lane(0x16df31, 0x24, x[0]);
        x[0] = scalar(0x16df37, center + 4);
        x[0] = sum(x[0], local(0x16df3c, 0x34));
        save_lane(0x16df42, 0x28, x[0]);
        x[0] = local(0x16df48, 0x38);
        x[0] = sum(x[0], scalar(0x16df4e, center + 8));
        save_lane(0x16df53, 0x2c, x[0]);
    }
    x[0] = _mm_setzero_ps();
    x[0] = difference(x[0], local(0x16df5c, 0xb980));
    data = sp + 0xf4;
    push(0x16df6c, data);
    x[1] = x[0];
    x[1] = product(x[1], local(0x16df70, 0x1c));
    save_lane(0x16df76, 0x34, x[1]);
    x[1] = local(0x16df7c, 0x20);
    value = sp + 0x34;
    x[1] = product(x[1], x[0]);
    push(0x16df8a, value);
    save_lane(0x16df8b, 0x3c, x[1]);
    x[1] = local(0x16df91, 0x28);
    push(0x16df97, center);
    field = sp + 0x178;
    x[1] = product(x[1], x[0]);
    push(0x16dfa3, field);
    save_lane(0x16dfa4, 0x48, x[1]);
    {
        const native_frame_query_ray::Offer ray(s.memory,s.services,0x16dfaa,gp);
        call(0x16dfaa);
    }
    test(Byte(value), 1);
    x[4] = local(0x16dfb1, 0x28);
    x[3] = local(0x16dfb7, 0x24);
    if (!flags.zf) {
        data = slot(0x16dfbf, 0x108);
        value = slot(0x16dfc6, 0x10c);
        field = slot(0x16dfcd, 0x110);
        load_endpoint();
    } else {
        x[0] = scalar(0x16dfd9, center);
        x[1] = scalar(0x16dfdd, center + 4);
        x[2] = local(0x16dfe2, 0x38);
        x[0] = sum(x[0], local(0x16dfe8, 0x30));
        x[1] = sum(x[1], local(0x16dfee, 0x34));
        x[2] = sum(x[2], scalar(0x16dff4, center + 8));
    }
}

inline void UpdateSphere::accumulate() {
    test(Byte(gp[3]), 1);
    x[5] = scalar(0x16dffb, 0x46a0cc);
    x[6] = local(0x16e003, 0x2c);
    x[0] = product(sum(x[0], x[3]), x[5]);
    x[1] = product(sum(x[1], x[4]), x[5]);
    x[2] = product(sum(x[2], x[6]), x[5]);
    x[5] = difference(x[0], x[3]);
    x[3] = difference(x[1], x[4]);
    save_lane(0x16e02f, 0xb0, x[3]);
    save_lane(0x16e038, 0xac, x[5]);
    square(0x16e041, 0xac, 0x16e048);
    x[3] = difference(x[2], x[6]);
    save_lane(0x16e056, 0xb4, x[3]);
    add_square(0x16e05f, 0xb4, 0x16e066);
    add_square(0x16e06f, 0xb0, 0x16e076);
    s.fp.st(0) = fp::root(s.fp.st(0));
    save(0x16e081, 0x14, fp::u(fp::spill(s.fp.st(0))));
    s.fp.pop();
    const Word base = flags.zf ? 0x16e0dd : 0x16e087;
    const Word totals = flags.zf ? 0x64 : 0x54;
    const Word minimum = flags.zf ? 0x8c : 0x94;
    const Word count = flags.zf ? 0x90 : 0x88;
    x[3] = local(base, totals);
    x[3] = sum(x[3], x[0]);
    x[0] = local(base + 10, totals + 4);
    x[0] = sum(x[0], x[1]);
    x[1] = local(base + 20, minimum);
    save_lane(base + 29, totals + 4, x[0]);
    x[0] = local(base + 35, totals + 8);
    x[0] = sum(x[0], x[2]);
    save_lane(base + 45, totals + 8, x[0]);
    x[0] = local(base + 51, 0x14);
    flags.scalar_compare(x[1], x[0], false);
    save_lane(base + 60, totals, x[3]);
    if (!flags.cf && !flags.zf) save_lane(base + 68, minimum, x[0]);
    save(base + 77, count, increment(slot(base + 77, count)));
}

inline void UpdateSphere::publish(bool primary) {
    auto& [value, field, data, saved, stack, out, surface, center] = gp;
    x[0] = scalar(primary ? 0x16e15f : 0x16e1c9, 0x46a0d0);
    if (!primary) field = slot(0x16e1d1, 0xb98c);
    x[1] = _mm_cvtsi32_ss(x[1], std::bit_cast<std::int32_t>(value));
    if (primary) value = slot(0x16e16b, 0xb98c);
    x[0] = ratio(x[0], x[1]);
    const Word pc = primary ? 0x16e176 : 0x16e1e0;
    const Word totals = primary ? 0x50 : 0x60;
    x[1] = local(pc, totals);
    x[1] = product(x[1], x[0]);
    store(pc + 10, out, sse::bits(x[1]));
    x[1] = local(pc + 15, totals + 4);
    x[1] = product(x[1], x[0]);
    store(pc + 25, out + 4, sse::bits(x[1]));
    x[1] = local(pc + 30, totals + 8);
    surface = pop(pc + 36);
    x[1] = product(x[1], x[0]);
    x[0] = local(pc + 41, primary ? 0x8c : 0x84);
    store(pc + 50, out + 8, sse::bits(x[1]));
    center = pop(pc + 55);
    store(pc + 56, primary ? value : field, sse::bits(x[0]));
    set_byte(0, 1);
    out = pop(pc + 62);
    release(scratch);
    finish(pc + 69, 28);
}

inline void UpdateSphere::unchanged() {
    auto& [value, field, data, saved, stack, out, surface, center] = gp;
    data = read(0x16e228, center);
    x[0] = local(0x16e22a, 0xb97c);
    store(0x16e233, out, data);
    value = read(0x16e236, center + 4);
    data = slot(0x16e239, 0xb98c);
    store(0x16e240, out + 4, value);
    field = read(0x16e243, center + 8);
    surface = pop(0x16e246);
    store(0x16e247, out + 8, field);
    center = pop(0x16e24a);
    store(0x16e24b, data, sse::bits(x[0]));
    set_byte(0, flags.logic(0, 1));
    out = pop(0x16e251);
    release(scratch);
    finish(0x16e258, 28);
}
} // namespace halo2::native_frame_callbacks
