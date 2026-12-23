#pragma once
#include "physics/runtime/native_tu15_observed_contact_frame.hpp"
#include "physics/runtime/native_tu15_matrix_leaves.hpp"
#include "physics/runtime/native_tu15_frame_moving_shape_types.hpp"
#include <cstdlib>

namespace halo2::native_moving_shape_frame {
using namespace native_tu15_contact;
using native_tu15_leaves::ordered_add_ps;
using native_tu15_leaves::ordered_mul_ps;

inline bool admitted(SourcePhysicsContactImage image) {
    static const bool reference = std::getenv("HALO2_REFERENCE_MOVING_SHAPE_FRAME") != nullptr;
    return !reference && image == SourcePhysicsContactImage::TitleUpdate15;
}

// The same 2E5320 shape policy runs twice with different live registers,
// stack slots and instruction boundaries. The VM-facing caller must also
// expose the transient stores and exact child ABI on interrupted updates.
template<class State> struct Process : Frame<State, 0> {
    using Base = Frame<State, 0>;
    using Base::s;
    using Base::gp;
    using Base::flags;
    using Base::at;
    using Base::read;
    using Base::store;
    using Base::push;
    using Base::pop;
    using Base::call;
    using Base::finish;
    Word &a = gp[0], &c = gp[1], &d = gp[2], &first = gp[3];
    Word &sp = gp[4], &bp = gp[5], &shape = gp[6], &second = gp[7];

    template<Word Site, class Dispatch> void shape_type(Word address, Dispatch &dispatch) {
        const Word target = read(Site, address);
        s.push(Site, Site + 3u);
        if (!native_frame_moving_shape_types::complete<Site>(s, target))
            dispatch(s, target, Site, false);
    }

    void clock(Word site) {
        at(site);
        if (!s.services.timestamp_counter)
            throw std::runtime_error("Required original contact RDTSC owner unavailable");
        const auto stamp = s.services.timestamp_counter();
        a = Word(stamp); d = Word(stamp >> 32);
    }

    void profile_begin() {
        a = read(0x2e5329, 0x48c978);
        push(0x2e532e, first);
        store(0x2e532f, sp + 0x14, 4, c);
        c = read(0x2e5333, 0x48c974);
        at(0x2e5339); flags.minus(c, a, 4);
        push(0x2e533b, shape);
        push(0x2e533c, second);
        at(0x2e533d); if (!flags.cf) return;
        store(0x2e533f, c, 4, 0x41c398);
        clock(0x2e5345);
        store(0x2e5347, sp + 0x24, 4, a);
        a = read(0x2e534b, sp + 0x24);
        store(0x2e534f, c + 4, 4, a);
        at(0x2e5352); c = flags.plus(c, 12, 4);
        store(0x2e5355, 0x48c974, 4, c);
    }
    void profile_end() {
        a = read(0x2e566b, 0x48c974);
        flags.minus(a, read(0x2e5670, 0x48c978), 4);
        at(0x2e5676); if (!flags.cf) return;
        at(0x2e5678); c = a;
        store(0x2e567a, c, 4, 0x41c394);
        clock(0x2e5680);
        store(0x2e5682, sp + 0x2c, 4, a);
        a = read(0x2e5686, sp + 0x2c);
        store(0x2e568a, c + 4, 4, a);
        at(0x2e568d); c = flags.plus(c, 12, 4);
        store(0x2e5690, 0x48c974, 4, c);
    }
    __m128 vector(Word pc, Word address) {
        at(pc); return v(s.memory, address);
    }
    void publish(Word pc, __m128 value) {
        at(pc); vw(s.memory, s.observe, pc, shape + 16, value);
    }

    // The SIMD reduction spills a single before comparing on x87. The
    // high-byte test treats equality and unordered values as ineligible.
    template<bool Right, class Dispatch> bool eligible(Dispatch& dispatch) {
        auto &x = s.xmm;
        Word &payload = Right ? second : first;
        c = read(Right ? 0x2e54a3 : 0x2e5387, payload + 12);
        at(Right ? 0x2e54a6 : 0x2e538a); flags.logic(c, 4);
        shape = read(Right ? 0x2e54a8 : 0x2e538c, payload);
        at(Right ? 0x2e54aa : 0x2e538e); a = payload;
        at(Right ? 0x2e54ac : 0x2e5390);
        if (!flags.zf) {
            if constexpr (Right) at(0x2e54ae);
            do {
                at(Right ? 0x2e54b0 : 0x2e5392); a = c;
                c = read(Right ? 0x2e54b2 : 0x2e5394, a + 12);
                at(Right ? 0x2e54b5 : 0x2e5397); flags.logic(c, 4);
                at(Right ? 0x2e54b7 : 0x2e5399);
            } while (!flags.zf);
        }
        Word &owner = Right ? c : second;
        owner = read(Right ? 0x2e54b9 : 0x2e539b, a + 0x20);
        a = read(Right ? 0x2e54bc : 0x2e539e, owner + 0x3c);
        x[0] = vector(Right ? 0x2e54bf : 0x2e53a1, a + 0x40);
        at(Right ? 0x2e54c3 : 0x2e53a5); a = flags.plus(a, 0x40, 4);
        at(Right ? 0x2e54c6 : 0x2e53a8); x[0] = ordered_mul_ps(x[0], x[0]);
        at(Right ? 0x2e54c9 : 0x2e53ab); x[1] = x[0];
        at(Right ? 0x2e54cc : 0x2e53ae); x[1] = _mm_shuffle_ps(x[1], x[0], 0x55);
        at(Right ? 0x2e54d0 : 0x2e53b2); x[2] = x[0];
        if constexpr (!Right) { at(0x2e53b5); a = sp + 0x28; }
        at(Right ? 0x2e54d3 : 0x2e53b9); x[1] = _mm_add_ss(x[1], x[0]);
        at(Right ? 0x2e54d7 : 0x2e53bd); x[2] = _mm_shuffle_ps(x[2], x[0], 0xaa);
        if constexpr (Right) { at(0x2e54db); d = sp + 0x28; }
        at(Right ? 0x2e54df : 0x2e53c1); x[2] = _mm_add_ss(x[2], x[1]);
        store(Right ? 0x2e54e3 : 0x2e53c5, Right ? d : a, 4, u(_mm_cvtss_f32(x[2])));
        s.fp.push(ext(f(read(Right ? 0x2e54e7 : 0x2e53c9, sp + 0x28))));
        s.fp.comparison(ext(f(read(Right ? 0x2e54eb : 0x2e53cd, shape + 0x20))), 1);
        if constexpr (Right) store(0x2e54ee, sp + 0x2c, 4, c);
        at(Right ? 0x2e54f2 : 0x2e53d0); s.set(0, s.fp.word(), 2, 0);
        at(Right ? 0x2e54f4 : 0x2e53d2); flags.logic((a >> 8) & 0x41u, 1);
        at(Right ? 0x2e54f7 : 0x2e53d5); if (!flags.zf) return false;
        push(Right ? 0x2e54fd : 0x2e53db, owner);
        call(Right ? 0x2e54fe : 0x2e53dc, Right ? 0x2e5503 : 0x2e53e1, 0x283380, dispatch);
        at(Right ? 0x2e5503 : 0x2e53e1); sp = flags.plus(sp, 4, 4);
        at(Right ? 0x2e5506 : 0x2e53e4); flags.logic(a & 255u, 1);
        at(Right ? 0x2e5508 : 0x2e53e6); return !flags.zf;
    }

    template<bool Right, class Dispatch> void update(Dispatch& dispatch) {
        auto& x = s.xmm;
        if (!eligible<Right>(dispatch)) {
            at(Right ? 0x2e55b2 : 0x2e5489); x[0] = _mm_setzero_ps();
            publish(Right ? 0x2e55b5 : 0x2e548c, x[0]);
            return;
        }
        if constexpr (Right) a = read(0x2e550e, sp + 0x2c);
        c = read(Right ? 0x2e5512 : 0x2e53ec, (Right ? a : second) + 0x3c);
        x[1] = vector(Right ? 0x2e5515 : 0x2e53ef, c + 0x40);
        a = read(Right ? 0x2e5519 : 0x2e53f3, (Right ? second : first) + 8);
        x[3] = vector(Right ? 0x2e551c : 0x2e53f6, a + 0x40);
        x[2] = vector(Right ? 0x2e5520 : 0x2e53fa, a + 0x20);
        x[5] = vector(Right ? 0x2e5524 : 0x2e53fe, a + 0x30);
        if constexpr (Right) {
            at(0x2e5528); a = flags.plus(a, 0x20, 4);
            a = read(0x2e552b, sp + 0x20);
        } else {
            at(0x2e5402); c = flags.plus(c, 0x40, 4);
            c = read(0x2e5405, bp + 0x10);
        }
        // Transpose three packed columns, preserving the fourth lane and
        // destination operand of every product, including NaN propagation.
        at(Right ? 0x2e552f : 0x2e5408); x[0] = x[2];
        at(Right ? 0x2e5532 : 0x2e540b); x[0] = _mm_shuffle_ps(x[0], x[5], 0x44);
        at(Right ? 0x2e5536 : 0x2e540f); x[2] = _mm_shuffle_ps(x[2], x[5], 0xee);
        if constexpr (!Right) { at(0x2e5413); a = flags.plus(a, 0x20, 4); }
        at(Right ? 0x2e553a : 0x2e5416); x[4] = x[3];
        at(Right ? 0x2e553d : 0x2e5419); x[4] = _mm_shuffle_ps(x[4], x[3], 0x44);
        at(Right ? 0x2e5541 : 0x2e541d); x[7] = x[3];
        if constexpr (Right) {
            at(0x2e5544); c = flags.plus(c, 0x40, 4);
            c = read(0x2e5547, bp + 0x10);
        }
        at(Right ? 0x2e554a : 0x2e5420); x[7] = _mm_shuffle_ps(x[7], x[3], 0xee);
        at(Right ? 0x2e554e : 0x2e5424); x[5] = x[0];
        at(Right ? 0x2e5551 : 0x2e5427); x[3] = x[1];
        at(Right ? 0x2e5554 : 0x2e542a); x[3] = _mm_shuffle_ps(x[3], x[1], 0x55);
        at(Right ? 0x2e5558 : 0x2e542e); x[5] = _mm_shuffle_ps(x[5], x[4], 0xdd);
        at(Right ? 0x2e555c : 0x2e5432); x[5] = ordered_mul_ps(x[5], x[3]);
        at(Right ? 0x2e555f : 0x2e5435); x[0] = _mm_shuffle_ps(x[0], x[4], 0x88);
        at(Right ? 0x2e5563 : 0x2e5439); x[2] = _mm_shuffle_ps(x[2], x[7], 0x88);
        at(Right ? 0x2e5567 : 0x2e543d); x[3] = x[1];
        at(Right ? 0x2e556a : 0x2e5440); x[6] = x[1];
        at(Right ? 0x2e556d : 0x2e5443); x[3] = _mm_shuffle_ps(x[3], x[1], 0x00);
        at(Right ? 0x2e5571 : 0x2e5447); x[0] = ordered_mul_ps(x[0], x[3]);
        at(Right ? 0x2e5574 : 0x2e544a); x[6] = _mm_shuffle_ps(x[6], x[1], 0xaa);
        at(Right ? 0x2e5578 : 0x2e544e); x[2] = ordered_mul_ps(x[2], x[6]);
        at(Right ? 0x2e557b : 0x2e5451); x[0] = ordered_add_ps(x[0], x[5]);
        at(Right ? 0x2e557e : 0x2e5454); x[0] = ordered_add_ps(x[0], x[2]);
        publish(Right ? 0x2e5581 : 0x2e5457, x[0]);
        d = read(Right ? 0x2e5585 : 0x2e545b, c + 0x10);
        x[1] = vector(Right ? 0x2e5588 : 0x2e545e, shape + 16);
        const Word spill = sp + (Right ? 0x2c : 0x28);
        store(Right ? 0x2e558c : 0x2e5462, spill, 4, d);
        x[0] = _mm_set_ss(f(read(Right ? 0x2e5590 : 0x2e5466, spill)));
        at(Right ? 0x2e5596 : 0x2e546c); x[2] = x[0];
        at(Right ? 0x2e5599 : 0x2e546f); x[2] = _mm_shuffle_ps(x[2], x[0], 0);
        if constexpr (Right) { at(0x2e559d); a = flags.plus(a, 2, 4); }
        at(Right ? 0x2e55a0 : 0x2e5473); x[2] = ordered_mul_ps(x[2], x[1]);
        publish(Right ? 0x2e55a3 : 0x2e5476, x[2]);
        store(Right ? 0x2e55a7 : 0x2e547a, sp + 0x20, 4, Right ? a : 1u);
        store(Right ? 0x2e55ab : 0x2e5482, sp + 0x24, 1, 1);
        at(Right ? 0x2e55b0 : 0x2e5487);
    }

    template<class Dispatch, class Cache> void refresh(Dispatch& dispatch, Cache cache) {
        shape = read(0x2e55b9, sp + 0x1c);
        a = read(0x2e55bd, sp + 0x20);
        flags.minus(a, read(0x2e55c1, shape + 0xf0), 4);
        at(0x2e55c7);
        if (!flags.zf) {
            c = read(0x2e55c9, bp + 0x10);
            d = read(0x2e55cc, c + 12);
            store(0x2e55cf, d, 1, 0);
            at(0x2e55d2);
        } else {
            s.set(0, read(0x2e55d4, sp + 0x24, 1), 1, 0);
            at(0x2e55d8); flags.logic(a & 255u, 1);
            at(0x2e55da); if (flags.zf) return;
        }
        c = read(0x2e55dc, second + 8);
        d = read(0x2e55df, first + 8);
        a = read(0x2e55e2, first);
        shape = read(0x2e55e4, second);
        at(0x2e55e6); c = flags.plus(c, 0x20, 4);
        push(0x2e55e9, c);
        at(0x2e55ea); d = flags.plus(d, 0x20, 4);
        push(0x2e55ed, d);
        at(0x2e55ee); c = sp + 0x38;
        store(0x2e55f2, sp + 0x2c, 4, a);
        call(0x2e55f6, 0x2e55fb, 0x2e4550, dispatch);
        a = read(0x2e55fb, shape);
        at(0x2e55fd); c = shape;
        shape_type<0x2e55ff>(a + 0x14, dispatch);
        at(0x2e5602); flags.minus(a, 5, 4);
        at(0x2e5605);
        if (flags.zf) {
            d = read(0x2e5607, sp + 0x24);
            at(0x2e560b); c = sp + 0x30;
            push(0x2e560f, c);
            c = read(0x2e5610, sp + 0x20);
            push(0x2e5614, shape);
            push(0x2e5615, d);
            at(0x2e5616); c = flags.plus(c, 12, 4);
            push(0x2e5619, 0x2e561e); cache(s);
            at(0x2e561e);
        } else {
            c = read(0x2e5620, sp + 0x24);
            at(0x2e5624); a = sp + 0x30;
            push(0x2e5628, a);
            push(0x2e5629, shape);
            push(0x2e562a, c);
            c = read(0x2e562b, sp + 0x28);
            at(0x2e562f); c = flags.plus(c, 12, 4);
            call(0x2e5632, 0x2e5637, 0x309060, dispatch);
        }
        d = read(0x2e5637, sp + 0x1c);
        store(0x2e563b, d + 0x2c, 4, 0xbf800000);
        at(0x2e5642); shape = d;
    }

    template<class Dispatch, class Cache, class Convex> void run(Dispatch dispatch, Cache cache, Convex convex) {
        push(0x2e5320, bp);
        at(0x2e5321); bp = sp;
        at(0x2e5323); sp = flags.logic(sp & ~15u, 4);
        at(0x2e5326); sp = flags.minus(sp, 0x64, 4);
        profile_begin();
        c = read(0x2e535b, bp + 0x10);
        d = read(0x2e535e, c + 12);
        first = read(0x2e5361, bp + 8);
        s.set(0, read(0x2e5364, d, 1), 1, 0);
        c = read(0x2e5366, first);
        d = read(0x2e5368, c);
        store(0x2e536a, sp + 0x24, 1, 0);
        store(0x2e536f, sp + 0x1b, 1, a);
        store(0x2e5373, sp + 0x20, 4, 0);
        shape_type<0x2e537b>(d + 0x14, dispatch);
        at(0x2e537e); flags.minus(a, 0x17, 4);
        at(0x2e5381); if (flags.zf) update<false>(dispatch);
        second = read(0x2e5490, bp + 12);
        c = read(0x2e5493, second);
        a = read(0x2e5495, c);
        shape_type<0x2e5497>(a + 0x14, dispatch);
        at(0x2e549a); flags.minus(a, 0x17, 4);
        at(0x2e549d); if (flags.zf) update<true>(dispatch);
        refresh(dispatch, cache);
        a = read(0x2e5644, bp + 0x14);
        c = read(0x2e5647, bp + 0x10);
        push(0x2e564a, a);
        push(0x2e564b, c);
        push(0x2e564c, second);
        push(0x2e564d, first);
        at(0x2e564e); c = shape;
        push(0x2e5650, 0x2e5655); convex(s);
        d = read(0x2e5655, sp + 0x20);
        a = read(0x2e5659, bp + 0x10);
        store(0x2e565c, shape + 0xf0, 4, d);
        c = read(0x2e5662, a + 12);
        s.set(2, read(0x2e5665, sp + 0x1b, 1), 1, 0);
        store(0x2e5669, c, 1, d);
        profile_end();
        pop(0x2e5696, 7);
        pop(0x2e5697, 6);
        pop(0x2e5698, 3);
        at(0x2e5699); sp = bp;
        pop(0x2e569b, 5);
        finish(0x2e569c, 16);
    }
};
} // namespace halo2::native_moving_shape_frame
