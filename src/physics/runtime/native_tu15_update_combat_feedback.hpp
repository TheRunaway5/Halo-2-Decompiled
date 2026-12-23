#pragma once
#include "physics/runtime/native_tu15_update_service.hpp"

namespace halo2::native_update_common::actions {

template<Word Entry, class State, class Route>
struct CombatFeedback : Service<Entry, State, Route> {
    using Base = Service<Entry, State, Route>;
    using Base::f; using Base::s; using Base::g; using Base::flags;
    using Base::call; using Base::pop; using Base::leave;

    using Base::tag;
    static_assert(Entry == 0x156840);
    static constexpr Word tags = 0x4f0414, responses = 0x51df5c, local_players = 0x4f54f0;
    static constexpr Word players = 0x4f54f4, headers = 0x4ecbd0, one = 0x46a0d0;
    static constexpr Word minimum = 0x46a12c, threshold = 0x46a0cc;
    static constexpr Word locals = 0x9c, arguments = 28;
    struct Axes { Word forward[3], up[3]; };
    static_assert(sizeof(Axes) == 24);
    decltype((s.xmm)) x = s.xmm;
    decltype((s.fp)) st = s.fp;

    bool above() const { return !flags.cf && !flags.zf; }
    __m128 component(const Fields &v, Word pc, Word offset) {
        return _mm_set_ss(fp::f(f.field(pc, v, offset)));
    }
    void load(Word pc, Word at) { st.push(fp::ext(fp::f(f.read(pc, at)))); }
    void spill(Word pc, Word at) {
        f.store(pc, at, native_tu15_x87::single_spill(st.st(0), st.status));
    }

    // A player may disappear during a feedback callback. Resolve its
    // current unit independently for the animation and direction passes.
    bool find_response() {
        g[ecx] = f.read(0x1568a3, players);
        g[edx] = f.read(0x1568a9, g[ecx]+0x44);
        g[eax] = flags.logic(g[eax] & 0xffff, 4);
        g[eax] = flags.product(g[eax], 0x21c);
        g[eax] = f.read(0x1568b7, g[eax]+g[edx]+0x2c);
        flags.minus(g[eax], none, 4);
        if (flags.zf) return false;
        g[ecx] = f.read(0x1568c4, headers);
        g[edx] = f.read(0x1568ca, g[ecx]+0x44);
        x[0] = _mm_setzero_ps();
        g[eax] = flags.logic(g[eax] & 0xffff, 4)*3;
        g[eax] = f.read(0x1568d8, g[edx]+g[eax]*4+8);
        x[1] = f.scalar(0x1568dc, g[eax]+0xf0);
        flags.scalar_compare(x[1], x[0], false);
        f.store(0x1568e7, g[esp]+0x44, g[eax]);
        s.set(edx, above() ? 1u : flags.logic(0, 1), 1, 0);

        g[esi] = f.read(0x1568f3, g[edi]+0x6c);
        g[ebx] = flags.logic(0, 4);
        flags.logic(g[esi], 4);
        if (flags.zf || flags.sf != flags.of) return false;
        g[eax] = f.read(0x156900, g[edi]+0x70);
        do {
            const bool active = flags.logic(g[edx] & 0xff, 1) != 0;
            flags.minus(f.read(active ? 0x156907 : 0x15690d, g[eax], 2), active, 2);
            if (!flags.zf) return true;
            g[ebx] = flags.increment(g[ebx], 4, false);
            g[eax] = flags.plus(g[eax], 0x4c, 4);
            flags.minus(g[ebx], g[esi], 4);
        } while (flags.sf != flags.of);
        return false;
    }

