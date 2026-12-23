#pragma once

// TU1.5 E9E50. Release the item held by the action record. The source
// keeps unit and item handles across the service calls, but rebuilds the
// object pointer after the marker query. No borrowed view crosses a call.
#include "gameplay/units/native_tu15_update_create.hpp"

namespace halo2::native_update_common::actions {
using moves::add_ss;

template<class State, class Route>
struct Release : Calls<0xe9e50, State, Route> {
    using Base = Calls<0xe9e50, State, Route>;
    using Base::f; using Base::s; using Base::g; using Base::flags; using Base::call;
    static constexpr Word locals = 0xcc, unit_handle = 0xe0, blend = 0xe4;
    static constexpr Word mounted = 0x13, vector = 0x14, temp = 0x24, item_handle = 0x34;
    static constexpr Word direction = 0x48, position = 0x54, marker = 0x60;
    static constexpr Word saved_unit = 0x64, saved_slot = 0x68;
    static constexpr Word preserved_bit = 1u << 17;
    static constexpr Word tag_table = 0x4f0414;

    __m128 component(Word pc, const Fields &v, Word offset) {
        return _mm_set_ss(fp::f(f.field(pc, v, offset)));
    }
    void write_vector(Word pc, unsigned first) {
        for (unsigned i = 0; i < 3; ++i)
            f.write_scalar(pc + 6*i, g[esp] + vector + 4*i, s.xmm[first+i]);
    }
    void detach() {
        s.set(eax, f.read(0xe9eac, g[ebp] + offsetof(Action, kind), 2), 2);
        f.store(0xe9eb0, g[esp] + 0x2c, g[eax], 2);
        g[eax] = flags.shift(flags.logic(g[ebx] & 0xffff, 4) * 3, 2, 4);
        f.push(0xe9ec2, g[edi]);
        g[edi] = f.read(0xe9ec3, g[ecx] + g[eax] + 8);
        f.store(0xe9ec7, g[ebp] + offsetof(Action, item), g[edx]);
        f.store(0xe9eca, g[ebp] + offsetof(Action, kind), g[edx], 2);
        f.store(0xe9ece, g[esp] + saved_slot, g[eax]);
        g[eax] = f.read(0xe9ed2, g[edi] + 4);
        f.store(0xe9ed5, g[esp] + marker, g[edx]);
        g[edx] = f.read(0xe9ed9, g[edi] + 4);
        g[eax] = flags.right(g[eax], 17, 4, false);
        g[edx] = flags.logic(g[edx] & ~preserved_bit, 4);
        s.set(eax, flags.logic(g[eax] & 1, 1), 1);
        f.store(0xe9ee7, g[edi] + 4, g[edx]);
        f.store(0xe9eea, g[edi] + 0xc0, flags.logic(f.read(0xe9eea, g[edi] + 0xc0, 1) & 0xfd, 1), 1);
        f.store(0xe9ef1, g[esp] + mounted, 0, 1);
        f.store(0xe9ef6, g[esp] + 0x23, g[eax], 1);
        call(0xe9efa, 0xbbac0);
        s.set(eax, f.read(0xe9eff, g[esp] + 0x23, 1), 1);
        const bool restore = flags.logic(g[eax], 1) != 0;
        g[eax] = f.read(0xe9f05, g[edi] + 4);
        g[eax] = flags.logic(restore ? g[eax] | preserved_bit : g[eax] & ~preserved_bit, 4);
        f.store(0xe9f16, g[edi] + 4, g[eax]);
    }

