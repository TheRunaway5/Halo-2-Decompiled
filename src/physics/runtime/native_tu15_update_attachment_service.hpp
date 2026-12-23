#pragma once
#include "physics/runtime/native_tu15_update_service.hpp"
#include "physics/runtime/native_tu15_frame_root_flag.hpp"

namespace halo2::native_update_common::actions {
using moves::add_ss;

template<Word Entry, class State, class Route, bool CaptureRounding>
struct AttachmentCalls : Service<Entry, State, Route> {
    using Base = Service<Entry, State, Route>;
    using Base::f; using Base::s; using Base::g; using Base::flags; using Base::call;
    using Base::pop; using Base::leave; using Base::object_offset;
    decltype((s.xmm)) x = s.xmm;
    static constexpr Word headers = moves::object::globals::object_headers;
    static constexpr Word multiplier = 0x19660d, increment = 0x3c6ef35f;
    __m128 component(Word pc, const Fields &fields, Word offset) {
        return _mm_set_ss(fp::f(f.field(pc, fields, offset)));
    }

    // One random direction and one magnitude draw. Both seed writes are
    // visible, including if a table read or the later x87 work faults.
    void random_direction() {
        g[edi] = f.read(0xff886, 0x4f3cd8);
        g[edx] = flags.product(f.read(0xff88c, g[edi]), multiplier);
        g[edx] = flags.plus(g[edx], increment, 4);
        g[ecx] = flags.product(flags.right(g[edx], 16, 4, false), 0x402);
        g[ecx] = signed_word(flags.right(g[ecx], 16, 4, false));
        f.store(0xff8ab, g[edi], g[edx]);
        g[edx] = flags.product(g[edx], multiplier);
        g[ecx] = 0x44b8e8 + g[ecx] * 12;
        g[ebp] = f.read(0xff8bd, g[ecx]);
        f.store(0xff8bf, g[esp] + 12, g[ebp]);
        {
            const Fields yz(s.memory, g[ecx] + 4, 8);
            g[ebp] = f.field(0xff8c3, yz, 0);
            g[ecx] = f.field(0xff8c6, yz, 4);
        }
        f.store(0xff8c9, g[esp] + 20, g[ecx]);
        g[ecx] = g[edx] + increment;
        f.store(0xff8d3, g[edi], g[ecx]);
        g[ecx] = flags.logic(flags.right(g[ecx], 16, 4, false), 4);
    }
    void spin_scale() {
        auto &st = s.fp;
        {
            const Fields yz(s.memory, g[esi] + 4, 8);
            st.push(fp::ext(fp::f(f.field(0xff8da, yz, 4))));
            st.push(fp::ext(fp::f(f.field(0xff8dd, yz, 0))));
        }
        f.store(0xff8e0, g[esp] + 8, g[ecx]);
        st.push(fp::ext(fp::f(f.read(0xff8e4, g[esi]))));
        f.store(0xff8e6, g[esp] + 16, g[ebp]);
        // Only materialize the two temporary squares if one of the
        // original FLD instructions can overflow the caller's x87 stack.
        if (st.count > 6) {
            f.position(0xff8ea);
            st.push(st.st(1));
            st.st(0) = fp::mul(st.st(0), st.st(2));
            f.position(0xff8ee);
            st.push(st.st(3));
        }
        const auto yz = fp::add(fp::mul(st.st(1), st.st(1)), fp::mul(st.st(2), st.st(2)));
        st.st(2) = physics_solver_detail::root(fp::add(yz, fp::mul(st.st(0), st.st(0))));
        st.pop();
        st.pop();
        st.push(static_cast<long double>(fp::si(f.read(0xff902, g[esp] + 8))));
        if (flags.sf != flags.of)
            st.st(0) = fp::add(st.st(0), fp::ext(fp::f(f.read(0xff908, 0x46a0c8))));
        st.st(0) = fp::mul(st.st(0), fp::ext(fp::f(f.read(0xff90e, 0x46a160))));
        x[2] = f.scalar(0xff914, g[esp] + 20);
        st.st(1) = fp::mul(st.st(1), st.st(0));
        st.pop();
        st.st(0) = fp::mul(st.st(0), fp::ext(fp::f(f.read(0xff91c, 0x41c4cc))));
        // The combat caller publishes the FSTP rounding bit even if
        // the following store faults. LiveSupport keeps its prior C1.
        const auto magnitude = CaptureRounding
            ? native_tu15_x87::single_spill(st.st(0), st.status)
            : fp::u(fp::spill(st.st(0)));
        f.store(0xff922, g[esp] + 8, magnitude);
        st.pop();
    }