    void copy_response(Word sp) {
        flags.logic(g[edx] & 0xff, 1);
        x[3] = f.scalar(0x156946, one);
        x[1] = f.scalar(0x15694e, 0x456914);
        x[2] = f.scalar(0x156956, 0x456910);
        g[esi] = g[eax]+4;
        g[edi] = sp+0x24;
        for (g[ecx] = 8; g[ecx]; --g[ecx]) {
            f.store(0x15696a, g[edi], f.read(0x15696a, g[esi]));
            const Word step = (s.other_flags & 1024) ? -4u : 4u;
            g[esi] += step;
            g[edi] += step;
        }
        f.write_scalar(0x15696c, sp+0x34, x[3]);
        if (flags.zf) {
            f.write_scalar(0x156988, sp+0x38, x[3]);
            f.write_scalar(0x15698e, sp+0x3c, x[0]);
            f.write_scalar(0x156994, sp+0x40, x[0]);
        } else {
            f.write_scalar(0x156974, sp+0x38, x[0]);
            f.write_scalar(0x15697a, sp+0x3c, x[1]);
            f.write_scalar(0x156980, sp+0x40, x[2]);
        }
    }

    void timing(Word sp) {
        x[0] = f.scalar(0x15699a, sp+0x28);
        flags.scalar_compare(x[0], f.scalar(0x1569a0, threshold), false);
        if (above()) {
            g[eax] = f.read(0x1569a9, sp+0x44);
            flags.minus(f.read(0x1569ad, g[eax]+0x1fc, 2), none, 2);
            if (flags.zf) {
                g[eax] = 1;
                f.write_scalar(0x1569bc, sp+0x28, x[2]);
                f.write_scalar(0x1569c2, sp+0x30, x[1]);
                f.store(0x1569c8, sp+0x2c, g[eax], 2);
                return;
            }
        }
        flags.logic(g[edx] & 0xff, 1);
        x[0] = f.scalar(0x1569d1, 0x456918);
        if (flags.zf) f.write_scalar(0x1569eb, sp+0x28, x[0]);
        else {
            x[1] = f.scalar(0x1569db, 0x46a16c);
            f.write_scalar(0x1569e3, sp+0x28, x[1]);
        }
        f.write_scalar(0x1569f1, sp+0x30, x[0]);
        g[eax] = 1;
        f.store(0x1569fc, sp+0x2c, 0, 2);
    }

    void timed_response() {
        const Word sp = g[esp];
        x[2] = f.scalar(0x156920, g[eax]+8);
        x[1] = f.scalar(0x156925, minimum);
        flags.scalar_compare(x[2], x[1], false);
        if (!above()) return;
        x[2] = f.scalar(0x156936, g[eax]+0x10);
        flags.scalar_compare(x[2], x[1], false);
        if (!above()) return;
        copy_response(sp);
        timing(sp);
        x[0] = f.scalar(0x156a03, sp+0xc0);
        f.store(0x156a0c, sp+0x26, g[eax], 2);
        f.store(0x156a11, sp+0x24, g[eax], 2);
        g[eax] = 2;
        call(0x156a1b, 0x17f8a0);
        g[eax] = f.read(0x156a20, g[esp]+0x10);
        f.push(0x156a24, g[ecx]);
        g[ecx] = g[esp]+0x28;
        f.write_scalar(0x156a29, g[esp], x[0]);
        call(0x156a2e, 0x1578a0);
    }

    void playback() {
        timed_response();
        const Fields args(s.memory, g[esp]+0xb4, 20);
        g[ecx] = f.field(0x156a33, args, 16);
        g[esi] = f.field(0x156a3a, args, 0);
        f.push(0x156a41, g[ecx]);
        g[edi] = g[ebx];
        g[eax] = g[ebp];
        call(0x156a46, 0x2296c0);
        f.push(0x156a4b, g[ebx]);
        g[edx] = g[esi];
        f.push(0x156a4e, g[edx]);
        call(0x156a4f, 0x22c7f0);
        g[edi] = f.read(0x156a54, g[esp]+0x20);
    }