    void seat_marker() {
        {
            const Fields parent(s.memory, g[esi] + 0x14, 0x1fc - 0x14 + 2);
            g[eax] = f.field(0xe9f19, parent, 0);
            if (!flags.minus(g[eax], none, 4)) return;
            s.set(ecx, f.template field<2>(0xe9f21, parent, 0x1fc - 0x14), 2);
            if (!flags.minus(g[ecx], none, 2)) return;
        }
        g[eax] = flags.logic(g[eax] & 0xffff, 4);
        g[edx] = g[eax] * 3;
        g[eax] = f.read(0xe9f36, moves::object::globals::object_headers);
        g[eax] = f.read(0xe9f3b, g[eax] + 0x44);
        g[edx] = f.body(0xe9f3e, g[eax], g[edx]);
        g[eax] = f.read(0xe9f42, g[edx]);
        g[edx] = f.read(0xe9f44, tag_table);
        g[eax] = flags.shift(flags.logic(g[eax] & 0xffff, 4), 4, 4);
        g[edx] = f.read(0xe9f52, g[eax] + g[edx] + 8);
        g[eax] = signed_word(g[ecx]);
        g[ecx] = f.read(0xe9f59, g[edx] + 0x1cc);
        g[eax] = flags.plus(flags.product(g[eax], 0xb0), g[ecx], 4);
        {
            const Fields seat(s.memory, g[eax], 0x14);
            g[ecx] = flags.right(f.field(0xe9f67, seat, 0), 11, 4, false);
            if (!flags.logic(g[ecx] & 1, 1)) return;
            g[edx] = f.field(0xe9f71, seat, 0x10);
        }
        f.store(0xe9f74, g[esp] + mounted, 1, 1);
        f.store(0xe9f79, g[esp] + marker, g[edx]);
    }

    void alternate() {
        g[eax] = g[esp] + position;
        g[ecx] = g[ebx];
        call(0xe9f99, 0xcd4a0);
        g[esi] = flags.plus(g[esi], 0x168, 4);
        {
            const Fields axis(s.memory, g[esi], 12);
            g[eax] = f.field(0xe9fa4, axis, 0);
            g[ecx] = f.field(0xe9fa6, axis, 4);
            g[edx] = f.field(0xe9fa9, axis, 8);
        }
        f.store(0xe9fac, g[esp] + temp, g[eax]);
        g[eax] = f.read(0xe9fb0, g[esp] + 0x30);
        f.push(0xe9fb4, g[eax]);
        f.push(0xe9fb5, g[ebx]);
        g[edi] = g[esp] + temp + 8;
        g[ebx] = g[esp] + position + 8;
        f.store(0xe9fbe, g[esp] + 0x30, g[ecx]);
        f.store(0xe9fc2, g[esp] + 0x34, g[edx]);
        call(0xe9fc6, 0xb33f0);
    }

    // Either the parent supplies the velocity, or it is computed from a
    // supplied pair of vectors, falling back to the unit's current axes.
    void parent_velocity() {
        g[eax] = f.read(0xea014, g[esp] + item_handle);
        g[esi] = g[esp] + temp;
        call(0xea01c, 0xbbe00);
        g[ecx] = g[esp] + vector;
        f.push(0xea025, g[ecx]);
        g[edx] = g[esi];
        f.push(0xea028, g[edx]);
        g[eax] = g[ebx];
        call(0xea02b, 0x207620);
        const Fields stack(s.memory, g[esp], saved_unit + 4);
        s.xmm[7] = component(0xea030, stack, vector + 8);
        s.xmm[6] = component(0xea036, stack, vector + 4);
        s.xmm[5] = component(0xea03c, stack, vector);
        g[esi] = f.field(0xea042, stack, saved_unit);
    }

    bool supplied_vectors() {
        {
            const Fields args(s.memory, g[esp] + 0xe8, 8);
            g[ecx] = flags.logic(f.field(0xea04b, args, 0), 4);
            if (!g[ecx]) return false;
            g[eax] = flags.logic(f.field(0xea056, args, 4), 4);
            if (!g[eax]) return false;
        }
        g[edx] = f.read(0xea061, g[ecx]);
        f.store(0xea063, g[esp] + position, g[edx]);
        {
            const Fields yz(s.memory, g[ecx] + 4, 8);
            g[edx] = f.field(0xea067, yz, 0);
            g[ecx] = f.field(0xea06a, yz, 4);
        }
        f.store(0xea06d, g[esp] + position + 4, g[edx]);
        g[edx] = f.read(0xea071, g[eax] + 4);
        f.store(0xea074, g[esp] + position + 8, g[ecx]);
        g[ecx] = f.read(0xea078, g[eax]);
        return true;
    }