    Word impart_velocity() {
        f.object_table(0xff820);
        g[eax] = object_offset(g[ebx]);
        g[eax] = f.body(0xff833, g[edx], g[eax]);
        g[ecx] = f.read(0xff837, g[eax] + 0x14);
        g[esp] = flags.minus(g[esp], 16, 4);
        flags.minus(g[ecx], none, 4);
        f.reached(flags.zf);
        if (flags.zf) {
            constexpr Word load[]{0xff846, 0xff85a, 0xff86f};
            constexpr Word write[]{0xff852, 0xff867, 0xff87c};
            for (unsigned i = 0; i < 3; ++i) {
                x[0] = f.scalar(load[i], g[eax] + 0x88 + 4*i);
                x[0] = add_ss(x[0], f.scalar(load[i] + 8, g[esi] + 4*i));
                f.write_scalar(write[i], g[eax] + 0x88 + 4*i, x[0]);
            }
            f.push(0xff884, g[ebp]);
            f.push(0xff885, g[edi]);
            random_direction();
            spin_scale();
            {
                const Fields direction(s.memory, g[esp] + 8, 12);
                x[3] = component(0xff926, direction, 0);
                x[0] = x[3];
                x[0] = mul_ss(x[0], component(0xff92f, direction, 4));
                x[1] = x[3];
                x[1] = mul_ss(x[1], component(0xff938, direction, 8));
                x[2] = mul_ss(x[2], x[3]);
            }
            x[3] = add_ss(f.scalar(0xff942, g[eax] + 0x94), x[0]);
            f.write_scalar(0xff94e, g[eax] + 0x94, x[3]);
            x[0] = add_ss(f.scalar(0xff956, g[eax] + 0x98), x[1]);
            f.write_scalar(0xff962, g[eax] + 0x98, x[0]);
            x[0] = add_ss(f.scalar(0xff96a, g[eax] + 0x9c), x[2]);
            f.write_scalar(0xff976, g[eax] + 0x9c, x[0]);
            g[eax] = g[ebx];
            call(0xff980, 0x100d40);
            f.push(0xff985, g[ebx]);
            s.set(edx, flags.logic(0, 1), 1);
            call(0xff988, 0xbbbc0);
            const Fields saved(s.memory, g[esp], 8);
            g[edi] = f.pop(0xff98d, saved);
            g[ebp] = f.pop(0xff98e, saved);
        }
        return f.finish(0xff992, 16, 0, Fields(s.memory, g[esp] + 16, 4));
    }

