#pragma once
#include "physics/runtime/native_tu15_update_service.hpp"

namespace halo2::native_update_common::actions {

template<Word Entry, class State, class Route>
struct CombatPriority : Service<Entry, State, Route> {
    using Base = Service<Entry, State, Route>;
    using Base::f; using Base::s; using Base::g; using Base::flags;
    using Base::call; using Base::pop; using Base::leave;

    static constexpr Word clock = 0x51df54, enabled = 0x47524c, players = 0x4f54f4;
    static constexpr Word active = 0x88, last_score = 0x98;

    // Preserve the direction flag and overlapping records. An observed
    // write can change the next word, so each transfer has its own read.
    void copy(Word site, Word offset, Word count) {
        g[edi] = g[eax] + offset;
        for (g[ecx] = count; g[ecx]; --g[ecx]) {
            f.store(site, g[edi], f.read(site, g[esi]));
            const Word step = (s.other_flags & 1024) ? -4u : 4u;
            g[esi] += step;
            g[edi] += step;
        }
    }

    void scale_time(Word rate, Word multiply, Word address) {
        auto &x = s.xmm;
        x[0] = _mm_cvtsi32_ss(x[0], std::bit_cast<std::int32_t>(rate));
        x[0] = mul_ss(x[0], f.scalar(multiply, address));
    }

    Word timed() {
        auto &x = s.xmm;
        g[edx] = f.read(0x1578a0, clock);
        f.push(0x1578a6, g[esi]);
        g[esi] = g[ecx];
        s.set(ecx, f.read(0x1578a9, g[eax]+0x1a, 2), 2, 0);
        flags.minus(std::uint16_t(g[ecx]), f.read(0x1578ad, g[esi]+2, 2), 2);
        if (!flags.zf && flags.sf == flags.of) {
            g[ecx] = signed_word(f.read(0x1578b3, g[eax]+0x7e, 2));
            scale_time(g[ecx], 0x1578bb, g[edx]+4);
            flags.scalar_compare(x[0], f.scalar(0x1578c0, g[esi]+4), false);
            if (!flags.cf && !flags.zf) return leave(0x157919, 4, esi);
        }
        g[ecx] = signed_word(f.read(0x1578c6, g[esi], 2));
        flags.minus(f.read(0x1578c9, enabled + 2*g[ecx], 2), 0, 2);
        if (!flags.zf) {
            f.push(0x1578d4, g[edi]);
            copy(0x1578dd, 0x18, 8);
            g[edx] = signed_word(f.read(0x1578df, g[edx]+2, 2));
            scale_time(g[edx], 0x1578e7, g[eax]+0x1c);
            g[ecx] = Word(_mm_cvttss_si32(x[0]));
            f.store(0x1578f0, g[eax]+0x7e, g[ecx], 2);
            s.set(ecx, f.read(0x1578f4, g[eax]+active, 1), 1, 0);
            f.store(0x1578fa, g[eax]+0x1c, fp::u(_mm_cvtss_f32(x[0])));
            x[0] = f.scalar(0x1578ff, g[eax]+0x24);
            x[0] = mul_ss(x[0], f.scalar(0x157904, g[esp]+12));
            s.set(ecx, flags.logic(std::uint8_t(g[ecx]) | 1, 1), 1, 0);
            f.store(0x15790d, g[eax]+0x24, fp::u(_mm_cvtss_f32(x[0])));
            f.store(0x157912, g[eax]+active, g[ecx], 1);
            g[edi] = pop(0x157918);
        }
        return leave(0x157919, 4, esi);
    }

    bool accept_elapsed() {
        auto &x = s.xmm;
        const Fields record(s.memory, g[eax], last_score+4);
        g[ecx] = signed_word(f.template field<2>(0x157d80, record, 0x82));
        x[1] = _mm_cvtsi32_ss(x[1], std::bit_cast<std::int32_t>(g[ecx]));
        x[0] = mul_ss(x[0], x[1]);
        x[1] = f.scalar(0x157d8f, g[esi]);
        flags.scalar_compare(x[1], x[0], false);
        x[1] = f.scalar(0x157d96, g[esp]+16);
        if (!flags.cf && !flags.zf) return true;
        flags.scalar_compare(x[1], _mm_set_ss(fp::f(f.field(0x157d9e,record,last_score))), false);
        if (!flags.cf && !flags.zf) return true;
        flags.scalar_compare(x[1], _mm_set_ss(fp::f(f.field(0x157da7,record,last_score))), false);
        if (flags.cf) return false;
        x[2] = f.scalar(0x157db0, g[esi]);
        flags.scalar_compare(x[2], x[0], false);
        return !flags.cf && !flags.zf;
    }