    // Form and normalize two perpendicular vectors in the source's exact
    // scalar order. The first normalization may replace a degenerate axis.
    void player_axes() {
        auto &x = s.xmm;
        g[ebx] = f.read(0xea0b5, 0x4ecc1c);
        g[ebx] = f.read(0xea0bb, g[ebx] + 0x134);
        f.store(0xea0c1, g[esp] + 0x30, g[ebx]);
        g[ebx] = f.read(0xea0c5, 0x474d10);
        {
            const Fields up(s.memory, g[ebx], 12);
            x[2] = component(0xea0cb, up, 4);
            x[3] = component(0xea0d0, up, 8);
            x[4] = component(0xea0d5, up, 0);
        }
        f.store(0xea0d9, g[esp] + 0x40, g[eax]);
        x[0] = f.scalar(0xea0dd, g[esp] + 0x40);
        x[2] = mul_ss(x[2], x[0]);
        x[4] = mul_ss(x[4], x[0]);
        x[0] = f.scalar(0xea0eb, g[ebx]);
        f.store(0xea0ef, g[esp] + 0x3c, g[edx]);
        x[1] = f.scalar(0xea0f3, g[esp] + 0x3c);
        x[3] = mul_ss(x[3], x[1]);
        x[2] = _mm_sub_ss(x[2], x[3]);
        {
            const Fields up(s.memory, g[ebx] + 4, 8);
            x[3] = component(0xea101, up, 4);
            x[0] = mul_ss(x[0], x[1]);
            x[1] = component(0xea10a, up, 0);
        }
        f.store(0xea10f, g[esp] + 0x38, g[ecx]);
        f.write_scalar(0xea113, g[esp] + vector, x[2]);
        x[2] = f.scalar(0xea119, g[esp] + 0x38);
        x[3] = mul_ss(x[3], x[2]);
        x[1] = mul_ss(x[1], x[2]);
        x[3] = _mm_sub_ss(x[3], x[4]);
        x[0] = _mm_sub_ss(x[0], x[1]);
        g[eax] = g[esp] + vector;
        f.write_scalar(0xea133, g[esp] + vector + 4, x[3]);
        f.write_scalar(0xea139, g[esp] + vector + 8, x[0]);
        call(0xea13f, 0x30bd0);
        flags.scalar_compare(x[0], f.scalar(0xea144, 0x46a0e8), true);
        s.set(eax, flags.bits() | 2, 1, 8);
        flags.logic((g[eax] >> 8) & 0x44, 1);
        if (!flags.pf) {
            {
                const Fields up(s.memory, g[ebx], 12);
                g[ecx] = f.field(0xea151, up, 0);
                g[edx] = f.field(0xea153, up, 4);
                g[eax] = f.field(0xea156, up, 8);
            }
            f.store(0xea159, g[esp] + vector, g[ecx]);
            f.store(0xea15d, g[esp] + vector + 4, g[edx]);
            f.store(0xea161, g[esp] + vector + 8, g[eax]);
        }
        {
            const Fields stack(s.memory, g[esp], 0x44);
            x[0] = component(0xea165, stack, vector + 8);
            x[1] = component(0xea16b, stack, vector + 4);
            x[2] = component(0xea171, stack, 0x40);
            x[3] = component(0xea177, stack, 0x3c);
        }
        x[5] = mul_ss(x[1], x[2]);
        x[4] = _mm_sub_ss(mul_ss(x[0], x[3]), x[5]);
        f.write_scalar(0xea18f, g[esp] + temp, x[4]);
        {
            const Fields stack(s.memory, g[esp], 0x3c);
            x[4] = x[2];
            x[2] = component(0xea198, stack, vector);
            x[5] = x[0];
            x[0] = component(0xea1a1, stack, 0x38);
        }
        x[4] = mul_ss(x[4], x[2]);
        x[5] = mul_ss(x[5], x[0]);
        x[1] = mul_ss(x[1], x[0]);
        x[3] = mul_ss(x[3], x[2]);
        x[4] = _mm_sub_ss(x[4], x[5]);
        x[1] = _mm_sub_ss(x[1], x[3]);
        g[eax] = g[esp] + temp;
        f.write_scalar(0xea1c3, g[esp] + temp + 4, x[4]);
        f.write_scalar(0xea1c9, g[esp] + temp + 8, x[1]);
        call(0xea1cf, 0x30bd0);
    }