    // Relative orientation and translation are independent records. Copy
    // the source before the parent and local transforms are composed.
    void basis() {
        const Fields axes(s.memory, g[ecx], 24);
        x[1] = component(0xbb9ae, axes, 12);
        x[1] = mul_ss(x[1], component(0xbb9b2, axes, 4));
        x[2] = component(0xbb9b7, axes, 16);
        x[2] = mul_ss(x[2], component(0xbb9bc, axes, 0));
        x[3] = component(0xbb9c0, axes, 12);
        x[3] = mul_ss(x[3], component(0xbb9c4, axes, 8));
        x[4] = component(0xbb9c9, axes, 20);
        x[4] = mul_ss(x[4], component(0xbb9ce, axes, 4));
        x[1] = _mm_sub_ss(x[1], x[2]);
        x[2] = component(0xbb9d7, axes, 20);
        x[2] = mul_ss(x[2], component(0xbb9dc, axes, 0));
        x[2] = _mm_sub_ss(x[2], x[3]);
        x[3] = component(0xbb9e4, axes, 16);
        x[3] = mul_ss(x[3], component(0xbb9e9, axes, 8));
    }
    Word compose() {
        g[esp] = flags.minus(g[esp], 0x9c, 4);
        f.push(0xbb916, g[edi]);
        x[0] = _mm_setzero_ps();
        f.object_table(0xbb91a);
        x[1] = f.scalar(0xbb923, 0x46a0d0);
        g[eax] = object_offset(g[esi]);
        g[ecx] = f.body(0xbb935, g[edx], g[eax]);
        constexpr Word identity[]{0x38, 0x3c, 0x4c, 0x5c, 0x40, 0x44, 0x48, 0x50, 0x54, 0x58};
        for (unsigned i = 0; i < std::size(identity); ++i)
            f.write_scalar(0xbb939 + 6*i, g[esp] + identity[i], x[i < 4]);
        g[eax] = g[ecx] + 0x64;
        g[edx] = f.read(0xbb978, g[eax]);
        f.store(0xbb97a, g[esp] + 0x60, g[edx]);
        g[edx] = f.read(0xbb97e, g[eax] + 4);
        f.store(0xbb981, g[esp] + 0x64, g[edx]);
        g[eax] = f.read(0xbb985, g[eax] + 8);
        f.store(0xbb988, g[esp] + 0x68, g[eax]);
        f.write_scalar(0xbb98c, g[esp] + 4, x[1]);
        g[eax] = g[ecx] + 0x7c;
        g[edx] = g[ecx] = flags.plus(g[ecx], 0x70, 4);
        g[edi] = f.read(0xbb99a, g[edx]);
        f.store(0xbb99c, g[esp] + 8, g[edi]);
        g[edi] = f.read(0xbb9a0, g[edx] + 4);
        f.store(0xbb9a3, g[esp] + 12, g[edi]);
        g[edx] = f.read(0xbb9a7, g[edx] + 8);
        f.store(0xbb9aa, g[esp] + 16, g[edx]);
        basis();
        f.write_scalar(0xbb9ee, g[esp] + 0x18, x[2]);
        f.write_scalar(0xbb9f4, g[esp] + 0x1c, x[1]);
        x[3] = _mm_sub_ss(x[3], x[4]);
        f.write_scalar(0xbb9fe, g[esp] + 0x14, x[3]);
        g[ecx] = f.read(0xbba04, g[eax]);
        f.store(0xbba06, g[esp] + 0x20, g[ecx]);
        g[edx] = f.read(0xbba0a, g[eax] + 4);
        f.store(0xbba0d, g[esp] + 0x24, g[edx]);
        g[eax] = f.read(0xbba11, g[eax] + 8);
        g[ecx] = g[esp] + 0x6c;
        f.push(0xbba18, g[ecx]);
        g[ecx] = f.read(0xbba19, g[esp] + 0xa8);
        g[edx] = g[esp] + 0x3c;
        f.store(0xbba24, g[esp] + 0x2c, g[eax]);
        for (Word i = 0; i < 3; ++i) f.write_scalar(0xbba28 + 6*i, g[esp] + 0x30 + 4*i, x[0]);
        call(0xbba3a, 0x145560);
        g[edx] = g[esp] + 0x6c;
        f.push(0xbba43, g[edx]);
        g[edx] = g[esp] + 8;
        g[ecx] = g[esp] + 0x70;
        call(0xbba4c, 0x145560);
        f.push(0xbba51, 0);
        f.push(0xbba53, 0);
        f.push(0xbba55, g[esi]);
        g[edx] = g[esp] + 0x94;
        g[ecx] = g[esp] + 0x7c;
        g[eax] = g[esp] + 0xa0;
        call(0xbba68, 0xb95d0);
        const Fields stack(s.memory, g[esp], 0xa4);
        g[edi] = f.pop(0xbba6d, stack);
        f.reached(0);
        return f.finish(0xbba74, 0x9c, 4, stack);
    }

    Word unlink() {
        f.push(0xbb8c0, g[ebx]);
        f.push(0xbb8c1, g[esi]);
        f.push(0xbb8c2, g[edi]);
        g[edi] = g[eax];
        g[eax] = f.read(0xbb8c5, headers);
        g[ecx] = f.read(0xbb8ca, g[eax] + 0x44);
        g[eax] = flags.logic(g[edi] & 0xffff, 4);
        g[edx] = g[eax] * 3;
        g[ebx] = f.body(0xbb8d7, g[ecx], g[edx]);
        g[eax] = f.read(0xbb8db, g[ebx] + 0x14);
        g[esi] = g[ecx] + g[edx]*4;
        g[eax] = object_offset(g[eax]);
        g[edx] = flags.plus(f.body(0xbb8e9, g[ecx], g[eax]), 16, 4);
        call(0xbb8f0, 0xc0680);
        f.store(0xbb8f5, g[esi] + 2, flags.logic(f.read(0xbb8f5, g[esi] + 2, 1) & 0x7f, 1), 1);
        g[edi] = pop(0xbb8f9);
        g[eax] = none;
        g[esi] = pop(0xbb8ff);
        f.store(0xbb900, g[ebx] + 0x14, g[eax]);
        f.store(0xbb903, g[ebx] + 0x18, g[eax], 1);
        f.reached(0);
        return leave(0xbb906, 0, ebx);
    }

