#pragma once
#include "physics/runtime/native_tu15_update_shape_base.hpp"

namespace halo2::native_update_common::actions {

// Build the Havok constraints for one TU1.5 body instance. The two
// transforms, node mapping and descriptors live in the original aligned
// frame because the constructors and their observers receive those addresses.
template<Word Entry, class State, class Route>
struct ConstraintService : ShapeCalls<Entry, State, Route> {
    using Base = ShapeCalls<Entry, State, Route>;
    using Base::f; using Base::s; using Base::g; using Base::flags; using Base::x;
    using Base::call; using Base::pop; using Base::leave; using Base::indirect;
    static constexpr Word allocator = 0x48c938, degrees = 0x46a164;
    struct Constraint {
        Word name;
        std::int16_t parent, child;
        std::byte frames[104];
        std::int16_t region;
    };
    struct Override {
        std::int16_t type, index;
        Word reserved;
        float friction;
    };
    static_assert(offsetof(Constraint, region) == 112 && sizeof(Override) == 12);
    static constexpr Word mapping = 0x35c, current = 0x1c, friction = 0x24;

    bool next() {
        g[eax] = f.read(0x1dfad0, g[esp] + current);
        g[ecx] = g[esp] + 0x38;
        g[edx] = g[esp] + 0x20;
        call(0x1dfadc, 0x1f3460);
        g[ebx] = signed_word(f.read(0x1dfae1, g[esp] + 0x22, 2));
        flags.minus(g[ebx], f.read(0x1dfae6, g[eax]), 4);
        f.store(0x1dfae8, g[esp] + 0x3c, g[ebx]);
        if (flags.sf == flags.of) return false;
        g[ecx] = f.read(0x1dfaf2, g[eax] + 4);
        g[edi] = g[ebx];
        g[edi] = flags.product(g[edi], f.read(0x1dfaf7, g[esp] + 0x38));
        g[edi] = flags.plus(g[edi], g[ecx], 4);
        return !flags.zf;
    }

    bool eligible() {
        g[ecx] = signed_word(f.read(0x1dfb04, g[esp] + 0x20, 2));
        g[eax] = f.read(0x1dfb09, g[esi] + 8);
        f.push(0x1dfb0c, g[ebx]);
        f.push(0x1dfb0d, g[ecx]);
        f.store(0x1dfb0e, g[esp] + 0x34, g[ecx]);
        call(0x1dfb12, 0xdda10);
        if (flags.logic(g[eax], 1)) return false;
        s.set(eax, f.read(0x1dfb1f, g[edi] + offsetof(Constraint, parent), 2), 2);
        if (!flags.minus(g[eax], none, 2)) return false;
        g[eax] = signed_word(g[eax]);
        flags.minus(g[eax], none, 4);
        s.set(eax, f.read(0x1dfb3e, g[esp] + mapping + g[eax], 1), 1);
        s.set(edx, f.read(0x1dfb45, g[edi] + offsetof(Constraint, child), 2), 2);
        g[ecx] = signed_word(g[edx]);
        flags.minus(g[ecx], none, 4);
        g[eax] = tick::sx8(g[eax]);
        const bool world = flags.zf;
        g[ecx] = tick::sx8(f.read(world ? 0x1dfb54 : 0x1dfb5d,
                                    g[esp] + mapping + (world ? 256u : g[ecx]), 1));
        if (!flags.minus(g[eax], g[ecx], 4) || !flags.minus(g[eax], none, 4)) return false;
        g[esi] = f.read(0x1dfb78, g[ebp] + 8);
        g[esi] = f.read(0x1dfb7b, g[esi] + 0x70);
        g[eax] = flags.shift(g[eax]*3, 5, 4);
        g[eax] = f.read(0x1dfb84, g[esi] + g[eax] + 0x40);
        if (flags.minus(f.read(0x1dfb88, g[eax] + 0x40, 1), 0, 1)) return false;
        g[eax] = flags.logic(0, 4);
        g[eax] = !flags.minus(g[edx], none, 2);
        g[edx] = flags.logic(0, 4);
        g[edx] = !flags.minus(g[ecx], none, 4);
        return !flags.minus(g[edx], g[eax], 4);
    }