    // Apply the player definition's three origin offsets. The first ten
    // frame loads after +0x64 all address one contiguous stack record.
    void player_position() {
        auto &x = s.xmm;
        g[eax] = f.read(0xea1d4, g[esp] + 0x30);
        x[1] = f.scalar(0xea1d8, g[eax] + 0x60);
        x[0] = f.scalar(0xea1dd, g[esp] + 0x38);
        x[2] = f.scalar(0xea1e3, g[eax] + 0x64);
        {
            const Fields stack(s.memory, g[esp], 0x60);
            x[0] = mul_ss(x[0], x[1]);
            x[0] = add_ss(x[0], component(0xea1ec, stack, position));
            x[3] = x[0];
            x[0] = component(0xea1f5, stack, 0x3c);
            x[0] = mul_ss(x[0], x[1]);
            x[0] = add_ss(x[0], component(0xea1ff, stack, position + 4));
            g[ecx] = f.field(0xea205, stack, item_handle);
            x[4] = x[0];
            x[0] = component(0xea20c, stack, 0x40);
            x[0] = mul_ss(x[0], x[1]);
            x[1] = component(0xea216, stack, vector);
            x[0] = add_ss(x[0], component(0xea21c, stack, position + 8));
            x[3] = add_ss(mul_ss(x[1], x[2]), x[3]);
            x[1] = x[3];
            x[1] = component(0xea22d, stack, vector + 4);
            x[4] = add_ss(mul_ss(x[1], x[2]), x[4]);
            x[1] = x[4];
            x[1] = component(0xea23e, stack, vector + 8);
            x[1] = mul_ss(x[1], x[2]);
            x[2] = component(0xea248, stack, temp);
            x[1] = add_ss(x[1], x[0]);
        }
        x[0] = f.scalar(0xea252, g[eax] + 0x68);
        x[2] = add_ss(mul_ss(x[2], x[0]), x[3]);
        f.write_scalar(0xea25f, g[esp] + 0x38, x[2]);
        x[2] = f.scalar(0xea265, g[esp] + temp + 4);
        x[2] = add_ss(mul_ss(x[2], x[0]), x[4]);
        f.push(0xea273, 0);
        f.write_scalar(0xea275, g[esp] + 0x40, x[2]);
        x[2] = f.scalar(0xea27b, g[esp] + 0x30);
        f.push(0xea281, 0);
        x[2] = mul_ss(x[2], x[0]);
        f.push(0xea287, g[ecx]);
        x[2] = add_ss(x[2], x[1]);
        g[edx] = flags.logic(0, 4);
        g[ecx] = flags.logic(0, 4);
        g[eax] = g[esp] + 0x44;
        f.write_scalar(0xea294, g[esp] + 0x4c, x[2]);
        call(0xea29a, 0xb95d0);
        f.store(0xea29f, g[esp] + blend, 0, 1);
    }

