#pragma once
#include "physics/runtime/native_tu15_update_shape_base.hpp"

namespace halo2::native_update_common::actions {

// An extra FLD of a denormal can raise DE even when the TU instruction
// would propagate a quiet NaN without raising it. Keep each m32 operand.
enum class MassOp { add, multiply, reverse_subtract, divide };
template<MassOp Op>
inline long double mass_operand(long double value, Word bits) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    if constexpr (Op == MassOp::add) asm volatile("fadds %1" : "+t"(value) : "m"(bits));
    if constexpr (Op == MassOp::multiply) asm volatile("fmuls %1" : "+t"(value) : "m"(bits));
    if constexpr (Op == MassOp::reverse_subtract) asm volatile("fsubrs %1" : "+t"(value) : "m"(bits));
    if constexpr (Op == MassOp::divide) asm volatile("fdivs %1" : "+t"(value) : "m"(bits));
    return value;
#else
    throw std::runtime_error("Required TU1.5 mass arithmetic unavailable");
#endif
}

template<Word Entry, class State, class Route>
struct MassService : ShapeCalls<Entry, State, Route> {
    using Base = ShapeCalls<Entry, State, Route>;
    using Base::f; using Base::s; using Base::g; using Base::flags; using Base::call;
    using Base::leave; using Base::pop; using Base::x; using Base::load_vector; using Base::store_vector;
    decltype((s.fp)) st = s.fp;
    struct Part {
        float volume, mass;
        Word reserved[2];
        __m128 center, inertia[3], transform[4];
    };
    static_assert(sizeof(Part) == 0x90 && offsetof(Part, inertia) == 32 && offsetof(Part, transform) == 80);
    static constexpr Word mass = 20, volume = 24, scale = 28, center = 32, position = 48, zero = 64, tensor = 80;
    long double real(Word pc, Word address) { return fp::ext(fp::f(f.read(pc, address))); }
    void spill(Word pc, Word address) {
        f.position(pc);
        f.store(pc, address, fp::u(fp::spill(st.st(0))));
        st.pop();
    }

    // Parallel-axis correction. Preserve the two live coordinates under
    // each sum, including the temporary stack depth on a masked fault.
    void diagonal(Word pc, Word axis) {
        if (st.count > 6) {
            f.position(pc);
            st.push(st.st(0));
            st.st(0) = fp::mul(st.st(0), st.st(1));
            f.position(pc + 4);
            st.push(st.st(2));
        }
        const auto first = fp::mul(st.st(0), st.st(0));
        const auto second = fp::mul(st.st(1), st.st(1));
        st.push(fp::add(first, second));
        st.st(0) = mass_operand<MassOp::multiply>(st.st(0), f.read(pc + 10, g[esp] + 8));
        const Word field = g[eax] + 20*axis;
        st.st(0) = mass_operand<MassOp::add>(st.st(0), f.read(pc + 14, field));
        spill(pc + (axis == 0 ? 16 : 17), field);
        st.pop(); st.pop();
    }
    void off_diagonal(Word pc, Word first, Word second, Word a, Word b) {
        st.push(real(pc, g[esp] + 8));
        {
            const Fields delta(s.memory, g[ecx], 12);
            st.st(0) = mass_operand<MassOp::multiply>(st.st(0), f.field(pc + 4, delta, first));
            st.st(0) = mass_operand<MassOp::multiply>(st.st(0), f.field(pc + (first ? 7 : 6), delta, second));
        }
        const Word sub = pc + (first ? 10 : 9);
        st.st(0) = mass_operand<MassOp::reverse_subtract>(st.st(0), f.read(sub, g[eax] + a));
        f.store(sub + 3, g[eax] + a, fp::u(fp::spill(st.st(0))));
        spill(sub + 6, g[eax] + b);
    }
    Word translate() {
        g[ecx] = f.read(0x2e5a50, g[esp] + 4);
        st.push(real(0x2e5a54, g[ecx] + 8));
        g[eax] = f.read(0x2e5a57, g[esp] + 12);
        st.push(real(0x2e5a5b, g[ecx] + 4));
        diagonal(0x2e5a5e, 0);
        st.push(real(0x2e5a74, g[ecx] + 8));
        st.push(real(0x2e5a77, g[ecx]));
        diagonal(0x2e5a79, 1);
        st.push(real(0x2e5a91, g[ecx] + 4));
        st.push(real(0x2e5a94, g[ecx]));
        diagonal(0x2e5a96, 2);
        off_diagonal(0x2e5aae, 0, 4, 4, 16);
        off_diagonal(0x2e5ac0, 8, 4, 24, 36);
        off_diagonal(0x2e5ad3, 0, 8, 32, 8);
        return leave(0x2e5ae5, 0);
    }