    Word detach() {
        g[esp] = flags.minus(g[esp], 8, 4);
        f.push(0xbbac3, g[ebp]);
        f.push(0xbbac4, g[esi]);
        g[esi] = f.read(0xbbac5, headers);
        g[edx] = f.read(0xbbacb, g[esi] + 0x44);
        g[eax] = flags.logic(g[ebx] & 0xffff, 4);
        f.push(0xbbad5, g[edi]);
        g[edi] = flags.shift(g[eax] * 3, 2, 4);
        g[ebp] = f.read(0xbbadc, g[edx] + g[edi] + 8);
        g[eax] = f.read(0xbbae0, g[ebp] + 0x14);
        g[ecx] = object_offset(g[eax]);
        g[edx] = f.body(0xbbaee, g[edx], g[ecx]);
        f.store(0xbbaf2, g[esp] + 16, g[edx]);
        if (!native_frame_root_flag::transfer_port(f, 0xbbaf6u, 0xbbafbu, g[eax]))
            call(0xbbaf6, 0xbbd50);
        g[edx] = f.read(0xbbafb, g[esi] + 0x44);
        s.set(ecx, g[eax], 1);
        g[eax] = object_offset(f.read(0xbbb00, g[ebp] + 0x14));
        g[eax] = f.body(0xbbb0b, g[edx], g[eax]);
        g[edx] = tick::sx8(f.read(0xbbb0f, g[ebp] + 0x18, 1));
        g[esi] = signed_word(f.read(0xbbb13, g[eax] + 0x116, 2));
        g[edx] = flags.plus(flags.product(g[edx], 0x34), g[eax], 4);
        g[esi] = flags.plus(g[esi], g[edx], 4);
        flags.logic(g[ecx], 1);
        f.store(0xbbb23, g[esp] + 15, g[ecx], 1);
        f.reached(flags.zf);
        if (!flags.zf) {
            f.push(0xbbb29, 0);
            f.push(0xbbb2b, 0);
            f.push(0xbbb2d, 0);
            f.push(0xbbb2f, 1);
            f.push(0xbbb31, g[ebx]);
            call(0xbbb32, 0xc0f60);
        }
        g[eax] = g[ebx];
        call(0xbbb39, 0xbb8c0);
        f.push(0xbbb3e, g[esi]);
        g[esi] = g[ebx];
        call(0xbbb41, 0xbb910);
        s.set(eax, f.read(0xbbb46, g[esp] + 15, 1), 1);
        if (flags.logic(g[eax], 1)) {
            f.push(0xbbb4e, 0);
            f.push(0xbbb50, g[ebx]);
            call(0xbbb51, 0xba630);
        }
        s.set(eax, flags.right(f.read(0xbbb56, g[ebp] + 0xc0, 1), 7, 1, false), 1);
        if (!flags.logic(g[eax] & 1, 1)) {
            f.object_table(0xbbb63);
            s.set(ecx, f.read(0xbbb6c, g[edx] + g[edi] + 3, 1), 1);
            g[eax] = flags.shift(1, g[ecx] & 255, 4);
            flags.logic(g[eax], 1);
            if (!flags.sf) {
                f.push(0xbbb7b, g[ebx]);
                call(0xbbb7c, 0xba8c0);
            }
        }
        g[ecx] = f.read(0xbbb81, g[esp] + 16);
        g[eax] = g[ecx] + 0x94;
        g[ecx] = flags.plus(g[ecx], 0x88, 4);
        f.push(0xbbb91, g[ecx]);
        g[esi] = g[ebx];
        call(0xbbb94, 0xb9800);
        g[edi] = g[ebx];
        call(0xbbb9b, 0xb92c0);
        g[eax] = g[ebx];
        call(0xbbba2, 0xb9390);
        g[eax] = f.read(0xbbba7, g[ebp] + 4);
        {
            const Fields saved(s.memory, g[esp], 8);
            g[edi] = f.pop(0xbbbaa, saved);
            g[eax] = flags.logic(g[eax] & 0xfbffffff, 4);
            g[esi] = f.pop(0xbbbb0, saved);
        }
        f.store(0xbbbb1, g[ebp] + 4, g[eax]);
        const Fields stack(s.memory, g[esp], 16);
        g[ebp] = f.pop(0xbbbb4, stack);
        return f.finish(0xbbbb8, 8, 0, stack);
    }

