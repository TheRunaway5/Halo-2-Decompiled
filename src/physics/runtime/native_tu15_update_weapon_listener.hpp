#pragma once

#include "physics/runtime/native_tu15_update_service.hpp"
#include "physics/runtime/native_tu15_frame_packed_color.hpp"

namespace halo2::native_update_common::actions {

// The player command callbacks query the same weapon flags at +0x12c.
// One uses a byte and accepts NONE. The other does a full word load.
template<Word Entry, class State, class Route>
struct WeaponListener : Service<Entry, State, Route> {
    using Base = Service<Entry, State, Route>;
    using Base::f; using Base::s; using Base::g; using Base::flags;
    using Base::call; using Base::leave;
    using Base::pop;
    static constexpr Word definition_flags = 0x12c;

    template<bool Optional>
    Word weapon_flag() {
        if constexpr (Optional) {
            s.set(eax, flags.logic(0, 1), 1);
            flags.minus(g[ecx], none, 4);
            if (flags.zf) return leave(0x1063ca, 0);
            g[ecx] = flags.logic(g[ecx] & 0xffff, 4);
            g[eax] = g[ecx] * 3;
        }
        g[ecx] = f.read(Optional ? 0x1063a0 : 0x1063d0, 0x4ecbd0);
        g[edx] = f.read(Optional ? 0x1063a6 : 0x1063d6, g[ecx] + 68);
        if constexpr (!Optional) g[eax] = this->object_offset(g[eax]);
        g[eax] = f.read(Optional ? 0x1063a9 : 0x1063e1, g[edx] + 4 * g[eax] + 8);
        g[ecx] = f.read(Optional ? 0x1063ad : 0x1063e5, g[eax]);
        g[edx] = f.read(Optional ? 0x1063af : 0x1063e7, 0x4f0414);
        g[ecx] = this->tag_offset(g[ecx]);
        g[eax] = this->tag(Optional ? 0x1063be : 0x1063f6, g[edx], g[ecx]);
        if constexpr (Optional)
            s.set(eax, f.read(0x1063c2, g[eax] + definition_flags + 3, 1), 1);
        else {
            g[eax] = f.read(0x1063fa, g[eax] + definition_flags);
            g[eax] = flags.right(g[eax], 28, 4, false);
        }
        s.set(eax, flags.logic(g[eax] & 1, 1), 1);
        return leave(Optional ? 0x1063ca : 0x106405, 0);
    }

    static constexpr Word sound_state = 0x4f2c50;
    static constexpr Word listeners = 0x88, listener_stride = 72;
    static constexpr Word active = 6, position = 48;
    static constexpr Word listener_position = 0x4f54f0;
    Word stack(Word pc, Word offset) { return f.read(pc, g[esp] + offset); }
    void save(Word pc, Word offset, Word value) { f.store(pc, g[esp] + offset, value); }
    __m128 number(Word pc, Word at) { return _mm_set_ss(fp::f(f.read(pc, at))); }
    void spill(Word pc, Word offset, __m128 v) { save(pc, offset, fp::u(_mm_cvtss_f32(v))); }

