#pragma once

// TU1.5 2E81E0, the segment/capsule test. Keep the source's rounded
// vector lanes, extended comparisons and aligned exception-chain frame.
// The two projection services and sphere fallback remain the live owners.
#include "physics/runtime/native_tu15_update_estimates.hpp"
#include "physics/runtime/native_tu15_packed_sse.hpp"

namespace halo2::native_update_common::actions {
namespace packed = native_packed_sse;
using moves::add_ss;

// Estimate replay is shared with the four-axis constraint initializer.

template<class State, class Route, class Estimate>
struct Capsule : Calls<0x2e81e0, State, Route> {
    using Base = Calls<0x2e81e0, State, Route>;
    using Base::f; using Base::s; using Base::g; using Base::flags; using Base::call;
    Estimates<3> &estimates;
    Estimate service;
    decltype((s.xmm)) x = s.xmm;
    decltype((s.fp)) st = s.fp;
    static constexpr Word scratch = 0x10, distance = 0x14, fraction = 0x18, projection = 0x1c;
    static constexpr Word axis = 0x20, end = 0x30, start = 0x40, sample = 0x50, ray_end = 0x60;
    static constexpr Word unit_vector = 0x41c500, one = 0x46a0d0, zero = 0x46a0e8;

    __m128 load(Word pc, Word address) {
        f.position(pc);
        const Fields field(s.memory, address, 16);
        __m128 value;
        if (field.bytes.size() == 16) std::memcpy(&value, field.bytes.data(), 16);
        else value = fp::v(s.memory, address);
        if (f.trace) {
            std::array<Word, 4> bits;
            std::memcpy(bits.data(), &value, 16);
            for (Word i = 0; i < 4; ++i)
                f.trace->events.push_back({0, pc, address + 4*i, 4, bits[i]});
        }
        return value;
    }
    void store(Word pc, Word address, __m128 value) {
        f.position(pc);
        std::array<std::uint64_t, 2> bits;
        std::memcpy(bits.data(), &value, 16);
        for (Word i = 0; i < 2; ++i) {
            fp::w(s.memory, s.observe, pc, address + 8*i, 8, bits[i]);
            if (f.trace) f.trace->events.push_back(tick::wide_event(1, pc, address + 8*i, 8, &bits[i]));
        }
    }

    void estimate(Word pc, unsigned dest) {
        estimates.invoke<0x2e81e0>(f, service, pc, dest);
    }
    long double real(Word pc, Word address) { return fp::ext(fp::f(f.read(pc, address))); }
    void spill(Word pc, Word address) {
        f.position(pc);
        f.store(pc, address, fp::u(fp::spill(st.st(0))));
        st.pop();
    }
    void test_status(Word mask) {
        s.set(eax, st.word(), 2);
        flags.logic((g[eax] >> 8) & mask, 1);
    }
    void compare(Word pc, Word address, Word mask) {
        st.comparison(real(pc, address), 1);
        test_status(mask);
    }
    // The intermediate sum retains three upper lanes. The shuffle of z
    // provides the upper lanes of the final result.
    void sum_xyz(unsigned temp) {
        x[temp] = add_ss(packed::broadcast<1>(x[0]), x[0]);
        x[0] = add_ss(packed::broadcast<2>(x[0]), x[temp]);
    }

    void enter() {
        f.push(0x2e81e0, g[ebp]);
        g[ebp] = g[esp];
        g[esp] = flags.logic(g[esp] & ~15u, 4);
        f.push(0x2e81e6, 0xffffffff);
        f.push(0x2e81e8, 0x37df8b);
        g[eax] = f.read(0x2e81ed, s.fs_base);
        f.push(0x2e81f3, g[eax]);
        f.store(0x2e81f4, s.fs_base, g[esp]);
        g[esp] = flags.minus(g[esp], 0xb8, 4);
        f.push(0x2e8201, g[ebx]);
        g[ebx] = f.read(0x2e8202, g[ebp] + 12);
        f.push(0x2e8205, g[esi]);
        f.push(0x2e8206, g[edi]);
        g[esi] = g[ecx];
        g[ecx] = g[esp] + end;
        f.push(0x2e820d, g[ecx]);
        g[eax] = g[esi] + 0x20;
        f.push(0x2e8211, g[eax]);
        g[edi] = g[esi] + 0x10;
        f.push(0x2e8215, g[edi]);
        f.push(0x2e8216, g[ebx]);
        g[ecx] = g[esi];
        call(0x2e8219, 0x2e7ff0);
    }