    void base_velocity() {
        if (!supplied_vectors()) {
            g[ecx] = f.read(0xea07c, g[esp] + unit_handle);
            g[eax] = g[esp] + position;
            call(0xea087, 0xcd4a0);
            g[edx] = g[eax] = g[esi] + 0x168;
            const Fields axis(s.memory, g[eax], 8);
            g[ecx] = f.field(0xea094, axis, 0);
            g[edx] = f.field(0xea096, axis, 4);
        }
        flags.minus(f.read(0xea099, g[esi] + 0x13c), none, 4);
        g[eax] = f.read(0xea0a0, g[eax] + 8);
        f.store(0xea0a3, g[esp] + direction, g[ecx]);
        f.store(0xea0a7, g[esp] + direction + 4, g[edx]);
        f.store(0xea0ab, g[esp] + direction + 8, g[eax]);
        if (!flags.zf) {
            player_axes();
            player_position();
        }
        auto &x = s.xmm;
        g[edx] = f.read(0xea2a7, g[esp] + 0x44);
        x[0] = f.scalar(0xea2ab, g[edx] + 0x1b0);
        {
            const Fields axis(s.memory, g[esp] + direction, 12);
            x[6] = component(0xea2b3, axis, 4);
            x[7] = component(0xea2b9, axis, 8);
            x[5] = x[0];
            x[5] = mul_ss(x[5], component(0xea2c2, axis, 0));
        }
        x[6] = mul_ss(x[6], x[0]);
        x[7] = mul_ss(x[7], x[0]);
        write_vector(0xea2d0, 5);
    }

    void blend_velocity() {
        s.set(eax, f.read(0xea2e2, g[esp] + blend, 1), 1);
        if (!flags.logic(g[eax], 1)) return;
        {
            const Fields timer(s.memory, g[ebp] + offsetof(Action, elapsed), 2);
            s.set(eax, f.template field<1>(0xea2f1, timer, 1), 1);
            flags.logic(g[eax], 1);
            if (flags.zf || flags.sf != flags.of) return;
            g[ecx] = signed_byte(f.template field<1>(0xea2fc, timer, 0));
        }
        g[edx] = signed_byte(g[eax]);
        auto &x = s.xmm;
        x[1] = _mm_cvtsi32_ss(x[1], fp::si(g[edx]));
        x[0] = _mm_cvtsi32_ss(x[0], fp::si(g[ecx]));
        x[0] = _mm_div_ss(x[0], x[1]);
        x[1] = f.scalar(0xea30f, 0x46a0d0);
        flags.scalar_compare(x[1], x[0], false);
        f.write_scalar(0xea31a, g[esp] + 0x30, x[0]);
        if (flags.cf || flags.zf) return;
        g[ecx] = f.read(0xea326, 0x4f3cd8);
        f.push(0xea32c, 0x3fb33333);
        f.push(0xea331, 0x3f19999a);
        call(0xea336, 0x259b0);
        f.position(0xea33b);
        f.store(0xea33b, g[esp] + 0x44, fp::u(fp::spill(s.fp.st(0))));
        s.fp.pop();
        {
            const Fields factors(s.memory, g[esp] + 0x30, 0x18);
            x[3] = component(0xea33f, factors, 0x14);
            x[7] = component(0xea345, factors, 0);
        }
        {
            const Fields axis(s.memory, g[esi] + 0x168, 12);
            x[0] = component(0xea34b, axis, 0);
            x[1] = component(0xea353, axis, 4);
            x[2] = component(0xea35b, axis, 8);
        }
        {
            const Fields yz(s.memory, g[esp] + vector + 4, 8);
            x[4] = component(0xea363, yz, 0);
            x[5] = component(0xea369, yz, 4);
        }
        x[6] = f.scalar(0xea36f, 0x46a0d0);
        for (unsigned i = 0; i < 3; ++i) x[i] = mul_ss(x[i], x[3]);
        x[3] = f.scalar(0xea383, g[esp] + vector);
        x[6] = _mm_sub_ss(x[6], x[7]);
        x[5] = mul_ss(x[5], x[7]);
        x[3] = mul_ss(x[3], x[7]);
        x[4] = mul_ss(x[4], x[7]);
        for (unsigned i = 0; i < 3; ++i) x[i] = mul_ss(x[i], x[6]);
        x[2] = add_ss(x[2], x[5]);
        x[0] = add_ss(x[0], x[3]);
        x[1] = add_ss(x[1], x[4]);
        write_vector(0xea3b1, 0);
        for (unsigned i = 0; i < 3; ++i) x[i+5] = x[i];
    }