    // Transform each child twice in TU order. The first pass finds the
    // weighted center. The second rotates and translates each tensor.
    bool sum_parts() {
        g[eax] = f.read(0x2e5b29, g[esi]);
        g[edi] = flags.logic(0, 4);
        do {
            g[ecx] = g[eax] + g[edi] + offsetof(Part, center);
            f.push(0x2e5b34, g[ecx]);
            g[edx] = g[eax] + g[edi] + offsetof(Part, transform);
            f.push(0x2e5b39, g[edx]);
            g[ecx] = g[esp] + position + 8;
            call(0x2e5b3e, 0x2e4690);
            st.push(real(0x2e5b43, g[esp] + mass));
            g[eax] = f.read(0x2e5b47, g[esi]);
            {
                const Fields weight(s.memory, g[eax] + g[edi] + offsetof(Part, mass), 4);
                st.st(0) = mass_operand<MassOp::add>(st.st(0), f.field(0x2e5b49, weight, 0));
                g[ecx] = f.field(0x2e5b4d, weight, 0);
            }
            x[1] = load_vector(0x2e5b51, g[esp] + position);
            f.store(0x2e5b56, g[esp] + scale, g[ecx]);
            x[0] = f.scalar(0x2e5b5a, g[esp] + scale);
            spill(0x2e5b60, g[esp] + mass);
            st.push(real(0x2e5b64, g[esp] + volume));
            g[ecx] = f.read(0x2e5b68, g[esi] + 4);
            st.st(0) = mass_operand<MassOp::add>(st.st(0), f.read(0x2e5b6b, g[eax] + g[edi]));
            x[2] = native_packed_sse::broadcast<0>(x[0]);
            x[0] = load_vector(0x2e5b75, g[esp] + center);
            g[ebx] = flags.increment(g[ebx], 4, false);
            spill(0x2e5b7b, g[esp] + volume);
            x[2] = native_packed_sse::multiply(x[2], x[1]);
            g[edi] = flags.plus(g[edi], sizeof(Part), 4);
            flags.minus(g[ebx], g[ecx], 4);
            x[0] = native_packed_sse::add(x[0], x[2]);
            store_vector(0x2e5b8d, g[esp] + center, x[0]);
        } while (flags.sf != flags.of);
        st.push(real(0x2e5b94, g[esp] + mass));
        st.comparison(real(0x2e5b98, 0x46a0e8), 1);
        s.set(eax, st.word(), 2);
        flags.logic((g[eax] >> 8) & 0x41, 1);
        return flags.pf;
    }
    void publish_center() {
        st.push(real(0x2e5bb1, 0x46a0d0));
        g[ebx] = f.read(0x2e5bb7, g[ebp] + 12);
        st.st(0) = mass_operand<MassOp::divide>(st.st(0), f.read(0x2e5bba, g[esp] + mass));
        {
            const Fields totals(s.memory, g[esp] + mass, 8);
            g[eax] = f.field(0x2e5bbe, totals, 4);
            g[edx] = f.field(0x2e5bc2, totals, 0);
        }
        f.store(0x2e5bc6, g[ebx] + 4, g[edx]);
        f.store(0x2e5bc9, g[ebx], g[eax]);
        g[ebx] = flags.plus(g[ebx], offsetof(Part, inertia), 4);
        g[edi] = flags.logic(0, 4);
        f.store(0x2e5bd0, g[esp] + volume, g[edi]);
        spill(0x2e5bd4, g[esp] + scale);
        x[0] = f.scalar(0x2e5bd8, g[esp] + scale);
        x[1] = native_packed_sse::broadcast<0>(x[0]);
        x[0] = x[1];
        x[0] = native_packed_sse::multiply(x[0], load_vector(0x2e5be8, g[esp] + center));
        store_vector(0x2e5bed, g[ebx] - 16, x[0]);
        store_vector(0x2e5bf1, g[esp] + center, x[0]);
        x[0] = load_vector(0x2e5bf6, g[esp] + zero);
        store_vector(0x2e5bfb, g[ebx], x[0]);
        store_vector(0x2e5bfe, g[ebx] + 16, x[0]);
        store_vector(0x2e5c02, g[ebx] + 32, x[0]);
    }
    void sum_tensors() {
        flags.minus(f.read(0x2e5c06, g[esi] + 4), g[edi], 4);
        if (flags.zf || flags.sf != flags.of) return;
        do {
            g[ecx] = f.read(0x2e5c10, g[esi]);
            x[0] = load_vector(0x2e5c12, g[ecx] + g[edi] + offsetof(Part, inertia));
            g[eax] = g[ecx] + g[edi];
            store_vector(0x2e5c1a, g[esp] + tensor, x[0]);
            x[0] = load_vector(0x2e5c1f, g[eax] + 48);
            store_vector(0x2e5c23, g[esp] + tensor + 16, x[0]);
            x[0] = load_vector(0x2e5c28, g[eax] + 64);
            g[eax] = flags.plus(g[eax], offsetof(Part, transform), 4);
            f.push(0x2e5c2f, g[eax]);
            g[ecx] = g[esp] + tensor + 4;
            store_vector(0x2e5c34, g[esp] + tensor + 36, x[0]);
            call(0x2e5c39, 0x2e4a20);

            g[edx] = f.read(0x2e5c3e, g[esi]);
            g[eax] = g[edi] + g[edx];
            g[ecx] = g[eax] + offsetof(Part, center);
            f.push(0x2e5c46, g[ecx]);
            g[eax] = flags.plus(g[eax], offsetof(Part, transform), 4);
            f.push(0x2e5c4a, g[eax]);
            g[ecx] = g[esp] + position + 8;
            call(0x2e5c4f, 0x2e4690);
            x[0] = load_vector(0x2e5c54, g[esp] + position);
            g[eax] = f.read(0x2e5c59, g[esi]);
            x[0] = native_packed_sse::subtract(x[0], load_vector(0x2e5c5b, g[esp] + center));
            g[edx] = g[esp] + tensor;
            store_vector(0x2e5c64, g[esp] + position, x[0]);
            g[ecx] = f.read(0x2e5c69, g[eax] + g[edi] + offsetof(Part, mass));
            f.push(0x2e5c6d, g[edx]); f.push(0x2e5c6e, g[ecx]);
            g[edx] = g[esp] + position + 8;
            f.push(0x2e5c73, g[edx]);
            call(0x2e5c74, 0x2e5a50);
            g[esp] = flags.plus(g[esp], 12, 4);
            g[eax] = g[esp] + tensor;
            f.push(0x2e5c80, g[eax]);
            g[ecx] = g[ebx];
            call(0x2e5c83, 0x2e4900);
            g[eax] = f.read(0x2e5c88, g[esp] + volume);
            g[ecx] = f.read(0x2e5c8c, g[esi] + 4);
            g[eax] = flags.increment(g[eax], 4, false);
            g[edi] = flags.plus(g[edi], sizeof(Part), 4);
            flags.minus(g[eax], g[ecx], 4);
            f.store(0x2e5c98, g[esp] + volume, g[eax]);
        } while (flags.sf != flags.of);
    }