    void dispatch_feedback() {
        {
            const Fields args(s.memory, g[esp]+0xbc, 12);
            g[ebx] = f.field(0x156a58, args, 8);
            g[eax] = f.field(0x156a5f, args, 0);
        }
        g[esi] = f.read(0x156a66, g[esp]+0x10);
        f.push(0x156a6a, g[ebx]);
        g[ecx] = g[edi]+0x74;
        g[edx] = g[ebp];
        call(0x156a70, 0x157920);
        f.push(0x156a75, g[ebx]);
        g[ebx] = g[esi];
        g[ecx] = g[edi]+0x8c;
        g[eax] = g[ebx];
        call(0x156a80, 0x157d70);

        g[eax] = f.read(0x156a85, g[edi]+0xac);
        g[edx] = flags.logic(none, 4);
        flags.minus(g[eax], g[edx], 4);
        if (flags.zf) return;
        x[0] = f.scalar(0x156a92, one);
        g[ecx] = flags.logic(0, 4);
        f.push(0x156a9c, g[eax]);
        g[eax] = g[esp]+0x58;
        const Word sp = g[esp];
        f.store(0x156aa1, sp+0x5a, 0, 1);
        f.store(0x156aa6, sp+0x58, g[ecx], 2);
        f.store(0x156aab, sp+0x5b, g[ecx], 1);
        f.write_scalar(0x156aaf, sp+0x5c, x[0]);
        f.store(0x156ab5, sp+0x60, g[ecx]);
        f.store(0x156ab9, sp+0xa0, g[edx]);
        f.store(0x156ac0, sp+0x9c, g[edx]);
        f.store(0x156ac7, sp+0xa8, g[ecx]);
        f.store(0x156ace, sp+0xa4, g[ecx]);
        f.store(0x156ad5, sp+0xac, g[ecx]);
        call(0x156adc, 0x18cdd0);
    }

    bool resolve_positions() {
        g[ecx] = f.read(0x156b1f, local_players);
        g[eax] = f.read(0x156b25, g[ecx]+12+g[ebp]*4);
        flags.minus(g[eax], none, 4);
        s.set(ecx, !flags.zf, 1, 0);
        if (flags.logic(g[ecx] & 0xff, 1)) {
            g[edx] = f.read(0x156b33, players);
            g[ecx] = f.read(0x156b39, g[edx]+0x44);
            g[eax] = flags.logic(g[eax] & 0xffff, 4);
            g[eax] = flags.product(g[eax], 0x21c);
            g[ebx] = f.read(0x156b47, g[ecx]+g[eax]+0x2c);
        } else g[ebx] = flags.logic(none, 4);
        f.push(0x156b50, 3);
        g[eax] = g[ebx];
        call(0x156b54, 0xbcdf0);
        if (!flags.logic(g[eax], 4)) return false;
        f.push(0x156b61, none);
        g[eax] = g[esi];
        call(0x156b65, 0xbcdf0);
        if (!flags.logic(g[eax], 4)) return false;
        g[ecx] = g[ebp];
        call(0x156b74, 0x172200);
        g[edi] = g[eax];
        if (!flags.logic(g[edi], 4)) return false;
        g[esi] = g[esp]+0x48;
        g[eax] = g[ebx];
        call(0x156b89, 0xcd440);
        g[edx] = f.read(0x156b8e, g[esp]+0xb8);
        g[eax] = f.read(0x156b95, g[edx]+4);
        g[esi] = g[esp]+0x14;
        call(0x156b9c, 0xbbe00);
        return true;
    }