    void transforms() {
        g[eax] = signed_word(f.read(0x1dfbab, g[edi] + offsetof(Constraint, region), 2));
        x[0] = _mm_setzero_ps();
        g[ecx] = g[eax]*3;
        g[eax] = f.read(0x1dfbb5, g[ebp] + 12);
        g[edx] = f.read(0x1dfbb8, g[eax] + 0x48);
        g[edx] = f.read(0x1dfbbb, g[edx] + 0x34);
        f.push(0x1dfbbe, g[edi]);
        g[esi] = g[edx] + g[ecx]*8;
        g[ecx] = g[esp] + 0x18;
        f.push(0x1dfbc6, g[ecx]);
        g[edx] = g[esp] + 0x20;
        f.push(0x1dfbcb, g[edx]);
        g[ecx] = g[esp] + 0x8c;
        f.push(0x1dfbd3, g[ecx]);
        g[edx] = g[esp] + 0x368;
        f.push(0x1dfbdb, g[edx]);
        f.push(0x1dfbdc, g[eax]);
        g[eax] = f.read(0x1dfbdd, g[ebp] + 8);
        f.push(0x1dfbe0, g[eax]);
        g[eax] = g[esp] + 0x5c;
        f.write_scalar(0x1dfbe5, g[esp] + 0x40, x[0]);
        call(0x1dfbeb, 0x1e01a0);
    }

    void override_friction() {
        g[edx] = f.read(0x1dfbf0, g[esi] + 8);
        g[eax] = flags.logic(0, 4);
        flags.logic(g[edx], 4);
        if (flags.zf || flags.sf != flags.of) return;
        g[ecx] = f.read(0x1dfbf9, g[esi] + 12);
        do {
            s.set(esi, f.read(0x1dfc00, g[esp] + 0x20, 2), 2);
            if (!flags.minus(f.read(0x1dfc05, g[ecx], 2), g[esi], 2)) {
                s.set(esi, f.read(0x1dfc0a, g[esp] + 0x22, 2), 2);
                if (!flags.minus(f.read(0x1dfc0f, g[ecx] + 2, 2), g[esi], 2)) {
                    x[0] = f.scalar(0x1dfc1f, g[ecx] + offsetof(Override, friction));
                    f.write_scalar(0x1dfc24, g[esp] + friction, x[0]);
                    break;
                }
            }
            g[eax] = flags.increment(g[eax], 4, false);
            g[ecx] = flags.plus(g[ecx], sizeof(Override), 4);
            flags.minus(g[eax], g[edx], 4);
        } while (flags.sf != flags.of);
    }

    void joint_axes(Word pc, Word descriptor, Word target) {
        g[ecx] = g[esp] + 0x90;
        f.push(pc + 7, g[ecx]);
        g[edx] = g[esp] + 0x54;
        f.push(pc + 12, g[edx]);
        g[eax] = g[esp] + 0xa8;
        f.push(pc + 20, g[eax]);
        g[ecx] = g[esp] + 0x6c;
        f.push(pc + 25, g[ecx]);
        g[ecx] = f.read(pc + 26, g[esp] + 0x24);
        g[edx] = g[esp] + 0xc0;
        f.push(pc + 37, g[edx]);
        g[eax] = g[esp] + 0x84;
        f.push(pc + 45, g[eax]);
        f.push(pc + 46, g[ecx]);
        g[ecx] = f.read(pc + 47, g[esp] + 0x34);
        g[eax] = g[esp] + descriptor + 28;
        call(pc + 58, target);
    }

    void construct(Word resume, Word descriptor, Word size, Word target) {
        indirect(resume - 3, resume, g[edx] + 16);
        g[ecx] = g[esp] + descriptor;
        f.push(resume + 7, g[ecx]);
        g[ecx] = g[eax];
        f.store(resume + 10, g[eax] + 4, size, 2);
        call(resume + 16, target);
    }