    bool apply_velocity() {
        g[ebx] = f.read(0xea009, g[esi] + 0x12c);
        if (flags.minus(g[ebx], none, 4)) parent_velocity();
        else base_velocity();
        blend_velocity();
        g[ecx] = f.read(0xea3cc, g[esp] + unit_handle);
        f.push(0xea3d3, 1);
        g[eax] = g[esp] + temp + 4;
        f.push(0xea3d9, g[eax]);
        f.push(0xea3da, g[ecx]);
        call(0xea3db, 0x10eeb0);
        auto &x = s.xmm;
        if (flags.logic(g[eax], 1)) {
            x[0] = add_ss(f.scalar(0xea3e4, g[esp] + temp), x[5]);
            f.write_scalar(0xea3ee, g[esp] + vector, x[0]);
            x[0] = f.scalar(0xea3f4, g[esp] + temp + 4);
            x[5] = f.scalar(0xea3fa, g[esp] + vector);
            x[0] = add_ss(x[0], x[6]);
            f.write_scalar(0xea404, g[esp] + vector + 4, x[0]);
            x[0] = f.scalar(0xea40a, g[esp] + temp + 8);
            x[6] = f.scalar(0xea410, g[esp] + vector + 4);
            x[0] = add_ss(x[0], x[7]);
            f.write_scalar(0xea41a, g[esp] + vector + 8, x[0]);
            x[7] = x[0];
        }
        {
            const Fields velocity(s.memory, g[edi] + 0x88, 12);
            for (unsigned i = 0; i < 3; ++i)
                x[i+5] = _mm_sub_ss(x[i+5], component(0xea423 + 8*i, velocity, 4*i));
        }
        g[edi] = f.read(0xea43b, g[esp] + item_handle);
        g[esi] = g[esp] + vector;
        g[ebx] = g[edi];
        write_vector(0xea445, 5);
        call(0xea457, 0xff820);
        g[esi] = f.read(0xea45c, g[esp] + unit_handle);
        g[eax] = g[esp] + temp;
        g[ecx] = g[esi];
        call(0xea469, 0xcd4a0);
        f.push(0xea46e, g[esi]);
        g[ecx] = g[esp] + temp + 4;
        call(0xea473, 0xbe200);
        if (!flags.logic(g[eax], 1)) return false;
        g[esi] = f.read(0xea480, g[esp] + saved_unit);
        return true;
    }

    void finalize_item() {
        g[edi] = f.read(0xea484, g[esp] + item_handle);
        f.push(0xea488, g[edi]);
        call(0xea489, 0xb1a70);
        s.set(eax, f.read(0xea48e, g[esp] + mounted, 1), 1);
        if (!flags.logic(g[eax], 1)) return;
        g[edx] = f.read(0xea49a, g[esp] + marker);
        g[eax] = f.read(0xea49e, g[esi] + 0x14);
        f.push(0xea4a1, 1);
        f.push(0xea4a3, g[edx]);
        f.push(0xea4a4, g[eax]);
        s.set(ecx, flags.logic(0, 1), 1);
        g[ebx] = g[esp] + 0x78;
        call(0xea4ab, 0xbad60);
        f.object_table(0xea4b0);
        g[eax] = f.read(0xea4b9, g[esp] + saved_slot);
        g[eax] = f.read(0xea4bd, g[edx] + g[eax] + 8);
        g[edx] = f.read(0xea4c1, g[eax] + 0x12c);
        g[eax] = flags.plus(g[eax], 0x12c, 4);
        g[edx] = flags.logic(g[edx] | 0x400, 4);
        f.push(0xea4d2, 0);
        f.store(0xea4d4, g[eax], g[edx]);
        g[edx] = f.read(0xea4d6, g[esp] + 0x70);
        g[eax] = f.read(0xea4da, g[esi] + 0x14);
        g[ecx] = g[esp] + 0xd0;
        f.push(0xea4e4, g[ecx]);
        f.push(0xea4e5, g[edx]);
        f.push(0xea4e6, g[eax]);
        g[eax] = g[edi];
        call(0xea4e9, 0x102560);
    }

