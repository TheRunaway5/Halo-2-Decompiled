#pragma once

#include "physics/runtime/native_tu15_observed_contact_frame.hpp"
#include "physics/runtime/native_tu15_matrix_leaves.hpp"
#include <cstdlib>

namespace halo2::native_contact_speed {
using namespace native_tu15_contact;

inline bool admitted(SourcePhysicsContactImage image) {
    static const bool reference = std::getenv("HALO2_REFERENCE_CONTACT_SPEED") != nullptr;
    return !reference && image == SourcePhysicsContactImage::TitleUpdate15;
}

// TU1.5 283120. Keep the loop exits distinct: a missing first property
// resolves through slot zero, a missing second property is stored on the stack.
template<class State> struct Contact : Frame<State, 0x3a60u> {
    using Base = Frame<State, 0x3a60u>;
    using Base::s;
    using Base::gp;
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

    template<Word Site, Word Key>
    bool lookup(Word &address, Word &index, const Word &count) {
        do {
            flags.minus(read(Site, address), Key, 4);
            at(Site + 6); if (flags.zf) return true;
            at(Site + (Site == 0x283190 ? 8 : 12)); index = flags.increment(index, 4, false);
            constexpr Word next = Site + (Site == 0x283190 ? 9 : 13);
            at(next); address = flags.plus(address, 8, 4);
            at(next + 3); flags.minus(index, count, 4);
            at(next + 5);
        } while (flags.sf != flags.of);
        return false;
    }

    void properties() {
        di = read(0x28312c, bp + 12);
        c = read(0x28312f, di + 0x34);
        at(0x283132); a = flags.logic(0, 4);
        at(0x283134); flags.logic(c, 4);
        at(0x283136);
        bool hit = false;
        if (!flags.zf && flags.sf == flags.of) {
            si = read(0x283138, di + 0x30);
            at(0x28313b); d = si;
            at(0x28313d);
            hit = lookup<0x283140, 0x2001>(d, a, c);
        }
        if (hit) {
            a = read(0x2831ea, si + a * 8 + 4);
            at(0x2831ee);
        } else {
            at(0x283154); a = flags.logic(0, 4);
        }
        at(0x283156); d = flags.logic(0, 4);
        at(0x283158); flags.logic(c, 4);
        at(0x28315a);
        hit = false;
        if (!flags.zf && flags.sf == flags.of) {
            di = read(0x28315c, di + 0x30);
            at(0x28315f); si = di;
            hit = lookup<0x283161, 0x2002>(si, d, c);
        }
        if (hit) {
            c = read(0x2831f3, di + d * 8 + 4);
            store(0x2831f7, sp + 0x18, 4, c);
            at(0x2831fb);
        } else {
            store(0x283175, sp + 0x18, 4, 0);
        }

        d = read(0x28317d, bp + 16);
        si = read(0x283180, d + 0x34);
        at(0x283183); c = flags.logic(0, 4);
        at(0x283185); flags.logic(si, 4);
        at(0x283187);
        hit = false;
        if (!flags.zf && flags.sf == flags.of) {
            di = read(0x283189, d + 0x30);
            at(0x28318c); d = di;
            at(0x28318e);
            hit = lookup<0x283190, 0x2001>(d, c, si);
        }
        if (hit) {
            d = read(0x2831fd, di + c * 8 + 4);
            at(0x283201);
        } else {
            at(0x2831a0); d = flags.logic(0, 4);
        }
    }

    void resolve() {
        c = read(0x2831a2, 0x52be5c);
        c = read(0x2831a8, c + 0x44);
        at(0x2831ab); a = flags.logic(a & 0xffff, 4);
        at(0x2831b0); a *= 5;
        at(0x2831b3); a = flags.shift(a, 5, 4);
        at(0x2831b6); di = c + a;
        a = read(0x2831b9, 0x4ecbd0);
        c = read(0x2831be, a + 0x44);
        a = read(0x2831c1, di + 8);
        at(0x2831c4); a = flags.logic(a & 0xffff, 4);
        at(0x2831c9); flags.minus(d, ~0u, 4);
        at(0x2831cc); a *= 3;
        b = read(0x2831cf, c + a * 4 + 8);
        at(0x2831d3);
        if (!flags.zf) {
            at(0x2831d5); flags.logic(di, 4);
            at(0x2831d7);
            if (!flags.zf) {
                // Both lookups deliberately use the same record in EDI.
                a = read(0x2831d9, di + 8);
                at(0x2831dc); a = flags.logic(a & 0xffff, 4);
                at(0x2831e1); d = a * 3;
                si = read(0x2831e4, c + d * 4 + 8);
                at(0x2831e8);
                return;
            }
        }
        at(0x283203); si = flags.logic(0, 4);
    }

    Word scalar() const { return u(_mm_cvtss_f32(x[0])); }
    __m128 load(Word site, Word address) { return _mm_set_ss(f(read(site, address))); }
    void vector(Word site, Word address, unsigned reg) {
        at(site); x[reg] = v(s.memory, address);
    }

    // Preserve Y + X, then Z + (Y + X), the high lanes, and both
    // observable writes into the square-root temporary.
    template<bool Relative> void length() {
        using native_tu15_leaves::ordered_sum_ss;
        at(Relative ? 0x28327d : 0x283212); x[0] = native_tu15_leaves::ordered_mul_ps(x[0], x[0]);
        if constexpr (!Relative) {
            at(0x283215); a = flags.plus(a, 0x40, 4);
        }
        at(Relative ? 0x283280 : 0x283218); x[1] = x[0];
        at(Relative ? 0x283283 : 0x28321b); x[1] = _mm_shuffle_ps(x[1], x[0], 0x55);
        at(Relative ? 0x283287 : 0x28321f); x[2] = x[0];
        at(Relative ? 0x28328a : 0x283222); x[1] = ordered_sum_ss(x[1], x[0]);
        at(Relative ? 0x28328e : 0x283226); x[2] = _mm_shuffle_ps(x[2], x[0], 0xaa);
        at(Relative ? 0x283292 : 0x28322a); x[0] = x[2];
        at(Relative ? 0x283295 : 0x28322d); x[0] = ordered_sum_ss(x[0], x[1]);
        if constexpr (Relative) x[1] = load(0x283299, sp + 0x18);
        constexpr Word spill = Relative ? 0x28329f : 0x283231;
        at(spill); vw(s.memory, s.observe, pc(spill), sp + 0x20, x[0]);
        at(spill + 5); x[0] = _mm_move_ss(x[0], _mm_sqrt_ss(x[0]));
        store(spill + 9, sp + 0x20, 4, scalar());
        vector(spill + 15, sp + 0x20, 0);
    }

    template<class Dispatch> void measure(Dispatch dispatch) {
        a = read(0x283205, bp + 12);
        a = read(0x283208, a + 0x3c);
        vector(0x28320b, a + 0x40, 0);
        d = read(0x28320f, bp + 16);
        length<false>();
        at(0x283245); c = sp + 0x18;
        store(0x283249, c, 4, scalar());
        c = read(0x28324d, d + 0x3c);
        x[0] = load(0x283250, sp + 0x18);
        a = read(0x283256, c);
        store(0x283258, sp + 0x14, 4, scalar());
        this->indirect(0x28325e, 0x283261, a + 0x18, dispatch);
        at(0x283261); flags.minus(a, 7, 4);
        at(0x283264);
        if (!flags.zf) {
            c = read(0x283266, bp + 16);
            d = read(0x283269, c + 0x3c);
            a = read(0x28326c, bp + 12);
            vector(0x28326f, d + 0x40, 1);
            c = read(0x283273, a + 0x3c);
            vector(0x283276, c + 0x40, 0);
            at(0x28327a); x[0] = _mm_sub_ps(x[0], x[1]);
            length<true>();
            at(0x2832b3); d = sp + 0x1c;
            store(0x2832b7, d, 4, scalar());
            x[0] = load(0x2832bb, sp + 0x1c);
            at(0x2832c1); flags.scalar_compare(x[1], x[0], false);
            at(0x2832c4);
            if (!flags.cf && !flags.zf) {
                store(0x2832c6, sp + 0x14, 4, scalar());
                at(0x2832cc);
                return;
            }
        }
        x[0] = load(0x2832ce, sp + 0x14);
    }

    enum class Decision { reject, keep, apply };
    template<class Check> Decision decide(Check check) {
        s.set(0, read(0x2832d4, b + 0xaa, 1), 1, 0);
        at(0x2832da); flags.logic(a & 255u, 1);
        at(0x2832dc);
        if (flags.zf) {
            a = read(0x2832de, di + 8);
            c = read(0x2832e1, 0x4ecbd0);
            d = read(0x2832e7, c + 0x44);
            at(0x2832ea); a = flags.logic(a & 0xffff, 4);
            at(0x2832ef); a *= 3;
            a = read(0x2832f2, d + a * 4 + 8);
            s.set(1, read(0x2832f6, a + 0x3dd, 1), 1, 0);
            at(0x2832fc); flags.logic(c & 255u, 1);
            at(0x2832fe);
            if (!flags.zf) {
                at(0x283300); flags.logic(si, 4);
                at(0x283302);
                if (!flags.zf) {
                    s.set(1, read(0x283304, si + 0xaa, 1), 1, 0);
                    at(0x28330a); flags.logic(c & 255u, 1);
                    at(0x28330c); if (flags.zf) return Decision::reject;
                }
            }
            s.set(1, read(0x28330e, a + 0x34b, 1), 1, 0);
            at(0x283314); flags.logic(c & 255u, 1);
            at(0x283316);
            if (flags.zf) {
                x[1] = load(0x283318, bp + 0x1c);
                at(0x28331d); flags.scalar_compare(x[1], x[0], false);
                at(0x283320);
                if (!flags.cf && !flags.zf) {
                    at(0x283322); x[1] = x[0];
                }
                x[2] = load(0x283325, bp + 0x14);
                at(0x28332a); flags.scalar_compare(x[1], x[2], false);
                at(0x28332d); if (!flags.cf && !flags.zf) return Decision::apply;
                at(0x28332f); s.set(3, flags.logic(0, 1), 1, 0);
                at(0x283331); flags.scalar_compare(x[0], x[2], false);
                at(0x283334); if (flags.cf || flags.zf) return Decision::keep;
                si = read(0x283336, bp + 8);
                push(0x283339, 0x28333e); check(s);
                at(0x28333e); flags.logic(a & 255u, 1);
                at(0x283340); if (!flags.zf) return Decision::keep;
                x[0] = load(0x283342, sp + 0x14);
                at(0x283348); return Decision::apply;
            }
        }
        flags.scalar_compare(x[0], load(0x28334a, bp + 0x14), false);
        at(0x28334e);
        return flags.cf || flags.zf ? Decision::reject : Decision::apply;
    }

    template<class Dispatch, class Check, class Notify>
    void evaluate(Dispatch dispatch, Check check, Notify notify) {
        push(0x283120, bp);
        at(0x283121); bp = sp;
        at(0x283123); sp = flags.logic(sp & ~15u, 4);
        at(0x283126); sp = flags.minus(sp, 0x24, 4);
        push(0x283129, b);
        push(0x28312a, si);
        push(0x28312b, di);
        properties();
        resolve();
        measure(dispatch);
        switch (decide(check)) {
        case Decision::reject:
            pop(0x28336f, 7);
            pop(0x283370, 6);
            at(0x283371); s.set(0, flags.logic(0, 1), 1, 0);
            pop(0x283373, 3);
            at(0x283374); sp = bp;
            pop(0x283376, 5);
            finish(0x283377, 0);
            return;
        case Decision::apply:
            x[0] = native_tu15_leaves::ordered_difference_ss(x[0], load(0x283350, bp + 0x18));
            push(0x283355, c);
            store(0x283356, sp, 4, scalar());
            push(0x28335b, di);
            di = read(0x28335c, bp + 8);
            at(0x28335f); s.set(3, 1, 1, 0);
            push(0x283361, 0x283366); notify(s);
            break;
        case Decision::keep:
            break;
        }
        at(0x283366); s.set(0, b, 1, 0);
        pop(0x283368, 7);
        pop(0x283369, 6);
        pop(0x28336a, 3);
        at(0x28336b); sp = bp;
        pop(0x28336d, 5);
        finish(0x28336e, 0);
    }
};
} // namespace halo2::native_contact_speed