    bool outside() {
        x[7] = load(0x2e821e, g[ebx]);
        x[1] = load(0x2e8221, g[esp] + end);
        x[0] = packed::subtract(x[7], x[1]);
        x[0] = packed::multiply(x[0], x[0]);
        sum_xyz(1);
        store(0x2e8242, g[esp] + axis, x[0]);
        x[0] = _mm_move_ss(x[0], _mm_sqrt_ss(x[0]));
        f.write_scalar(0x2e824b, g[esp] + axis, x[0]);
        x[0] = load(0x2e8251, g[esp] + axis);
        g[edx] = g[esp] + scratch;
        f.write_scalar(0x2e825a, g[edx], x[0]);
        st.push(real(0x2e825e, g[esp] + scratch));
        compare(0x2e8262, g[esi] + 12, 5);
        return flags.pf;
    }

    bool close_enough() {
        x[6] = load(0x2e8270, g[ebx] + 16);
        x[1] = load(0x2e8274, g[edi]);
        x[0] = load(0x2e8277, g[esi] + 0x20);
        g[eax] = g[esp] + 0x80;
        f.push(0x2e8282, g[eax]);
        g[ecx] = g[esp] + 0x74;
        f.push(0x2e8287, g[ecx]);
        g[edx] = g[esp] + 0x24;
        f.push(0x2e828c, g[edx]);
        g[eax] = g[esp] + 0x24;
        f.push(0x2e8291, g[eax]);
        g[ecx] = g[esp] + 0x24;
        f.push(0x2e8296, g[ecx]);
        g[edx] = g[esp] + 0x34;
        f.push(0x2e829b, g[edx]);
        f.push(0x2e829c, g[edi]);
        g[eax] = g[esp] + 0x6c;
        f.push(0x2e82a1, g[eax]);
        store(0x2e82a2, g[esp] + 0x50, x[0]);
        store(0x2e82a7, g[esp] + 0x80, x[6]);
        x[0] = packed::subtract(x[0], x[1]);
        x[6] = packed::subtract(x[6], x[7]);
        f.push(0x2e82b5, g[ebx]);
        g[ecx] = g[esi];
        f.store(0x2e82b8, g[esp] + 0x38, 0x7f7fffff);
        store(0x2e82c0, g[esp] + 0x74, x[6]);
        store(0x2e82c5, g[esp] + 0x64, x[1]);
        store(0x2e82ca, g[esp] + 0x44, x[0]);
        call(0x2e82cf, 0x2e7e20);
        st.push(real(0x2e82d4, g[esi] + 12));
        f.position(0x2e82d7);
        st.push(st.st(0));
        st.st(0) = fp::mul(st.st(0), st.st(1));
        st.push(real(0x2e82db, g[esp] + distance));
        st.comparison(st.st(1), 2);
        s.set(eax, st.word(), 2);
        st.pop();
        flags.logic((g[eax] >> 8) & 0x41, 1);
        return !flags.zf;
    }

    void normalize_axis() {
        x[5] = load(0x2e82ee, g[esp] + axis);
        x[0] = packed::multiply(x[5], x[5]);
        x[1] = add_ss(packed::broadcast<1>(x[0]), x[0]);
        x[2] = packed::broadcast<2>(x[0]);
        g[ecx] = g[esp] + scratch;
        x[2] = add_ss(x[2], x[1]);
        f.write_scalar(0x2e8313, g[ecx], x[2]);
        st.push(real(0x2e8317, g[esp] + scratch));
        compare(0x2e831b, 0x41c4ec, 0x41);
        if (!flags.zf) {
            st.push(real(0x2e839e, zero));
            x[1] = _mm_setzero_ps();
            return;
        }
        sum_xyz(1);
        store(0x2e833b, g[esp] + axis, x[0]);
        estimate(0x2e8340, 1);
        f.write_scalar(0x2e8344, g[esp] + axis, x[1]);
        x[4] = load(0x2e834a, g[esp] + axis);
        f.store(0x2e834f, g[esp] + scratch, 0x3f000000);
        x[2] = f.scalar(0x2e8357, g[esp] + scratch);
        f.store(0x2e835d, g[esp] + scratch, 0x40400000);
        x[3] = f.scalar(0x2e8365, g[esp] + scratch);
        x[1] = mul_ss(mul_ss(x[0], x[4]), x[4]);
        x[3] = _mm_sub_ss(x[3], x[1]);
        x[2] = packed::broadcast<0>(mul_ss(mul_ss(x[2], x[4]), x[3]));
        g[edx] = g[esp] + scratch;
        x[0] = mul_ss(x[0], x[2]);
        x[1] = x[2];
        f.write_scalar(0x2e8391, g[edx], x[0]);
        st.push(real(0x2e8395, g[esp] + scratch));
        x[1] = packed::multiply(x[1], x[5]);
    }