    // Transform the difference into local axes. Read the entire basis
    // before the first write and keep the source order of scalar sums.
    void project(Word sp) {
        const Fields basis(s.memory, g[edi]+0x20, sizeof(Axes));
        const Fields positions(s.memory, sp+0x10, 0x44);
        x[1] = component(basis, 0x156ba1, 4);
        x[1] = mul_ss(x[1], component(basis, 0x156ba6, 20));
        x[0] = component(basis, 0x156bab, 8);
        x[0] = mul_ss(x[0], component(basis, 0x156bb0, 16));
        x[2] = component(basis, 0x156bb5, 8);
        x[2] = mul_ss(x[2], component(basis, 0x156bba, 12));
        x[6] = component(basis, 0x156bbf, 4);
        x[6] = mul_ss(x[6], component(basis, 0x156bc4, 12));
        x[4] = component(positions, 0x156bc9, 8);
        x[4] = _mm_sub_ss(x[4], component(positions, 0x156bcf, 0x3c));
        x[5] = component(positions, 0x156bd5, 12);
        x[5] = _mm_sub_ss(x[5], component(positions, 0x156bdb, 0x40));
        x[3] = component(positions, 0x156be1, 4);
        x[3] = _mm_sub_ss(x[3], component(positions, 0x156be7, 0x38));
        g[esi] = f.field(0x156bed, positions, 0);
        x[1] = _mm_sub_ss(x[1], x[0]);
        x[0] = component(basis, 0x156bf5, 20);
        x[0] = mul_ss(x[0], component(basis, 0x156bfa, 0));
        x[2] = _mm_sub_ss(x[2], x[0]);
        x[0] = component(basis, 0x156c03, 0);
        x[0] = mul_ss(x[0], component(basis, 0x156c08, 16));
        x[2] = mul_ss(x[2], x[4]);
        x[0] = _mm_sub_ss(x[0], x[6]);
        x[0] = mul_ss(x[0], x[5]);
        x[0] = moves::add_ss(x[0], x[2]);
        x[2] = component(basis, 0x156c1d, 4);
        x[2] = mul_ss(x[2], x[4]);
        x[1] = mul_ss(x[1], x[3]);
        x[0] = moves::add_ss(x[0], x[1]);
        x[1] = component(basis, 0x156c2e, 8);
        x[1] = mul_ss(x[1], x[5]);
        x[1] = moves::add_ss(x[1], x[2]);
        x[2] = component(basis, 0x156c3b, 0);
        x[2] = mul_ss(x[2], x[3]);
        x[1] = moves::add_ss(x[1], x[2]);
        x[2] = component(basis, 0x156c48, 20);
        x[2] = mul_ss(x[2], x[5]);
        x[5] = component(basis, 0x156c51, 16);
        x[5] = mul_ss(x[5], x[4]);
        x[4] = component(basis, 0x156c5a, 12);
        x[2] = moves::add_ss(x[2], x[5]);
        x[4] = mul_ss(x[4], x[3]);
        x[2] = moves::add_ss(x[2], x[4]);
    }

    bool normalize() {
        s.set(ebx, 0xff, 1, 0);
        g[eax] = g[esp]+0x14;
        f.write_scalar(0x156c71, g[esp]+0x14, x[0]);
        f.write_scalar(0x156c77, g[esp]+0x18, x[1]);
        f.write_scalar(0x156c7d, g[esp]+0x1c, x[2]);
        f.write_scalar(0x156c83, g[esi]+0x8c, x[0]);
        f.write_scalar(0x156c8b, g[esi]+0x90, x[2]);
        f.write_scalar(0x156c93, g[esi]+0x94, x[1]);
        f.store(0x156c9b, g[esi]+0x89, g[ebx], 1);
        call(0x156ca1, 0x30bd0);
        x[1] = x[0];
        x[0] = _mm_setzero_ps();
        flags.scalar_compare(x[1], x[0], true);
        s.set(eax, flags.bits() | 2, 1, 8);
        flags.logic((g[eax]>>8) & 0x44, 1);
        return flags.pf;
    }

    void vertical(Word sp) {
        load(0x156cb9, sp+0x1c);
        st.st(0) = std::fabs(st.st(0));
        load(0x156cbf, threshold);
        std::swap(st.st(0), st.st(1));
        s.compare_and_pop(st.st(1));
        st.pop();
        if (!above()) return;
        x[1] = f.scalar(0x156ccd, sp+0x1c);
        flags.scalar_compare(x[1], x[0], false);
        if (above()) f.store(0x156cd8, g[esi]+0x84, g[ebx], 1);
        else f.store(0x156ce0, g[esi]+0x86, g[ebx], 1);
    }

