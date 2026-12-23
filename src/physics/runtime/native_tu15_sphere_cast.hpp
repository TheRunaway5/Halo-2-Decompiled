#pragma once
#include "physics/runtime/native_tu15_component_transform.hpp"
#include "physics/runtime/native_tu15_packed_sse.hpp"

namespace halo2::native_object_motion_tail::sphere_cast {
// TU1.5 306BC0: ECX owns the sphere list. The three caller slots name
// a result byte, two endpoints and the current closest hit. Packed products
// include W, but each scalar dot product sums only (Y + X) then Z.
enum Path : unsigned {
    empty, tested, receding, no_intersection, past_end, before_start,
    farther, closest, another, path_count
};
inline std::atomic<std::uint64_t> coverage{};

template<class State, class Route> struct Cast : MotionCall<State, Route> {
    using Base = MotionCall<State, Route>;
    using Base::Base;
    using Base::gp;
    using Base::s;
    using Base::flags;
    using Base::push;
    using Base::pop;
    using Base::load;
    using Base::store;
    using Base::extend;
    using Base::scalar;
    using Base::reached;

    long double operand(Word pc, Word address) {
        return physics_step_detail::ext(std::bit_cast<float>(load(pc, address)));
    }
    void spill_float(Word pc, Word address) {
        store(pc, address, 4, std::bit_cast<Word>(physics_step_detail::spill(s.fp.st(0))));
    }
    void test_status(Word mask) {
        gp[eax] = (gp[eax] & 0xffff0000u) | s.fp.word();
        flags.logic((gp[eax] >> 8) & mask, 1);
    }
    void dot(__m128 a, __m128 b) {
        auto &x = s.xmm;
        x[0] = native_packed_sse::multiply(a, b);
        x[4] = transform::add_scalar(_mm_shuffle_ps(x[0], x[0], 0x55), x[0]);
        x[5] = transform::add_scalar(_mm_shuffle_ps(x[0], x[0], 0xaa), x[4]);
    }

    // Only a closer hit replaces the output. Preserve the intermediate
    // unscaled vector store even when the final normalized value aliases it.
    void publish() {
        auto &x = s.xmm;
        spill_float(0x306cfb, gp[edx] + 0x14);
        gp[ebx] = (gp[ebx] & ~255u) | 1u;
        spill_float(0x306d00, gp[esp] + 0x10);
        s.fp.pop();
        x[0] = scalar(0x306d04, gp[esp] + 0x10);
        extend(0x306d0a, 0x46a0d0);
        x[0] = _mm_shuffle_ps(x[0], x[0], 0);
        x[3] = native_packed_sse::multiply(x[0], x[2]);
        x[2] = native_packed_sse::subtract(this->read_vector(0x306d1a, 0x41c500), x[0]);
        x[0] = native_packed_sse::add(native_packed_sse::multiply(x[2], x[1]), x[3]);
        this->store_vector(0x306d2d, gp[edx], x[0]);
        s.fp.st(0) = physics_solver_detail::divide(s.fp.st(0), operand(0x306d30, gp[esi]));
        store(0x306d32, gp[edx] + 0x10, 4, gp[edi]);
        spill_float(0x306d35, gp[esp] + 0x10);
        s.fp.pop();
        x[1] = scalar(0x306d39, gp[esp] + 0x10);
        x[2] = native_packed_sse::multiply(_mm_shuffle_ps(x[1], x[1], 0), x[0]);
        this->store_vector(0x306d49, gp[edx], x[2]);
    }

    void test_sphere() {
        namespace fp = physics_step_detail;
        auto &x = s.xmm;
        auto &stack = s.fp;
        reached(tested);
        gp[eax] = load(0x306be1, gp[ebp] + 0xc);
        x[2] = this->read_vector(0x306be4, gp[eax] + 0x10);
        x[1] = this->read_vector(0x306be8, gp[eax]);
        x[0] = this->read_vector(0x306beb, gp[esi] - 0xc);
        x[2] = native_packed_sse::subtract(x[2], x[0]);
        x[1] = native_packed_sse::subtract(x[1], x[0]);
        dot(x[1], x[1]);
        x[3] = native_packed_sse::subtract(x[2], x[1]);
        gp[eax] = gp[esp] + 0x1c;
        this->write_scalar(0x306c1b, gp[eax], x[5]);
        dot(x[3], x[1]);
        gp[eax] = gp[esp] + 0x18;
        this->write_scalar(0x306c3f, gp[eax], x[5]);

        // B = 2 dot(delta, start - center). Compare in extended precision
        // before reloading the rounded coefficient for the discriminant.
        extend(0x306c43, gp[esp] + 0x18);
        stack.st(0) = fp::add(stack.st(0), stack.st(0));
        spill_float(0x306c49, gp[esp] + 0x10);
        stack.comparison(operand(0x306c4d, 0x46a0e8), 1);
        test_status(1);
        if (flags.zf) { reached(receding); return; }

        extend(0x306c5e, gp[esi]);
        x[0] = x[3];
        extend(0x306c63, gp[esp] + 0x10);
        x[0] = native_packed_sse::multiply(x[0], x[3]);
        stack.st(0) = fp::mul(stack.st(0), operand(0x306c6a, gp[esp] + 0x10));
        stack.push(stack.st(1));
        x[3] = _mm_shuffle_ps(x[0], x[0], 0x55);
        stack.st(0) = fp::mul(stack.st(0), stack.st(2));
        gp[eax] = gp[esp] + 0x14;
        x[3] = transform::add_scalar(x[3], x[0]);
        stack.st(0) = fp::sub(operand(0x306c84, gp[esp] + 0x1c), stack.st(0));
        x[4] = transform::add_scalar(_mm_shuffle_ps(x[0], x[0], 0xaa), x[3]);
        this->write_scalar(0x306c90, gp[eax], x[4]);
        stack.st(0) = fp::mul(stack.st(0), operand(0x306c94, gp[esp] + 0x14));
        stack.st(0) = fp::mul(stack.st(0), operand(0x306c98, 0x46a120));
        stack.st(1) = fp::sub(stack.st(1), stack.st(0));
        stack.pop();
        stack.st(1) = stack.st(0);
        stack.pop();
        stack.comparison(operand(0x306ca2, 0x46a0e8), 0);
        test_status(0x41);
        if (!flags.pf) { reached(no_intersection); stack.pop(); return; }

        extend(0x306cb3, gp[esp] + 0x10);
        stack.st(0) = -stack.st(0);
        std::swap(stack.st(0), stack.st(1));
        stack.st(0) = physics_solver_detail::root(stack.st(0));
        stack.st(1) = fp::sub(stack.st(1), stack.st(0));
        stack.pop();
        stack.st(0) = fp::mul(stack.st(0), operand(0x306cc3, 0x46a0cc));
        spill_float(0x306cc9, gp[esp] + 0x10);
        stack.comparison(operand(0x306ccd, gp[esp] + 0x14), 1);
        test_status(1);
        if (flags.zf) { reached(past_end); return; }
        extend(0x306cd8, gp[esp] + 0x10);
        stack.comparison(operand(0x306cdc, 0x46a0e8), 1);
        test_status(5);
        if (!flags.pf) { reached(before_start); return; }
        extend(0x306ce9, gp[esp] + 0x10);
        stack.st(0) = physics_solver_detail::divide(stack.st(0), operand(0x306ced, gp[esp] + 0x14));
        stack.comparison(operand(0x306cf1, gp[edx] + 0x14), 0);
        test_status(5);
        if (flags.pf) { reached(farther); stack.pop(); return; }
        reached(closest);
        publish();
    }

    void run() {
        push(0x306bc0, gp[ebp]);
        gp[ebp] = gp[esp];
        gp[esp] = flags.minus(flags.logic(gp[esp] & ~15u, 4), 0x14, 4);
        gp[eax] = load(0x306bc9, gp[ecx] + 0xc);
        push(0x306bcc, gp[ebx]);
        push(0x306bcd, gp[esi]);
        push(0x306bce, gp[edi]);
        gp[ebx] &= ~255u;
        gp[edi] = 0;
        flags.logic(gp[eax], 4);
        if (flags.zf || this->less()) reached(empty);
        else {
            gp[edx] = load(0x306bdb, gp[ebp] + 0x10);
            gp[esi] = gp[ecx] + 0x1c;
            for (;;) {
                test_sphere();
                // The output is caller controlled, so reload the count.
                gp[eax] = load(0x306d50, gp[ecx] + 0xc);
                gp[edi] = flags.increment(gp[edi], 4, false);
                gp[esi] = flags.plus(gp[esi], 0x10, 4);
                flags.minus(gp[edi], gp[eax], 4);
                if (!this->less()) break;
                reached(another);
            }
        }
        gp[eax] = load(0x306d5f, gp[ebp] + 8);
        gp[edi] = pop(0x306d62);
        gp[esi] = pop(0x306d63);
        store(0x306d64, gp[eax], 1, gp[ebx] & 255u);
        gp[ebx] = pop(0x306d66);
        gp[esp] = gp[ebp];
        gp[ebp] = pop(0x306d69);
        this->finish(0x306d6a, 12);
    }
};
} // namespace halo2::native_object_motion_tail::sphere_cast