    void hinge() {
        g[ecx] = g[esp] + 0x2f0;
        call(0x1dfc3c, 0x31dc50);
        g[edx] = g[esp] + 0xa0;
        f.push(0x1dfc48, g[edx]);
        g[eax] = g[esp] + 0x64;
        f.push(0x1dfc4d, g[eax]);
        g[eax] = f.read(0x1dfc4e, g[esp] + 0x1c);
        g[ecx] = g[esp] + 0xb8;
        f.push(0x1dfc59, g[ecx]);
        g[ecx] = f.read(0x1dfc5a, g[esp] + 0x24);
        g[edx] = g[esp] + 0x7c;
        f.push(0x1dfc62, g[edx]);
        f.push(0x1dfc63, g[eax]);
        g[eax] = g[esp] + 0x304;
        call(0x1dfc6b, 0x1d67a0);
        g[ecx] = f.read(0x1dfc70, allocator);
        g[edx] = f.read(0x1dfc76, g[ecx]);
        f.push(0x1dfc78, 39);
        f.push(0x1dfc7a, 160);
        construct(0x1dfc82, 0x2f0, 160, 0x31df10);
    }

    void friction_flags(__m128 fallback) {
        flags.scalar_compare(x[0], fallback, true);
        s.set(eax, flags.bits() | 2, 1, 8);
        flags.logic(s.reg(eax, 1, 8) & 0x44, 1);
    }

    void limited_hinge() {
        g[edx] = f.read(0x1dfc9c, g[ebp] + 12);
        g[eax] = f.read(0x1dfc9f, g[edx] + 0x48);
        g[esi] = f.read(0x1dfca2, g[eax] + 0xec);
        g[edi] = flags.product(g[ebx], 0x84);
        g[ecx] = g[esp] + 0x1c0;
        g[edi] = flags.plus(g[edi], g[esi], 4);
        call(0x1dfcb9, 0x31d420);
        joint_axes(0x1dfcbe, 0x1c0, 0x1d65a0);
        x[0] = f.scalar(0x1dfcfd, g[esp] + friction);
        x[1] = _mm_setzero_ps();
        friction_flags(x[1]);
        if (!flags.pf) x[0] = f.scalar(0x1dfd0f, g[edi] + 0x78);
        f.write_scalar(0x1dfd14, g[esp] + 0x248, x[0]);

        // Both limits are negated, then ordered before scaling. Preserve
        // the asymmetric choice on equal or unordered operands.
        x[0] = x[1];
        x[0] = _mm_sub_ss(x[0], f.scalar(0x1dfd20, g[edi] + 0x7c));
        x[2] = x[1];
        x[2] = _mm_sub_ss(x[2], f.scalar(0x1dfd28, g[edi] + 0x80));
        flags.scalar_compare(x[0], x[2], false);
        if (!flags.cf && !flags.zf) x[0] = x[2];
        x[2] = f.scalar(0x1dfd38, degrees);
        x[0] = mul_ss(x[0], x[2]);
        f.write_scalar(0x1dfd44, g[esp] + 0x240, x[0]);
        x[0] = x[1];
        x[0] = _mm_sub_ss(x[0], f.scalar(0x1dfd50, g[edi] + 0x7c));
        x[1] = _mm_sub_ss(x[1], f.scalar(0x1dfd55, g[edi] + 0x80));
        flags.scalar_compare(x[0], x[1], false);
        if (flags.cf || flags.zf) x[0] = x[1];
        g[ecx] = f.read(0x1dfd65, allocator);
        x[0] = mul_ss(x[0], x[2]);
        f.push(0x1dfd6f, 39);
        f.write_scalar(0x1dfd71, g[esp] + 0x248, x[0]);
        g[edx] = f.read(0x1dfd7a, g[ecx]);
        f.push(0x1dfd7c, 224);
        construct(0x1dfd84, 0x1c0, 224, 0x31d660);
    }

    void limit(Word offset, Word load, Word compare, Word second, Word first = 0) {
        const Fields pair(s.memory, g[edi] + offset, 8);
        x[0] = _mm_set_ss(fp::f(f.field(load, pair, 0)));
        flags.scalar_compare(x[0], _mm_set_ss(fp::f(f.field(compare, pair, 4))), false);
        if (first && (flags.cf || flags.zf)) x[0] = _mm_set_ss(fp::f(f.field(first, pair, 0)));
        else if (first || flags.cf || flags.zf) x[0] = _mm_set_ss(fp::f(f.field(second, pair, 4)));
    }
    void angle(Word pc, Word slot) {
        f.write_scalar(pc, g[esp] + slot, x[0]);
        s.fp.push(fp::ext(fp::f(f.read(pc + 6, g[esp] + slot))));
    }
    void scale(Word pc) {
        auto &value = s.fp.st(0);
        value = fp::mul(value, fp::ext(fp::f(f.read(pc, degrees))));
    }
    void trig(Word pc, Word slot, bool cosine = false) {
        auto &value = s.fp.st(0);
        std::uint16_t status;
        value = cosine ? native_tu15_x87::fcos(value, status) : native_tu15_x87::fsin(value, status);
        s.fp.status = (s.fp.status & ~0x600u) | (status & 0x600);
        f.store(pc, g[esp] + slot, fp::u(fp::spill(value)));
        s.fp.pop();
    }