    bool keep_item() {
        g[ebx] = f.read(0xe9f7d, g[esp] + unit_handle);
        f.push(0xe9f84, g[ebx]);
        g[edx] = 1;
        call(0xe9f8a, 0xb18b0);
        if (flags.logic(g[eax], 1)) {
            alternate();
            return false;
        }
        s.set(eax, f.read(0xe9ff6, g[ebp] + offsetof(Action, override_count), 1), 1);
        if (flags.logic(g[eax], 1)) return false;
        s.set(eax, f.read(0xe9ffd, g[esp] + mounted, 1), 1);
        return flags.logic(g[eax], 1) || apply_velocity();
    }
    void release() {
        detach();
        seat_marker();
        if (keep_item()) {
            f.reached(1);
            finalize_item();
        } else {
            f.reached(2);
            g[ecx] = f.read(0xe9fcb, g[esp] + item_handle);
            f.push(0xe9fcf, g[ecx]);
            call(0xe9fd0, 0xba570);
        }
        g[eax] = f.read(0xe9fd5, g[esp] + unit_handle);
        f.push(0xe9fdc, 0);
        f.push(0xe9fde, 0);
        call(0xe9fe0, 0xd33a0);
        g[edi] = f.pop(0xe9fe5, Fields(s.memory, g[esp], 4));
    }
    Word run() {
        g[esp] = flags.minus(g[esp], locals, 4);
        g[eax] = f.read(0xe9e56, moves::object::globals::object_headers);
        g[ecx] = f.read(0xe9e5b, g[eax] + 0x44);
        g[eax] = flags.logic(f.read(0xe9e5e, g[esp] + 0xd0) & 0xffff, 4);
        f.push(0xe9e6a, g[ebx]);
        g[edx] = g[eax] * 3;
        f.push(0xe9e6e, g[ebp]);
        f.push(0xe9e6f, g[esi]);
        g[esi] = f.body(0xe9e70, g[ecx], g[edx]);
        {
            const Fields owner(s.memory, g[esi], action_offset + 2);
            g[eax] = f.field(0xe9e74, owner, 0);
            g[ebp] = signed_word(f.template field<2>(0xe9e76, owner, action_offset));
        }
        g[edx] = f.read(0xe9e7d, tag_table);
        g[ebx] = f.read(0xe9e83, g[esi] + g[ebp] + offsetof(Action, item));
        g[eax] = flags.shift(flags.logic(g[eax] & 0xffff, 4), 4, 4);
        g[eax] = f.read(0xe9e8f, g[eax] + g[edx] + 8);
        g[ebp] = flags.plus(g[ebp], g[esi], 4);
        g[edx] = flags.logic(none, 4);
        flags.minus(g[ebx], g[edx], 4);
        f.store(0xe9e9a, g[esp] + 0x60, g[esi]);
        f.store(0xe9e9e, g[esp] + 0x40, g[eax]);
        f.store(0xe9ea2, g[esp] + 0x30, g[ebx]);
        if (!flags.zf) release();
        else f.reached(0);
        g[esi] = f.pop(0xe9fe6, Fields(s.memory, g[esp], 4));
        f.store(0xe9fe7, g[ebp] + offsetof(Action, stage), 3, 1);
        const Fields stack(s.memory, g[esp], locals + 12);
        g[ebp] = f.pop(0xe9feb, stack);
        g[ebx] = f.pop(0xe9fec, stack);
        return f.finish(0xe9ff3, locals, 16, stack);
    }
};

template<class State, class Reference, class Route>
Word release(State &s, Reference reference, Route route) {
    return execute<0xe9e50>(s, reference, [&](moves::Frame<State> &frame) {
        return Release<State, Route>{{frame, route}}.run();
    });
}
} // namespace halo2::native_update_common::actions