    // Closest approach along the direction perpendicular to the axis.
    // Keep the axis length live on the x87 stack through the bounds test.
    bool advance() {
        x[0] = packed::multiply(x[6], x[1]);
        sum_xyz(2);
        g[eax] = g[esp] + scratch;
        f.write_scalar(0x2e83c4, g[eax], x[0]);
        st.push(real(0x2e83c8, g[esp] + scratch));
        st.st(0) = -st.st(0);
        g[ecx] = g[esp] + scratch;
        spill(0x2e83d2, g[esp] + scratch);
        x[0] = f.scalar(0x2e83d6, g[esp] + scratch);
        st.push(real(0x2e83dc, g[esi] + 12));
        x[0] = packed::broadcast<0>(x[0]);
        f.position(0x2e83e3);
        st.push(st.st(0));
        x[0] = packed::multiply(x[0], x[1]);
        st.st(1) = fp::mul(st.st(1), st.st(0));
        st.pop();
        x[6] = packed::add(x[6], x[0]);
        x[0] = packed::multiply(x[6], x[6]);
        st.st(0) = fp::sub(st.st(0), real(0x2e83f3, g[esp] + distance));
        x[2] = add_ss(packed::broadcast<1>(x[0]), x[0]);
        st.st(0) = physics_solver_detail::root(st.st(0));
        x[0] = add_ss(packed::broadcast<2>(x[0]), x[2]);
        store(0x2e840c, g[esp] + axis, x[0]);
        estimate(0x2e8411, 2);
        f.store(0x2e8415, g[esp] + scratch, 0x3f000000);
        x[4] = f.scalar(0x2e841d, g[esp] + scratch);
        f.store(0x2e8423, g[esp] + scratch, 0x40400000);
        x[3] = f.scalar(0x2e842b, g[esp] + scratch);
        f.write_scalar(0x2e8431, g[esp] + axis, x[2]);
        x[2] = load(0x2e8437, g[esp] + axis);
        x[0] = mul_ss(mul_ss(x[0], x[2]), x[2]);
        store(0x2e8444, g[esp] + 0x70, x[3]);
        x[3] = _mm_sub_ss(x[3], x[0]);
        x[0] = mul_ss(mul_ss(x[4], x[2]), x[3]);
        f.write_scalar(0x2e8458, g[ecx], x[0]);
        store(0x2e845c, g[esp] + 0x80, x[4]);
        st.st(0) = fp::mul(st.st(0), real(0x2e8464, g[esp] + scratch));
        st.push(real(0x2e8468, g[esp] + fraction));
        st.st(0) = fp::sub(st.st(0), st.st(1));
        spill(0x2e846e, g[esp] + fraction);
        st.pop();
        st.push(real(0x2e8474, g[esp] + fraction));
        compare(0x2e8478, one, 0x41);
        if (!flags.zf) return true;
        st.pop();
        return false;
    }

    bool on_segment() {
        x[4] = load(0x2e84a4, g[esp] + start);
        g[eax] = f.read(0x2e84a9, g[esp] + fraction);
        x[3] = load(0x2e84ad, unit_vector);
        x[5] = load(0x2e84b4, g[esp] + ray_end);
        x[0] = packed::multiply(x[4], x[1]);
        sum_xyz(2);
        f.store(0x2e84d2, g[esp] + distance, g[eax]);
        g[edx] = g[esp] + scratch;
        f.write_scalar(0x2e84da, g[edx], x[0]);
        x[0] = packed::broadcast<0>(f.scalar(0x2e84de, g[esp] + distance));
        x[2] = packed::subtract(x[3], x[0]);
        x[0] = packed::multiply(x[0], x[5]);
        x[2] = packed::add(packed::multiply(x[2], x[7]), x[0]);
        x[0] = packed::multiply(x[2], x[1]);
        store(0x2e84fd, g[esp] + sample, x[2]);
        sum_xyz(2);
        g[ecx] = g[esp] + distance;
        f.write_scalar(0x2e8519, g[ecx], x[0]);
        st.push(real(0x2e851d, g[esp] + distance));
        st.st(0) = fp::sub(st.st(0), real(0x2e8521, g[esp] + scratch));
        spill(0x2e8525, g[esp] + distance);
        st.push(real(0x2e8529, g[esp] + fraction));
        compare(0x2e852d, zero, 1);
        if (!flags.zf) return false;
        st.push(real(0x2e853e, g[esp] + distance));
        compare(0x2e8542, zero, 0x41);
        if (!flags.zf) return false;
        st.push(real(0x2e8553, g[esp] + distance));
        st.comparison(st.st(1), 1);
        test_status(5);
        return !flags.pf;
    }