    void ragdoll() {
        g[edx] = f.read(0x1dfd9e, g[ebp] + 12);
        g[eax] = f.read(0x1dfda1, g[edx] + 0x48);
        g[ecx] = f.read(0x1dfda4, g[eax] + 0xbc);
        g[edi] = flags.product(g[ebx], 0x94);
        g[edi] = flags.plus(g[edi], g[ecx], 4);
        g[ecx] = g[esp] + 0xf0;
        call(0x1dfdbb, 0x31c9d0);
        joint_axes(0x1dfdc0, 0xf0, 0x1d69b0);
        limit(0x78, 0x1dfdff, 0x1dfe04, 0x1dfe0a, 0x1dfe11);
        x[1] = f.scalar(0x1dfe16, degrees);
        x[0] = mul_ss(x[0], x[1]);
        f.write_scalar(0x1dfe22, g[esp] + 0x16c, x[0]);
        limit(0x78, 0x1dfe2b, 0x1dfe30, 0x1dfe38);
        x[0] = mul_ss(x[0], x[1]);
        f.write_scalar(0x1dfe41, g[esp] + 0x170, x[0]);
        limit(0x88, 0x1dfe4a, 0x1dfe52, 0x1dfe5b, 0x1dfe65);
        angle(0x1dfe6d, 0x30);
        scale(0x1dfe77);
        trig(0x1dfe7f, 0x164);
        limit(0x88, 0x1dfe86, 0x1dfe8e, 0x1dfe99);
        angle(0x1dfea1, 0x34);
        scale(0x1dfeab);
        trig(0x1dfeb3, 0x168);
        limit(0x80, 0x1dfeba, 0x1dfec2, 0x1dfecd);
        angle(0x1dfed5, 0x28);
        x[0] = f.scalar(0x1dfedf, g[esp] + friction);
        scale(0x1dfee5);
        friction_flags(f.scalar(0x1dfeeb, 0x46a0e8));
        trig(0x1dfef8, 0x160, true);
        if (!flags.pf) x[0] = f.scalar(0x1dff01, g[edi] + 0x90);
        g[ecx] = f.read(0x1dff09, allocator);
        f.push(0x1dff0f, 39);
        f.write_scalar(0x1dff11, g[esp] + 0x178, x[0]);
        g[edx] = f.read(0x1dff1a, g[ecx]);
        f.push(0x1dff1c, 224);
        construct(0x1dff24, 0xf0, 224, 0x31ce10);
    }

    void spring() {
        g[edx] = f.read(0x1dff3e, g[ebp] + 12);
        g[ebx] = flags.product(g[ebx], 0x7c);
        g[eax] = f.read(0x1dff44, g[edx] + 0x48);
        g[ebx] = flags.plus(g[ebx], f.read(0x1dff47, g[eax] + 0xfc), 4);
        g[ecx] = g[esp] + 0x180;
        call(0x1dff54, 0x31e970);
        g[ecx] = f.read(0x1dff59, g[esp] + 0x14);
        f.push(0x1dff5d, g[ecx]);
        g[ecx] = f.read(0x1dff5e, g[esp] + 0x1c);
        g[edi] = g[esp] + 0xb4;
        g[eax] = g[esp] + 0x74;
        g[esi] = g[esp] + 0x184;
        call(0x1dff74, 0x1d6b80);
        x[0] = f.scalar(0x1dff79, g[ebx] + 0x78);
        g[ecx] = f.read(0x1dff7e, allocator);
        f.push(0x1dff84, 39);
        f.write_scalar(0x1dff86, g[esp] + 0x1b4, x[0]);
        g[edx] = f.read(0x1dff8f, g[ecx]);
        f.push(0x1dff91, 80);
        construct(0x1dff96, 0x180, 80, 0x31ec10);
        g[ebx] = f.read(0x1dffab, g[esp] + 0x3c);
    }

