#pragma once

#include "rendering/effects/native_tu15_frame_decals_boundary.hpp"

namespace halo2::native_frame_decals {

// 183176. Normalize the edge in TU1.5's X,Z,Y order. Degenerate edges
// reuse the source projection. Resolve the signed rotation using the edge
// direction and the two plane normals, then compose it around the pivot.
template<class State> bool Frame<State>::rotate(Trig cosine, Trig sine) {
    auto &[a, arg, component, context, stack, frame, basis, surface] = gp;
    auto &x = s.xmm;
    auto &fp = s.fp;
    for (Word i = 0; i < 3; ++i) {
        const Word site = 0x183176 + 15 * i;
        fp.push(real(site, stack + 212 + i * 4));
        fp.st(0) = physics_step_detail::sub(fp.st(0), real(site + 7, stack + 88 + i * 4));
        spill(site + 11, stack + 36 + i * 4);
    }
    constexpr Word offsets[]{36, 44, 40};
    for (Word i = 0; i < 3; ++i) {
        const Word site = i ? 0x1831ab + 10 * (i - 1) : 0x1831a3;
        fp.push(real(site, stack + offsets[i]));
        fp.st(0) = physics_step_detail::mul(fp.st(0), real(site + 4, stack + offsets[i]));
        if (i) accumulate();
    }
    fp.st(0) = physics_solver_detail::root(fp.st(0));
    round_top(0x1831c1, stack + 24);
    fp.st(0) = std::fabs(fp.st(0));
    fp.push(real(0x1831c7, 0x46a0ec));
    s.compare_and_pop(fp.st(1));
    fp.pop();
    if (!flags.cf && !flags.zf) return false;
    x[0] = scalar(0x1831d7, 0x46a0d0);
    x[3] = scalar(0x1831df, stack + 24);
    above(x[3], x[2]);
    x[6] = scalar(0x1831e8, stack + 40);
    x[7] = scalar(0x1831ee, stack + 44);
    x[1] = div(x[0], x[3]);
    x[5] = x[1];
    x[5] = mul(x[5], scalar(0x1831fe, stack + 36));
    x[6] = mul(x[6], x[1]);
    x[7] = mul(x[7], x[1]);
    store(0x18320c, stack + 36, bits(x[5]));
    store(0x183212, stack + 40, bits(x[6]));
    store(0x183218, stack + 44, bits(x[7]));
    if (flags.cf || flags.zf) return false;
    basis = read(0x183224, frame + 20);
    x[3] = scalar(0x183227, stack + 60);
    x[1] = scalar(0x18322d, stack + 56);
    x[1] = mul(x[1], scalar(0x183233, basis + 76));
    x[4] = x[3];
    x[4] = mul(x[4], scalar(0x18323b, basis + 72));
    x[3] = mul(x[3], scalar(0x183240, basis + 68));
    x[1] = sub(x[1], x[4]);
    x[4] = scalar(0x183249, stack + 52);
    x[4] = mul(x[4], scalar(0x18324f, basis + 76));
    x[3] = sub(x[3], x[4]);
    x[4] = scalar(0x183258, stack + 56);
    x[4] = mul(x[4], scalar(0x18325e, basis + 68));
    store(0x183263, stack + 336, bits(x[3]));
    x[3] = scalar(0x18326c, stack + 52);
    x[3] = mul(x[3], scalar(0x183272, basis + 72));
    x[3] = sub(x[3], x[4]);
    x[3] = mul(x[3], x[7]);
    x[1] = mul(x[1], x[5]);
    x[1] = add(x[1], x[3]);
    x[3] = scalar(0x183287, stack + 336);
    x[3] = mul(x[3], x[6]);
    x[1] = add(x[1], x[3]);
    above(x[2], x[1]);
    x[3] = scalar(0x18329b, 0x46a0dc);
    store(0x1832a3, stack + 140, bits(x[0]));
    if (flags.cf || flags.zf) store(0x1832ae, stack + 140, bits(x[3]));
    a = read(0x1832b7, stack + 52);
    if (equal(a, read(0x1832bb, basis + 68))) {
        arg = read(0x1832c0, stack + 56);
        if (equal(arg, read(0x1832c4, basis + 72))) {
            component = read(0x1832c9, stack + 60);
            equal(component, read(0x1832cd, basis + 76));
        }
    }
    if (flags.zf) {
        store(0x1832d2, stack + 224, bits(x[2]));
        fp.push(real(0x1832db, stack + 224));
    } else {
        x[1] = scalar(0x1832e7, basis + 76);
        x[1] = mul(x[1], scalar(0x1832ec, stack + 60));
        x[2] = scalar(0x1832f2, basis + 72);
        x[2] = mul(x[2], scalar(0x1832f7, stack + 56));
        x[1] = add(x[1], x[2]);
        x[2] = scalar(0x183301, basis + 68);
        x[2] = mul(x[2], scalar(0x183306, stack + 52));
        x[1] = add(x[1], x[2]);
        if (above(x[3], x[1])) x[1] = x[3];
        else if (above(x[1], x[0])) x[1] = x[0];
        else {
            above(x[3], x[1]);
            above(x[1], x[0]);
            store(0x183334, stack + 100, bits(x[0]));
        }
        store(0x18333c, stack + 100, bits(x[1]));
        fp.push(real(0x183342, stack + 100));
        call(0x183346, 0x18334b);
        x[7] = scalar(0x18334b, stack + 44);
        x[6] = scalar(0x183351, stack + 40);
        x[5] = scalar(0x183357, stack + 36);
        x[0] = scalar(0x18335d, 0x46a0d0);
    }

    // Rodrigues rotation. Both trigonometric functions take the same
    // unrounded x87 angle. The sine is spilled first.
    fp.st(0) = physics_step_detail::mul(fp.st(0), real(0x183365, stack + 140));
    x[1] = mul(x[7], x[7]);
    store(0x183373, stack + 328, bits(x[1]));
    at(0x18337c);
    fp.push(fp.st(0));
    x[1] = x[6];
    std::uint16_t status;
    at(0x183381);
    fp.st(0) = sine(fp.st(0), status);
    fp.status = (fp.status & ~0x600) | (status & 0x600);
    x[2] = mul(x[5], x[5]);
    x[4] = mul(x[6], x[6]);
    spill(0x183391, stack + 24);
    x[3] = scalar(0x183395, stack + 24);
    at(0x18339b);
    fp.st(0) = cosine(fp.st(0), status);
    fp.status = (fp.status & ~0x600) | (status & 0x600);
    x[7] = mul(x[7], x[3]);
    x[1] = mul(x[1], x[3]);
    store(0x1833a5, stack + 312, bits(x[1]));
    x[1] = sub(x[0], x[2]);
    x[3] = x[0];
    spill(0x1833b8, stack + 28);
    x[3] = sub(x[3], scalar(0x1833bc, stack + 28));
    fp.push(real(0x1833c2, stack + 36));
    x[1] = mul(x[1], scalar(0x1833c6, stack + 28));
    fp.st(0) = physics_step_detail::mul(fp.st(0), real(0x1833cc, stack + 24));
    x[1] = add(x[1], x[2]);
    x[2] = x[3];
    x[3] = mul(x[3], scalar(0x1833d7, stack + 44));
    spill(0x1833dd, stack + 308);
    x[2] = mul(x[2], x[6]);
    x[2] = mul(x[2], x[5]);
    x[5] = x[2];
    x[2] = add(x[2], x[7]);
    store(0x1833f3, stack + 264, bits(x[2]));
    x[5] = sub(x[5], x[7]);
    x[7] = scalar(0x183400, stack + 312);
    x[2] = sub(x[0], x[4]);
    x[2] = mul(x[2], scalar(0x183410, stack + 28));
    x[2] = add(x[2], x[4]);
    x[4] = x[3];
    x[4] = mul(x[4], scalar(0x18341d, stack + 36));
    store(0x183423, stack + 236, bits(x[3]));
    x[3] = x[4];
    x[4] = sub(x[4], x[7]);
    store(0x183433, stack + 268, bits(x[4]));
    x[4] = scalar(0x18343c, stack + 328);
    x[0] = sub(x[0], x[4]);
    x[0] = mul(x[0], scalar(0x183449, stack + 28));
    x[3] = add(x[3], x[7]);
    x[7] = scalar(0x183453, stack + 308);
    x[0] = add(x[0], x[4]);
    x[4] = scalar(0x183460, stack + 236);
    x[4] = mul(x[4], x[6]);
    x[6] = add(x[4], x[7]);
    store(0x183474, stack + 280, bits(x[6]));

    // Rotate the displaced projection origin. TU1.5 rounds and exposes
    // partial products before writing the final translated coordinates.
    x[6] = scalar(0x18347d, basis + 208);
    x[6] = sub(x[6], scalar(0x183485, stack + 88));
    x[4] = sub(x[4], x[7]);
    x[7] = scalar(0x18348f, basis + 212);
    x[7] = sub(x[7], scalar(0x183497, stack + 92));
    store(0x18349d, stack + 196, bits(x[6]));
    store(0x1834a6, stack + 200, bits(x[7]));
    x[7] = scalar(0x1834af, basis + 216);
    x[7] = sub(x[7], scalar(0x1834b7, stack + 96));
    store(0x1834bd, stack + 152, bits(x[6]));
    x[6] = scalar(0x1834c6, stack + 200);
    store(0x1834cf, stack + 228, bits(x[6]));
    x[6] = mul(x[3], x[7]);
    store(0x1834df, stack + 16, bits(x[6]));
    store(0x1834e5, stack + 204, bits(x[7]));
    x[7] = scalar(0x1834ee, stack + 16);
    x[6] = x[5];
    x[6] = mul(x[6], scalar(0x1834f7, stack + 200));
    store(0x183500, stack + 272, bits(x[5]));
    x[7] = add(x[7], x[6]);
    store(0x18350d, stack + 16, bits(x[7]));
    x[6] = x[1];
    x[6] = mul(x[6], scalar(0x183516, stack + 196));
    x[7] = add(x[7], x[6]);
    store(0x183523, stack + 196, bits(x[7]));
    x[6] = x[4];
    x[6] = mul(x[6], scalar(0x18352f, stack + 204));
    store(0x183538, stack + 16, bits(x[6]));
    x[7] = scalar(0x18353e, stack + 16);
    x[6] = x[2];
    x[6] = mul(x[6], scalar(0x183547, stack + 200));
    x[7] = add(x[7], x[6]);
    x[6] = scalar(0x183554, stack + 264);
    x[6] = mul(x[6], scalar(0x18355d, stack + 152));
    store(0x183566, stack + 16, bits(x[7]));
    x[7] = add(x[7], x[6]);
    store(0x183570, stack + 200, bits(x[7]));
    x[6] = x[0];
    x[6] = mul(x[6], scalar(0x18357c, stack + 204));
    store(0x183585, stack + 16, bits(x[6]));
    x[6] = scalar(0x18358b, stack + 280);
    x[6] = mul(x[6], scalar(0x183594, stack + 228));
    x[7] = scalar(0x18359d, stack + 16);
    x[7] = add(x[7], x[6]);
    x[6] = scalar(0x1835a7, stack + 268);
    x[6] = mul(x[6], scalar(0x1835b0, stack + 152));
    store(0x1835b9, stack + 16, bits(x[7]));
    x[7] = add(x[7], x[6]);
    x[6] = scalar(0x1835c3, basis + 180);
    store(0x1835cb, stack + 204, bits(x[7]));

    // Rotate both tangent vectors and the normal in the same Z,Y,X
    // accumulation order. The source rereads components after each store.
    x[7] = mul(x[3], x[6]);
    x[6] = x[5];
    x[5] = scalar(0x1835de, basis + 176);
    x[6] = mul(x[6], x[5]);
    x[5] = scalar(0x1835ea, basis + 172);
    x[7] = add(x[7], x[6]);
    x[6] = mul(x[1], x[5]);
    x[5] = scalar(0x1835fd, basis + 180);
    x[7] = add(x[7], x[6]);
    store(0x183609, stack + 160, bits(x[7]));
    x[6] = mul(x[4], x[5]);
    x[5] = scalar(0x183619, basis + 176);
    x[7] = mul(x[2], x[5]);
    x[5] = scalar(0x183628, basis + 172);
    x[6] = add(x[6], x[7]);
    x[7] = scalar(0x183634, stack + 264);
    x[7] = mul(x[7], x[5]);
    x[5] = scalar(0x183641, basis + 180);
    x[6] = add(x[6], x[7]);
    x[7] = scalar(0x18364d, stack + 280);
    store(0x183656, stack + 164, bits(x[6]));
    x[6] = mul(x[0], x[5]);
    x[5] = scalar(0x183666, basis + 176);
    x[7] = mul(x[7], x[5]);
    x[5] = scalar(0x183672, basis + 172);
    x[6] = add(x[6], x[7]);
    x[7] = scalar(0x18367e, stack + 268);
    x[7] = mul(x[7], x[5]);
    x[5] = scalar(0x18368b, basis + 188);
    x[6] = add(x[6], x[7]);
    store(0x183697, stack + 168, bits(x[6]));
    x[6] = scalar(0x1836a0, basis + 192);
    x[7] = mul(x[3], x[6]);
    x[6] = scalar(0x1836af, stack + 272);
    x[6] = mul(x[6], x[5]);
    x[5] = scalar(0x1836bc, basis + 184);
    x[7] = add(x[7], x[6]);
    x[6] = mul(x[1], x[5]);
    x[5] = scalar(0x1836cf, basis + 192);
    x[7] = add(x[7], x[6]);
    x[6] = x[4];
    store(0x1836de, stack + 172, bits(x[7]));
    x[6] = mul(x[6], x[5]);
    x[5] = scalar(0x1836eb, basis + 188);
    x[7] = mul(x[2], x[5]);
    x[5] = scalar(0x1836fa, basis + 184);
    x[6] = add(x[6], x[7]);
    x[7] = scalar(0x183706, stack + 264);
    x[7] = mul(x[7], x[5]);
    x[5] = scalar(0x183713, basis + 192);
    x[6] = add(x[6], x[7]);
    x[7] = scalar(0x18371f, stack + 280);
    store(0x183728, stack + 176, bits(x[6]));
    x[6] = mul(x[0], x[5]);
    x[5] = scalar(0x183738, basis + 188);
    x[7] = mul(x[7], x[5]);
    x[5] = scalar(0x183744, basis + 184);
    x[6] = add(x[6], x[7]);
    x[7] = scalar(0x183750, stack + 268);
    x[7] = mul(x[7], x[5]);
    x[5] = scalar(0x18375d, basis + 204);
    x[3] = mul(x[3], x[5]);
    x[5] = scalar(0x183769, stack + 272);
    x[6] = add(x[6], x[7]);
    x[7] = scalar(0x183776, basis + 200);
    store(0x18377e, stack + 180, bits(x[6]));
    x[6] = scalar(0x183787, basis + 196);
    x[1] = mul(x[1], x[6]);
    x[5] = mul(x[5], x[7]);
    x[3] = add(x[3], x[5]);
    x[3] = add(x[3], x[1]);
    x[1] = scalar(0x18379f, stack + 264);
    x[1] = mul(x[1], x[6]);
    store(0x1837ac, stack + 184, bits(x[3]));
    x[3] = scalar(0x1837b5, basis + 204);
    x[0] = mul(x[0], x[3]);
    x[4] = mul(x[4], x[3]);
    x[2] = mul(x[2], x[7]);
    x[4] = add(x[4], x[2]);
    x[4] = add(x[4], x[1]);
    x[1] = scalar(0x1837d1, stack + 280);
    x[1] = mul(x[1], x[7]);
    x[0] = add(x[0], x[1]);
    x[1] = scalar(0x1837e2, stack + 268);
    x[1] = mul(x[1], x[6]);
    x[0] = add(x[0], x[1]);
    store(0x1837f3, stack + 192, bits(x[0]));
    for (Word i = 0; i < 3; ++i) {
        const Word site = 0x1837fc + 24 * i;
        x[0] = scalar(site, stack + 196 + 4 * i);
        x[0] = add(x[0], scalar(site + 9, stack + 88 + 4 * i));
        if (i < 2) store(site + 15, stack + 196 + 4 * i, bits(x[0]));
    }
    a = stack + 344;
    push(0x183842, a);
    arg = basis + 220;
    store(0x183849, stack + 208, bits(x[0]));
    x[0] = scalar(0x183852, 0x46a0d0);
    push(0x18385a, arg);
    context = stack + 164;
    store(0x183862, stack + 196, bits(x[4]));
    store(0x18386b, stack + 164, bits(x[0]));
    call(0x183874, 0x183879);
    for (Word i = 0; i < 3; ++i) {
        const Word site = 0x183879 + 64 * i;
        const Word bounds = basis + 140 + 8 * i;
        x[0] = scalar(site, stack + 184 + i * 4);
        x[1] = above(x[0], scalar(site + 9, bounds)) ? scalar(site + 18, bounds) : x[0];
        const bool larger = above(x[0], scalar(site + 31, bounds + 4));
        store(site + 38, bounds, bits(x[1]));
        if (!larger) x[0] = scalar(site + 48, bounds + 4);
        store(site + 56, bounds + 4, bits(x[0]));
    }
    return true;
}
} // namespace halo2::native_frame_decals