    bool test_position() {
        g[eax] = g[esp] + 0x14;
        f.push(0xbe224, g[eax]);
        f.push(0xbe225, g[edx]);
        f.store(0xbe226, g[esp] + 0x40, 0xffff, 2);
        x[0] = f.scalar(0xbe22d, g[esi] + 0x64);
        x[0] = _mm_sub_ss(x[0], f.scalar(0xbe232, g[ecx]));
        f.write_scalar(0xbe236, g[esp] + 16, x[0]);
        x[0] = f.scalar(0xbe23c, g[esi] + 0x68);
        x[0] = _mm_sub_ss(x[0], f.scalar(0xbe241, g[ecx] + 4));
        f.push(0xbe246, g[edi]);
        g[eax] = g[esp] + 0x14;
        f.push(0xbe24b, g[eax]);
        f.write_scalar(0xbe24c, g[esp] + 0x1c, x[0]);
        x[0] = f.scalar(0xbe252, g[esi] + 0x6c);
        x[0] = _mm_sub_ss(x[0], f.scalar(0xbe257, g[ecx] + 8));
        f.push(0xbe25c, g[ecx]);
        f.push(0xbe25d, 0x20800005);
        s.set(ebx, flags.logic(0, 1), 1);
        f.write_scalar(0xbe264, g[esp] + 0x28, x[0]);
        call(0xbe26a, 0x16c620);
        if (!flags.logic(g[eax], 1) && flags.minus(f.read(0xbe273, g[esi] + 0x2c, 2), none, 2))
            return true;
        if (!flags.minus(f.read(0xbe27a, g[esp] + 0x34, 2), none, 2)) return false;
        f.push(0xbe282, 0);
        g[ecx] = g[esp] + 0x34;
        f.push(0xbe288, g[ecx]);
        f.push(0xbe289, g[edi]);
        g[edx] = flags.logic(0, 4);
        g[ecx] = flags.logic(0, 4);
        g[eax] = g[esp] + 0x28;
        call(0xbe292, 0xb95d0);
        return true;
    }
    Word place() {
        g[esp] = flags.minus(g[esp], 0x68, 4);
        g[edx] = f.read(0xbe203, headers);
        g[edx] = f.read(0xbe209, g[edx] + 0x44);
        f.push(0xbe20c, g[ebx]);
        f.push(0xbe20d, g[esi]);
        g[eax] = object_offset(g[edi]);
        g[esi] = f.body(0xbe218, g[edx], g[eax]);
        g[edx] = f.read(0xbe21c, g[esp] + 0x74);
        const bool valid = test_position();
        f.reached(valid);
        const Word pc = valid ? 0xbe297 : 0xbe2a1;
        const Fields stack(s.memory, g[esp], 0x74);
        g[esi] = f.pop(pc, stack);
        s.set(eax, valid ? 1 : g[ebx], 1);
        g[ebx] = f.pop(pc + 3, stack);
        return f.finish(pc + 7, 0x68, 4, stack);
    }
    Word run() {
        if constexpr (Entry == 0xff820) return impart_velocity();
        if constexpr (Entry == 0xbb910) return compose();
        if constexpr (Entry == 0xbb8c0) return unlink();
        if constexpr (Entry == 0xbbac0) return detach();
        if constexpr (Entry == 0xbe200) return place();
    }
};
template<Word Entry, class State, class Route>
using AttachmentService = AttachmentCalls<Entry, State, Route, false>;
template<Word Entry, class State, class Route>
using CombatAttachment = AttachmentCalls<Entry, State, Route, true>;
} // namespace halo2::native_update_common::actions