    Word combine() {
        this->aligned_frame(0x74);
        f.push(0x2e5af9, g[ebx]); f.push(0x2e5afa, g[esi]);
        g[esi] = f.read(0x2e5afb, g[ebp] + 8);
        g[eax] = f.read(0x2e5afe, g[esi] + 4);
        x[0] = _mm_setzero_ps();
        g[ebx] = flags.logic(0, 4);
        flags.logic(g[eax], 4);
        f.push(0x2e5b08, g[edi]);
        store_vector(0x2e5b09, g[esp] + zero, x[0]);
        store_vector(0x2e5b0e, g[esp] + center, x[0]);
        f.store(0x2e5b13, g[esp] + mass, 0);
        f.store(0x2e5b1b, g[esp] + volume, 0);
        const bool valid = !flags.zf && !flags.sf && sum_parts();
        if (valid) {
            publish_center();
            sum_tensors();
            g[edi] = pop(0x2e5ca2); g[esi] = pop(0x2e5ca3);
            g[eax] = flags.logic(0, 4);
            g[ebx] = pop(0x2e5ca6);
        } else {
            g[eax] = 1;
            g[edi] = pop(0x2e5baa); g[esi] = pop(0x2e5bab); g[ebx] = pop(0x2e5bac);
        }
        g[esp] = g[ebp];
        return leave(valid ? 0x2e5ca9 : 0x2e5baf, 0, ebp);
    }
    Word run() {
        if constexpr (Entry == 0x2e5a50) return translate();
        else { static_assert(Entry == 0x2e5af0); return combine(); }
    }
};
} // namespace halo2::native_update_common::actions