    // Project the listener displacement onto the projectile segment.
    // The zero direction follows the source's non-dividing path. Keep
    // each reload in order since the original inputs can alias the stack.
    void project() {
        auto &x = s.xmm;
        x[1] = number(0x18c612, g[edi] + 8);
        x[5] = number(0x18c617, g[edi] + 4);
        x[2] = number(0x18c61c, g[esi] + position);
        x[3] = number(0x18c621, g[esi] + position + 4);
        x[4] = number(0x18c626, g[esi] + position + 8);
        x[2] = _mm_sub_ss(x[2], number(0x18c62b, g[ebx]));
        x[3] = _mm_sub_ss(x[3], number(0x18c62f, g[ebx] + 4));
        x[4] = _mm_sub_ss(x[4], number(0x18c634, g[ebx] + 8));
        spill(0x18c639, 72, x[0]);
        x[0] = number(0x18c63f, g[edi]);
        x[5] = mul_ss(x[5], x[5]);
        x[6] = mul_ss(x[1], x[1]);
        x[5] = moves::add_ss(x[5], x[6]);
        x[6] = _mm_setzero_ps();
        x[0] = mul_ss(x[0], x[0]);
        x[5] = moves::add_ss(x[5], x[0]);
        flags.scalar_compare(x[5], x[6], true);
        s.set(eax, flags.bits() | 2, 1, 8);
        flags.logic((g[eax] >> 8) & 0x44, 1);
        spill(0x18c664, 20, x[2]);
        spill(0x18c66a, 24, x[3]);
        spill(0x18c670, 28, x[4]);
        if (!flags.pf) {
            g[ecx] = stack(0x18c6d3, 20);
            g[edx] = stack(0x18c6d7, 24);
            g[eax] = stack(0x18c6db, 28);
            save(0x18c6df, 8, g[ecx]);
            x[2] = number(0x18c6e3, g[esp] + 8);
            save(0x18c6e9, 12, g[edx]);
            x[3] = number(0x18c6ed, g[esp] + 12);
            save(0x18c6f3, 16, g[eax]);
            x[4] = number(0x18c6f7, g[esp] + 16);
            x[5] = x[7] = x[6];
            return;
        }
        x[6] = number(0x18c678, g[edi]);
        x[7] = number(0x18c67c, g[edi] + 8);
        x[6] = mul_ss(x[6], x[2]);
        x[1] = mul_ss(x[1], x[4]);
        x[1] = moves::add_ss(x[1], x[6]);
        x[6] = number(0x18c68d, g[edi] + 4);
        x[6] = mul_ss(x[6], x[3]);
        x[1] = moves::add_ss(x[1], x[6]);
        x[6] = number(0x18c69a, g[edi] + 4);
        x[1] = _mm_div_ss(x[1], x[5]);
        x[5] = number(0x18c6a3, g[edi]);
        x[5] = mul_ss(x[5], x[1]);
        x[6] = mul_ss(x[6], x[1]);
        x[7] = mul_ss(x[7], x[1]);
        x[2] = _mm_sub_ss(x[2], x[5]);
        x[3] = _mm_sub_ss(x[3], x[6]);
        x[4] = _mm_sub_ss(x[4], x[7]);
        spill(0x18c6bf, 8, x[2]);
        spill(0x18c6c5, 12, x[3]);
        spill(0x18c6cb, 16, x[4]);
    }

    // Reject points behind the start, at or past the end, or outside
    // the audible radius. TU1.5 rejects unordered comparisons here too.
    bool within_radius() {
        auto &x = s.xmm;
        x[1] = number(0x18c703, g[edi] + 8);
        x[1] = mul_ss(x[1], x[7]);
        x[7] = number(0x18c70c, g[edi] + 4);
        x[7] = mul_ss(x[7], x[6]);
        x[6] = number(0x18c715, g[edi]);
        x[1] = moves::add_ss(x[1], x[7]);
        x[6] = mul_ss(x[6], x[5]);
        x[1] = moves::add_ss(x[1], x[6]);
        flags.scalar_compare(x[1], number(0x18c725, 0x46a0e8), false);
        if (flags.cf) return false;
        x[6] = number(0x18c732, g[edi] + 4);
        x[5] = number(0x18c737, g[edi] + 8);
        x[7] = mul_ss(x[6], x[6]);
        x[6] = mul_ss(x[5], x[5]);
        x[7] = moves::add_ss(x[7], x[6]);
        x[7] = moves::add_ss(x[7], x[0]);
        flags.scalar_compare(x[7], x[1], false);
        if (flags.cf || flags.zf) return false;
        x[0] = mul_ss(x[4], x[4]);
        x[1] = mul_ss(x[3], x[3]);
        x[0] = moves::add_ss(x[0], x[1]);
        x[1] = mul_ss(x[2], x[2]);
        x[0] = moves::add_ss(x[0], x[1]);
        x[1] = number(0x18c778, g[esp] + 72);
        x[2] = mul_ss(x[1], x[1]);
        flags.scalar_compare(x[2], x[0], false);
        spill(0x18c788, 76, x[0]);
        return !flags.cf && !flags.zf;
    }