    void interior_hit() {
        st.push(real(0x2e8564, g[esp] + distance));
        f.push(0x2e8568, g[ecx]);
        st.st(0) = physics_solver_detail::divide(st.st(0), st.st(1));
        g[ecx] = g[esp] + 0x64;
        spill(0x2e856f, g[esp]);
        st.pop();
        call(0x2e8574, 0x1ce520);
        x[0] = packed::broadcast<0>(load(0x2e8579, g[esp] + ray_end));
        x[1] = x[0];
        x[1] = packed::multiply(x[1], load(0x2e8585, g[esp] + end));
        x[2] = x[1];
        x[1] = packed::subtract(load(0x2e858d, unit_vector), x[0]);
        x[1] = packed::multiply(x[1], load(0x2e8597, g[esp] + start));
        x[1] = packed::add(x[1], x[2]);
        g[eax] = f.read(0x2e859f, g[ebp] + 16);
        g[edx] = f.read(0x2e85a2, g[esp] + fraction);
        x[0] = x[1];
        x[1] = packed::subtract(load(0x2e85a9, g[esp] + sample), x[0]);
        x[0] = packed::multiply(x[1], x[1]);
        x[2] = add_ss(packed::broadcast<1>(x[0]), x[0]);
        x[3] = packed::broadcast<2>(x[0]);
        x[0] = add_ss(x[3], x[2]);
        store(0x2e85d0, g[esp] + start, x[0]);
        estimate(0x2e85d5, 2);
        f.write_scalar(0x2e85d9, g[esp] + start, x[2]);
        x[2] = load(0x2e85df, g[esp] + start);
        x[3] = x[0] = mul_ss(mul_ss(x[0], x[2]), x[2]);
        x[3] = x[0] = _mm_sub_ss(load(0x2e85ef, g[esp] + 0x70), x[3]);
        x[0] = load(0x2e85fb, g[esp] + 0x80);
        x[0] = mul_ss(mul_ss(x[0], x[2]), x[3]);
        x[2] = packed::multiply(packed::broadcast<0>(x[0]), x[1]);
        store(0x2e8615, g[eax], x[2]);
        f.store(0x2e8618, g[eax] + 0x14, g[edx]);
        f.store(0x2e861b, g[eax] + 0x10, 0xffffffff);
    }

    bool endpoint_needed() {
        x[0] = packed::multiply(x[7], x[1]);
        sum_xyz(1);
        g[eax] = g[esp] + projection;
        f.write_scalar(0x2e865c, g[eax], x[0]);
        st.push(real(0x2e8660, g[esp] + projection));
        st.st(0) = fp::sub(st.st(0), real(0x2e8664, g[esp] + scratch));
        x[2] = load(0x2e8668, g[esp] + end);
        g[ecx] = g[esp] + projection;
        st.st(0) = physics_solver_detail::divide(st.st(0), st.st(1));
        spill(0x2e8673, g[esp] + projection);
        x[0] = packed::broadcast<0>(f.scalar(0x2e8677, g[esp] + projection));
        x[3] = packed::subtract(x[3], x[0]);
        st.pop();
        x[0] = packed::multiply(x[0], x[2]);
        x[1] = packed::add(packed::multiply(x[3], x[4]), x[0]);
        x[0] = packed::subtract(x[7], x[1]);
        x[0] = packed::multiply(x[0], x[0]);
        sum_xyz(1);
        store(0x2e86ae, g[esp] + end, x[0]);
        x[0] = _mm_move_ss(x[0], _mm_sqrt_ss(x[0]));
        f.write_scalar(0x2e86b7, g[esp] + end, x[0]);
        x[0] = load(0x2e86bd, g[esp] + end);
        f.write_scalar(0x2e86c2, g[ecx], x[0]);
        st.push(real(0x2e86c6, g[esp] + projection));
        compare(0x2e86ca, g[esi] + 12, 0x41);
        if (!flags.zf) return true;
        st.push(real(0x2e86d4, g[esp] + fraction));
        compare(0x2e86d8, zero, 5);
        return flags.pf;
    }