    bool horizontal(Word sp) {
        load(0x156ce6, sp+0x18);
        load(0x156cea, sp+0x14);
        st.st(1) = native_tu15_x87::fpatan(st.st(1), st.st(0));
        st.pop();
        spill(0x156cf0, sp+0x10);
        st.st(0) = std::fabs(st.st(0));
        spill(0x156cf6, sp+0x20);
        st.pop();
        load(0x156cfa, sp+0x10);
        load(0x156cfe, 0x46a550);
        s.compare_and_pop(st.st(1));
        st.pop();
        if (!above()) {
            x[0] = f.scalar(0x156d0a, sp+0x10);
            flags.scalar_compare(x[0], f.scalar(0x156d10, 0x46a54c), false);
            if (!above()) return false;
        }
        x[0] = f.scalar(0x156d19, sp+0x20);
        flags.scalar_compare(x[0], f.scalar(0x156d1f, 0x41c4cc), false);
        if (above()) return true;
        f.store(0x156d3b, g[esi]+0x87, g[ebx], 1);
        return false;
    }

    Word finish(Word pc) {
        const Fields stack(s.memory, g[esp], locals+8);
        g[ebp] = f.pop(pc, stack);
        return f.finish(pc+7, locals, arguments, stack);
    }
    Word indicator() {
        s.set(eax, f.read(0x156ae1, g[esp]+0xc8, 1), 1, 0);
        if (!flags.logic(g[eax] & 0xff, 1)) return 0;
        g[eax] = f.read(0x156af0, g[esp]+0xb8);
        g[esi] = f.read(0x156af7, g[eax]+4);
        flags.minus(g[esi], none, 4);
        if (flags.zf) return 0;
        g[eax] = f.read(0x156b03, g[edi]+0x14);
        if (flags.logic((g[eax]>>8) & 1, 1)) {
            g[edi] = pop(0x156b0b);
            g[esi] = pop(0x156b0c);
            f.store(0x156b0d, g[ebx]+0x86, 0xff, 1);
            g[ebx] = pop(0x156b14);
            return 0x156b15;
        }
        if (!resolve_positions()) return 0;
        project(g[esp]);
        if (!normalize()) return 0;
        vertical(g[esp]);
        if (!horizontal(g[esp])) return 0;
        g[edi] = pop(0x156d28);
        f.store(0x156d29, g[esi]+0x85, g[ebx], 1);
        g[esi] = pop(0x156d2f);
        g[ebx] = pop(0x156d30);
        return 0x156d31;
    }

    Word run() {
        g[esp] = flags.minus(g[esp], locals, 4);
        f.push(0x156846, g[ebp]);
        g[ebp] = f.read(0x156847, g[esp]+0xa4);
        flags.minus(g[ebp], none, 4);
        if (flags.zf) return finish(0x156d44);
        g[eax] = f.read(0x156857, g[esp]+0xa8);
        g[ecx] = f.read(0x15685e, tags);
        g[eax] = flags.logic(g[eax] & 0xffff, 4);
        f.push(0x156869, g[ebx]);
        g[eax] = flags.shift(g[eax], 4, 4);
        f.push(0x15686d, g[esi]);
        f.push(0x15686e, g[edi]);
        g[edi] = tag(0x15686f, g[ecx], g[eax]);
        g[eax] = f.read(0x156873, responses);
        g[edx] = flags.shift(g[ebp]*5, 5, 4);
        g[ecx] = g[eax]+g[edx]+0x30;
        g[edx] = f.read(0x156883, local_players);
        g[eax] = f.read(0x156889, g[edx]+12+4*g[ebp]);
        flags.minus(g[eax], none, 4);
        f.store(0x156890, g[esp]+0x10, g[ecx]);
        s.set(ecx, !flags.zf, 1, 0);
        flags.logic(g[ecx] & 0xff, 1);
        f.store(0x156899, g[esp]+0x20, g[edi]);
        if (!flags.zf && find_response()) playback();
        dispatch_feedback();
        if (const Word restore = indicator()) return finish(restore);
        g[edi] = pop(0x156d41);
        g[esi] = pop(0x156d42);
        g[ebx] = pop(0x156d43);
        return finish(0x156d44);
    }
};
} // namespace halo2::native_update_common::actions