    void ball_socket() {
        g[ecx] = g[esp] + 0xc0;
        call(0x1dffbb, 0x31e1f0);
        x[0] = this->load_vector(0x1dffc0, g[esp] + 0x70);
        const Fields bodies(s.memory, g[esp] + 0x14, 8);
        g[edx] = f.field(0x1dffc5, bodies, 4);
        g[eax] = f.field(0x1dffc9, bodies, 0);
        g[ecx] = f.read(0x1dffcd, allocator);
        this->store_vector(0x1dffd3, g[esp] + 0xd0, x[0]);
        x[0] = this->load_vector(0x1dffdb, g[esp] + 0xb0);
        f.push(0x1dffe3, 39);
        f.store(0x1dffe5, g[esp] + 0xc4, g[edx]);
        f.store(0x1dffec, g[esp] + 0xc8, g[eax]);
        this->store_vector(0x1dfff3, g[esp] + 0xe4, x[0]);
        g[edx] = f.read(0x1dfffb, g[ecx]);
        f.push(0x1dfffd, 96);
        construct(0x1e0002, 0xc0, 96, 0x31e3b0);
    }

    void prismatic() {
        g[edx] = f.read(0x1e001c, g[ebp] + 12);
        g[eax] = f.read(0x1e001f, g[edx] + 0x48);
        g[ecx] = f.read(0x1e0022, g[eax] + 0x104);
        g[esi] = flags.product(g[ebx], 0x84);
        g[esi] = flags.plus(g[esi], g[ecx], 4);
        g[ecx] = g[esp] + 0x250;
        call(0x1e0039, 0x31ecc0);
        joint_axes(0x1e003e, 0x250, 0x1d6c20);
        x[0] = f.scalar(0x1e007d, g[esi] + 0x7c);
        g[ecx] = f.read(0x1e0082, allocator);
        f.write_scalar(0x1e0088, g[esp] + 0x2e4, x[0]);
        x[0] = f.scalar(0x1e0091, g[esi] + 0x78);
        f.write_scalar(0x1e0096, g[esp] + 0x2e0, x[0]);
        x[0] = f.scalar(0x1e009f, g[esi] + 0x80);
        f.push(0x1e00a7, 39);
        f.write_scalar(0x1e00a9, g[esp] + 0x2ec, x[0]);
        g[edx] = f.read(0x1e00b2, g[ecx]);
        f.push(0x1e00b4, 240);
        construct(0x1e00bc, 0x250, 240, 0x31f020);
    }

    Word finish(Word pc) {
        const Fields saved(s.memory, g[esp], 12);
        g[edi] = f.pop(pc, saved);
        g[esi] = f.pop(pc + 1, saved);
        g[ebx] = f.pop(pc + 2, saved);
        g[esp] = g[ebp];
        return leave(pc + 5, 8, ebp);
    }

