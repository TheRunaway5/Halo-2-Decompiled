#pragma once

#include "rendering/effects/native_tu15_frame_decals_boundary.hpp"

namespace halo2::native_frame_decals {

// 182228. Quantize the incoming direction in the local surface frame.
// Each of the eight candidate lengths is evaluated in extended precision.
// The original control flow compares the unrounded length against epsilon
// and divides by the single-precision spill only after that comparison.
template<class State> void Frame<State>::direction() {
    auto &[i, best, component, definition, stack, output, normal, seed] = gp;
    auto &x = s.xmm;
    auto &fp = s.fp;
    seed = stack + 60;
    call(0x18222c, 0x182231);
    i = read(0x182231, stack + 124);
    x[3] = scalar(0x182235, stack + 60);
    x[0] = scalar(0x18223b, 0x46a0d0);
    x[4] = scalar(0x182243, i);
    x[5] = scalar(0x182247, i + 4);
    x[6] = scalar(0x18224c, i + 8);
    if (different(x[3], x[0])) {
        x[0] = div(x[0], x[3]);
        x[4] = mul(x[0], x[4]);
        x[1] = mul(x[0], x[5]);
        x[0] = mul(x[0], x[6]);
        x[5] = x[1];
        x[6] = x[0];
    }
    x[1] = scalar(0x182279, stack + 72);
    x[0] = scalar(0x18227f, stack + 68);
    x[2] = scalar(0x182285, stack + 84);
    x[0] = mul(x[0], x[5]);
    x[1] = mul(x[1], x[6]);
    x[1] = add(x[1], x[0]);
    x[0] = scalar(0x182297, stack + 64);
    x[0] = mul(x[0], x[4]);
    x[1] = add(x[1], x[0]);
    x[0] = scalar(0x1822a5, stack + 80);
    x[0] = mul(x[0], x[5]);
    x[5] = scalar(0x1822af, 0x45695c);
    x[2] = mul(x[2], x[6]);
    x[2] = add(x[2], x[0]);
    x[0] = scalar(0x1822bf, stack + 76);
    x[0] = mul(x[0], x[4]);
    x[2] = add(x[2], x[0]);
    best = 4;
    i = flags.logic(0, 4);
    do {
        component = signed_half(0x1822d4, 0x47520c + i * 2);
        store(0x1822dc, stack + 120, component);
        component = signed_half(0x1822e0, 0x475220 + i * 2);
        fp.push(physics_step_detail::si(read(0x1822e8, stack + 120)));
        store(0x1822ec, stack + 120, component);
        spill(0x1822f0, stack + 20);
        fp.push(physics_step_detail::si(read(0x1822f4, stack + 120)));
        round_top(0x1822f8, stack + 24);
        fp.st(0) = physics_step_detail::mul(fp.st(0), real(0x1822fc, stack + 24));
        fp.push(real(0x182300, stack + 20));
        fp.st(0) = physics_step_detail::mul(fp.st(0), real(0x182304, stack + 20));
        accumulate();
        fp.st(0) = physics_solver_detail::root(fp.st(0));
        round_top(0x18230c, stack + 120);
        fp.st(0) = std::fabs(fp.st(0));
        fp.push(real(0x182312, 0x46a0ec));
        s.compare_and_pop(fp.st(1));
        fp.pop();
        if (flags.cf || flags.zf) {
            x[0] = scalar(0x18231e, 0x46a0d0);
            x[0] = div(x[0], scalar(0x182326, stack + 120));
            x[4] = x[0];
            x[0] = mul(x[0], scalar(0x18232f, stack + 24));
            x[4] = mul(x[4], scalar(0x182335, stack + 20));
            x[6] = x[0];
        } else {
            x[6] = scalar(0x182340, stack + 24);
            x[4] = scalar(0x182346, stack + 20);
        }
        x[0] = mul(x[2], x[6]);
        x[6] = mul(x[1], x[4]);
        x[0] = add(x[0], x[6]);
        if (above(x[5], x[0])) {
            x[5] = x[0];
            best = i;
        }
        i = flags.increment(i, 4, false);
        flags.minus(i, 8, 4);
    } while (less());
    // 'best' starts at four and can only acquire a completed candidate
    // index from zero through seven. Keep the original flags for its load.
    equal(best, 8);
    i = signed_half(0x18237b, 0x47520c + best * 2);
    best = signed_half(0x182383, 0x475220 + best * 2);
    x[1] = convert(x[1], i);
    i = flags.minus(0, i, 4);
    flags.scalar_compare(x[3], scalar(0x182391, 0x46a0d0), true);
    x[2] = convert(x[2], i);
    capture_comparison();
    x[0] = convert(x[0], best);
    store(0x1823a4, stack + 20, bits(x[0]));
    store(0x1823aa, stack + 24, bits(x[2]));
    x[4] = x[1];
    x[5] = x[0];
    x[6] = x[7];
    if (flags.pf) {
        x[4] = mul(x[3], x[1]);
        x[5] = mul(x[3], x[0]);
        x[6] = mul(x[3], x[7]);
    }
    x[3] = scalar(0x1823d0, stack + 88);
    x[1] = scalar(0x1823d6, stack + 76);
    x[7] = scalar(0x1823dc, stack + 92);
    x[1] = mul(x[1], x[5]);
    x[0] = mul(x[3], x[6]);
    x[0] = add(x[0], x[1]);
    x[1] = scalar(0x1823f1, stack + 64);
    x[1] = mul(x[1], x[4]);
    x[0] = add(x[0], x[1]);
    x[1] = scalar(0x1823ff, stack + 80);
    x[1] = mul(x[1], x[5]);
    x[2] = mul(x[7], x[6]);
    x[2] = add(x[2], x[1]);
    x[1] = scalar(0x182414, stack + 68);
    x[1] = mul(x[1], x[4]);
    x[2] = add(x[2], x[1]);
    x[1] = scalar(0x182422, stack + 96);
    x[1] = mul(x[1], x[6]);
    x[6] = scalar(0x18242c, stack + 84);
    x[6] = mul(x[6], x[5]);
    x[5] = scalar(0x182436, stack + 72);
    x[5] = mul(x[5], x[4]);
    x[4] = _mm_setzero_ps();
    store(0x182443, stack + 120, 0);
    x[4] = scalar(0x182449, stack + 60);
    different(x[4], scalar(0x18244f, 0x46a0d0));
    x[1] = add(x[1], x[6]);
    x[6] = scalar(0x18245e, stack + 20);
    x[1] = add(x[1], x[5]);
    x[5] = scalar(0x182468, stack + 24);
    store(0x18246e, stack + 36, bits(x[0]));
    store(0x182474, stack + 40, bits(x[2]));
    store(0x18247a, stack + 44, bits(x[1]));
    if (flags.pf) {
        x[6] = x[4];
        x[6] = mul(x[6], scalar(0x182485, stack + 20));
        x[5] = x[4];
        x[4] = mul(x[4], scalar(0x18248e, 0x46a0e8));
        x[5] = mul(x[5], scalar(0x182496, stack + 24));
        store(0x18249c, stack + 120, bits(x[4]));
    }
    x[3] = mul(x[3], scalar(0x1824a2, stack + 120));
    x[4] = scalar(0x1824a8, stack + 76);
    x[7] = mul(x[7], scalar(0x1824ae, stack + 120));
    seed = read(0x1824b4, 0x4f3cd8);
    component = read(0x1824ba, stack + 148);
    x[4] = mul(x[4], x[5]);
    x[3] = add(x[3], x[4]);
    x[4] = scalar(0x1824c9, stack + 64);
    x[4] = mul(x[4], x[6]);
    x[3] = add(x[3], x[4]);
    x[4] = scalar(0x1824d7, stack + 80);
    x[4] = mul(x[4], x[5]);
    x[7] = add(x[7], x[4]);
    x[4] = scalar(0x1824e5, stack + 68);
    x[4] = mul(x[4], x[6]);
    x[7] = add(x[7], x[4]);
    x[4] = scalar(0x1824f3, stack + 96);
    x[4] = mul(x[4], scalar(0x1824f9, stack + 120));
    store(0x1824ff, stack + 24, bits(x[7]));
    x[7] = scalar(0x182505, stack + 84);
    x[7] = mul(x[7], x[5]);
    x[5] = scalar(0x18250f, stack + 72);
    x[4] = add(x[4], x[7]);
    x[5] = mul(x[5], x[6]);
    x[4] = add(x[4], x[5]);
}

// 1825CE. Select a stable perpendicular, preserving the authored random
// angle and the x87 condition bits from both hardware trigonometric calls.
template<class State> void Frame<State>::random_axis(Trig cosine, Trig sine) {
    auto &[value, arg, parameters, definition, stack, output, normal, seed] = gp;
    auto &x = s.xmm;
    auto &fp = s.fp;
    parameters = read(0x1825ce, stack + 148);
    if (equal(byte(0x1825d5, parameters), 0, 1)) {
        value = read(0x1825da, seed + 4);
        value = flags.plus(flags.product(value, 0x19660d), 0x3c6ef35f, 4);
        store(0x1825e8, seed + 4, value);
        value = flags.right(value, 16, 4, false);
        test(value);
        store(0x1825f0, stack + 116, value);
        fp.push(physics_step_detail::si(read(0x1825f4, stack + 116)));
        if (less()) fp.st(0) = physics_step_detail::add(fp.st(0), real(0x1825fa, 0x46a0c8));
        fp.st(0) = physics_step_detail::mul(fp.st(0), real(0x182600, 0x46a160));
        fp.st(0) = physics_step_detail::mul(fp.st(0), real(0x182606, 0x44923c));
        spill(0x18260c, parameters + 20);
    }
    fp.push(real(0x18260f, parameters + 20));
    at(0x182612);
    fp.push(fp.st(0));
    std::uint16_t status;
    at(0x182614);
    fp.st(0) = cosine(fp.st(0), status);
    fp.status = (fp.status & ~0x600) | (status & 0x600);
    spill(0x182616, stack + 116);
    at(0x18261a);
    fp.st(0) = sine(fp.st(0), status);
    fp.status = (fp.status & ~0x600) | (status & 0x600);
    spill(0x18261c, stack + 140);
    const auto magnitude = [&](Word site, Word source, Word destination) {
        fp.push(real(site, stack + source));
        fp.st(0) = std::fabs(fp.st(0));
        spill(site + 6, stack + destination);
    };
    magnitude(0x182623, 48, 148);
    magnitude(0x182630, 52, 120);
    magnitude(0x18263a, 56, 124);
    fp.push(real(0x182644, stack + 148));
    x[0] = scalar(0x18264b, stack + 124);
    fp.push(real(0x182651, stack + 120));
    s.compare_and_pop(fp.st(1));
    fp.pop();
    if (!flags.cf) flags.scalar_compare(x[0], scalar(0x18265b, stack + 148), false);
    if (!flags.cf) {
        x[1] = sub(x[7], x[6]);
        x[0] = x[7];
        x[2] = x[5];
    } else {
        flags.scalar_compare(x[0], scalar(0x182674, stack + 120), false);
        x[2] = x[7];
        if (!flags.cf) {
            x[0] = sub(x[7], x[5]);
            x[1] = x[4];
        } else {
            x[0] = x[6];
            x[2] = sub(x[2], x[4]);
            x[1] = x[7];
        }
    }
}

// 182194. Derive both tangent axes. In the direction-aligned case the
// eight-way snap has already produced the cross axis in local coordinates.
template<class State> void Frame<State>::orientation(Trig cosine, Trig sine) {
    auto &[a, incident, parameters, definition, stack, output, normal, seed] = gp;
    auto &x = s.xmm;
    normal = read(0x182194, stack + 120);
    seed = read(0x182198, 0x4f3cd8);
    normal = flags.plus(normal, 40, 4);
    a = normal;
    incident = read(0x1821a3, a);
    parameters = read(0x1821a5, a + 4);
    a = read(0x1821a8, a + 8);
    store(0x1821ab, stack + 56, a);
    s.set(0, half(0x1821af, definition), 2, 0);
    test(a & 8, 1);
    x[5] = scalar(0x1821b4, stack + 56);
    store(0x1821ba, stack + 48, incident);
    x[4] = scalar(0x1821be, stack + 48);
    store(0x1821c4, stack + 52, parameters);
    x[6] = scalar(0x1821c8, stack + 52);
    bool aligned = false;
    if (!flags.zf) {
        incident = read(0x1821d4, stack + 124);
        x[0] = x[6];
        x[0] = mul(x[0], scalar(0x1821db, incident + 4));
        x[1] = x[5];
        x[1] = mul(x[1], scalar(0x1821e3, incident + 8));
        x[0] = add(x[0], x[1]);
        x[1] = scalar(0x1821ec, incident);
        x[1] = mul(x[1], x[4]);
        x[0] = add(x[0], x[1]);
        x[1] = scalar(0x1821f8, 0x46a30c);
        aligned = above(x[1], x[0]);
    }
    if (aligned) {
        test(a & 32, 1);
        x[0] = scalar(0x18220b, 0x46a0dc);
        store(0x182213, stack + 116, bits(x[0]));
        store(0x182219, stack + 140, bits(x[7]));
        if (!flags.zf) {
            direction();
            store(0x1826d9, stack + 20, bits(x[3]));
            store(0x1826df, stack + 28, bits(x[4]));
            return;
        }
        x[2] = scalar(0x182586, incident);
        x[3] = scalar(0x18258a, incident);
        parameters = read(0x18258e, stack + 148);
        x[0] = x[6];
        x[0] = mul(x[0], scalar(0x182598, incident + 8));
        x[1] = x[5];
        x[1] = mul(x[1], scalar(0x1825a0, incident + 4));
        x[0] = sub(x[0], x[1]);
        x[1] = x[4];
        x[1] = mul(x[1], scalar(0x1825ac, incident + 8));
        x[2] = mul(x[2], x[5]);
        x[2] = sub(x[2], x[1]);
        x[1] = x[4];
        x[1] = mul(x[1], scalar(0x1825bc, incident + 4));
        x[3] = mul(x[3], x[6]);
        x[1] = sub(x[1], x[3]);
    } else random_axis(cosine, sine);
    x[7] = mul(x[5], x[2]);
    x[3] = mul(x[6], x[1]);
    x[3] = sub(x[3], x[7]);
    x[7] = mul(x[4], x[1]);
    x[5] = mul(x[5], x[0]);
    x[5] = sub(x[5], x[7]);
    x[4] = mul(x[4], x[2]);
    x[6] = mul(x[6], x[0]);
    store(0x1826bd, stack + 36, bits(x[0]));
    store(0x1826c3, stack + 40, bits(x[2]));
    store(0x1826c9, stack + 44, bits(x[1]));
    store(0x1826cf, stack + 24, bits(x[5]));
    x[4] = sub(x[4], x[6]);
    store(0x1826d9, stack + 20, bits(x[3]));
    store(0x1826df, stack + 28, bits(x[4]));
}

// 1826E5. Normalize each tangent independently, then rotate both by the
// saved angle. The original position and normal remain in the output.
template<class State> void Frame<State>::write_basis() {
    auto &[source, dest, parameters, definition, stack, output, temp, seed] = gp;
    auto &x = s.xmm;
    auto &fp = s.fp;
    const auto normalize = [&](Word site, Word offset) {
        for (Word i = 0; i < 3; ++i) {
            const Word p = i ? site + 8 + 10 * (i - 1) : site;
            const Word address = stack + offset - 4 * i;
            fp.push(real(p, address));
            fp.st(0) = physics_step_detail::mul(fp.st(0), real(p + 4, address));
            if (i) accumulate();
        }
        fp.st(0) = physics_solver_detail::root(fp.st(0));
        round_top(site + 30, stack + 148);
        fp.st(0) = std::fabs(fp.st(0));
        fp.push(real(site + 39, 0x46a0ec));
        s.compare_and_pop(fp.st(1));
        fp.pop();
        return flags.cf || flags.zf;
    };
    if (normalize(0x1826e5, 44)) {
        x[5] = scalar(0x182718, 0x46a0d0);
        x[5] = div(x[5], scalar(0x182720, stack + 148));
        x[0] = mul(x[5], x[0]);
        x[6] = mul(x[5], x[2]);
        x[5] = mul(x[5], x[1]);
        x[2] = x[6];
        x[1] = x[5];
    }
    if (normalize(0x182744, 28)) {
        x[5] = scalar(0x182777, 0x46a0d0);
        x[5] = div(x[5], scalar(0x18277f, stack + 148));
        x[3] = mul(x[5], x[3]);
        x[6] = x[5];
        x[6] = mul(x[6], scalar(0x182795, stack + 24));
        x[5] = mul(x[5], x[4]);
        store(0x18279f, stack + 24, bits(x[6]));
        x[4] = x[5];
    }
    x[5] = scalar(0x1827a8, stack + 140);
    source = output + 208;
    dest = source;
    source = read(0x1827b9, stack + 32);
    temp = read(0x1827bd, source);
    store(0x1827bf, dest, temp);
    temp = read(0x1827c1, source + 4);
    store(0x1827c4, dest + 4, temp);
    source = read(0x1827c7, source + 8);
    x[7] = mul(x[0], x[5]);
    store(0x1827d1, dest + 8, source);
    dest = read(0x1827d4, stack + 48);
    x[6] = x[3];
    x[6] = mul(x[6], scalar(0x1827db, stack + 116));
    x[6] = sub(x[6], x[7]);
    store(0x1827e5, output + 172, bits(x[6]));
    x[6] = scalar(0x1827ed, stack + 24);
    x[6] = mul(x[6], scalar(0x1827f3, stack + 116));
    x[7] = mul(x[2], x[5]);
    x[6] = sub(x[6], x[7]);
    store(0x182804, output + 176, bits(x[6]));
    x[6] = x[4];
    x[6] = mul(x[6], scalar(0x18280f, stack + 116));
    x[7] = x[1];
    source = output + 196;
    store(0x18281e, source, dest);
    dest = read(0x182820, stack + 52);
    store(0x182824, source + 4, dest);
    dest = read(0x182827, stack + 56);
    x[7] = mul(x[7], x[5]);
    x[6] = sub(x[6], x[7]);
    store(0x182833, output + 180, bits(x[6]));
    x[6] = scalar(0x18283b, stack + 116);
    x[0] = mul(x[0], x[6]);
    store(0x182845, source + 8, dest);
    dest = read(0x182848, 0x4f0414);
    x[3] = mul(x[3], x[5]);
    x[3] = add(x[3], x[0]);
    x[0] = scalar(0x182856, stack + 24);
    store(0x18285c, output + 184, bits(x[3]));
    x[0] = mul(x[0], x[5]);
    x[2] = mul(x[2], x[6]);
    x[4] = mul(x[4], x[5]);
    x[1] = mul(x[1], x[6]);
    x[0] = add(x[0], x[2]);
    store(0x182878, output + 188, bits(x[0]));
    x[4] = add(x[4], x[1]);
    store(0x182884, output + 192, bits(x[4]));
}
} // namespace halo2::native_frame_decals
