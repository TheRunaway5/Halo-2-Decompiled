#pragma once

#include "physics/runtime/native_tu15_observed_contact_frame.hpp"
#include "physics/runtime/native_tu15_matrix_leaves.hpp"
#include "physics/runtime/native_tu15_world_leaves.hpp"
#include <cstdlib>

namespace halo2::native_shape_dispatch {
using namespace native_tu15_contact;
using native_world_leaves_detail::ordered_add_ss;

inline bool admitted(SourcePhysicsContactImage image) {
    static const bool reference = std::getenv("HALO2_REFERENCE_SHAPE_DISPATCH") != nullptr;
    return !reference && image == SourcePhysicsContactImage::TitleUpdate15;
}

// TU1.5 281710. Resolve each contact's top-level collidable, retaining
// the asymmetric pushes and the two possible argument orders to 281890.
template<class State> struct Material : Frame<State, 0x3a70u> {
    using Base = Frame<State, 0x3a70u>;
    using Base::s;
    using Base::gp;
    using Base::indirect;
    using Base::call;
    using Base::pc;
    using Base::at;
    using Base::push;
    using Base::pop;
    using Base::read;
    using Base::store;
    using Base::finish;
    using Base::flags;
    Word &a = gp[0], &c = gp[1], &d = gp[2], &b = gp[3];
    Word &sp = gp[4], &bp = gp[5], &si = gp[6], &di = gp[7];
    decltype(WorldState::xmm) &x = s.xmm;

    template<Word Site, unsigned Register> void parent() {
        c = read(Site, si + (Register == 5 ? 8 : 12));
        a = read(Site + 3, c + 12);
        at(Site + 6); flags.logic(a, 4);
        at(Site + 8);
        while (!flags.zf) {
            at(Site + 10); c = a;
            a = read(Site + 12, c + 12);
            at(Site + 15); flags.logic(a, 4);
            at(Site + 17);
        }
        flags.minus(read(Site + 19, c + 24), d, 4);
        push(Site + 22, gp[Register]);
        at(Site + 23);
        if (flags.zf) {
            gp[Register] = read(Site + 25, c + 32);
            at(Site + 28);
        } else {
            at(Site + 30); gp[Register] = flags.logic(0, 4);
        }
    }
    template<Word Site, class Dispatch> bool allowed(Word &body, Dispatch &dispatch) {
        c = read(Site, body + 0x3c);
        a = read(Site + 3, c);
        indirect(Site + 5, Site + 8, a + 0x18, dispatch);
        at(Site + 8); flags.minus(a, 6, 4);
        at(Site + 11); if (flags.zf) return false;
        c = read(Site + 13, body + 0x3c);
        d = read(Site + 16, c);
        indirect(Site + 18, Site + 21, d + 0x18, dispatch);
        at(Site + 21); flags.minus(a, 7, 4);
        at(Site + 24); return !flags.zf;
    }
    void write_factor(Word site, Word address) {
        at(site); s.require_x87();
        w(s.memory, s.observe, pc(site), address, 4, u(spill(s.fp.st(0))));
        s.fp.pop();
    }
    template<class Dispatch, class Test, class Set, class Update>
    void factors(Dispatch &dispatch, Test &test, Set &set, Update &update) {
        flags.minus(read(0x28177b, bp + 0x48, 1), 1, 1);
        x[0] = _mm_set_ss(f(read(0x28177f, 0x46a0d0)));
        store(0x281787, sp + 0x20, 4, u(_mm_cvtss_f32(x[0])));
        store(0x28178d, sp + 0x10, 4, u(_mm_cvtss_f32(x[0])));
        at(0x281793); if (!flags.zf) return;
        flags.minus(read(0x281799, di + 0x48, 1), 1, 1);
        at(0x28179d); if (!flags.zf) return;
        if (!allowed<0x2817a3>(bp, dispatch) || !allowed<0x2817bd>(di, dispatch)) return;
        at(0x2817d7); c = di;
        call(0x2817d9, 0x2817de, 0x186c30, dispatch);
        write_factor(0x2817de, sp + 0x14);
        at(0x2817e2); c = bp;
        call(0x2817e4, 0x2817e9, 0x186c30, dispatch);
        write_factor(0x2817e9, sp + 0x18);
        x[1] = _mm_set_ss(f(read(0x2817ed, sp + 0x14)));
        x[0] = _mm_set_ss(f(read(0x2817f3, sp + 0x18)));
        push(0x2817f9, 0x2817fe); test(s);
        at(0x2817fe); flags.logic(a & 255u, 1);
        at(0x281800); if (flags.zf) return;
        push(0x281802, di);
        at(0x281803); c = sp + 0x14;
        at(0x281807); d = sp + 0x24;
        at(0x28180b); a = bp;
        push(0x28180d, 0x281812); set(s);
        a = read(0x281812, sp + 0x14);
        c = read(0x281816, sp + 0x24);
        d = read(0x28181a, si + 4);
        push(0x28181d, a);
        push(0x28181e, c);
        push(0x28181f, di);
        push(0x281820, bp);
        push(0x281821, d);
        push(0x281822, 0x281827); update(s);
        at(0x281827); sp = flags.plus(sp, 24, 4);
    }
    void left() {
        a = read(0x281834, si + 12);
        d = read(0x281837, si + 4);
        push(0x28183a, a);
        push(0x28183b, di);
        push(0x28183c, bp);
        push(0x28183d, a);
        a = read(0x28183e, si + 8);
        at(0x281841); c = flags.logic(0, 4);
        s.set(1, read(0x281843, si, 2), 2, 0);
        push(0x281846, a);
        a = read(0x281847, sp + 0x34);
        push(0x28184b, c);
        push(0x28184c, d);
        push(0x28184d, a);
        push(0x28184e, 0);
        push(0x281850, b);
        push(0x281851, 0x281856);
    }
    void right() {
        a = read(0x281860, si + 8);
        c = read(0x281863, si + 12);
        push(0x281866, a);
        push(0x281867, bp);
        push(0x281868, di);
        push(0x281869, a);
        a = read(0x28186a, si + 4);
        at(0x28186d); d = flags.logic(0, 4);
        s.set(2, read(0x28186f, si, 2), 2, 0);
        push(0x281872, c);
        c = read(0x281873, sp + 0x24);
        push(0x281877, d);
        push(0x281878, a);
        push(0x281879, c);
        push(0x28187a, 1);
        push(0x28187c, b);
        push(0x28187d, 0x281882);
    }
    template<class Dispatch, class Test, class Set, class Update, class Create>
    void process(Dispatch &dispatch, Test &test, Set &set, Update &update, Create &create) {
        at(0x281710); sp = flags.minus(sp, 12, 4);
        push(0x281713, b);
        push(0x281714, si);
        si = read(0x281715, sp + 0x18);
        a = read(0x281719, si + 32);
        at(0x28171c); d = 1;
        at(0x281721); flags.minus(a, d, 4);
        at(0x281723); b = c;
        at(0x281725);
        if (!flags.zf) {
            parent<0x28172b, 5>();
            parent<0x28174b, 7>();
            at(0x28176b); flags.logic(bp, 4);
            at(0x28176d);
            if (!flags.zf) {
                at(0x281773); flags.logic(di, 4);
                at(0x281775);
                if (!flags.zf) {
                    factors(dispatch, test, set, update);
                    a = read(0x28182a, si + 16);
                    at(0x28182d); b = flags.plus(b, 0xfffffffcu, 4);
                    at(0x281830); flags.minus(a, bp, 4);
                    at(0x281832);
                    if (flags.zf) {
                        left(); create(s);
                        pop(0x281856, 7); pop(0x281857, 5);
                        pop(0x281858, 6); pop(0x281859, 3);
                        at(0x28185a); sp = flags.plus(sp, 12, 4);
                        return finish(0x28185d, 4);
                    }
                    right(); create(s);
                }
            }
            pop(0x281882, 7); pop(0x281883, 5);
        }
        pop(0x281884, 6); pop(0x281885, 3);
        at(0x281886); sp = flags.plus(sp, 12, 4);
        finish(0x281889, 4);
    }
};

// TU1.5 2E4B60. The callbacks run in A, B order. Either callback may
// replace the second body's input, and both can clear the contact field.
template<class State> struct Shape : Frame<State, 0x3af0u> {
    using Base = Frame<State, 0x3af0u>;
    using Base::s;
    using Base::gp;
    using Base::indirect;
    using Base::call;
    using Base::pc;
    using Base::at;
    using Base::push;
    using Base::pop;
    using Base::read;
    using Base::store;
    using Base::finish;
    using Base::flags;
    Word &a = gp[0], &c = gp[1], &d = gp[2], &b = gp[3];
    Word &sp = gp[4], &bp = gp[5], &si = gp[6], &di = gp[7];
    decltype(WorldState::xmm) &x = s.xmm;

    void load(Word site, Word address) {
        at(site); s.require_x87(); s.fp.push(ext(f(r(s.memory, address, 4))));
    }
    void difference(Word site) {
        at(site); s.require_x87();
        s.fp.st(0) = sub(s.fp.st(0), ext(f(r(s.memory, di + 0x28, 4))));
    }
    void write(Word site, Word address) {
        at(site); s.require_x87();
        w(s.memory, s.observe, pc(site), address, 4, u(spill(s.fp.st(0))));
        s.fp.pop();
    }
    __m128 vector(Word site, Word address) {
        at(site); return v(s.memory, address);
    }
    template<Word Site> void direction() {
        at(Site); s.require_x87();
        s.fp.st(0) = divide(ext(f(r(s.memory, 0x46a0d0, 4))), s.fp.st(0));
        load(Site + 6, di + 0x24);
        difference(Site + 9);
        at(Site + 12); s.require_x87();
        s.fp.st(1) = mul(s.fp.st(1), s.fp.st(0)); s.fp.pop();
        constexpr Word offset = Site == 0x2e4c60 ? 0x1c : 0x20;
        write(Site + 14, sp + offset);
        x[0] = _mm_set_ss(f(read(Site + 18, sp + offset)));
        at(Site + 24); x[2] = x[0];
        at(Site + 27); x[2] = _mm_shuffle_ps(x[2], x[0], 0);
        at(Site + 31); x[2] = native_tu15_leaves::ordered_mul_ps(x[2], x[1]);
        at(Site + 34); vw(s.memory, s.observe, pc(Site + 34), sp + 0x24, x[2]);
    }
    template<class Dispatch, class Filter> bool admitted_pair(Dispatch &dispatch, Filter &filter) {
        di = read(0x2e4b6f, si + 8);
        a = read(0x2e4b72, di + 12);
        at(0x2e4b75); flags.logic(a, 4);
        store(0x2e4b77, sp + 0x18, 4, c);
        store(0x2e4b7b, sp + 0x14, 4, di);
        at(0x2e4b7f);
        if (!flags.zf) {
            do {
                store(0x2e4b81, sp + 0x14, 4, a);
                a = read(0x2e4b85, a + 12);
                at(0x2e4b88); flags.logic(a, 4);
                at(0x2e4b8a);
            } while (!flags.zf);
            di = read(0x2e4b8c, sp + 0x14);
        }
        b = read(0x2e4b90, si + 12);
        a = read(0x2e4b93, b + 12);
        at(0x2e4b96); flags.logic(a, 4);
        at(0x2e4b98);
        if (!flags.zf) {
            at(0x2e4b9a);
            do {
                at(0x2e4ba0); b = a;
                a = read(0x2e4ba2, b + 12);
                at(0x2e4ba5); flags.logic(a, 4);
                at(0x2e4ba7);
            } while (!flags.zf);
        }
        c = read(0x2e4ba9, c + 8);
        push(0x2e4bac, 0x2e4bb1); filter(s);
        at(0x2e4bb1); flags.logic(a, 4);
        at(0x2e4bb3); if (flags.zf) return false;
        a = read(0x2e4bb9, sp + 0x18);
        c = read(0x2e4bbd, a + 8);
        push(0x2e4bc0, 0x2e4bc5); filter(s);
        d = read(0x2e4bc5, a);
        push(0x2e4bc7, b);
        push(0x2e4bc8, di);
        at(0x2e4bc9); c = sp + 0x1b;
        push(0x2e4bcd, c);
        at(0x2e4bce); c = a;
        indirect(0x2e4bd0, 0x2e4bd3, d + 4, dispatch);
        flags.minus(read(0x2e4bd3, a, 1), 0, 1);
        at(0x2e4bd6); return !flags.zf;
    }
    template<class Dispatch, class Speed> void first(Dispatch &dispatch, Speed &speed) {
        d = read(0x2e4bdc, si + 8);
        c = read(0x2e4bdf, d);
        a = read(0x2e4be1, c);
        indirect(0x2e4be3, 0x2e4be6, a + 0x14, dispatch);
        at(0x2e4be6); flags.minus(a, 0x17, 4);
        at(0x2e4be9); if (!flags.zf) return;
        c = read(0x2e4bef, di + 0x20);
        d = read(0x2e4bf2, si + 8);
        di = read(0x2e4bf5, d);
        a = read(0x2e4bf7, c + 0x3c);
        load(0x2e4bfa, di + 0x24);
        x[0] = vector(0x2e4bfd, a + 0x40);
        difference(0x2e4c01);
        d = read(0x2e4c04, si + 0x1c);
        at(0x2e4c07); a = flags.plus(a, 0x40, 4);
        at(0x2e4c0a); x[0] = native_tu15_leaves::ordered_mul_ps(x[0], x[0]);
        push(0x2e4c0d, d);
        d = read(0x2e4c0e, di + 0x24);
        push(0x2e4c11, c);
        at(0x2e4c12); x[1] = x[0];
        write(0x2e4c15, sp);
        at(0x2e4c18); x[1] = _mm_shuffle_ps(x[1], x[0], 0x55);
        at(0x2e4c1c); x[2] = x[0];
        at(0x2e4c1f); x[1] = ordered_add_ss(x[1], x[0]);
        at(0x2e4c23); x[2] = _mm_shuffle_ps(x[2], x[0], 0xaa);
        at(0x2e4c27); a = sp + 0x20;
        at(0x2e4c2b); x[2] = ordered_add_ss(x[2], x[1]);
        push(0x2e4c2f, d);
        store(0x2e4c30, a, 4, u(_mm_cvtss_f32(x[2])));
        a = read(0x2e4c34, b + 0x20);
        push(0x2e4c37, a);
        push(0x2e4c38, c);
        push(0x2e4c39, si);
        store(0x2e4c3a, sp + 0x34, 4, c);
        push(0x2e4c3e, 0x2e4c43); speed(s);
        at(0x2e4c43); sp = flags.plus(sp, 24, 4);
        at(0x2e4c46); flags.logic(a & 255u, 1);
        at(0x2e4c48); if (flags.zf) return;
        load(0x2e4c4a, sp + 0x18);
        c = read(0x2e4c4e, sp + 0x1c);
        at(0x2e4c52); s.require_x87(); s.fp.st(0) = root(s.fp.st(0));
        a = read(0x2e4c54, c + 0x3c);
        x[1] = vector(0x2e4c57, a + 0x40);
        at(0x2e4c5b); d = sp + 0x20;
        push(0x2e4c5f, d);
        direction<0x2e4c60>();
        call(0x2e4c87, 0x2e4c8c, 0x1e10f0, dispatch);
        a = read(0x2e4c8c, si + 0x18);
        store(0x2e4c8f, a + 12, 4, 0);
    }
    template<class Dispatch, class Speed> void second(Dispatch &dispatch, Speed &speed) {
        c = read(0x2e4c96, si + 12);
        c = read(0x2e4c99, c);
        d = read(0x2e4c9b, c);
        indirect(0x2e4c9d, 0x2e4ca0, d + 0x14, dispatch);
        at(0x2e4ca0); flags.minus(a, 0x17, 4);
        at(0x2e4ca3); if (!flags.zf) return;
        a = read(0x2e4ca9, si + 12);
        di = read(0x2e4cac, a);
        b = read(0x2e4cae, b + 0x20);
        load(0x2e4cb1, di + 0x24);
        a = read(0x2e4cb4, b + 0x3c);
        difference(0x2e4cb7);
        x[0] = vector(0x2e4cba, a + 0x40);
        d = read(0x2e4cbe, sp + 0x14);
        at(0x2e4cc2); a = flags.plus(a, 0x40, 4);
        a = read(0x2e4cc5, d + 0x20);
        d = read(0x2e4cc8, di + 0x24);
        at(0x2e4ccb); x[0] = native_tu15_leaves::ordered_mul_ps(x[0], x[0]);
        at(0x2e4cce); x[1] = x[0];
        at(0x2e4cd1); x[1] = _mm_shuffle_ps(x[1], x[0], 0x55);
        at(0x2e4cd5); x[2] = x[0];
        at(0x2e4cd8); x[1] = ordered_add_ss(x[1], x[0]);
        at(0x2e4cdc); x[2] = _mm_shuffle_ps(x[2], x[0], 0xaa);
        at(0x2e4ce0); c = sp + 0x1c;
        at(0x2e4ce4); x[2] = ordered_add_ss(x[2], x[1]);
        store(0x2e4ce8, c, 4, u(_mm_cvtss_f32(x[2])));
        c = read(0x2e4cec, si + 0x1c);
        push(0x2e4cef, c);
        push(0x2e4cf0, c);
        write(0x2e4cf1, sp);
        push(0x2e4cf4, d);
        push(0x2e4cf5, a);
        push(0x2e4cf6, b);
        push(0x2e4cf7, si);
        push(0x2e4cf8, 0x2e4cfd); speed(s);
        at(0x2e4cfd); sp = flags.plus(sp, 24, 4);
        at(0x2e4d00); flags.logic(a & 255u, 1);
        at(0x2e4d02); if (flags.zf) return;
        load(0x2e4d04, sp + 0x1c);
        a = read(0x2e4d08, b + 0x3c);
        at(0x2e4d0b); s.require_x87(); s.fp.st(0) = root(s.fp.st(0));
        x[1] = vector(0x2e4d0d, a + 0x40);
        at(0x2e4d11); c = sp + 0x20;
        push(0x2e4d15, c);
        at(0x2e4d16); c = b;
        direction<0x2e4d18>();
        call(0x2e4d3f, 0x2e4d44, 0x1e10f0, dispatch);
        d = read(0x2e4d44, si + 0x18);
        store(0x2e4d47, d + 12, 4, 0);
    }
    template<class Dispatch, class Filter, class Speed>
    void process(Dispatch &dispatch, Filter &filter, Speed &speed) {
        push(0x2e4b60, bp);
        at(0x2e4b61); bp = sp;
        at(0x2e4b63); sp = flags.logic(sp & ~15u, 4);
        at(0x2e4b66); sp = flags.minus(sp, 0x24, 4);
        push(0x2e4b69, b);
        push(0x2e4b6a, si);
        si = read(0x2e4b6b, bp + 8);
        push(0x2e4b6e, di);
        if (admitted_pair(dispatch, filter)) {
            first(dispatch, speed);
            second(dispatch, speed);
        }
        pop(0x2e4d4e, 7);
        pop(0x2e4d4f, 6);
        pop(0x2e4d50, 3);
        at(0x2e4d51); sp = bp;
        pop(0x2e4d53, 5);
        finish(0x2e4d54, 4);
    }
};
} // namespace halo2::native_shape_dispatch