    Word mark_constraints() {
        g[edx] = f.read(0x1e00f1, g[esi] + 4);
        g[eax] = f.read(0x1e00f4, g[ebp] + 8);
        g[ecx] = f.read(0x1e00f7, g[eax] + 0x80);
        g[edx] = flags.logic(g[edx] & ~0x400u, 4);
        f.store(0x1e0103, g[esi] + 4, g[edx]);
        g[esi] = flags.logic(0, 4);
        flags.logic(g[ecx], 4);
        if (flags.zf || flags.sf != flags.of) return finish(0x1e017b);
        g[edi] = flags.logic(0, 4);
        for (;;) {
            g[ecx] = f.read(0x1e0110, g[ebp] + 8);
            g[edx] = f.read(0x1e0113, g[ecx] + 0x7c);
            g[eax] = f.read(0x1e0116, g[edx] + g[edi] + 8);
            g[ecx] = f.read(0x1e011a, 0x52be48);
            g[ebx] = f.read(0x1e0120, g[eax] + 16);
            call(0x1e0123, 0x3161e0);
            flags.minus(g[ebx], g[eax], 4);
            g[ecx] = f.read(0x1e012a, g[ebp] + 8);
            if (flags.zf) break;
            g[eax] = f.read(0x1e012f, g[ecx] + 0x80);
            g[esi] = flags.increment(g[esi], 4, false);
            g[edi] = flags.plus(g[edi], 12, 4);
            flags.minus(g[esi], g[eax], 4);
            if (flags.sf == flags.of) return finish(0x1e013d);
        }
        s.set(eax, f.read(0x1e0146, g[ecx] + 24, 1), 1);
        if (flags.minus(g[eax], 255, 1)) {
            g[edi] = f.read(0x1e014d, g[ecx] + 0x7c);
            g[eax] = tick::sx8(g[eax]);
            g[edx] = g[eax]*3;
            g[eax] = f.read(0x1e0156, g[ecx] + 0x70);
            g[edx] = flags.shift(g[edx], 5, 4);
            g[edx] = f.read(0x1e015c, g[eax] + g[edx] + 0x40);
            g[esi] *= 3;
            g[esi] = f.read(0x1e0163, g[edi] + g[esi]*4 + 8);
            if (!flags.minus(g[edx], f.read(0x1e0167, g[esi] + 12), 4)) {
                f.store(0x1e016c, g[ecx] + 24, 255, 1);
                f.store(0x1e0170, g[ecx] + 25, 255, 1);
            }
        }
        const Word address = g[ecx] + 4;
        f.store(0x1e0174, address, flags.logic(f.read(0x1e0174, address) | 0x400, 4));
        return finish(0x1e017b);
    }

    template<class Branch>
    Word build(Branch branch) {
        this->aligned_frame(0x454);
        f.push(0x1dfa8c, g[ebx]);
        f.push(0x1dfa8d, g[esi]);
        g[esi] = f.read(0x1dfa8e, g[ebp] + 8);
        g[eax] = f.read(0x1dfa91, g[esi] + 8);
        f.push(0x1dfa94, g[edi]);
        g[ecx] = g[esp] + 0x358;
        f.push(0x1dfa9c, g[ecx]);
        call(0x1dfa9d, 0x184a70);
        g[edx] = f.read(0x1dfaa2, g[ebp] + 12);
        g[eax] = f.read(0x1dfaa5, g[edx] + 0x44);
        g[eax] = f.read(0x1dfaa8, g[eax] + 0x24);
        g[ecx] = f.read(0x1dfaab, 0x4f0414);
        g[eax] = this->tag_offset(g[eax]);
        g[edx] = this->tag(0x1dfab9, g[ecx], g[eax]);
        g[edi] = g[esp] + current;
        f.store(0x1dfac1, g[edi], g[edx]);
        call(0x1dfac5, 0x1f33c0);
        while (next()) {
            if (eligible()) {
                transforms();
                override_friction();
                g[ecx] = f.read(0x1dfc2a, g[esp] + 0x2c);
                switch (branch(f.read(0x1dfc2e, 0x1e0184 + 4*g[ecx]), s.image)) {
                case 0x1dfc35: f.reached(0); hinge(); break;
                case 0x1dfc9c: f.reached(1); limited_hinge(); break;
                case 0x1dfd9e: f.reached(2); ragdoll(); break;
                case 0x1dff3e: f.reached(3); spring(); break;
                case 0x1dffb4: f.reached(4); ball_socket(); break;
                case 0x1e001c: f.reached(5); prismatic(); break;
                default: throw std::runtime_error("Required original solver dispatch target unavailable");
                }
                g[edx] = f.read(0x1e00d1, g[esp] + 0x2c);
                f.push(0x1e00d5, g[ebx]);
                f.push(0x1e00d6, g[edx]);
                g[edx] = f.read(0x1e00d7, g[ebp] + 8);
                f.push(0x1e00da, g[eax]);
                call(0x1e00db, 0x1d8400);
            } else f.reached(6);
            g[edi] = g[esp] + current;
            call(0x1e00e4, 0x1f3410);
            g[esi] = f.read(0x1e00e9, g[ebp] + 8);
        }
        return mark_constraints();
    }
};

template<class State, class Reference, class Route, class Branch>
Word build_constraints(State &s, Reference reference, Route route, Branch branch) {
    return execute<0x1dfa80>(s, reference, [&](moves::Frame<State> &frame) {
        return ConstraintService<0x1dfa80, State, Route>{{{frame, route}}}.build(branch);
    });
}
} // namespace halo2::native_update_common::actions
