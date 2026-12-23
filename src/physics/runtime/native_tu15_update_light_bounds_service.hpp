#pragma once
#include "physics/runtime/native_tu15_frame_stores.hpp"
#include "physics/runtime/native_tu15_frame_light_shape.hpp"
#include "physics/runtime/native_tu15_update_service.hpp"
#include "pstencil/native_tu15_light_pool_update_systems.hpp"

namespace halo2::native_update_common::actions {
using moves::add_ss;

template<Word Entry, class State, class Route>
struct LightBoundsService : Service<Entry, State, Route> {
    static_assert(Entry == 0xc48e0);
    using Base = Service<Entry, State, Route>;
    using Base::f; using Base::s; using Base::g; using Base::flags; using Base::call;
    decltype((s.xmm)) x = s.xmm;
    static constexpr Word sphere = 24, radius = 36, center = 56, position = 132;
    static constexpr Word extra = 156, extended_center = 160, minimum = 152;
    static constexpr Word shape = 44, axis = 20, width = 36, height = 40, far_distance = 64;
    __m128 scalar(Word pc, const Fields &m, Word offset) {
        return _mm_set_ss(fp::f(f.field(pc, m, offset)));
    }
    void simple() {
        if (flags.logic(f.read(0xc4932, g[ebp], 1) & 2, 1)) x[1] = f.scalar(0xc4938, g[esp] + shape + 4);
        else {
            const Fields sizes(s.memory, g[esp] + shape + 4, 8);
            x[0] = scalar(0xc4940, sizes, 0);
            x[1] = scalar(0xc4946, sizes, 4);
            flags.scalar_compare(x[0], x[1], false);
            if (!flags.cf && !flags.zf) x[1] = x[0];
        }
        {
            const Fields tag(s.memory, g[ebp], minimum + 4);
            x[0] = scalar(0xc4954, tag, 12);
            x[0] = mul_ss(x[0], x[1]);
            flags.scalar_compare(x[0], scalar(0xc495d, tag, minimum), false);
            if (flags.cf || flags.zf) x[0] = scalar(0xc4966, tag, minimum);
        }
        x[1] = f.scalar(0xc496e, g[esi] + extra);
        flags.scalar_compare(x[1], f.scalar(0xc4976, 0x46a0e8), false);
        g[eax] = g[esi] + sphere;
        if (!flags.cf && !flags.zf) {
            g[ecx] = g[esi] + extended_center;
            g[edi] = f.read(0xc4988, g[ecx]);
            g[edx] = g[eax];
            f.store(0xc498c, g[edx], g[edi]);
            tail(0xc498e, g[edi], g[ecx]);
            f.store(0xc4994, g[edx] + 4, g[edi]);
            x[1] = add_ss(x[1], x[0]);
            f.store(0xc499b, g[edx] + 8, g[ecx]);
            f.write_scalar(0xc499e, g[esi] + radius, x[1]);
        } else {
            g[edx] = g[esi] + position;
            g[edi] = f.read(0xc49ab, g[edx]);
            g[ecx] = g[eax];
            f.store(0xc49af, g[ecx], g[edi]);
            tail(0xc49b1, g[edi], g[edx]);
            f.store(0xc49b7, g[ecx] + 4, g[edi]);
            f.store(0xc49ba, g[ecx] + 8, g[edx]);
            f.write_scalar(0xc49bd, g[esi] + radius, x[0]);
        }
        g[edx] = g[eax];
        g[edi] = f.read(0xc49c4, g[edx]);
        g[ecx] = g[esi] + center;
        f.store(0xc49c9, g[ecx], g[edi]);
        tail(0xc49cb, g[edi], g[edx]);
        f.store(0xc49d1, g[ecx] + 4, g[edi]);
        f.store(0xc49d4, g[ecx] + 8, g[edx]);
        g[edx] = f.read(0xc49d7, g[eax]);
        g[ecx] = g[esi] + 40;
        f.store(0xc49dc, g[ecx], g[edx]);
        tail(0xc49de, g[edx], g[eax]);
        f.store(0xc49e4, g[ecx] + 4, g[edx]);
        f.store(0xc49e7, g[ecx] + 8, g[eax]);
        g[ecx] = f.read(0xc49ea, g[esi] + radius);
        f.store(0xc49ed, g[esi] + 52, g[ecx]);
        call(0xc49f0, 0xc4c80);
    }
    void tail(Word pc, Word &y, Word &pointer) {
        const Fields yz(s.memory, pointer + 4, 8);
        y = f.field(pc, yz, 0);
        pointer = f.field(pc + 3, yz, 4);
    }
    void extent() {
        {
            const Fields record(s.memory, g[esp], 124);
            x[0] = scalar(0xc4a12, record, 120);
            x[0] = mul_ss(x[0], scalar(0xc4a18, record, far_distance));
        }
        x[0] = mul_ss(x[0], f.scalar(0xc4a1e, 0x46a11c));
        {
            const Fields size(s.memory, g[esp] + 128, 8);
            x[0] = add_ss(x[0], scalar(0xc4a26, size, 4));
            x[1] = scalar(0xc4a2f, size, 0);
        }
        x[5] = f.scalar(0xc4a38, 0x46a0d0);
        x[1] = mul_ss(x[1], x[0]);
        f.write_scalar(0xc4a44, g[esp] + width, x[0]);
        x[0] = f.scalar(0xc4a4a, g[esp] + 112);
        f.write_scalar(0xc4a50, g[esp] + height, x[1]);
    }
    void signs() {
        {
            const Fields record(s.memory, g[esp], 112);
            x[1] = scalar(0xc4a56, record, 108);
            x[4] = x[0]; x[4] = mul_ss(x[4], scalar(0xc4a5f, record, 80));
            x[2] = x[1]; x[2] = mul_ss(x[2], scalar(0xc4a68, record, 76));
            x[4] = add_ss(x[4], x[2]);
            x[2] = scalar(0xc4a72, record, 104);
            x[3] = x[2]; x[3] = mul_ss(x[3], scalar(0xc4a7b, record, 72));
            x[4] = add_ss(x[4], x[3]);
        }
        x[3] = _mm_setzero_ps();
        flags.scalar_compare(x[4], x[3], false);
        x[4] = f.scalar(0xc4a8b, 0x46a0dc);
        f.write_scalar(0xc4a93, g[esp] + 32, x[5]);
        if (flags.cf) f.write_scalar(0xc4a9b, g[esp] + 32, x[4]);
        {
            const Fields up(s.memory, g[esi] + 184, 12);
            x[6] = scalar(0xc4aa1, up, 8);
            x[6] = mul_ss(x[6], x[0]);
            x[0] = scalar(0xc4aad, up, 4);
            x[0] = mul_ss(x[0], x[1]);
            x[6] = add_ss(x[6], x[0]);
            x[0] = scalar(0xc4abd, up, 0);
            x[0] = mul_ss(x[0], x[2]);
            x[6] = add_ss(x[6], x[0]);
        }
        flags.scalar_compare(x[6], x[3], false);
        f.write_scalar(0xc4ad0, g[esp] + 16, x[5]);
        if (flags.cf) f.write_scalar(0xc4ad8, g[esp] + 16, x[4]);
    }
    void normalize() {
        {
            const Fields direction(s.memory, g[esp] + 104, 12);
            g[eax] = f.field(0xc4ade, direction, 4);
            g[edx] = f.field(0xc4ae2, direction, 0);
            g[ecx] = f.field(0xc4ae6, direction, 8);
        }
        f.store(0xc4aea, g[esp] + axis + 4, g[eax]);
        g[eax] = g[esp] + axis;
        f.store(0xc4af2, g[esp] + axis, g[edx]);
        f.store(0xc4af6, g[esp] + axis + 8, g[ecx]);
        call(0xc4afa, 0x30bd0);
    }
    void corner() {
        {
            const Fields frame(s.memory, g[esp], 68);
            x[3] = scalar(0xc4aff, frame, far_distance);
            x[0] = scalar(0xc4b05, frame, axis);
        }
        g[eax] = f.read(0xc4b0b, 0x474ce8);
        {
            const Fields frame(s.memory, g[esp], 40);
            x[1] = scalar(0xc4b10, frame, axis + 4);
            x[2] = scalar(0xc4b16, frame, axis + 8);
            x[4] = scalar(0xc4b1c, frame, 32);
            x[4] = mul_ss(x[4], scalar(0xc4b22, frame, width));
        }
        x[5] = f.scalar(0xc4b28, 0x46a0cc);
        {
            const Fields origin(s.memory, g[eax], 12);
            constexpr Word read_pc[]{0xc4b34, 0xc4b3c, 0xc4b45};
            for (Word i = 0; i < 3; ++i) {
                x[i] = mul_ss(x[i], x[3]);
                x[i] = add_ss(x[i], scalar(read_pc[i], origin, i*4));
            }
        }
        x[4] = mul_ss(x[4], x[5]);
        {
            const Fields side(s.memory, g[esp] + 72, 12);
            x[3] = x[4];
            x[3] = mul_ss(x[3], scalar(0xc4b51, side, 0));
            x[3] = add_ss(x[3], x[0]);
            x[0] = scalar(0xc4b5b, side, 4);
            x[0] = mul_ss(x[0], x[4]);
            x[0] = add_ss(x[0], x[1]);
            x[1] = x[0];
            x[0] = scalar(0xc4b6c, side, 8);
            x[0] = mul_ss(x[0], x[4]);
        }
        x[4] = f.scalar(0xc4b76, g[esi] + 184);
        x[0] = add_ss(x[0], x[2]);
        x[2] = x[0];
        {
            const Fields frame(s.memory, g[esp], 44);
            x[0] = scalar(0xc4b85, frame, 16);
            x[0] = mul_ss(x[0], scalar(0xc4b8b, frame, height));
        }
        x[0] = mul_ss(x[0], x[5]);
        x[4] = mul_ss(x[4], x[0]);
        x[4] = add_ss(x[4], x[3]);
        const Fields up(s.memory, g[esi] + 188, 8);
        x[3] = scalar(0xc4b9d, up, 0);
        x[3] = mul_ss(x[3], x[0]);
        x[3] = add_ss(x[3], x[1]);
        x[1] = scalar(0xc4bad, up, 4);
        x[1] = mul_ss(x[1], x[0]);
        x[1] = add_ss(x[1], x[2]);
    }

