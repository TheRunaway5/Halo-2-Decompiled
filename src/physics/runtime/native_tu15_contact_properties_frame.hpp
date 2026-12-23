#pragma once

#include "physics/runtime/native_tu15_observed_contact_frame.hpp"
#include <cstdlib>

namespace halo2::native_contact_properties {
using namespace native_tu15_contact;

inline bool admitted(SourcePhysicsContactImage image) {
    static const bool reference = std::getenv("HALO2_REFERENCE_CONTACT_PROPERTIES") != nullptr;
    return !reference && image == SourcePhysicsContactImage::TitleUpdate15;
}

template<class State, Word Delta> struct Contact : Frame<State, Delta> {
    using Base = Frame<State, Delta>;
    using Base::s;
    using Base::gp;
    using Base::at;
    using Base::push;
    using Base::pop;
    using Base::read;
    using Base::store;
    using Base::finish;
    using Base::flags;
    Word &a = gp[0], &c = gp[1], &d = gp[2], &b = gp[3];
    Word &sp = gp[4], &bp = gp[5], &si = gp[6], &di = gp[7];

    // 281D40 inspects both owners' property tables before selecting a side.
    // The two scans have separate read and fault boundaries even on a self-pair.
    template<class Callback> void notify(Callback &callback) {
        push(0x281d40, b);
        push(0x281d41, bp);
        bp = read(0x281d42, sp + 12);
        c = read(0x281d46, bp + 8);
        d = read(0x281d49, c + 0x34);
        b = read(0x281d4c, bp + 12);
        push(0x281d4f, si);
        at(0x281d50); a = flags.logic(0, 4);
        at(0x281d52); flags.logic(d, 4);
        push(0x281d54, di);
        store(0x281d55, sp + 20, 4, b);
        at(0x281d59);
        bool found = false;
        if (!flags.zf && flags.sf == flags.of) {
            di = read(0x281d5b, c + 0x30);
            at(0x281d5e); si = di;
            do {
                flags.minus(read(0x281d60, si), 0x2001, 4);
                at(0x281d66);
                if (flags.zf) {
                    a = read(0x281dca, di + 8 * a + 4);
                    at(0x281dce);
                    found = true;
                    break;
                }
                at(0x281d68); a = flags.increment(a, 4, false);
                at(0x281d69); si = flags.plus(si, 8, 4);
                at(0x281d6c); flags.minus(a, d, 4);
                at(0x281d6e);
            } while (flags.sf != flags.of);
        }
        if (!found) { at(0x281d70); a = flags.logic(0, 4); }
        di = read(0x281d72, b + 0x34);
        at(0x281d75); d = flags.logic(0, 4);
        at(0x281d77); flags.logic(di, 4);
        at(0x281d79);
        found = false;
        if (!flags.zf && flags.sf == flags.of) {
            b = read(0x281d7b, b + 0x30);
            at(0x281d7e); si = b;
            do {
                flags.minus(read(0x281d80, si), 0x2001, 4);
                at(0x281d86);
                if (flags.zf) {
                    d = read(0x281dd0, b + 8 * d + 4);
                    b = read(0x281dd4, sp + 20);
                    at(0x281dd8);
                    found = true;
                    break;
                }
                at(0x281d88); d = flags.increment(d, 4, false);
                at(0x281d89); si = flags.plus(si, 8, 4);
                at(0x281d8c); flags.minus(d, di, 4);
                at(0x281d8e);
            } while (flags.sf != flags.of);
            if (!found) b = read(0x281d90, sp + 20);
        }
        if (!found) { at(0x281d94); d = flags.logic(0, 4); }
        flags.minus(read(0x281d96, bp + 16), c, 4);
        at(0x281d99);
        if (flags.zf) {
            d = read(0x281d9b, 0x52be5c);
            si = read(0x281da1, d + 0x44);
            at(0x281da4); a = flags.logic(a & 0xffff, 4);
            at(0x281da9); a *= 5;
            at(0x281dac); a = flags.shift(a, 5, 4);
            s.set(2, read(0x281daf, a + si + 4, 1), 1, 0);
            at(0x281db3); a = flags.plus(a, si, 4);
            at(0x281db5); flags.logic(d & 1, 1);
            at(0x281db8);
            if (!flags.zf) {
                push(0x281dba, bp);
                push(0x281dbb, a);
                at(0x281dbc); a = b;
                push(0x281dbe, 0x281dc3);
                callback(s);
                pop(0x281dc3, 7);
                pop(0x281dc4, 6);
                pop(0x281dc5, 5);
                pop(0x281dc6, 3);
                finish(0x281dc7, 4);
                return;
            }
        } else {
            at(0x281dda); d = flags.logic(d & 0xffff, 4);
            at(0x281de0); a = d * 5;
            d = read(0x281de3, 0x52be5c);
            si = read(0x281de9, d + 0x44);
            at(0x281dec); a = flags.shift(a, 5, 4);
            s.set(2, read(0x281def, a + si + 4, 1), 1, 0);
            at(0x281df3); a = flags.plus(a, si, 4);
            at(0x281df5); flags.logic(d & 1, 1);
            at(0x281df8);
            if (!flags.zf) {
                push(0x281dfa, bp);
                push(0x281dfb, a);
                at(0x281dfc); a = c;
                at(0x281dfe); c = b;
                push(0x281e00, 0x281e05);
                callback(s);
            }
        }
        pop(0x281e05, 7);
        pop(0x281e06, 6);
        pop(0x281e07, 5);
        pop(0x281e08, 3);
        finish(0x281e09, 4);
    }

    // 1DD710 reloads the signed count and both backing tables after a
    // rejected callback. A child can change the collection or its backing.
    template<class Test> void find(Test &test) {
        push(0x1dd710, c);
        push(0x1dd711, b);
        push(0x1dd712, bp);
        bp = read(0x1dd713, a + 32);
        push(0x1dd716, si);
        at(0x1dd717); si = c;
        at(0x1dd719); c = flags.logic(0, 4);
        push(0x1dd71b, di);
        store(0x1dd71c, sp + 16, 4, c);
        find_rows(test);
    }

    // A validated wheel caller can supply the first member directly.
    // Resume at the same predicate and never retain a view across it.
    template<class Test> bool match_member(Test &test) {
        test(s);
        at(0x1dd77f); flags.logic(a & 0xff, 1);
        at(0x1dd781);
        if (!flags.zf) {
            at(0x1dd790); a = di;
            pop(0x1dd792, 7);
            pop(0x1dd793, 6);
            pop(0x1dd794, 5);
            pop(0x1dd795, 3);
            pop(0x1dd796, 1);
            finish(0x1dd797, 4);
            return true;
        }
        a = read(0x1dd783, sp + 16);
        at(0x1dd787); a = flags.increment(a, 4, false);
        store(0x1dd788, sp + 16, 4, a);
        at(0x1dd78c); c = a;
        at(0x1dd78e);
        return false;
    }

    template<class Test> void find_rows(Test &test) {
        for (;;) {
            at(0x1dd720); flags.minus(bp, ~0u, 4);
            at(0x1dd723);
            if (flags.zf) {
                at(0x1dd725); a = flags.logic(0, 4);
                at(0x1dd727);
            } else {
                a = read(0x1dd729, 0x52d690);
                a = read(0x1dd72e, a + 0x44);
                at(0x1dd731); d = bp;
                at(0x1dd733); d = flags.logic(d & 0xffff, 4);
                at(0x1dd739); d = flags.shift(d, 6, 4);
                a = Word(std::int16_t(read(0x1dd73c, d + a + 2, 2)));
            }
            at(0x1dd741); flags.minus(c, a, 4);
            at(0x1dd743);
            if (flags.sf == flags.of) break;
            a = read(0x1dd745, 0x52d690);
            at(0x1dd74a); d = bp;
            at(0x1dd74c); d = flags.logic(d & 0xffff, 4);
            at(0x1dd752); d = flags.shift(d, 4, 4);
            at(0x1dd755); d = flags.plus(d, c, 4);
            c = read(0x1dd757, a + 0x44);
            di = read(0x1dd75a, c + 4 * d + 4);
            d = read(0x1dd75e, sp + 24);
            at(0x1dd762); a = di;
            at(0x1dd764); a = flags.logic(a & 0xffff, 4);
            at(0x1dd769); b = a * 5;
            a = read(0x1dd76c, 0x52d68c);
            push(0x1dd771, d);
            d = read(0x1dd772, a + 0x44);
            at(0x1dd775); b = flags.shift(b, 5, 4);
            at(0x1dd778); b = flags.plus(b, d, 4);
            push(0x1dd77a, 0x1dd77f);
            if (match_member(test)) return;
        }
        pop(0x1dd79a, 7);
        pop(0x1dd79b, 6);
        pop(0x1dd79c, 5);
        at(0x1dd79d); a = flags.logic(~0u, 4);
        pop(0x1dd7a0, 3);
        pop(0x1dd7a1, 1);
        finish(0x1dd7a2, 4);
    }

    void consider(Word cmp, Word skip, Word load, Word select, Word address, Word index) {
        flags.scalar_compare(s.xmm[0], _mm_set_ss(f(read(cmp, address))), false);
        at(skip);
        if (!flags.cf && !flags.zf) {
            // COMISS and MOVSS are two source reads. Preserve both even if
            // the backing value is unchanged and the result is already known.
            s.xmm[0] = _mm_set_ss(f(read(load, address)));
            at(select); di = index;
        }
    }

    // 1D86B0 keeps at most 28 rows. On the replacement path, evict only
    // the first row strictly below the retained minimum. Unordered or
    // equal inputs cannot replace it. Reload the table after each child.
    template<class Remove, class Grow, class Build, class Publish>
    void append(Remove &remove, Grow &grow, Build &build, Publish &publish) {
        a = read(0x1d86b0, sp + 4);
        push(0x1d86b4, b);
        push(0x1d86b5, bp);
        push(0x1d86b6, si);
        si = read(0x1d86b7, a + 0x8c);
        at(0x1d86bd); flags.minus(si, 28, 4);
        at(0x1d86c0); s.set(1, flags.sf != flags.of, 1, 0);
        at(0x1d86c3); bp = flags.logic(~0u, 4);
        at(0x1d86c6); flags.logic(c & 255, 1);
        push(0x1d86c8, di);
        at(0x1d86c9);
        if (flags.zf) {
            c = read(0x1d86cf, a + 8);
            d = read(0x1d86d2, 0x4ecbd0);
            d = read(0x1d86d8, d + 0x44);
            at(0x1d86db); c = flags.logic(c & 0xffff, 4);
            at(0x1d86e1); c *= 3;
            s.set(1, read(0x1d86e4, d + 4 * c + 3, 1), 1, 0);
            at(0x1d86e8); b = 1;
            at(0x1d86ed); b = flags.shift(b, c & 255, 4);
            at(0x1d86ef); flags.logic(b & 1, 1);
            at(0x1d86f2);
            if (flags.zf) return complete();
            s.xmm[0] = _mm_set_ss(f(read(0x1d86f8, 0x45695c)));
            at(0x1d8700); di = flags.logic(~0u, 4);
            at(0x1d8703); c = flags.logic(0, 4);
            at(0x1d8705); flags.minus(si, 4, 4);
            at(0x1d8708);
            if (flags.sf == flags.of) {
                d = read(0x1d870a, a + 0x88);
                at(0x1d8710); b = d + 48;
                at(0x1d8713); a = si - 3;
                at(0x1d8716); d = flags.plus(d, 192, 4);
                at(0x1d871c);
                do {
                    consider(0x1d8720, 0x1d8723, 0x1d8725, 0x1d8729, b, c);
                    consider(0x1d872b, 0x1d872f, 0x1d8731, 0x1d8736, d - 72, c + 1);
                    consider(0x1d8739, 0x1d873c, 0x1d873e, 0x1d8742, d, c + 2);
                    consider(0x1d8745, 0x1d8749, 0x1d874b, 0x1d8750, d + 72, c + 3);
                    at(0x1d8753); c = flags.plus(c, 4, 4);
                    at(0x1d8756); b = flags.plus(b, 288, 4);
                    at(0x1d875c); d = flags.plus(d, 288, 4);
                    at(0x1d8762); flags.minus(c, a, 4);
                    at(0x1d8764);
                } while (flags.sf != flags.of);
                a = read(0x1d8766, sp + 20);
            }
            at(0x1d876a); flags.minus(c, si, 4);
            at(0x1d876c);
            if (flags.sf != flags.of) {
                a = read(0x1d876e, a + 0x88);
                at(0x1d8774); d = 9 * c;
                at(0x1d8777); d = a + 8 * d + 48;
                at(0x1d877b);
                do {
                    consider(0x1d8780, 0x1d8783, 0x1d8785, 0x1d8789, d, c);
                    at(0x1d878b); c = flags.increment(c, 4, false);
                    at(0x1d878c); d = flags.plus(d, 72, 4);
                    at(0x1d878f); flags.minus(c, si, 4);
                    at(0x1d8791);
                } while (flags.sf != flags.of);
                a = read(0x1d8793, sp + 20);
            }
            at(0x1d8797); flags.minus(di, ~0u, 4);
            at(0x1d879a);
            if (flags.zf) return complete();
            push(0x1d87a0, di);
            push(0x1d87a1, a);
            push(0x1d87a2, 0x1d87a7);
            remove(s);
            a = read(0x1d87a7, sp + 20);
        }
        bp = read(0x1d87ab, a + 0x8c);
        b = read(0x1d87b1, a + 0x8c);
        at(0x1d87b7); si = a + 0x88;
        a = read(0x1d87bd, si + 8);
        at(0x1d87c0); di = b + 1;
        at(0x1d87c3); a = flags.logic(a & 0x7fffffff, 4);
        at(0x1d87c8); flags.minus(a, di, 4);
        at(0x1d87ca);
        if (flags.sf != flags.of) {
            at(0x1d87cc); a = flags.plus(a, a, 4);
            at(0x1d87ce); flags.minus(di, a, 4);
            push(0x1d87d0, 72);
            at(0x1d87d2); if (flags.sf == flags.of) a = di;
            push(0x1d87d5, a);
            push(0x1d87d6, si);
            push(0x1d87d7, 0x1d87dc);
            grow(s);
            at(0x1d87dc); sp = flags.plus(sp, 12, 4);
        }
        d = read(0x1d87df, si);
        at(0x1d87e1); c = b * 9;
        at(0x1d87e4); a = d + c * 8;
        at(0x1d87e7); flags.logic(a, 4);
        store(0x1d87e9, si + 4, 4, di);
        di = read(0x1d87ec, sp + 48);
        at(0x1d87f0);
        if (!flags.zf) {
            c = read(0x1d87f2, sp + 68);
            d = read(0x1d87f6, sp + 64);
            push(0x1d87fa, c);
            c = read(0x1d87fb, sp + 64);
            push(0x1d87ff, d);
            d = read(0x1d8800, sp + 64);
            push(0x1d8804, c);
            c = read(0x1d8805, sp + 56);
            push(0x1d8809, d);
            d = read(0x1d880a, sp + 56);
            push(0x1d880e, c);
            c = read(0x1d880f, sp + 72);
            push(0x1d8813, d);
            d = read(0x1d8814, sp + 56);
            push(0x1d8818, c);
            c = read(0x1d8819, sp + 52);
            push(0x1d881d, di);
            push(0x1d881e, d);
            d = read(0x1d881f, sp + 72);
            push(0x1d8823, 0x1d8828);
            build(s);
        }
        c = read(0x1d8828, si);
        at(0x1d882a); a = bp * 9;
        flags.logic(read(0x1d882e, c + 8 * a + 68, 1) & 0x20, 1);
        at(0x1d8833);
        if (!flags.zf) {
            d = read(0x1d8835, di + 0x34);
            at(0x1d8838); a = flags.logic(0, 4);
            at(0x1d883a); flags.logic(d, 4);
            at(0x1d883c);
            bool found = false;
            if (!flags.zf && flags.sf == flags.of) {
                si = read(0x1d883e, di + 0x30);
                at(0x1d8841); c = si;
                do {
                    flags.minus(read(0x1d8843, c), 0x2002, 4);
                    at(0x1d8849);
                    if (flags.zf) {
                        a = read(0x1d8875, si + 8 * a + 4);
                        at(0x1d8879);
                        found = true;
                        break;
                    }
                    at(0x1d884b); a = flags.increment(a, 4, false);
                    at(0x1d884c); c = flags.plus(c, 8, 4);
                    at(0x1d884f); flags.minus(a, d, 4);
                    at(0x1d8851);
                } while (flags.sf != flags.of);
            }
            if (!found) { at(0x1d8853); a = flags.logic(0, 4); }
            c = read(0x1d8855, sp + 20);
            si = read(0x1d8859, c + 0x70);
            at(0x1d885c); d = a * 3;
            push(0x1d885f, c);
            at(0x1d8860); d = flags.shift(d, 5, 4);
            push(0x1d8863, a);
            at(0x1d8864); d = flags.plus(d, si, 4);
            push(0x1d8866, d);
            push(0x1d8867, 0x1d886c);
            publish(s);
        }
        complete();
    }
    void complete() {
        pop(0x1d886c, 7);
        pop(0x1d886d, 6);
        at(0x1d886e); a = bp;
        pop(0x1d8870, 5);
        pop(0x1d8871, 3);
        finish(0x1d8872, 52);
    }
};

template<class State> using Pair = Contact<State, 0x3a70>;
template<class State> using Group = Contact<State, 0x48c0>;
template<class State> using Rows = Contact<State, 0x48c0>;
} // namespace halo2::native_contact_properties
