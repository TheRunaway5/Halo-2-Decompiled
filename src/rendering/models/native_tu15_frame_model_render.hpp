#pragma once
#include "physics/runtime/native_tu15_frame_resource_resident.hpp"

#include "physics/runtime/native_tu15_frame_callbacks.hpp"
#include "physics/runtime/native_tu15_move_unit.hpp"

namespace halo2::native_frame_model_render {
using native_frame_callbacks::Word;
using native_frame_callbacks::Byte;
using native_move_unit::sum;
using native_move_unit::product;
using enum native_object_tick_detail::boundary::Register;
constexpr Word packed_format = 0x2e, channel_scale = 0x46a0c4;

// The two TU1.5 light-probe operations called by D4350. All record views
// end before the next access. Resource dispatch and the three color calls
// can each replace the observer or enable tracing on return.
template<class State> struct Lighting : native_frame_callbacks::Boundary<State> {
    using Base = native_frame_callbacks::Boundary<State>;
    using Base::gp;
    using Base::flags;
    using Base::x;
    using Base::sp;
    using Base::plus;
    using Base::reserve;
    using Base::release;
    using Base::push;
    using Base::pop;
    using Base::finish;
    using Base::test;
    using Base::equal;
    using Base::set_byte;
    using Base::set_half;
    using Base::byte;
    using Base::half;
    using Base::read;
    using Base::slot;
    using Base::store;
    using Base::call;
    void resolve_color_stream() {
        push(0xd5ae0, gp[ebx]);
        push(0xd5ae1, gp[esi]);
        gp[ebx] = flags.logic(0, 4);
        const bool direct = test(Byte(gp[edx]), 1);
        push(0xd5ae6, gp[edi]);
        gp[eax] *= 3;
        if (direct) {
            gp[edx] = read(0xd5aec, gp[ecx] + 0x54);
            const Word row = gp[edx] + 4 * gp[eax];
            gp[edi] = read(0xd5aef, row + 8);
            gp[eax] = row;
        } else {
            gp[edx] = read(0xd5af8, gp[ecx] + 0x64);
            gp[esi] = slot(0xd5afb, 0x10);
            gp[eax] = gp[edx] + 4 * gp[eax];
            gp[edx] = read(0xd5b02, gp[eax] + 8);
            gp[edi] = gp[edx] + 2 * gp[esi];
        }

        gp[esi] = half(0xd5b08, gp[eax] + 2);
        gp[edx] = read(0xd5b0c, gp[ecx] + 0x44);
        gp[esi] = flags.product(gp[esi], 0x38);
        set_byte(eax, byte(0xd5b12, gp[esi] + gp[edx]));
        gp[esi] = plus(gp[esi], gp[edx]);
        if (test(gp[eax] & 2, 1)) {
            gp[ecx] = gp[esi] + 12;
            gp[eax] = 3;
            if (!native_frame_resource_resident::transfer_live(this->s, 0xd5b23u, 0xd5b28u, gp[ecx]))
                call(0xd5b23, 0x130980);
            if (test(Byte(gp[eax]), 1)) {
                gp[eax] = read(0xd5b2c, gp[esi] + 0x34);
                gp[eax] = read(0xd5b2f, gp[eax] + 4);
                set_byte(ecx, byte(0xd5b32, gp[eax] + 0x20));
                gp[eax] = plus(gp[eax], 0x20);
                const bool packed = equal(Byte(gp[ecx]), packed_format, 1);
                gp[ecx] = half(0xd5b3b, gp[edi]);
                gp[edi] = pop(packed ? 0xd5b40 : 0xd5b4f);
                // SHL sets the modeled flags. The RGB24 LEA preserves CMP.
                gp[ecx] = packed ? flags.shift(gp[ecx], 2, 4) : gp[ecx] * 3;
                gp[esi] = pop(packed ? 0xd5b44 : 0xd5b53);
                store(packed ? 0xd5b45 : 0xd5b54, gp[eax] + 4, gp[ecx]);
                store(packed ? 0xd5b48 : 0xd5b57, gp[eax] + 8, gp[ecx]);
                gp[ebx] = pop(packed ? 0xd5b4b : 0xd5b5a);
                return finish(packed ? 0xd5b4c : 0xd5b5b, 4);
            }
        }
        gp[edi] = pop(0xd5b5e);
        gp[esi] = pop(0xd5b5f);
        gp[eax] = gp[ebx];
        gp[ebx] = pop(0xd5b62);
        finish(0xd5b63, 4);
    }

    __m128 local(Word site, Word offset) const {
        return _mm_set_ss(std::bit_cast<float>(slot(site, offset)));
    }
    void publish(Word site, Word address, __m128 lane) const {
        store(site, address, std::bit_cast<Word>(_mm_cvtss_f32(lane)));
    }

    void unpack_colors() {
        // The production x87 color leaf publishes three scalar values per
        // vertex, with a distinct return PC for each of the three calls.
        gp[ecx] = half(0xd5b9a, gp[edi]);
        gp[ecx] = read(0xd5b9d, gp[esi] + 4 * gp[ecx]);
        gp[eax] = sp + 0x10;
        call(0xd5ba4, 0x1346c0);
        gp[edx] = half(0xd5ba9, gp[edi] + 2);
        gp[ecx] = read(0xd5bad, gp[esi] + 4 * gp[edx]);
        gp[eax] = sp + 0x1c;
        call(0xd5bb4, 0x1346c0);
        gp[ecx] = half(0xd5bb9, gp[edi] + 4);
        gp[ecx] = read(0xd5bbd, gp[esi] + 4 * gp[ecx]);
        gp[eax] = sp + 0x28;
        call(0xd5bc4, 0x1346c0);

        x[7] = local(0xd5bc9, 0x10);
        x[6] = local(0xd5bcf, 0x24);
        x[5] = local(0xd5bd5, 0x20);
        x[4] = local(0xd5bdb, 0x1c);
        x[2] = local(0xd5be1, 0x30);
        x[1] = local(0xd5be7, 0x2c);
        x[0] = local(0xd5bed, 0x28);
    }

    void channel(unsigned lane, Word value) {
        // CVTSI2SS preserves each destination's high lanes.
        x[lane] = _mm_cvtsi32_ss(x[lane], int(value));
    }

    void expand_rgb24() {
        // Each RGB24 load is split into a halfword and a byte. The first
        // scratch spill overwrites the caller's original stack argument.
        gp[eax] = half(0xd5bf8, gp[edi]);
        gp[edx] = plus(gp[esi] + 2 * gp[eax], gp[eax]);
        set_half(eax, half(0xd5c00, gp[edx]));
        set_byte(ecx, byte(0xd5c03, gp[edx] + 2));
        store(0xd5c06, sp + 0x38, gp[eax] & 0xffff, 2);

        gp[eax] = half(0xd5c0b, gp[edi] + 2);
        x[3] = _mm_set_ss(std::bit_cast<float>(read(0xd5c0f, channel_scale)));
        gp[edx] = plus(gp[esi] + 2 * gp[eax], gp[eax]);
        set_half(eax, half(0xd5c1c, gp[edx]));
        store(0xd5c1f, sp + 8, gp[eax] & 0xffff, 2);
        gp[eax] = half(0xd5c24, gp[edi] + 4);
        set_byte(edx, byte(0xd5c28, gp[edx] + 2));

        gp[esi] = plus(gp[esi] + 2 * gp[eax], gp[eax]);
        set_half(eax, half(0xd5c30, gp[esi]));
        store(0xd5c33, sp + 12, gp[eax] & 0xffff, 2);
        set_byte(eax, byte(0xd5c38, gp[esi] + 2));

        gp[esi] = byte(0xd5c3b, sp + 0x38);
        channel(7, gp[esi]);
        gp[esi] = byte(0xd5c44, sp + 0x39);
        gp[ecx] = Byte(gp[ecx]);
        channel(0, gp[esi]);
        x[0] = product(x[0], x[3]);
        publish(0xd5c54, sp + 0x14, x[0]);

        channel(0, gp[ecx]);
        gp[ecx] = byte(0xd5c5e, sp + 8);
        channel(4, gp[ecx]);
        gp[ecx] = byte(0xd5c67, sp + 9);
        gp[edx] = Byte(gp[edx]);
        channel(5, gp[ecx]);
        gp[ecx] = byte(0xd5c73, sp + 12);
        channel(6, gp[edx]);
        gp[edx] = byte(0xd5c7c, sp + 13);
        x[0] = product(x[0], x[3]);
        gp[eax] = Byte(gp[eax]);
        publish(0xd5c88, sp + 0x18, x[0]);

        channel(0, gp[ecx]);
        channel(1, gp[edx]);
        channel(2, gp[eax]);
        for (unsigned lane : {7u, 4u, 5u, 6u, 0u, 1u, 2u})
            x[lane] = product(x[lane], x[3]);
    }

    void blend_triangle() {
        // Per channel, evaluate (C-A)*v + (B-A)*u + A in this order.
        // Both weights are read from the guest frame. Red is published
        // before green and blue reload A, even if the buffers overlap.
        x[3] = local(0xd5cb6, 0x3c);
        x[0] = _mm_sub_ss(x[0], x[7]);
        x[0] = product(x[0], local(0xd5cc0, 0x40));
        x[4] = product(_mm_sub_ss(x[4], x[7]), x[3]);
        x[0] = sum(x[0], x[4]);
        x[4] = local(0xd5cd2, 0x40);
        x[0] = sum(x[0], x[7]);
        publish(0xd5cdc, gp[ebx], x[0]);

        x[0] = local(0xd5ce0, 0x14);
        x[1] = _mm_sub_ss(x[1], x[0]);
        x[5] = _mm_sub_ss(x[5], x[0]);
        x[1] = product(x[1], x[4]);
        x[5] = product(x[5], x[3]);
        x[1] = sum(sum(x[1], x[5]), x[0]);

        x[0] = local(0xd5cfe, 0x18);
        x[2] = product(_mm_sub_ss(x[2], x[0]), x[4]);
        x[6] = product(_mm_sub_ss(x[6], x[0]), x[3]);
        x[2] = sum(x[2], x[6]);
        gp[edi] = pop(0xd5d18);
        x[2] = sum(x[2], x[0]);
        publish(0xd5d1d, gp[ebx] + 4, x[1]);
        publish(0xd5d22, gp[ebx] + 8, x[2]);
    }

    void interpolate_triangle_color() {
        reserve(0x2c);
        set_byte(eax, flags.logic(0, 1));
        if (test(gp[ecx])) {
            gp[eax] = 3 * gp[edx];
            gp[edx] = slot(0xd5b80, 0x30);
            gp[edx] = read(0xd5b84, gp[edx] + 0x24);
            push(0xd5b87, gp[esi]);
            gp[esi] = read(0xd5b88, gp[ecx] + 12);
            push(0xd5b8b, gp[edi]);
            gp[edi] = gp[edx] + 2 * gp[eax];
            gp[edx] = read(0xd5b8f, gp[ecx] + 4);
            set_byte(eax, byte(0xd5b92, gp[ecx]));
            gp[esi] = plus(gp[esi], gp[edx]);
            if (equal(Byte(gp[eax]), packed_format, 1)) unpack_colors();
            else expand_rgb24();
            blend_triangle();
            set_byte(eax, 1);
            gp[esi] = pop(0xd5d29);
        }
        release(0x2c);
        finish(0xd5d2d, 12);
    }
};
} // namespace halo2::native_frame_model_render