    void pass_point() {
        auto &st = s.fp;
        st.push(fp::ext(fp::f(stack(0x18c794, 76))));
        g[eax] = f.read(0x18c798, g[edi] + 8);
        st.st(0) = physics_solver_detail::root(st.st(0));
        g[ecx] = f.read(0x18c79d, g[edi]);
        g[edx] = f.read(0x18c79f, g[edi] + 4);
        save(0x18c7a2, 28, g[eax]);
        g[eax] = g[esp] + 20;
        save(0x18c7aa, 20, g[ecx]);
        save(0x18c7ae, 24, g[edx]);
        st.st(0) = -st.st(0);
        // The x87 multiplies by the unrounded negative distance, then
        // adds each listener coordinate before a single-precision spill.
        for (Word i = 0; i < 3; ++i) {
            const Word pc = 0x18c7b4 + 13 * i;
            st.push(fp::ext(fp::f(stack(pc, 8 + 4 * i))));
            st.st(0) = fp::mul(st.st(0), st.st(1));
            const Word bits = f.read(pc + 6, g[esi] + position + 4 * i);
            st.st(0) = fp::add(st.st(0), fp::ext(fp::f(bits)));
            save(pc + 9, 32 + 4 * i, fp::u(fp::spill(st.st(0))));
            st.pop();
        }
        st.pop();
        call(0x18c7dd, 0x30bd0);
    }

    Word emit() {
        g[eax] = g[esp] + 20;
        if (!native_frame_packed_color::transfer_port(f, 0x18c7e6u, 0x18c7ebu))
            call(0x18c7e6, 0x18bbc0);
        g[ecx] = f.read(0x18c7eb, 0x474d04);
        g[edx] = f.read(0x18c7f1, g[ecx]);
        s.xmm[0] = number(0x18c7f3, 0x46a0d0);
        save(0x18c7fb, 44, g[eax]);
        g[eax] = f.read(0x18c7ff, g[ecx] + 4);
        g[ecx] = f.read(0x18c802, g[ecx] + 8);
        save(0x18c805, 52, g[eax]);
        g[eax] = stack(0x18c809, 84);
        save(0x18c80d, 48, g[edx]);
        g[edx] = f.read(0x18c811, g[eax]);
        g[eax] = f.read(0x18c813, g[eax] + 4);
        save(0x18c816, 60, g[edx]);
        f.push(0x18c81a, g[ebp]);
        g[edx] = g[esp] + 36;
        save(0x18c81f, 60, g[ecx]);
        save(0x18c823, 68, g[eax]);
        call(0x18c827, 0x18c3e0);
        g[esi] = pop(0x18c82c);
        s.set(eax, 1, 1);
        g[ebp] = pop(0x18c82f);
        g[esp] = flags.plus(g[esp], 60, 4);
        return leave(0x18c833, 16);
    }

    Word reject(bool clear = true) {
        if (clear) s.set(eax, flags.logic(0, 1), 1);
        g[esi] = pop(0x18c838);
        g[ebp] = pop(0x18c839);
        g[esp] = flags.plus(g[esp], 60, 4);
        return leave(0x18c83d, 16);
    }

    Word listener() {
        g[edx] = f.read(0x18c5b0, sound_state);
        g[esp] = flags.minus(g[esp], 60, 4);
        f.push(0x18c5b9, g[ebp]);
        g[ebp] = stack(0x18c5ba, 68);
        g[ecx] = g[ebp] * 9;
        f.push(0x18c5c2, g[esi]);
        g[esi] = g[edx] + listeners + g[ebp] * listener_stride;
        s.set(ecx, f.read(0x18c5ca, g[esi] + active, 1), 1);
        s.set(eax, flags.logic(0, 1), 1);
        if (!flags.logic(g[ecx] & 0xff, 1)) return reject(false);

        g[eax] = g[ebp];
        call(0x18c5d9, 0x158290);
        g[ecx] = g[eax];
        g[edx] = flags.shift(1, g[ecx] & 0xff, 4);
        if (flags.logic(g[edx] & 3, 1)) {
            g[eax] = flags.logic(none, 4);
            flags.minus(g[ebp], none, 4);
            if (!flags.zf) {
                g[eax] = f.read(0x18c5f4, listener_position);
                g[eax] = f.read(0x18c5f9, g[eax] + 12 + g[ebp] * 4);
            }
            flags.minus(stack(0x18c5fd, 76), g[eax], 4);
            if (flags.zf) return reject();
        }
        g[ebp] = stack(0x18c607, 80);
        g[eax] = g[ebp];
        call(0x18c60d, 0x21f740);
        project();
        if (!within_radius()) return reject();
        pass_point();
        return emit();
    }

    Word run() {
        if constexpr (Entry == 0x106390) return weapon_flag<true>();
        else if constexpr (Entry == 0x1063d0) return weapon_flag<false>();
        else {
            static_assert(Entry == 0x18c5b0);
            return listener();
        }
    }
};
} // namespace halo2::native_update_common::actions