    Word elapsed() {
        auto &x = s.xmm;
        f.push(0x157d70, g[ecx]);
        f.push(0x157d71, g[ebx]);
        g[ebx] = f.read(0x157d72, clock);
        x[0] = f.scalar(0x157d78, g[ebx]+4);
        f.push(0x157d7d, g[esi]);
        g[esi] = g[ecx];
        if (accept_elapsed()) {
            g[edx] = g[eax]+0x50;
            f.push(0x157dbc, g[edi]);
            copy(0x157dc4, 0x50, 7);
            f.store(0x157dc6, g[eax]+last_score, fp::u(_mm_cvtss_f32(x[1])));
            g[ecx] = signed_word(f.read(0x157dce, g[ebx]+2, 2));
            scale_time(g[ecx], 0x157dd6, g[edx]);
            f.store(0x157dda, g[esp]+20, fp::u(_mm_cvtss_f32(x[0])));
            s.fp.push(fp::ext(fp::f(f.read(0x157de0, g[esp]+20))));
            f.store(0x157de4, g[esp]+12, physics_contact_runtime_detail::integer_spill(s.fp.st(0),s.fp.status));
            s.fp.pop();
            s.set(ecx, f.read(0x157de8, g[eax]+active, 1), 1, 0);
            s.set(edx, f.read(0x157dee, g[esp]+12, 2), 2, 0);
            s.set(ecx, flags.logic(std::uint8_t(g[ecx]) | 4, 1), 1, 0);
            f.store(0x157df6, g[eax]+0x82, g[edx], 2);
            f.store(0x157dfd, g[eax]+active, g[ecx], 1);
            g[edi] = pop(0x157e03);
        }
        return leave(0x157e04, 4, esi, ebx, ecx);
    }

    // Order of the three squared terms differs between candidates.
    // Preserve both sums, including the tie and unordered cases.
    bool nearer() {
        g[eax] = f.read(0x153e2f, players);
        g[ecx] = f.read(0x153e34, g[eax]+0x44);
        g[ebp] = flags.product(flags.logic(g[ebp]&0xffff,4),0x21c);
        g[eax] = f.read(0x153e43, g[ecx]+g[ebp]+0x2c);
        f.push(0x153e47, g[esi]);
        g[esi] = g[esp]+20;
        call(0x153e4c, 0xbbe00);
        g[eax] = f.read(0x153e51, g[edi]+4);
        g[esi] = g[esp]+32;
        call(0x153e58, 0xbbe00);
        g[eax] = f.read(0x153e5d, g[ebx]+4);
        g[esi] = g[esp]+8;
        call(0x153e64, 0xbbe00);
        const Fields points(s.memory, g[esp]+8, 36);
        auto &x = s.xmm;
        const auto coordinate = [&](Word site, Word offset) {
            return _mm_set_ss(fp::f(f.field(site, points, offset)));
        };
        x[4] = coordinate(0x153e69, 12);
        x[0] = coordinate(0x153e6f, 0);
        x[5] = coordinate(0x153e75, 16);
        x[3] = coordinate(0x153e7b, 24);
        x[1] = coordinate(0x153e81, 4);
        x[6] = coordinate(0x153e87, 20);
        x[2] = coordinate(0x153e8d, 8);
        x[0] = _mm_sub_ss(x[0], x[4]);
        x[1] = _mm_sub_ss(x[1], x[5]);
        x[3] = _mm_sub_ss(x[3], x[4]);
        x[4] = coordinate(0x153e9f, 28);
        x[2] = _mm_sub_ss(x[2], x[6]);
        x[4] = _mm_sub_ss(x[4], x[5]);
        x[5] = _mm_sub_ss(coordinate(0x153ead, 32), x[6]);
        x[6] = mul_ss(x[2], x[2]);
        x[2] = mul_ss(x[0], x[0]);
        x[0] = mul_ss(x[1], x[1]);
        x[6] = moves::add_ss(moves::add_ss(x[6], x[2]), x[0]);
        x[0] = mul_ss(x[5], x[5]);
        x[1] = mul_ss(x[4], x[4]);
        x[0] = moves::add_ss(x[0], x[1]);
        x[1] = mul_ss(x[3], x[3]);
        x[0] = moves::add_ss(x[0], x[1]);
        flags.scalar_compare(x[0], x[6], false);
        g[esi] = pop(0x153ef4);
        return !flags.cf && !flags.zf;
    }

    Word closest() {
        s.set(ecx, f.read(0x153e10, g[ebx], 2), 2, 0);
        s.set(edx, f.read(0x153e13, g[edi], 2), 2, 0);
        g[esp] = flags.minus(g[esp], 36, 4);
        s.set(eax, flags.logic(0,1), 1, 0);
        flags.minus(std::uint16_t(g[ecx]), std::uint16_t(g[edx]), 2);
        f.push(0x153e1e, g[ebp]);
        g[ebp] = f.read(0x153e1f, g[esp]+44);
        const bool tied = flags.zf;
        if (tied && !nearer()) {
            s.set(eax, flags.logic(0,1), 1, 0);
            g[ebp] = pop(0x153f0c);
            g[esp] = flags.plus(g[esp], 36, 4);
            return leave(0x153f10, 4);
        }
        if (tied || (!flags.zf && flags.sf == flags.of)) {
            g[edx] = f.read(0x153ef7, g[ebx]);
            f.store(0x153ef9, g[edi], g[edx]);
            g[ecx] = f.read(0x153efb, g[ebx]+4);
            s.set(eax, 1, 1, 0);
            f.store(0x153f00, g[edi]+4, g[ecx]);
        }
        g[ebp] = pop(0x153f03);
        g[esp] = flags.plus(g[esp], 36, 4);
        return leave(0x153f07, 4);
    }

    Word run() {
        if constexpr (Entry == 0x1578a0) return timed();
        else if constexpr (Entry == 0x157d70) return elapsed();
        else { static_assert(Entry == 0x153e10); return closest(); }
    }
};
} // namespace halo2::native_update_common::actions