    Word endpoint() {
        st.push(real(0x2e86e9, g[esp] + distance));
        g[edi] = flags.logic(0, 4);
        st.comparison(real(0x2e86ef, zero), 1);
        f.store(0x2e86f5, g[esp] + 0xb4, g[edi]);
        test_status(0x41);
        const auto center = flags.pf ? x[2] : x[4];
        x[7] = packed::subtract(x[7], center);
        x[5] = packed::subtract(x[5], center);
        g[edx] = f.read(0x2e8711, g[esi] + 12);
        f.push(0x2e8714, g[edx]);
        g[ecx] = g[esp] + 0x34;
        store(0x2e8719, g[esp] + 0x94, x[7]);
        store(0x2e8721, g[esp] + 0xa4, x[5]);
        call(0x2e8729, 0x2e8fc0);
        {
            const Fields args(s.memory, g[ebp] + 8, 12);
            g[eax] = f.field(0x2e872e, args, 8);
            g[esi] = f.field(0x2e8731, args, 0);
        }
        f.push(0x2e8734, g[eax]);
        g[ecx] = g[esp] + 0x94;
        f.push(0x2e873c, g[ecx]);
        f.push(0x2e873d, g[esi]);
        g[ecx] = g[esp] + 0x3c;
        f.store(0x2e8742, g[esp] + 0xd8, g[edi]);
        call(0x2e8749, 0x2e8dd0);
        g[ecx] = g[esp] + end;
        f.store(0x2e8752, g[esp] + 0xcc, 0xffffffff);
        call(0x2e875d, 0xb4150);
        {
            const Fields stack(s.memory, g[esp], 0xc8);
            g[ecx] = f.field(0x2e8762, stack, 0xc4);
            g[edi] = f.pop(0x2e8769, stack);
            g[eax] = g[esi];
            g[esi] = f.pop(0x2e876c, stack);
        }
        f.store(0x2e876d, s.fs_base, g[ecx]);
        g[ebx] = f.pop(0x2e8774, Fields(s.memory, g[esp], 4));
        return leave(0x2e8777);
    }

    Word leave(Word pc) {
        g[esp] = g[ebp];
        const Fields stack(s.memory, g[esp], 8);
        g[ebp] = f.pop(pc, stack);
        f.pop(pc + 1, stack);
        g[esp] += 12;
        return 0;
    }
    Word finish(bool hit) {
        const Word pc = hit ? 0x2e8622 : 0x2e8487;
        g[eax] = f.read(pc, g[ebp] + 8);
        f.store(pc + 3, g[eax], hit, 1);
        g[ecx] = f.read(pc + 6, g[esp] + 0xc4);
        f.store(pc + 13, s.fs_base, g[ecx]);
        {
            const Fields stack(s.memory, g[esp], 12);
            g[edi] = f.pop(pc + 20, stack);
            g[esi] = f.pop(pc + 21, stack);
            g[ebx] = f.pop(pc + 22, stack);
        }
        return leave(pc + 25);
    }
    Word run() {
        enter();
        if (!outside()) { f.reached(0); return finish(false); }
        if (!close_enough()) { f.reached(1); return finish(false); }
        normalize_axis();
        if (!advance()) { f.reached(2); return finish(false); }
        if (on_segment()) {
            f.reached(3);
            interior_hit();
            return finish(true);
        }
        if (!endpoint_needed()) { f.reached(4); return finish(false); }
        f.reached(5);
        return endpoint();
    }
};

template<class State, class Reference, class Route, class Estimate>
Word capsule(State &s, Reference reference, Route route, Estimate estimate) {
    Estimates<3> estimates;
    return execute<0x2e81e0>(s, [&](State &v) {
        reference(v, estimates);
        if (estimates.recorded != estimates.consumed) throw std::logic_error("Unused TU1.5 segment estimate");
    }, [&](moves::Frame<State> &frame) {
        return Capsule<State, Route, Estimate>{{frame, route}, estimates, estimate}.run();
    });
}
} // namespace halo2::native_update_common::actions
