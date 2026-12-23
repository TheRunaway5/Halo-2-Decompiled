#pragma once

#include "physics/runtime/native_tu15_observed_contact_frame.hpp"
#include <cstdlib>

namespace halo2::native_contact_pair {
using namespace native_tu15_contact;

inline bool admitted(SourcePhysicsContactImage image) {
    static const bool reference = std::getenv("HALO2_REFERENCE_CONTACT_PAIR") != nullptr;
    return !reference && image == SourcePhysicsContactImage::TitleUpdate15;
}

template<class State, Word Delta> struct Registers : Frame<State, Delta> {
    using Base = Frame<State, Delta>;
    using Base::gp;
    Word &a = gp[0], &c = gp[1], &d = gp[2], &b = gp[3];
    Word &sp = gp[4], &bp = gp[5], &si = gp[6], &di = gp[7];
};

// The 2E9670 caller gives 30A1E0 a private, aligned 64-byte scratch area.
// The pushed addresses and stack residue are visible to the retained caller.
template<class State> struct Bounds : Registers<State, 0x3ab0u> {
    using Base = Registers<State, 0x3ab0u>;
    using Base::s;
    using Base::at;
    using Base::push;
    using Base::pop;
    using Base::read;
    using Base::finish;
    using Base::flags;
    using Base::a;
    using Base::c;
    using Base::d;
    using Base::sp;
    using Base::bp;
    template<class Quantize> void prepare(Quantize quantize) {
        push(0x2e9670, bp);
        at(0x2e9671); bp = sp;
        at(0x2e9673); sp = flags.logic(sp & ~15u, 4);
        at(0x2e9676); sp = flags.minus(sp, 64, 4);
        a = read(0x2e9679, bp + 12);
        d = read(0x2e967c, bp + 8);
        push(0x2e967f, a);
        a = read(0x2e9680, c + 16);
        push(0x2e9683, d);
        push(0x2e9684, a);
        at(0x2e9685); c = sp + 12;
        push(0x2e9689, 0x2e968e); quantize(s);
        at(0x2e968e); sp = bp;
        pop(0x2e9690, 5);
        finish(0x2e9691, 8);
    }
};

template<class State> struct Pair : Registers<State, 0x3a70u> {
    using Base = Registers<State, 0x3a70u>;
    using Base::s;
    using Base::at;
    using Base::push;
    using Base::pop;
    using Base::read;
    using Base::store;
    using Base::finish;
    using Base::flags;
    using Base::a;
    using Base::c;
    using Base::d;
    using Base::b;
    using Base::sp;
    using Base::bp;
    using Base::si;
    using Base::di;

    // Each shape inherits its owner from the end of its parent chain.
    template<class Properties> void collect(Properties properties) {
        do {
            a = read(0x281bf5, sp + si + 0x10);
            c = read(0x281bf9, a);
            at(0x281bfb); d = a;
            a = read(0x281bfd, a + 12);
            at(0x281c00); flags.logic(a, 4);
            at(0x281c02);
            if (!flags.zf) {
                do {
                    at(0x281c04); d = a;
                    a = read(0x281c06, d + 12);
                    at(0x281c09); flags.logic(a, 4);
                    at(0x281c0b);
                } while (!flags.zf);
            }
            flags.minus(read(0x281c0d, d + 0x18), 1, 4);
            at(0x281c11);
            if (flags.zf) {
                a = read(0x281c13, d + 0x20);
                at(0x281c16);
            } else {
                at(0x281c18); a = flags.logic(0, 4);
            }
            d = read(0x281c1a, sp + si + 0x18);
            push(0x281c1e, d);
            at(0x281c1f); d = sp + si + 0x28;
            at(0x281c23); b = sp + si + 0x30;
            push(0x281c27, d);
            push(0x281c28, 0x281c2d); properties(s);
            at(0x281c2d); si = flags.plus(si, 4, 4);
            at(0x281c30); flags.minus(si, 8, 4);
            at(0x281c33);
        } while (flags.sf != flags.of);
    }

    // Only a 0/1 or 1/0 combination evaluates the vector test. Keep the
    // original scalar SSE ordering, including its unordered comparison.
    template<class Vector> bool override_pair(Vector vector) {
        at(0x281c35); flags.minus(bp, ~0u, 4);
        pop(0x281c38, 3);
        at(0x281c39); if (flags.zf) return false;
        at(0x281c3f); flags.minus(di, ~0u, 4);
        at(0x281c42); if (flags.zf) return false;
        a = read(0x281c48, 0x52be5c);
        c = read(0x281c4d, a + 0x44);
        at(0x281c50); bp = flags.logic(bp & 0xffffu, 4);
        at(0x281c56); a = bp;
        at(0x281c58); d = a * 5;
        at(0x281c5b); di = flags.logic(di & 0xffffu, 4);
        at(0x281c61); a = di;
        at(0x281c63); a *= 5;
        at(0x281c66); d = flags.shift(d, 5, 4);
        at(0x281c69); d = flags.plus(d, c, 4);
        at(0x281c6b); a = flags.shift(a, 5, 4);
        at(0x281c6e); a = flags.plus(a, c, 4);
        c = read(0x281c70, 0x4ecbd0);
        si = read(0x281c76, c + 0x44);
        c = read(0x281c79, d + 8);
        at(0x281c7c); c = flags.logic(c & 0xffffu, 4);
        at(0x281c82); c *= 3;
        di = read(0x281c85, si + c * 4 + 3, 1);
        c = read(0x281c8a, a + 8);
        at(0x281c8d); c = flags.logic(c & 0xffffu, 4);
        at(0x281c93); flags.logic(di, 4);
        at(0x281c95); c *= 3;
        c = read(0x281c98, si + c * 4 + 3, 1);
        at(0x281c9d);
        if (flags.zf) {
            at(0x281c9f); flags.minus(c, 1, 4);
            at(0x281ca2);
        }
        if (!flags.zf) {
            at(0x281ca4); flags.logic(c, 4);
            at(0x281ca6); if (!flags.zf) return false;
            at(0x281ca8); flags.minus(di, 1, 4);
            at(0x281cab); if (!flags.zf) return false;
            at(0x281cad); a = d;
        }
        a = read(0x281caf, a + 8);
        push(0x281cb2, 0);
        at(0x281cb4); c = sp + 0x18;
        push(0x281cb8, 0x281cbd); vector(s);
        auto &x = s.xmm;
        x[0] = _mm_set_ss(f(read(0x281cbd, sp + 0x1c)));
        at(0x281cc3); x[1] = x[0];
        at(0x281cc6); x[1] = _mm_mul_ss(x[1], x[0]);
        x[0] = _mm_set_ss(f(read(0x281cca, sp + 0x18)));
        at(0x281cd0); x[2] = x[0];
        at(0x281cd3); x[2] = _mm_mul_ss(x[2], x[0]);
        x[0] = _mm_set_ss(f(read(0x281cd7, sp + 0x14)));
        at(0x281cdd); x[1] = _mm_add_ss(x[1], x[2]);
        at(0x281ce1); x[2] = x[0];
        at(0x281ce4); x[2] = _mm_mul_ss(x[2], x[0]);
        x[0] = _mm_set_ss(f(read(0x281ce8, 0x46a0d0)));
        at(0x281cf0); x[1] = _mm_add_ss(x[1], x[2]);
        at(0x281cf4); flags.scalar_compare(x[1], x[0], false);
        at(0x281cf7); return !flags.cf && !flags.zf;
    }

    void combine(Word site, Word offset) {
        at(site); s.require_x87();
        s.fp.st(0) = mul(s.fp.st(0), ext(f(r(s.memory, sp + offset, 4))));
    }
    void load(Word site, Word offset) {
        at(site); s.require_x87();
        s.fp.push(ext(f(r(s.memory, sp + offset, 4))));
    }
    void square_root(Word site) {
        at(site); s.require_x87(); s.fp.st(0) = root(s.fp.st(0));
    }
    void write_result(Word site, Word address) {
        at(site); s.require_x87();
        w(s.memory, s.observe, this->pc(site), address, 4, u(spill(s.fp.st(0))));
        s.fp.pop();
    }
    template<class Properties, class Vector> void evaluate(Properties properties, Vector vector) {
        at(0x281bd0); sp = flags.minus(sp, 0x24, 4);
        push(0x281bd3, bp);
        bp = read(0x281bd4, sp + 0x38);
        push(0x281bd8, si);
        push(0x281bd9, di);
        di = read(0x281bda, sp + 0x44);
        store(0x281bde, sp + 0x14, 4, a);
        a = read(0x281be2, sp + 0x3c);
        store(0x281be6, sp + 0x18, 4, c);
        store(0x281bea, sp + 12, 4, d);
        store(0x281bee, sp + 16, 4, a);
        at(0x281bf2); si = flags.logic(0, 4);
        push(0x281bf4, b);
        collect(properties);
        if (override_pair(vector)) {
            d = read(0x281cf9, sp + 0x34);
            at(0x281cfd); s.xmm[1] = _mm_xor_ps(s.xmm[1], s.xmm[1]);
            a = read(0x281d00, sp + 0x38);
            pop(0x281d04, 7);
            pop(0x281d05, 6);
            store(0x281d06, d, 4, u(_mm_cvtss_f32(s.xmm[1])));
            store(0x281d0a, a, 4, u(_mm_cvtss_f32(s.xmm[0])));
            pop(0x281d0e, 5);
            at(0x281d0f); sp = flags.plus(sp, 0x24, 4);
            finish(0x281d12, 20);
            return;
        }
        load(0x281d15, 0x20);
        c = read(0x281d19, sp + 0x34);
        combine(0x281d1d, 0x24);
        d = read(0x281d21, sp + 0x38);
        pop(0x281d25, 7);
        pop(0x281d26, 6);
        square_root(0x281d27);
        pop(0x281d29, 5);
        write_result(0x281d2a, c);
        load(0x281d2c, 0x1c);
        combine(0x281d30, 0x20);
        square_root(0x281d34);
        write_result(0x281d36, d);
        at(0x281d38); sp = flags.plus(sp, 0x24, 4);
        finish(0x281d3b, 20);
    }
};

// 1DD7B0 admits at most 15 entries for the owner and 32 globally. When
// the owner list is full, the last eligible row wins. The child can edit
// both lists, so query their live counts again after it returns.
template<class State> struct Admission : Registers<State, 0x48c0u> {
    using Base = Registers<State, 0x48c0u>;
    using Base::s;
    using Base::at;
    using Base::push;
    using Base::pop;
    using Base::read;
    using Base::store;
    using Base::finish;
    using Base::flags;
    using Base::a;
    using Base::c;
    using Base::d;
    using Base::b;
    using Base::sp;
    using Base::bp;
    using Base::si;
    using Base::di;
    static constexpr Word owners = 0x52d690, entries = 0x52d68c, counter = 0x50ec10;
    static Word signed_count(Word half) { return (half ^ 0x8000u) - 0x8000u; }

    void candidate() {
        c = read(0x1dd7e6, owners);
        b = read(0x1dd7ec, c + 0x44);
        at(0x1dd7ef); si = d;
        at(0x1dd7f1); si = flags.logic(si & 0xffffu, 4);
        at(0x1dd7f7); c = si;
        at(0x1dd7f9); c = flags.shift(c, 6, 4);
        push(0x1dd7fc, bp);
        bp = signed_count(read(0x1dd7fd, c + b + 2, 2));
        at(0x1dd802); flags.minus(bp, 15, 4);
        at(0x1dd805);
        if (flags.zf) {
            at(0x1dd807); di = flags.logic(0, 4);
            at(0x1dd809);
            for (;;) {
                at(0x1dd810); flags.minus(di, bp, 4);
                at(0x1dd812); if (flags.sf == flags.of) break;
                at(0x1dd814); a = si;
                at(0x1dd816); a = flags.shift(a, 4, 4);
                at(0x1dd819); a = flags.plus(a, di, 4);
                c = read(0x1dd81b, b + a * 4 + 4);
                a = read(0x1dd81f, entries);
                a = read(0x1dd824, a + 0x44);
                at(0x1dd827); c = flags.logic(c & 0xffffu, 4);
                at(0x1dd82d); c *= 5;
                at(0x1dd830); c = flags.shift(c, 5, 4);
                s.xmm[1] = _mm_set_ss(f(read(0x1dd833, c + a + 4)));
                at(0x1dd839); flags.scalar_compare(s.xmm[1], s.xmm[0], false);
                at(0x1dd83c);
                if (!flags.cf && !flags.zf) {
                    at(0x1dd83e); a = di;
                    store(0x1dd840, sp + 16, 4, a);
                    at(0x1dd844); di = flags.increment(di, 4, false);
                    at(0x1dd845);
                } else {
                    a = read(0x1dd847, sp + 16);
                    at(0x1dd84b); di = flags.increment(di, 4, false);
                    at(0x1dd84c);
                }
            }
        }
        pop(0x1dd84e, 5);
    }
    void decline() {
        pop(0x1dd87c, 7);
        pop(0x1dd87d, 6);
        at(0x1dd87e); s.set(0, flags.logic(0, 1), 1, 0);
        pop(0x1dd880, 3);
        pop(0x1dd881, 1);
        finish(0x1dd882, 4);
    }

    template<class Remove, class Select> void global(Remove remove, Select select) {
        di = read(0x1dd8a9, entries);
        flags.minus(read(0x1dd8af, di + 0x3c), si, 4);
        at(0x1dd8b2); if (!flags.zf) return;
        push(0x1dd8b4, 0x1dd8b9); select(s);
        at(0x1dd8b9); flags.minus(a, ~0u, 4);
        at(0x1dd8bc); if (flags.zf) return;
        d = read(0x1dd8be, di + 0x44);
        at(0x1dd8c1); c = a;
        at(0x1dd8c3); c = flags.logic(c & 0xffffu, 4);
        at(0x1dd8c9); c *= 5;
        at(0x1dd8cc); c = flags.shift(c, 5, 4);
        s.xmm[1] = _mm_set_ss(f(read(0x1dd8cf, c + d + 4)));
        at(0x1dd8d5); flags.scalar_compare(s.xmm[1], s.xmm[0], false);
        at(0x1dd8d8); if (flags.cf || flags.zf) return;
        push(0x1dd8da, a);
        push(0x1dd8db, 0x1dd8e0); remove(s);
        a = read(0x1dd8e0, counter);
        at(0x1dd8e5); flags.logic(a, 4);
        at(0x1dd8e7);
        if (!flags.zf && flags.sf == flags.of) {
            at(0x1dd8e9); a = flags.increment(a, 4, true);
            store(0x1dd8ea, counter, 4, a);
            at(0x1dd8ef);
        } else store(0x1dd8f1, counter, 4, ~0u);
    }

    template<class Remove, class Select> void check(Remove remove, Select select) {
        push(0x1dd7b0, c);
        at(0x1dd7b1); a = flags.logic(~0u, 4);
        push(0x1dd7b4, b);
        at(0x1dd7b5); s.set(2, flags.logic(0, 1), 1, 0);
        at(0x1dd7b7); flags.minus(c, ~0u, 4);
        push(0x1dd7ba, si);
        store(0x1dd7bb, sp + 8, 4, a);
        at(0x1dd7bf);
        if (!flags.zf) {
            si = read(0x1dd7c1, sp + 16);
            si = read(0x1dd7c5, si + 0x70);
            at(0x1dd7c8); c *= 3;
            at(0x1dd7cb); c = flags.shift(c, 5, 4);
            flags.logic(read(0x1dd7ce, c + si + 0x45, 1) & 1u, 1);
            at(0x1dd7d3);
            if (flags.zf) {
                pop(0x1dd93d, 6);
                at(0x1dd93e); s.set(0, d & 255u, 1, 0);
                pop(0x1dd940, 3);
                pop(0x1dd941, 1);
                finish(0x1dd942, 4);
                return;
            }
        }
        d = read(0x1dd7d9, sp + 16);
        d = read(0x1dd7dd, d + 0x20);
        at(0x1dd7e0); flags.minus(d, ~0u, 4);
        push(0x1dd7e3, di);
        at(0x1dd7e4); if (!flags.zf) candidate();
        at(0x1dd84f); flags.minus(d, ~0u, 4);
        at(0x1dd852); si = 32;
        at(0x1dd857);
        bool full = false;
        if (!flags.zf) {
            di = read(0x1dd859, owners);
            di = read(0x1dd85f, di + 0x44);
            at(0x1dd862); c = d;
            at(0x1dd864); c = flags.logic(c & 0xffffu, 4);
            at(0x1dd86a); c = flags.shift(c, 6, 4);
            c = signed_count(read(0x1dd86d, c + di + 2, 2));
            at(0x1dd872); flags.minus(c, 15, 4);
            at(0x1dd875); full = flags.sf == flags.of;
        }
        at(full ? 0x1dd877 : 0x1dd885); flags.minus(a, ~0u, 4);
        at(full ? 0x1dd87a : 0x1dd888);
        if (flags.zf) {
            if (full) return decline();
            global(remove, select);
        } else {
            at(0x1dd88a); d = flags.logic(d & 0xffffu, 4);
            at(0x1dd890); d = flags.shift(d, 4, 4);
            at(0x1dd893); d = flags.plus(d, a, 4);
            a = read(0x1dd895, owners);
            c = read(0x1dd89a, a + 0x44);
            d = read(0x1dd89d, c + d * 4 + 4);
            push(0x1dd8a1, d);
            push(0x1dd8a2, 0x1dd8a7); remove(s);
            at(0x1dd8a7);
        }
        a = read(0x1dd8fb, entries);
        flags.minus(read(0x1dd900, a + 0x3c), si, 4);
        at(0x1dd903); if (flags.sf == flags.of) return decline();
        c = read(0x1dd909, sp + 0x14);
        a = read(0x1dd90d, c + 0x20);
        at(0x1dd910); flags.minus(a, ~0u, 4);
        at(0x1dd913);
        if (!flags.zf) {
            d = read(0x1dd915, owners);
            c = read(0x1dd91b, d + 0x44);
            at(0x1dd91e); a = flags.logic(a & 0xffffu, 4);
            at(0x1dd923); a = flags.shift(a, 6, 4);
            a = signed_count(read(0x1dd926, a + c + 2, 2));
            at(0x1dd92b); flags.minus(a, 15, 4);
            at(0x1dd92e); if (flags.sf == flags.of) return decline();
        }
        pop(0x1dd934, 7);
        pop(0x1dd935, 6);
        at(0x1dd936); s.set(0, 1, 1, 0);
        pop(0x1dd938, 3);
        pop(0x1dd939, 1);
        finish(0x1dd93a, 4);
    }
};
} // namespace halo2::native_contact_pair
