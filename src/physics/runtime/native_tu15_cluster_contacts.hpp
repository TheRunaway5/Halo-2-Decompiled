#pragma once

#include "physics/runtime/native_tu15_motion_call.hpp"

// BE610 -> 1E1980. The cluster owns 0x60-byte bodies and 0x48-byte
// contacts. Build the two bounded notification lists on the caller's stack
// so a callback sees exactly the same record, flags and spill locations.
namespace halo2::native_object_motion_tail {
namespace contact {
enum Path : unsigned {
    inactive,
    disabled,
    suppressed,
    exempt,
    enabled,
    recent,
    body_quad,
    body_tail,
    no_peer,
    fixed_peer,
    query_peer,
    best_peer,
    queue_breakable,
    queue_other,
    scan_quad,
    scan_tail,
    compare_peer,
    transfer,
    update_peak,
    rank_quad,
    rank_tail,
    notify_peer,
    notify_owner,
    flush_breakable,
    flush_other,
    path_count
};
inline std::atomic<std::uint64_t> coverage{};

template <class State, class Route> struct ClusterContacts : MotionCall<State, Route> {
    using MotionCall<State, Route>::MotionCall;
    using MotionCall<State, Route>::s;
    using MotionCall<State, Route>::gp;
    using MotionCall<State, Route>::flags;
    using MotionCall<State, Route>::reached;
    using MotionCall<State, Route>::read;
    using MotionCall<State, Route>::store;
    using MotionCall<State, Route>::push;
    using MotionCall<State, Route>::pop;
    using MotionCall<State, Route>::child;
    using MotionCall<State, Route>::signed_byte;
    using MotionCall<State, Route>::signed_short;
    using MotionCall<State, Route>::less;
    using MotionCall<State, Route>::load;
    using MotionCall<State, Route>::slot;
    using MotionCall<State, Route>::save;
    using MotionCall<State, Route>::scalar;
    using MotionCall<State, Route>::spill;
    using MotionCall<State, Route>::extend;
    using MotionCall<State, Route>::round_time;
    void square(unsigned lane, Word pc) {
        this->at(pc);
        auto &fp = s.fp;
        fp.push(fp.st(lane));
        fp.st(0) = physics_step_detail::mul(fp.st(0), fp.st(lane + 1));
    }
    void accumulate() {
        auto &fp = s.fp;
        fp.st(1) = physics_step_detail::add(fp.st(1), fp.st(0));
        fp.pop();
    }
    void magnitude(Word pc, Word offset) {
        auto &fp = s.fp;
        accumulate();
        fp.st(3) = physics_solver_detail::root(fp.st(0));
        fp.pop();
        fp.pop();
        fp.pop();
        save(pc, offset, std::bit_cast<Word>(physics_step_detail::spill(fp.st(0))));
        fp.pop();
    }

    // Test the same unordered-or-nonzero condition as UCOMISS/LAHF/TEST.
    // Keep the second read of an uncapped weight and both scalar divides.
    bool nonzero(__m128 value) {
        flags.scalar_compare(value, s.xmm[6], true);
        const auto ah = (flags.bits() | 2u) & 0xffu;
        gp[eax] = (gp[eax] & ~0xff00u) | (ah << 8);
        flags.logic(ah & 0x44u, 1);
        return flags.pf;
    }
    bool capped(__m128 value, __m128 limit, __m128 &quotient) {
        if (!nonzero(value)) return true;
        quotient = _mm_div_ss(limit, value);
        flags.scalar_compare(limit, quotient, false);
        return !flags.cf && !flags.zf;
    }
    __m128 weight(__m128 limit, __m128 value, __m128 &scratch, Word reload, Word at) {
        if (capped(value, limit, scratch)) return limit;
        scratch = scalar(reload, at);
        return nonzero(scratch) ? _mm_div_ss(limit, scratch) : s.xmm[6];
    }

    // The first 3 lanes of a full group accumulate in XMM1. The last
    // lane and scalar remainder reuse the loaded inverse without re-reading.
    void body_lane(Word body_pc, Word info_pc, Word inverse_pc, Word reload_pc, Word at, unsigned lane) {
        auto &x = s.xmm;
        gp[eax] = load(body_pc, at);
        if (lane == 1) x[1] = _mm_add_ss(x[1], scalar(0x1e1b2du, gp[esp] + 0x2c));
        gp[edx] = load(info_pc, gp[eax] + 0x3c);
        if (lane == 2) x[1] = _mm_add_ss(x[1], x[3]);
        const auto inverse = gp[edx] + 0x2c;
        if (!lane) {
            x[2] = scalar(inverse_pc, inverse);
            x[0] = scalar(0x1e1aefu, 0x46a0d0u);
            x[1] = weight(x[0], x[2], x[1], reload_pc, inverse);
        } else {
            x[3] = x[1];
            x[1] = scalar(inverse_pc, inverse);
            x[1] = weight(x[0], x[1], x[2], reload_pc, inverse);
        }
    }
    void sum_weights() {
        auto &x = s.xmm;
        gp[edi] = load(0x1e1abdu, gp[esi] + 0x74);
        flags.minus(gp[edi], 4, 4);
        if (!less()) {
            reached(body_quad);
            gp[eax] = slot(0x1e1ac9u, 0x18);
            gp[ecx] = load(0x1e1acdu, gp[eax] + 0x70) + 0xa0;
            gp[esi] = gp[edi] / 4;
            gp[ebx] = gp[esi] * 4;
            do {
                body_lane(0x1e1ae4u, 0x1e1ae7u, 0x1e1aeau, 0x1e1b11u, gp[ecx] - 0x60, 0);
                body_lane(0x1e1b2bu, 0x1e1b33u, 0x1e1b39u, 0x1e1b58u, gp[ecx], 1);
                body_lane(0x1e1b72u, 0x1e1b75u, 0x1e1b7fu, 0x1e1b9eu, gp[ecx] + 0x60, 2);
                gp[eax] = load(0x1e1bb8u, gp[ecx] + 0xc0);
                gp[edx] = load(0x1e1bbeu, gp[eax] + 0x3c);
                x[2] = scalar(0x1e1bc1u, gp[edx] + 0x2c);
                const bool divide = nonzero(x[2]);
                x[1] = _mm_add_ss(x[1], x[3]);
                if (divide) {
                    x[3] = _mm_div_ss(x[0], x[2]);
                    flags.scalar_compare(x[0], x[3], false);
                    if (flags.cf || flags.zf) x[0] = nonzero(x[2]) ? _mm_div_ss(x[0], x[2]) : x[6];
                }
                gp[ecx] = flags.plus(gp[ecx], 0x180, 4);
                gp[esi] = flags.increment(gp[esi], 4, true);
                x[0] = _mm_add_ss(x[0], x[1]);
                spill(0x1e1bfcu, 0x2c, x[0]);
            } while (!flags.zf);
        }
        flags.minus(gp[ebx], gp[edi], 4);
        if (less()) {
            reached(body_tail);
            gp[edx] = slot(0x1e1c0cu, 0x18);
            gp[eax] = load(0x1e1c10u, gp[edx] + 0x70);
            gp[edx] = gp[eax] + 0x40 + 0x60 * gp[ebx];
            gp[edi] = flags.minus(gp[edi], gp[ebx], 4);
            do {
                gp[eax] = load(0x1e1c20u, gp[edx]);
                gp[ecx] = load(0x1e1c22u, gp[eax] + 0x3c);
                x[2] = scalar(0x1e1c25u, gp[ecx] + 0x2c);
                x[0] = scalar(0x1e1c2au, 0x46a0d0u);
                if (!capped(x[2], x[0], x[1])) {
                    x[1] = x[2];
                    x[0] = nonzero(x[1]) ? _mm_div_ss(x[0], x[1]) : x[6];
                }
                x[0] = _mm_add_ss(x[0], scalar(0x1e1c5cu, gp[esp] + 0x2c));
                gp[edx] = flags.plus(gp[edx], 0x60, 4);
                gp[edi] = flags.increment(gp[edi], 4, true);
                spill(0x1e1c66u, 0x2c, x[0]);
            } while (!flags.zf);
        }
    }

    // 1E1F00 and 1E2420 both scan the contact table, once for the
    // requested peer and once for the overall maximum as well. PCs differ
    // even between adjacent lanes. The remainder reloads the owner once.
    struct Lane {
        Word index, impulse, body, info, inverse, reload, peak, owner, match, best;
    };
    static constexpr Lane for_peer[]{
        {0x1e1f00, 0x1e1f03, 0x1e1f0e, 0x1e1f12, 0x1e1f15, 0x1e1f34, 0, 0x1e1f4e, 0x1e1f52, 0x1e1f64},
        {0x1e1f6b, 0x1e1f6e, 0x1e1f79, 0x1e1f7d, 0x1e1f80, 0x1e1f9f, 0, 0x1e1fb9, 0x1e1fbd, 0x1e1fd2},
        {0x1e1fd9, 0x1e1fdd, 0x1e1fe8, 0x1e1fec, 0x1e1fef, 0x1e200e, 0, 0x1e2028, 0x1e202c, 0x1e2041},
        {0x1e2048, 0x1e204f, 0x1e205d, 0x1e2061, 0x1e2064, 0x1e2083, 0, 0x1e209d, 0x1e20a1, 0x1e20b6},
        {0x1e2100, 0x1e2103, 0x1e210e, 0x1e2112, 0x1e2115, 0x1e2134, 0, 0, 0x1e214e, 0x1e2160},
    };
    static constexpr Lane overall[]{
        {0x1e2420, 0x1e2423, 0x1e242e, 0x1e2432, 0x1e2435, 0x1e2454, 0x1e247b, 0x1e2482, 0x1e2486, 0x1e2490},
        {0x1e2497, 0x1e249a, 0x1e24a5, 0x1e24a9, 0x1e24ac, 0x1e24cb, 0x1e24f5, 0x1e24fc, 0x1e2500, 0x1e250d},
        {0x1e2514, 0x1e2518, 0x1e2523, 0x1e2527, 0x1e252a, 0x1e2549, 0x1e2570, 0x1e2577, 0x1e257b, 0x1e2585},
        {0x1e258c, 0x1e2593, 0x1e25a1, 0x1e25a5, 0x1e25a8, 0x1e25c7, 0x1e25f1, 0x1e25f8, 0x1e25fc, 0x1e2609},
        {0x1e2660, 0x1e2663, 0x1e266e, 0x1e2672, 0x1e2675, 0x1e2694, 0x1e26bb, 0, 0x1e26c2, 0x1e26cc},
    };

    template <bool rank> void scan_lane(unsigned lane, Word at, Word index) {
        const auto &pc = rank ? overall[lane] : for_peer[lane];
        auto &x = s.xmm;
        const Word part = signed_byte(read(pc.index, at, 1));
        x[2] = scalar(pc.impulse, at - 0xd);
        gp[eax] = load(pc.body, gp[esi] + 0x40 + part * 0x60);
        gp[edx] = load(pc.info, gp[eax] + 0x3c);
        const auto inverse = gp[edx] + 0x2c;
        x[1] = scalar(pc.inverse, inverse);
        if (capped(x[1], x[4], x[0]))
            x[0] = x[4];
        else {
            x[1] = scalar(pc.reload, inverse);
            x[0] = nonzero(x[1]) ? _mm_div_ss(x[4], x[1]) : x[6];
        }
        if constexpr (rank) {
            x[0] = _mm_mul_ss(_mm_mul_ss(x[0], x[3]), x[2]);
            flags.scalar_compare(x[0], x[5], false);
            if (!flags.cf && !flags.zf) {
                save(pc.peak, 0x18, index);
                x[5] = x[0];
            }
        }
        Word requested = gp[ebp];
        if (pc.owner) {
            const auto reg = (rank ? lane == 1 || lane == 3 : lane == 2) ? edx : eax;
            gp[reg] = requested = slot(pc.owner, rank ? 0x20 : 0x18);
        }
        flags.minus(load(pc.match, at - 0x2d), requested, 4);
        if constexpr (!rank) x[0] = _mm_mul_ss(_mm_mul_ss(x[0], x[7]), x[2]);
        if (flags.zf) {
            auto &best = x[rank ? 7 : 5];
            flags.scalar_compare(x[0], best, false);
            if (!flags.cf && !flags.zf) {
                if constexpr (!rank) {
                    if (lane && lane < 4) gp[lane == 2 ? eax : edx] = index;
                } else if (lane == 1 || lane == 3)
                    gp[eax] = index;
                save(pc.best, 0x14, index);
                best = x[0];
            }
        }
    }

    template <bool rank> void strongest(Word count) {
        gp[edi] = 0;
        flags.minus(count, 4, 4);
        save(rank ? 0x1e23ec : 0x1e1ed2, 0x34, count);
        if (!less()) {
            reached(rank ? rank_quad : scan_quad);
            gp[eax] = slot(rank ? 0x1e23f6 : 0x1e1edc, 0x1c);
            gp[ecx] = load(rank ? 0x1e23fa : 0x1e1ee0, gp[eax] + 0x88);
            if constexpr (!rank) gp[ebp] = slot(0x1e1ee6, 0x34) - 3;
            gp[esi] = load(rank ? 0x1e2400 : 0x1e1eea, gp[eax] + 0x70);
            if constexpr (rank) {
                s.xmm[3] = _mm_div_ss(s.xmm[4], scalar(0x1e2406, gp[esp] + 0x30));
                gp[ebp] = 2;
            }
            gp[ebx] = gp[ecx] + 0x45;
            gp[ecx] += 0x8d;
            do {
                scan_lane<rank>(0, gp[ebx], gp[edi]);
                scan_lane<rank>(1, gp[ecx], gp[edi] + 1);
                scan_lane<rank>(2, gp[ecx] + 0x48, gp[edi] + 2);
                scan_lane<rank>(3, gp[ecx] + 0x90, gp[edi] + 3);
                if constexpr (rank) {
                    gp[eax] = slot(0x1e2610, 0x34) - 3;
                    gp[ebp] += 4;
                }
                gp[edi] += 4;
                gp[ebx] += 0x120;
                gp[ecx] += 0x120;
                flags.minus(gp[edi], gp[rank ? eax : ebp], 4);
            } while (less());
        }
        flags.minus(gp[edi], slot(rank ? 0x1e2631 : 0x1e20d4, 0x34), 4);
        if (less()) {
            reached(rank ? rank_tail : scan_tail);
            gp[eax] = slot(rank ? 0x1e263b : 0x1e20de, 0x1c);
            gp[edx] = load(rank ? 0x1e263f : 0x1e20e2, gp[eax] + 0x88);
            gp[esi] = load(rank ? 0x1e2645 : 0x1e20e8, gp[eax] + 0x70);
            gp[ebp] = slot(rank ? 0x1e2648 : 0x1e20eb, rank ? 0x20 : 0x18);
            gp[ebx] = slot(rank ? 0x1e264c : 0x1e20ef, 0x34);
            if constexpr (rank) s.xmm[3] = _mm_div_ss(s.xmm[4], scalar(0x1e2656, gp[esp] + 0x30));
            gp[ecx] = gp[edx] + 0x45 + gp[edi] * 0x48;
            do {
                scan_lane<rank>(4, gp[ecx], gp[edi]);
                ++gp[edi];
                gp[ecx] += 0x48;
                flags.minus(gp[edi], gp[ebx], 4);
            } while (less());
        }
    }

    void queue_peer() {
        reached(queue_other);
        auto &x = s.xmm;
        x[1] = scalar(0x1e1e90, gp[esp] + 0x24);
        x[5] = scalar(0x1e1e96, 0x44aac8);
        gp[edx] = gp[ebp];
        spill(0x1e1ea0, 0x3c, x[1]);
        save(0x1e1ea6, 0x14, ~0u);
        child(0x1e1eae, 0x1e1eb3, 0x1d80a0);
        if (low_byte(gp[eax])) {
            x[1] = _mm_add_ss(x[1], scalar(0x1e1eb7, gp[ebp] + 0x14));
            x[3] = _mm_add_ss(x[3], scalar(0x1e1ebc, gp[ebp] + 0x14));
            spill(0x1e1ec1, 0x3c, x[1]);
        }
        gp[eax] = load(0x1e1ec7, gp[ebp] + 0x8c);
        strongest<false>(gp[eax]);
        gp[ecx] = slot(0x1e216f, 0x4c);
        gp[edx] = slot(0x1e2173, 0x14);
        gp[esi] = slot(0x1e2177, 0x1c);
        gp[esi] = load(0x1e217b, gp[esi] + 0x88);
        gp[eax] = flags.product(gp[ecx], 0x2c);
        gp[edx] = gp[esi] + 0x1c + gp[edx] * 0x48;
        gp[edi] = load(0x1e218d, gp[edx]);
        x[0] = scalar(0x1e218f, gp[esp] + 0x3c);
        gp[ebp] = slot(0x1e2195, 0x1c);
        gp[esi] = gp[esp] + 0x6c + gp[eax];
        store(0x1e219d, gp[esi], 4, gp[edi]);
        gp[edi] = load(0x1e219f, gp[edx] + 4);
        gp[edx] = load(0x1e21a2, gp[edx] + 8);
        store(0x1e21a5, gp[esi] + 4, 4, gp[edi]);
        store(0x1e21a8, gp[esi] + 8, 4, gp[edx]);
        gp[edx] = slot(0x1e21ab, 0x18);
        gp[esi] = load(0x1e21af, 0x474d04);
        gp[edi] = load(0x1e21b5, gp[esi]);
        save(0x1e21b7, 0x78 + gp[eax], gp[edx]);
        gp[edx] = gp[esp] + 0x80 + gp[eax];
        store(0x1e21c2, gp[edx], 4, gp[edi]);
        gp[edi] = load(0x1e21c4, gp[esi] + 4);
        gp[esi] = load(0x1e21c7, gp[esi] + 8);
        store(0x1e21ca, gp[edx] + 4, 4, gp[edi]);
        store(0x1e21cd, gp[edx] + 8, 4, gp[esi]);
        gp[edx] = slot(0x1e21d0, 0x40);
        gp[ecx] = flags.increment(gp[ecx], 4, false);
        spill(0x1e21d5, 0x7c + gp[eax], x[6]);
        save(0x1e21db, 0x8c + gp[eax], gp[edx]);
        spill(0x1e21e2, 0x90 + gp[eax], x[3]);
        spill(0x1e21eb, 0x94 + gp[eax], x[0]);
        save(0x1e21f4, 0x4c, gp[ecx]);
    }
    void consider_peer() {
        set_low_byte(gp[eax], read(0x1e1e57, gp[esp] + 0x13, 1));
        flags.logic(low_byte(gp[eax]), 1);
        if (flags.zf) return;
        set_low_byte(gp[eax], read(0x1e1e63, gp[esp] + 0x2f, 1));
        flags.logic(low_byte(gp[eax]), 1);
        if (flags.zf) return;
        flags.minus(gp[edi], ~0u, 4);
        if (flags.zf) return;
        flags.scalar_compare(s.xmm[3], scalar(0x1e1e78, 0x46a180), false);
        if (flags.cf) return;
        flags.minus(slot(0x1e1e85, 0x4c), 16, 4);
        if (flags.cf) queue_peer();
    }

    // Resolve the other body only after computing the impulse. A vtable
    // callback can change both globals and scratch state. Reload its spills.
    bool fixed() {
        if (!gp[ecx]) {
            reached(no_peer);
            return false;
        }
        gp[eax] = signed_byte(read(0x1e1d67, gp[esi] + 0x46, 1));
        gp[edx] = gp[eax] * 3;
        gp[eax] = load(0x1e1d6e, gp[ecx] + 0x70);
        gp[edx] = flags.shift(gp[edx], 5, 4);
        gp[eax] = load(0x1e1d74, gp[eax] + gp[edx] + 0x40);
        set_low_byte(gp[ecx], read(0x1e1d78, gp[eax] + 0x40, 1));
        flags.logic(low_byte(gp[ecx]), 1);
        if (!flags.zf) {
            reached(fixed_peer);
            return true;
        }
        reached(query_peer);
        gp[eax] = load(0x1e1d7f, gp[eax] + 0x3c);
        gp[edx] = load(0x1e1d82, gp[eax]);
        gp[ecx] = gp[eax];
        const auto target = load(0x1e1d86, gp[edx] + 0x18);
        child(0x1e1d86, 0x1e1d89, target);
        flags.minus(gp[eax], 6, 4);
        s.xmm[6] = _mm_setzero_ps();
        s.xmm[4] = scalar(0x1e1d8f, 0x46a0d0);
        s.xmm[7] = scalar(0x1e1d97, gp[esp] + 0x58);
        s.xmm[3] = scalar(0x1e1d9d, gp[esp] + 0x5c);
        return flags.zf;
    }
    void select_peer() {
        auto &x = s.xmm;
        if (gp[edi] != ~0u) {
            gp[ecx] = load(0x1e1dca, 0x4ecbd0);
            gp[edx] = load(0x1e1dd0, gp[ecx] + 0x44);
            gp[eax] = load(0x1e1ddd, gp[edx] + 8 + (gp[edi] & 0xffff) * 12);
            gp[ecx] = load(0x1e1de1, gp[eax]);
            gp[edx] = load(0x1e1de3, 0x4f0414);
            gp[ecx] = (gp[ecx] & 0xffff) * 16;
            gp[eax] = load(0x1e1df2, gp[edx] + 8 + gp[ecx]);
            set_low_byte(gp[ebx], (~read(0x1e1df6, gp[eax] + 2, 1) >> 5) & 1);
        }
        set_low_byte(gp[eax], read(0x1e1e01, gp[esp] + 0x13, 1));
        if (low_byte(gp[eax]) || !low_byte(gp[ebx])) return;
        if (slot(0x1e1e0d, 0x20) != ~0u) {
            flags.scalar_compare(x[3], scalar(0x1e1e14, gp[esp] + 0x28), false);
            if (flags.cf || flags.zf) return;
        }
        reached(best_peer);
        spill(0x1e1e1b, 0x28, x[3]);
        save(0x1e1e21, 0x20, gp[edi]);
    }
    void breakable() {
        flags.logic(read(0x1e1e25, gp[esi] + 0x44, 1) & 8, 1);
        if (flags.zf) return;
        flags.minus(slot(0x1e1e2b, 0x38), 16, 4);
        if (!flags.cf) return;
        gp[esi] = slot(0x1e1e32, 0x38);
        gp[eax] = load(0x1e1e36, gp[ebp] + 8);
        gp[esi] = flags.product(gp[esi], 0x94);
        gp[ecx] = slot(0x1e1e3f, 0x50);
        gp[esi] += gp[esp] + 0x32c;
        child(0x1e1e4a, 0x1e1e4f, 0x1e2800);
        flags.logic(low_byte(gp[eax]), 1);
        if (!flags.zf) {
            reached(queue_breakable);
            const auto count = slot(0x1e1e53, 0x38);
            save(0x1e1e53, 0x38, flags.increment(count, 4, false));
        }
    }

    void collect() {
        auto &x = s.xmm;
        x[7] = _mm_div_ss(x[4], scalar(0x1e1ca8, gp[esp] + 0x30));
        spill(0x1e1cae, 0x58, x[7]);
        do {
            const Word index = slot(0x1e1cc0, 0x50);
            gp[edx] = load(0x1e1cc4, gp[ebp] + 0x88);
            gp[esi] = gp[edx] + index * 0x48;
            gp[eax] = load(0x1e1ccd, gp[esi] + 0x14);
            gp[edi] = load(0x1e1cd4, gp[esi] + 0x18);
            save(0x1e1cdb, 0x18, gp[edi]);
            if (gp[eax] == ~0u)
                gp[ecx] = 0;
            else {
                gp[ecx] = (gp[eax] & 0xffff) * 0xa0;
                gp[eax] = load(0x1e1ce9, 0x52be5c);
                gp[edx] = load(0x1e1cee, gp[eax] + 0x44);
                gp[ecx] += gp[edx];
            }
            const auto part = signed_byte(read(0x1e1cfa, gp[esi] + 0x45, 1));
            x[2] = scalar(0x1e1cfe, gp[esi] + 0x38);
            gp[eax] = load(0x1e1d06, gp[ebp] + 0x70);
            gp[eax] = load(0x1e1d0c, gp[eax] + 0x40 + part * 0x60);
            gp[edx] = load(0x1e1d10, gp[eax] + 0x3c);
            x[1] = scalar(0x1e1d13, gp[edx] + 0x2c);
            x[3] = weight(x[4], x[1], x[0], 0x1e1d32, gp[edx] + 0x2c);
            x[3] = _mm_mul_ss(x[3], x[7]);
            store(0x1e1d52, gp[esp] + 0x13, 1, !gp[ecx]);
            flags.logic(gp[ecx], 4);
            x[3] = _mm_mul_ss(x[3], x[2]);
            spill(0x1e1d5d, 0x5c, x[3]);
            set_low_byte(gp[ebx], 1);
            const bool stationary = fixed();
            if (stationary)
                store(0x1e1da5, gp[esp] + 0x13, 1, 1);
            else
                set_low_byte(gp[eax], read(0x1e1dac, gp[esp] + 0x13, 1));
            if (stationary || low_byte(gp[eax])) {
                x[0] = scalar(0x1e1db4, gp[esp] + 0x24);
                flags.scalar_compare(x[0], x[3], false);
                if (flags.cf || flags.zf) spill(0x1e1dbf, 0x24, x[3]);
            }
            select_peer();
            breakable();
            consider_peer();
            gp[eax] = slot(0x1e21f8, 0x50);
            gp[ecx] = load(0x1e21fc, gp[ebp] + 0x8c);
            gp[eax] = flags.increment(gp[eax], 4, false);
            flags.minus(gp[eax], gp[ecx], 4);
            save(0x1e2205, 0x50, gp[eax]);
        } while (less());
    }

    // Compare the strongest dynamic peer's velocity against the original
    // cluster. Both elapsed-time tests use the title's FISTP rounding mode.
    void compare_velocity() {
        if (gp[eax] == ~0u) return;
        gp[ecx] = load(0x1e2222, 0x4ecbd0);
        gp[edx] = load(0x1e2228, gp[ecx] + 0x44);
        gp[eax] = load(0x1e2233, gp[edx] + 8 + (gp[eax] & 0xffff) * 12);
        gp[eax] = load(0x1e2237, gp[eax] + 0xb4);
        if (gp[eax] == ~0u) return;
        reached(compare_peer);
        auto &x = s.xmm;
        gp[ecx] = load(0x1e2246, 0x52be5c);
        gp[ebp] = load(0x1e224c, gp[ecx] + 0x44);
        gp[eax] = (gp[eax] & 0xffff) * 0xa0;
        gp[ecx] = load(0x1e225a, gp[eax] + gp[ebp] + 0x70);
        extend(0x1e225e, gp[ecx] + 0x14);
        gp[eax] = flags.plus(gp[eax], gp[ebp], 4);
        extend(0x1e2263, gp[ecx] + 0x10);
        gp[ecx] = flags.plus(gp[ecx], 0xc, 4);
        extend(0x1e2269, gp[ecx]);
        gp[edx] = signed_short(read(0x1e226b, gp[esi] + 2, 2));
        this->at(0x1e226f);
        s.fp.push(s.fp.st(1));
        gp[ecx] = load(0x1e2271, gp[esi] + 8);
        s.fp.st(0) = physics_step_detail::mul(s.fp.st(0), s.fp.st(2));
        x[0] = _mm_cvtsi32_ss(x[0], std::bit_cast<std::int32_t>(gp[edx]));
        this->at(0x1e227a);
        s.fp.push(s.fp.st(3));
        x[0] = _mm_mul_ss(x[0], scalar(0x1e227c, 0x46a238));
        s.fp.st(0) = physics_step_detail::mul(s.fp.st(0), s.fp.st(4));
        spill(0x1e2286, 0x40, x[0]);
        accumulate();
        square(1, 0x1e228e);
        magnitude(0x1e229c, 0x3c);
        round_time(0x1e22a0, 0x40, 0x1e22a4, 0x58);
        gp[edi] = load(0x1e22a8, gp[eax] + 0x10);
        gp[edx] = slot(0x1e22ab, 0x58);
        gp[ecx] = flags.minus(gp[ecx], gp[edi], 4);
        flags.minus(gp[ecx], gp[edx], 4);
        if (less()) {
            x[0] = scalar(0x1e22b5, gp[eax] + 0x14);
            x[0] = _mm_add_ss(x[0], scalar(0x1e22ba, gp[esp] + 0x3c));
        } else
            x[0] = scalar(0x1e22c2, gp[esp] + 0x3c);
        flags.scalar_compare(x[0], scalar(0x1e22c8, gp[esp] + 0x48), false);
        if (flags.cf || flags.zf) return;
        reached(transfer);
        gp[edx] = load(0x1e22cf, gp[eax] + 8);
        gp[ecx] = gp[esp] + 0x60;
        push(0x1e22d6, gp[ecx]);
        push(0x1e22d7, gp[edx]);
        child(0x1e22d8, 0x1e22dd, 0xd8c20);
        gp[eax] = slot(0x1e22dd, 0x44);
        gp[ecx] = slot(0x1e22e1, 0x60);
        gp[edx] = slot(0x1e22e5, 0x64);
        x[4] = scalar(0x1e22e9, 0x46a0d0);
        x[6] = _mm_setzero_ps();
        store(0x1e22f4, gp[eax] + 0xc4, 4, gp[ecx]);
        gp[ecx] = (gp[ecx] & 0xffff0000u) | read(0x1e22fa, gp[esp] + 0x68, 2);
        store(0x1e22ff, gp[eax] + 0xc8, 4, gp[edx]);
        store(0x1e2305, gp[eax] + 0xc2, 2, gp[ecx]);
    }
    void notify() {
        auto &x = s.xmm;
        gp[edx] = slot(0x1e2332, 0x44);
        set_low_byte(gp[eax], flags.right(read(0x1e2336, gp[edx] + 0x10a, 1), 2, 1, false));
        flags.logic(low_byte(gp[eax]) & 1, 1);
        if (!flags.zf) return;
        gp[ecx] = slot(0x1e2347, 0x54);
        gp[eax] = load(0x1e234b, gp[ecx] + 0x38);
        flags.minus(gp[eax], ~0u, 4);
        if (flags.zf) return;
        gp[edx] = load(0x1e2357, 0x4f0414);
        gp[eax] = load(0x1e2365, gp[edx] + 8 + (gp[eax] & 0xffff) * 16);
        gp[ecx] = load(0x1e2369, gp[eax] + 0x60);
        flags.logic(gp[ecx], 4);
        if (flags.zf || less()) return;
        x[0] = scalar(0x1e2374, 0x44aac8);
        gp[ecx] = signed_short(read(0x1e237c, gp[esi] + 2, 2));
        gp[eax] = flags.logic(~0u, 4);
        x[7] = x[5] = x[0];
        x[0] = _mm_cvtsi32_ss(x[0], std::bit_cast<std::int32_t>(gp[ecx]));
        x[0] = _mm_mul_ss(x[0], scalar(0x1e238d, 0x46a238));
        save(0x1e2395, 0x14, gp[eax]);
        save(0x1e2399, 0x18, gp[eax]);
        gp[eax] = load(0x1e239d, gp[esi] + 8);
        spill(0x1e23a0, 0x54, x[0]);
        round_time(0x1e23a6, 0x54, 0x1e23aa, 0x40);
        gp[ecx] = slot(0x1e23ae, 0x1c);
        gp[esi] = load(0x1e23b2, gp[ecx] + 0x10);
        gp[edx] = slot(0x1e23b5, 0x40);
        gp[eax] = flags.minus(gp[eax], gp[esi], 4);
        flags.minus(gp[eax], gp[edx], 4);
        if (less()) {
            reached(update_peak);
            x[0] = scalar(0x1e23bf, gp[esp] + 0x24);
            x[0] = _mm_add_ss(x[0], scalar(0x1e23c5, gp[ecx] + 0x14));
            spill(0x1e23ca, 0x24, x[0]);
            x[0] = scalar(0x1e23d0, gp[esp] + 0x28);
            x[0] = _mm_add_ss(x[0], scalar(0x1e23d6, gp[ecx] + 0x14));
            spill(0x1e23db, 0x28, x[0]);
        }
        gp[ecx] = load(0x1e23e1, gp[ecx] + 0x8c);
        strongest<true>(gp[ecx]);
        gp[ebx] = slot(0x1e26db, 0x20);
        flags.minus(gp[ebx], ~0u, 4);
        if (!flags.zf) {
            flags.minus(slot(0x1e26e4, 0x14), ~0u, 4);
            if (flags.zf) return;
        }
        gp[ecx] = slot(0x1e26ef, 0x18);
        flags.minus(gp[ecx], ~0u, 4);
        if (flags.zf) return;
        flags.minus(gp[ebx], ~0u, 4);
        gp[edi] = slot(0x1e26fb, 0x1c);
        gp[eax] = load(0x1e26ff, gp[edi] + 0x88);
        gp[esi] = slot(0x1e2705, 0x48);
        gp[edx] = gp[eax] + 0x1c + gp[ecx] * 0x48;
        gp[eax] = load(0x1e2710, gp[edx]);
        gp[ecx] = load(0x1e2712, gp[edx] + 4);
        gp[edx] = load(0x1e2715, gp[edx] + 8);
        save(0x1e2718, 0x60, gp[eax]);
        save(0x1e271c, 0x64, gp[ecx]);
        save(0x1e2720, 0x68, gp[edx]);
        if (!flags.zf) {
            reached(notify_peer);
            gp[eax] = load(0x1e2726, gp[edi] + 8);
            x[0] = scalar(0x1e2729, gp[esp] + 0x24);
            x[1] = scalar(0x1e272f, gp[esp] + 0x28);
            push(0x1e2735, gp[esi]);
            push(0x1e2736, gp[eax]);
            gp[eax] = slot(0x1e2737, 0x1c);
            gp[ecx] = gp[ebx];
            save(0x1e273d, 0x5c, gp[eax]);
            child(0x1e2741, 0x1e2746, 0x1e2980);
            flags.logic(low_byte(gp[eax]), 1);
            store(0x1e2748, gp[esp] + 0x44, 1, 1);
        }
        if (flags.zf) store(0x1e274f, gp[esp] + 0x44, 1, 0);
        reached(notify_owner);
        gp[ecx] = slot(0x1e2754, 0x44);
        gp[eax] = load(0x1e2758, gp[edi] + 8);
        x[0] = scalar(0x1e275b, gp[esp] + 0x28);
        x[1] = scalar(0x1e2761, gp[esp] + 0x24);
        push(0x1e2767, gp[ebx]);
        push(0x1e2768, gp[ecx]);
        push(0x1e2769, gp[esi]);
        gp[edx] = gp[esp] + 0x6c;
        push(0x1e276e, gp[edx]);
        child(0x1e276f, 0x1e2774, 0x1e2c90);
    }

    void flush() {
        gp[edi] = slot(0x1e2774, 0x38);
        flags.logic(gp[edi], 4);
        gp[ebp] = pop(0x1e277a);
        if (!flags.zf && !less()) {
            reached(flush_breakable);
            gp[esi] = gp[esp] + 0x328;
            do {
                gp[eax] = load(0x1e2790, gp[esi] + 0x90);
                gp[ecx] = load(0x1e2796, gp[esi] + 0x8c);
                push(0x1e279c, gp[eax]);
                gp[eax] = load(0x1e279d, gp[esi] + 0x88);
                push(0x1e27a3, gp[esi]);
                push(0x1e27a4, gp[ecx]);
                child(0x1e27a5, 0x1e27aa, 0x186ed0);
                gp[esi] = flags.plus(gp[esi], 0x94, 4);
                gp[edi] = flags.increment(gp[edi], 4, true);
            } while (!flags.zf);
        }
        gp[edi] = slot(0x1e27b3, 0x48);
        flags.logic(gp[edi], 4);
        if (!flags.zf && !less()) {
            reached(flush_other);
            gp[esi] = gp[esp] + 0x8c;
            do {
                gp[edx] = load(0x1e27c2, gp[esi] - 0x14);
                gp[eax] = load(0x1e27c5, gp[esi] - 0x18);
                gp[ecx] = load(0x1e27c8, gp[esi] - 4);
                s.xmm[0] = scalar(0x1e27cb, gp[esi] + 4);
                s.xmm[1] = scalar(0x1e27d0, gp[esi]);
                push(0x1e27d4, gp[edx]);
                push(0x1e27d5, gp[eax]);
                child(0x1e27d6, 0x1e27db, 0x1e2980);
                gp[esi] = flags.plus(gp[esi], 0x2c, 4);
                gp[edi] = flags.increment(gp[edi], 4, true);
            } while (!flags.zf);
        }
    }

    void contacts() {
        reached(enabled);
        push(0x1e1a0b, 0x1e27f0);
        push(0x1e1a10, 16);
        push(0x1e1a12, 0x94);
        gp[eax] = gp[esp] + 0x334;
        push(0x1e1a1e, gp[eax]);
        child(0x1e1a1f, 0x1e1a24, 0x20650);
        gp[edx] = load(0x1e1a24, 0x4ecbd0);
        gp[ecx] = (gp[edi] & 0xffff) * 3;
        gp[eax] = load(0x1e1a34, gp[edx] + 0x44);
        gp[eax] = load(0x1e1a37, gp[eax] + gp[ecx] * 4 + 8);
        gp[ecx] = load(0x1e1a3b, gp[eax]);
        save(0x1e1a3d, 0x40, gp[eax]);
        gp[eax] = load(0x1e1a41, gp[esi] + 0x70);
        extend(0x1e1a44, gp[eax] + 0x14);
        gp[eax] = flags.plus(gp[eax], 0xc, 4);
        extend(0x1e1a4a, gp[eax] + 4);
        gp[edx] = load(0x1e1a4d, 0x4f0414);
        extend(0x1e1a53, gp[eax]);
        auto &x = s.xmm;
        x[6] = _mm_setzero_ps();
        square(0, 0x1e1a58);
        gp[ecx] = (gp[ecx] & 0xffff) * 16;
        this->at(0x1e1a65);
        s.fp.push(s.fp.st(2));
        gp[ecx] = load(0x1e1a67, gp[ecx] + gp[edx] + 8);
        s.fp.st(0) = physics_step_detail::mul(s.fp.st(0), s.fp.st(3));
        const auto type = read(0x1e1a6d, gp[ecx] + 2, 1);
        accumulate();
        set_low_byte(gp[eax], flags.logic((~type >> 5) & 1, 1));
        square(3, 0x1e1a79);
        gp[edx] = gp[esi];
        save(0x1e1a7f, 0x34, gp[ebx]);
        save(0x1e1a83, 0x48, gp[ebx]);
        save(0x1e1a87, 0x50, gp[ecx]);
        accumulate();
        store(0x1e1a8d, gp[esp] + 0x2b, 1, low_byte(gp[eax]));
        spill(0x1e1a91, 0x2c, x[6]);
        s.fp.st(3) = physics_solver_detail::root(s.fp.st(0));
        s.fp.pop();
        s.fp.pop();
        s.fp.pop();
        save(0x1e1a9f, 0x44, std::bit_cast<Word>(physics_step_detail::spill(s.fp.st(0))));
        s.fp.pop();
        child(0x1e1aa3, 0x1e1aa8, 0x1d80a0);
        if (low_byte(gp[eax])) {
            reached(recent);
            x[0] = scalar(0x1e1aac, gp[esi] + 0x14);
            x[0] = _mm_add_ss(x[0], scalar(0x1e1ab1, gp[esp] + 0x44));
            spill(0x1e1ab7, 0x44, x[0]);
        }
        sum_weights();
        x[4] = scalar(0x1e1c6e, 0x46a0d0);
        push(0x1e1c76, gp[ebp]);
        gp[ebp] = slot(0x1e1c77, 0x1c);
        gp[eax] = load(0x1e1c7b, gp[ebp] + 0x8c);
        flags.logic(gp[eax], 4);
        spill(0x1e1c83, 0x24, x[6]);
        spill(0x1e1c89, 0x28, x[6]);
        save(0x1e1c8f, 0x20, ~0u);
        save(0x1e1c97, 0x50, 0);
        if (!flags.zf && !less()) {
            collect();
            gp[eax] = slot(0x1e220f, 0x20);
            flags.minus(gp[eax], ~0u, 4);
            gp[esi] = load(0x1e2216, 0x51df54);
            compare_velocity();
            x[0] = scalar(0x1e230c, gp[esp] + 0x24);
            flags.scalar_compare(x[0], scalar(0x1e2312, 0x46a180), false);
            if (flags.cf) {
                x[0] = scalar(0x1e231b, gp[esp] + 0x28);
                flags.scalar_compare(x[0], x[6], false);
                if (flags.cf) return flush();
            }
        } else
            gp[esi] = load(0x1e232c, 0x51df54);
        notify();
        flush();
    }

    bool admitted_owner() {
        if (!gp[eax]) {
            reached(inactive);
            return false;
        }
        child(0x1e19b2, 0x1e19b7, 0x1d9ec0);
        flags.logic(low_byte(gp[eax]), 1);
        if (flags.zf) {
            reached(disabled);
            return false;
        }
        child(0x1e19bf, 0x1e19c4, 0x1ce4d0);
        flags.logic(low_byte(gp[eax]), 1);
        if (!flags.zf) {
            reached(suppressed);
            return false;
        }
        return true;
    }
    bool exempt_owner() {
        gp[edi] = load(0x1e19cd, gp[esi] + 8);
        flags.minus(gp[edi], ~0u, 4);
        save(0x1e19d3, 0x3c, gp[edi]);
        if (flags.zf) return false;
        gp[edx] = load(0x1e19d9, 0x4ecbd0);
        gp[ecx] = (gp[edi] & 0xffff) * 3;
        gp[eax] = load(0x1e19e9, gp[edx] + 0x44);
        set_low_byte(gp[ecx], read(0x1e19ec, gp[eax] + 3 + gp[ecx] * 4, 1));
        gp[edx] = flags.shift(1, low_byte(gp[ecx]), 4);
        flags.logic(gp[edx] & 1, 1);
        if (flags.zf) return false;
        gp[eax] = gp[edi];
        child(0x1e19fe, 0x1e1a03, 0xe7e30);
        flags.logic(low_byte(gp[eax]), 1);
        return !flags.zf;
    }
    void run() {
        gp[esp] = flags.minus(gp[esp], 0xc5c, 4);
        gp[eax] = flags.logic(gp[eax] & 0xffff, 4);
        push(0x1e198b, gp[ebx]);
        push(0x1e198c, gp[esi]);
        gp[esi] = gp[eax] * 0xa0;
        gp[eax] = load(0x1e1990, 0x52be5c);
        gp[ecx] = load(0x1e1995, gp[eax] + 0x44);
        gp[eax] = load(0x1e199b, gp[esi] + gp[ecx] + 0x8c);
        gp[esi] += gp[ecx];
        gp[ebx] = 0;
        flags.minus(gp[eax], gp[ebx], 4);
        save(0x1e19a8, 0x14, gp[esi]);
        if (admitted_owner()) {
            push(0x1e19cc, gp[edi]);
            if (exempt_owner())
                reached(exempt);
            else
                contacts();
            gp[edi] = pop(0x1e27e1);
        }
        gp[esi] = pop(0x1e27e2);
        gp[ebx] = pop(0x1e27e3);
        gp[esp] = flags.plus(gp[esp], 0xc5c, 4);
        this->ret(0x1e27ea, 0);
        this->publish(0x1e27ea);
    }
};
} // namespace contact
} // namespace halo2::native_object_motion_tail
