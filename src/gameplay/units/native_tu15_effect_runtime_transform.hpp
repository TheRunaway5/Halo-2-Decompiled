#pragma once

#include "gameplay/units/native_tu15_effect_runtime_call.hpp"

namespace halo2::native_effect_runtime {
// 179230 builds six 28-byte marker records from one point, a normal and
// the incoming direction. Keep reads ordered across overlapping outputs.
template<class Base>
struct Transform : Base {
    using Base::Base;
    using Base::s;
    using Base::gp;
    using Base::flags;
    using Base::at;
    using Base::read;
    using Base::load;
    using Base::slot;
    using Base::save;
    using Base::store;
    using Base::scalar;
    using Base::write_scalar;
    using Base::spill;
    using Base::push;
    using Base::pop;
    using Base::finish;
    using Base::child;
    using Base::signed_short;
    using Base::index;
    using Base::offset;
    using Base::less;
    using Base::word;
    using Base::byte;
    using Base::low;
    using Base::local;
    using Base::single;
    using Base::extended;
    using Base::positive;
    using Base::definition_index;
    using Row = typename Base::Row;

    void origins() {
        push(0x179230, gp[ecx]);
        push(0x179231, gp[ebx]);
        push(0x179232, gp[ebp]);
        push(0x179233, gp[esi]);
        push(0x179234, gp[edi]);
        gp[esi] = gp[edx];
        gp[edx] = gp[ecx];
        gp[ebx] = load(0x179239, gp[edx]);
        gp[edi] = gp[eax];
        store(0x17923d, gp[edi], 4, gp[ebx]);
        gp[ebx] = load(0x17923f, gp[edx] + 4);
        store(0x179242, gp[edi] + 4, 4, gp[ebx]);
        gp[edx] = load(0x179245, gp[edx] + 8);
        store(0x179248, gp[edi] + 8, 4, gp[edx]);
        store(0x17924b, gp[eax] + 0x18, 4, 0x60000b8);
        constexpr Word markers[]{0x700054c, 0x8000550, 0xa0000bf, 0x70000c0};
        for (Word i = 0; i != 4; ++i) {
            const auto pc = 0x179254 + i * 28;
            gp[edi] = gp[ecx];
            gp[ebx] = load(pc, gp[edi]);
            gp[edx] = gp[eax] + (i + 1) * 28;
            store(pc + 5, gp[edx], 4, gp[ebx]);
            gp[ebx] = load(pc + 7, gp[edi] + 4);
            store(pc + 10, gp[edx] + 4, 4, gp[ebx]);
            gp[edi] = load(pc + 13, gp[edi] + 8);
            store(pc + 16, gp[edx] + 8, 4, gp[edi]);
            store(pc + 19, gp[edx] + 24, 4, markers[i]);
        }
        gp[edi] = load(0x1792c5, gp[ecx]);
        gp[edx] = gp[eax] + 0x8c;
        store(0x1792cd, gp[edx], 4, gp[edi]);
        gp[edi] = load(0x1792cf, gp[ecx] + 4);
        store(0x1792d2, gp[edx] + 4, 4, gp[edi]);
        gp[ecx] = load(0x1792d5, gp[ecx] + 8);
        store(0x1792d8, gp[edx] + 8, 4, gp[ecx]);
        gp[ecx] = slot(0x1792db, 0x18);
        store(0x1792df, gp[eax] + 0xa4, 4, 0x20000ca);
    }
    void directions() {
        auto& x = s.xmm;
        gp[ebx] = load(0x1792e9, gp[ecx]);
        x[0] = scalar(0x1792eb, 0x46a0dc);
        gp[edx] = gp[eax] + 12;
        gp[edi] = gp[edx];
        store(0x1792f8, gp[edi], 4, gp[ebx]);
        gp[ebx] = load(0x1792fa, gp[ecx] + 4);
        store(0x1792fd, gp[edi] + 4, 4, gp[ebx]);
        gp[ecx] = load(0x179300, gp[ecx] + 8);
        store(0x179303, gp[edi] + 8, 4, gp[ecx]);
        gp[ecx] = gp[eax] + 0x28;
        gp[edi] = gp[esi];
        gp[ebp] = load(0x17930b, gp[edi]);
        gp[ebx] = gp[ecx];
        store(0x17930f, gp[ebx], 4, gp[ebp]);
        gp[ebp] = load(0x179311, gp[edi] + 4);
        store(0x179314, gp[ebx] + 4, 4, gp[ebp]);
        gp[edi] = load(0x179317, gp[edi] + 8);
        store(0x17931a, gp[ebx] + 8, 4, gp[edi]);
        for (Word axis = 0; axis != 3; ++axis) {
            x[1] = scalar(axis ? 0x17931c + 14 * axis : 0x17931d, gp[esi] + 4 * axis);
            x[1] = product(x[1], x[0]);
            write_scalar(0x179325 + 14 * axis, gp[eax] + 0x44 + 4 * axis, x[1]);
        }
    }
    void reflect() {
        auto& x = s.xmm;
        x[0] = scalar(0x179346, gp[ecx] + 4);
        x[0] = product(x[0], scalar(0x17934b, gp[edx] + 4));
        x[1] = scalar(0x179350, gp[ecx] + 8);
        x[1] = product(x[1], scalar(0x179355, gp[edx] + 8));
        x[2] = scalar(0x17935a, gp[ecx]);
        x[0] = sum(x[0], x[1]);
        x[1] = scalar(0x179362, gp[ecx]);
        x[1] = product(x[1], scalar(0x179366, gp[edx]));
        x[0] = sum(x[0], x[1]);
        x[0] = product(x[0], scalar(0x17936e, 0x46a11c));
        x[1] = product(scalar(0x179376, gp[edx]), x[0]);
        x[2] = _mm_sub_ss(x[2], x[1]);
        write_scalar(0x179382, gp[eax] + 0x60, x[2]);
        x[2] = scalar(0x179387, gp[ecx] + 4);
        x[1] = x[0];
        x[1] = product(x[1], scalar(0x17938f, gp[edx] + 4));
        x[2] = _mm_sub_ss(x[2], x[1]);
        write_scalar(0x179398, gp[eax] + 0x64, x[2]);
        x[1] = product(scalar(0x17939d, gp[edx] + 8), x[0]);
        x[0] = _mm_sub_ss(scalar(0x1793a6, gp[ecx] + 8), x[1]);
        write_scalar(0x1793af, gp[eax] + 0x68, x[0]);
    }
    void normalize() {
        // Compare the extended length with the threshold before using
        // the separately rounded stack copy to form the reciprocal.
        auto& f = s.fp;
        {
            const Row v(*this, gp[ecx]);
            auto push_axis = [&](Word pc, Word offset) {
                const auto bits = v.get(pc, Field<Word>{offset});
                f.push(fp::ext(std::bit_cast<float>(bits)));
            };
            push_axis(0x1793b4, 8);
            push_axis(0x1793b7, 4);
            push_axis(0x1793ba, 0);
        }
        at(0x1793bc);
        f.push(f.st(0));
        f.st(0) = fp::mul(f.st(0), f.st(1));
        for (Word axis = 0; axis != 2; ++axis) {
            at(0x1793c0 + 6 * axis);
            f.push(f.st(2 + axis));
            f.st(0) = fp::mul(f.st(0), f.st(3 + axis));
            f.st(1) = fp::add(f.st(1), f.st(0));
            f.pop();
        }
        f.st(0) = fp::root(f.st(0));
        f.st(3) = f.st(0);
        f.pop();
        this->discard(0x1793d0);
        this->discard(0x1793d2);
        single(0x1793d4, gp[esp] + 0x10, false);
        f.st(0) = std::fabs(f.st(0));
        this->extend(0x1793da, 0x46a0ec);
        this->compare_pop(0x1793e0);
        this->discard(0x1793e2);
        if (!flags.cf && !flags.zf) return;
        auto& x = s.xmm;
        x[0] = scalar(0x1793e6, one);
        x[0] = _mm_div_ss(x[0], local(0x1793ee, 16));
        x[1] = x[0];
        x[1] = product(x[1], scalar(0x1793f7, gp[ecx]));
        write_scalar(0x1793fb, gp[ecx], x[1]);
        x[1] = x[0];
        x[1] = product(x[1], scalar(0x179402, gp[ecx] + 4));
        x[0] = product(x[0], scalar(0x179407, gp[ecx] + 8));
        write_scalar(0x17940c, gp[ecx] + 4, x[1]);
        write_scalar(0x179411, gp[ecx] + 8, x[0]);
    }
    void basis() {
        gp[ecx] = slot(0x179416, 0x18);
        gp[esi] = load(0x17941a, gp[ecx]);
        store(0x17941c, gp[edx], 4, gp[esi]);
        gp[esi] = load(0x17941e, gp[ecx] + 4);
        store(0x179421, gp[edx] + 4, 4, gp[esi]);
        gp[ecx] = load(0x179424, gp[ecx] + 8);
        store(0x179427, gp[edx] + 8, 4, gp[ecx]);
        gp[ecx] = load(0x17942a, 0x474d1c);
        gp[esi] = load(0x179430, gp[ecx]);
        gp[edx] = gp[eax] + 0x7c;
        store(0x179435, gp[edx], 4, gp[esi]);
        gp[esi] = load(0x179437, gp[ecx] + 4);
        store(0x17943a, gp[edx] + 4, 4, gp[esi]);
        gp[ecx] = load(0x17943d, gp[ecx] + 8);
        store(0x179440, gp[edx] + 8, 4, gp[ecx]);
        gp[edx] = load(0x179443, 0x474d10);
        gp[ecx] = load(0x179449, gp[edx]);
        gp[eax] = flags.plus(gp[eax], 0x98, 4);
        store(0x179450, gp[eax], 4, gp[ecx]);
        gp[ecx] = load(0x179452, gp[edx] + 4);
        gp[edi] = pop(0x179455);
        gp[esi] = pop(0x179456);
        store(0x179457, gp[eax] + 4, 4, gp[ecx]);
        gp[edx] = load(0x17945a, gp[edx] + 8);
        gp[ebp] = pop(0x17945d);
        store(0x17945e, gp[eax] + 8, 4, gp[edx]);
        gp[ebx] = pop(0x179461);
        gp[ecx] = pop(0x179462);
        finish(0x179463, 4);
    }
    void execute() {
        origins();
        directions();
        reflect();
        normalize();
        basis();
    }
};
} // namespace halo2::native_effect_runtime
