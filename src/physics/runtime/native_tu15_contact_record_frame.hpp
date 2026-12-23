#pragma once

#include "physics/runtime/native_tu15_observed_contact_frame.hpp"
#include <cstdlib>

namespace halo2::native_contact_records {
using namespace native_tu15_contact;

inline bool admitted(SourcePhysicsContactImage image) {
    static const bool reference = std::getenv("HALO2_REFERENCE_CONTACT_RECORDS") != nullptr;
    return !reference && image == SourcePhysicsContactImage::TitleUpdate15;
}

// TU1.5 1D76B0 and 1D8880 use the same signed-count property walk. Keep
// the physical cursor and index live at each conditional edge. A read can
// fault, and the first matching key wins even if the array has duplicates.
template<class State> struct Records : Frame<State, 0x48c0u> {
    using Base = Frame<State, 0x48c0u>;
    using Base::s;
    using Base::flags;
    using Base::gp;
    using Base::at;
    using Base::push;
    using Base::pop;
    using Base::read;
    using Base::store;
    using Base::finish;
    Word &record = gp[0], &c = gp[1], &d = gp[2], &b = gp[3];
    Word &sp = gp[4], &bp = gp[5], &si = gp[6], &di = gp[7];

    bool positive() const { return !flags.zf && flags.sf == flags.of; }
    bool scan(Word pc, Word key, Word &cursor, Word &index, const Word &count) {
        // The first branch in the lookup needs a near jump. All other
        // property loops use the short encoding.
        const Word advance = pc + (pc == 0x1d88a0 ? 12 : 8);
        do {
            flags.minus(read(pc, cursor), key, 4);
            at(pc + 6);
            if (flags.zf) return true;
            at(advance); index = flags.increment(index, 4, false);
            at(advance + 1); cursor = flags.plus(cursor, 8, 4);
            at(advance + 4); flags.minus(index, count, 4);
            at(advance + 6);
        } while (flags.sf != flags.of);
        return false;
    }

    // Initialize the fields of a 0x48-byte row. Its position and normal
    // come from the subsequent update, which owns the intervening bytes.
    void initialize() {
        push(0x1d76b0, b);
        push(0x1d76b1, bp);
        bp = read(0x1d76b2, sp + 0x14);
        store(0x1d76b6, record + 12, 4, d);
        s.set(2, read(0x1d76b9, sp + 0x2c, 2), 2, 0);
        push(0x1d76be, si);
        si = read(0x1d76bf, sp + 0x10);
        store(0x1d76c3, record, 2, c);
        s.set(1, read(0x1d76c6, sp + 0x2c, 2), 2, 0);
        store(0x1d76cb, record + 0x12, 2, d);
        store(0x1d76cf, record + 4, 4, si);
        store(0x1d76d2, record + 8, 4, ~0u);
        store(0x1d76d9, record + 0x10, 2, c);

        c = read(0x1d76dd, bp + 0x34);
        at(0x1d76e0); d = flags.logic(0, 4);
        at(0x1d76e2); flags.logic(c, 4);
        push(0x1d76e4, di);
        at(0x1d76e5);
        bool found = false;
        if (positive()) {
            b = read(0x1d76e7, bp + 0x30);
            at(0x1d76ea); di = b;
            at(0x1d76ec);
            found = scan(0x1d76f0, 0x2001, di, d, c);
        }
        if (found) {
            d = read(0x1d772f, b + d * 8 + 4);
            at(0x1d7733);
        } else {
            at(0x1d7700); d = flags.logic(0, 4);
        }
        at(0x1d7702); flags.minus(si, ~0u, 4);
        store(0x1d7705, record + 0x14, 4, d);
        at(0x1d7708);
        if (flags.zf) {
            c = read(0x1d7735, sp + 0x20);
        } else {
            at(0x1d770a); c = si;
            at(0x1d770c); si = flags.right(si, 29, 4, false);
            at(0x1d770f); d = flags.logic(~0u, 4);
            at(0x1d7712); c = flags.logic(c & 0xffffu, 4);
            at(0x1d7718); flags.minus(si, 3, 4);
            at(0x1d771b);
            if (!flags.zf) {
                at(0x1d771d); flags.minus(si, 4, 4);
                at(0x1d7720);
            }
            if (flags.zf) {
                d = read(0x1d7722, 0x52be70);
                d = read(0x1d7728, d + c * 4);
            }
            at(0x1d772b); c = d;
            at(0x1d772d);
        }
        at(0x1d7739); s.xmm[0] = _mm_setzero_ps();
        si = read(0x1d773c, sp + 0x18);
        store(0x1d7740, record + 0x38, 4, 0);
        s.xmm[0] = _mm_set_ss(f(read(0x1d7745, sp + 0x28)));
        store(0x1d774b, record + 0x18, 4, c);
        s.set(1, read(0x1d774e, sp + 0x24, 1), 1, 0);
        store(0x1d7752, record + 0x3c, 4, u(_mm_cvtss_f32(s.xmm[0])));
        s.xmm[0] = _mm_set_ss(f(read(0x1d7757, sp + 0x2c)));
        store(0x1d775d, record + 0x44, 1, c);
        store(0x1d7760, record + 0x40, 4, u(_mm_cvtss_f32(s.xmm[0])));

        d = read(0x1d7765, si + 0x34);
        at(0x1d7768); c = flags.logic(0, 4);
        at(0x1d776a); flags.logic(d, 4);
        at(0x1d776c);
        found = false;
        if (positive()) {
            di = read(0x1d776e, si + 0x30);
            at(0x1d7771); si = di;
            found = scan(0x1d7773, 0x2002, si, c, d);
        }
        if (found) {
            c = read(0x1d77b2, di + c * 8 + 4);
            at(0x1d77b6);
        } else {
            at(0x1d7783); c = flags.logic(0, 4);
        }
        store(0x1d7785, record + 0x45, 1, c);
        d = read(0x1d7788, bp + 0x34);
        at(0x1d778b); c = flags.logic(0, 4);
        at(0x1d778d); flags.logic(d, 4);
        at(0x1d778f);
        if (positive()) {
            di = read(0x1d7791, bp + 0x30);
            at(0x1d7794); si = di;
            if (scan(0x1d7796, 0x2002, si, c, d)) {
                c = read(0x1d77b8, di + c * 8 + 4);
                pop(0x1d77bc, 7);
                pop(0x1d77bd, 6);
                pop(0x1d77be, 5);
                store(0x1d77bf, record + 0x46, 1, c);
                pop(0x1d77c2, 3);
                return finish(0x1d77c3, 36);
            }
        }
        pop(0x1d77a6, 7);
        pop(0x1d77a7, 6);
        at(0x1d77a8); c = flags.logic(0, 4);
        pop(0x1d77aa, 5);
        store(0x1d77ab, record + 0x46, 1, c);
        pop(0x1d77ae, 3);
        finish(0x1d77af, 36);
    }

    static Word signed_byte(Word value) {
        return value & 0x80u ? value | 0xffffff00u : value;
    }
    bool matches() {
        flags.minus(read(0x1d8916, record, 2), si & 0xffffu, 2);
        at(0x1d8919);
        if (!flags.zf) return false;
        flags.minus(read(0x1d891b, record + 0x14), bp, 4);
        at(0x1d891e);
        if (!flags.zf) return false;
        di = signed_byte(read(0x1d8920, record + 0x45, 1));
        flags.minus(read(0x1d8924, sp + 16), di, 4);
        at(0x1d8928);
        if (!flags.zf) return false;
        di = signed_byte(read(0x1d892a, record + 0x46, 1));
        at(0x1d892e); flags.minus(b, di, 4);
        at(0x1d8930);
        return flags.zf;
    }

    // On a match 1D8970 inherits the caller's return address and the
    // rewritten second argument. A miss consumes both arguments locally.
    template<class Tail> void lookup(Tail tail) {
        push(0x1d8880, c);
        push(0x1d8881, b);
        push(0x1d8882, bp);
        at(0x1d8883); b = record;
        push(0x1d8885, si);
        si = read(0x1d8886, b + 0x34);
        at(0x1d8889); record = flags.logic(0, 4);
        at(0x1d888b); flags.logic(si, 4);
        push(0x1d888d, di);
        at(0x1d888e); di = c;
        at(0x1d8890);
        bool found = false;
        if (positive()) {
            d = read(0x1d8892, b + 0x30);
            at(0x1d8895); c = d;
            at(0x1d8897);
            found = scan(0x1d88a0, 0x2001, c, record, si);
        }
        if (found) {
            bp = read(0x1d8942, d + record * 8 + 4);
            at(0x1d8946);
        } else {
            at(0x1d88b4); bp = flags.logic(0, 4);
        }
        d = read(0x1d88b6, di + 0x34);
        at(0x1d88b9); record = flags.logic(0, 4);
        at(0x1d88bb); flags.logic(d, 4);
        at(0x1d88bd);
        found = false;
        if (positive()) {
            di = read(0x1d88bf, di + 0x30);
            at(0x1d88c2); c = di;
            found = scan(0x1d88c4, 0x2002, c, record, d);
        }
        if (found) {
            record = read(0x1d894b, di + record * 8 + 4);
            store(0x1d894f, sp + 16, 4, record);
            at(0x1d8953);
        } else {
            store(0x1d88d4, sp + 16, 4, 0);
        }
        at(0x1d88dc); record = flags.logic(0, 4);
        at(0x1d88de); flags.logic(si, 4);
        at(0x1d88e0);
        found = false;
        if (positive()) {
            d = read(0x1d88e2, b + 0x30);
            at(0x1d88e5); c = d;
            found = scan(0x1d88e7, 0x2002, c, record, si);
        }
        if (found) {
            b = read(0x1d8955, d + record * 8 + 4);
            at(0x1d8959);
        } else {
            at(0x1d88f7); b = flags.logic(0, 4);
        }
        record = read(0x1d88f9, sp + 24);
        d = read(0x1d88fd, record + 0x8c);
        at(0x1d8903); c = flags.logic(0, 4);
        at(0x1d8905); flags.logic(d, 4);
        at(0x1d8907);
        if (positive()) {
            si = read(0x1d8909, sp + 28);
            s.set(6, read(0x1d890d, si, 2), 2, 0);
            record = read(0x1d8910, record + 0x88);
            do {
                if (matches()) {
                    pop(0x1d895b, 7);
                    pop(0x1d895c, 6);
                    pop(0x1d895d, 5);
                    pop(0x1d895e, 3);
                    at(0x1d895f); sp = flags.plus(sp, 4, 4);
                    store(0x1d8962, sp + 8, 4, c);
                    at(0x1d8966); return tail(s);
                }
                at(0x1d8932); c = flags.increment(c, 4, false);
                at(0x1d8933); record = flags.plus(record, 0x48, 4);
                at(0x1d8936); flags.minus(c, d, 4);
                at(0x1d8938);
            } while (flags.sf != flags.of);
        }
        pop(0x1d893a, 7);
        pop(0x1d893b, 6);
        pop(0x1d893c, 5);
        pop(0x1d893d, 3);
        pop(0x1d893e, 1);
        finish(0x1d893f, 8);
    }
};
} // namespace halo2::native_contact_records