    void scaled_length() {
        auto &st = s.fp;
        const auto operand = [&](Word pc, Word address) { return fp::ext(fp::f(f.read(pc, address))); };
        f.write_scalar(0xc4bbd, g[esp] + axis + 8, x[1]);
        st.push(operand(0xc4bc3, g[esp] + axis + 8));
        st.st(0) = fp::mul(st.st(0), operand(0xc4bc7, g[esp] + axis + 8));
        f.write_scalar(0xc4bcb, g[esp] + axis + 4, x[3]);
        st.push(operand(0xc4bd1, g[esp] + axis + 4));
        f.write_scalar(0xc4bd5, g[esp] + axis, x[4]);
        st.st(0) = fp::mul(st.st(0), operand(0xc4bdb, g[esp] + axis + 4));
        st.st(1) = fp::add(st.st(1), st.st(0)); st.pop();
        st.push(operand(0xc4be1, g[esp] + axis));
        st.st(0) = fp::mul(st.st(0), operand(0xc4be5, g[esp] + axis));
        st.st(1) = fp::add(st.st(1), st.st(0)); st.pop();
        st.st(0) = physics_solver_detail::root(st.st(0));
        st.st(0) = fp::mul(st.st(0), operand(0xc4bed, g[ebp] + 12));
        f.store(0xc4bf0, g[esp] + 16, fp::u(fp::spill(st.st(0))));
        st.pop();
        // FCOMIP consumes the rounded length and chooses the definition
        // on equality (including opposite signed zero) or unordered.
        st.push(operand(0xc4bf4, g[ebp] + minimum));
        st.push(operand(0xc4bfa, g[esp] + 16));
        s.compare_and_pop(st.st(1));
        st.pop();
        x[0] = flags.cf || flags.zf ? f.scalar(0xc4c04, g[ebp] + minimum) : f.scalar(0xc4c0e, g[esp] + 16);
    }
    void frustum() {
        g[edi] = g[esi] + position;
        f.push(0xc4a06, g[ebp]);
        g[edx] = g[esp] + shape + 4;
        g[ecx] = g[edi];
        if (!native_frame_light_shape::transfer_port(f, 0xc4a0du, 0xc4a12u))
            call(0xc4a0d, 0xc3ab0);
        extent();
        signs();
        normalize();
        corner();
        scaled_length();
        x[1] = f.scalar(0xc4c14, g[esi] + extra);
        flags.scalar_compare(x[1], f.scalar(0xc4c1c, 0x46a0e8), false);
        g[eax] = g[esi] + sphere;
        f.write_scalar(0xc4c26, g[esi] + radius, x[0]);
        g[ecx] = g[eax];
        if (!flags.cf && !flags.zf) {
            g[edx] = g[esi] + extended_center;
            g[edi] = f.read(0xc4c35, g[edx]);
            f.store(0xc4c37, g[ecx], g[edi]);
            tail(0xc4c39, g[edi], g[edx]);
            f.store(0xc4c3f, g[ecx] + 4, g[edi]);
        } else {
            g[edx] = f.read(0xc4c44, g[edi]);
            f.store(0xc4c46, g[ecx], g[edx]);
            g[edx] = f.read(0xc4c48, g[edi] + 4);
            f.store(0xc4c4b, g[ecx] + 4, g[edx]);
            g[edx] = f.read(0xc4c4e, g[edi] + 8);
        }
        f.store(0xc4c51, g[ecx] + 8, g[edx]);
        {
            const Fields point(s.memory, g[eax], 12);
            g[ecx] = f.field(0xc4c54, point, 0);
            g[edx] = f.field(0xc4c56, point, 4);
            g[eax] = f.field(0xc4c59, point, 8);
        }
        g[esi] = flags.plus(g[esi], center, 4);
        const native_frame_stores::Field xyz[]{{0xc4c5f,0,4,g[ecx]}, {0xc4c61,4,4,g[edx]}, {0xc4c64,8,4,g[eax]}};
        native_frame_stores::publish(f, g[esi], xyz);
        call(0xc4c67, 0xc4c80);
    }
    Word run() {
        g[edx] = f.read(0xc48e0, native_light_pool_update::tag_instances_global);
        g[esp] = flags.minus(g[esp], 152, 4);
        f.push(0xc48ec, g[ebx]); f.push(0xc48ed, g[ebp]); f.push(0xc48ee, g[esi]);
        g[ebx] = g[eax];
        g[eax] = f.read(0xc48f1, native_light_pool_update::light_data_array_global);
        g[ebp] = f.read(0xc48f6, g[eax] + 68);
        g[esi] = flags.product(flags.logic(g[ebx] & 0xffff, 4), native_light_pool_update::light_entry_stride);
        g[ecx] = f.read(0xc4907, g[esi] + g[ebp] + 4);
        g[esi] = flags.plus(g[esi], g[ebp], 4);
        g[ecx] = flags.logic(g[ecx] & 0xffff, 4);
        f.push(0xc4913, g[edi]);
        g[ecx] = flags.shift(g[ecx], 4, 4);
        g[ebp] = this->tag(0xc4917, g[edx], g[ecx]);
        g[edi] = g[esp] + shape;
        g[eax] = g[ebx];
        call(0xc4921, 0xc3a20);
        const bool projected = flags.minus(f.read(0xc4926, g[esp] + shape, 2), 0, 2);
        if (projected) frustum();
        else simple();
        const Word pc = projected ? 0xc4c6c : 0xc49f5;
        const Fields saved(s.memory, g[esp], 172);
        g[edi] = f.pop(pc, saved); g[esi] = f.pop(pc + 1, saved);
        g[ebp] = f.pop(pc + 2, saved); g[ebx] = f.pop(pc + 3, saved);
        return f.finish(pc + 10, 152, 0, saved);
    }
};
} // namespace halo2::native_update_common::actions
