#pragma once

// 18F1A0 builds the attached location consumed by the speech callback.
// Preserve the per-axis store boundaries and the orientation's Z,Y,X
// accumulation, including the original destination of each SSE operand.
#include "physics/runtime/native_tu15_update_common.hpp"
#include "physics/runtime/native_tu15_frame_root_words.hpp"
#include "physics/runtime/native_tu15_frame_object_velocity.hpp"
#include "physics/runtime/native_tu15_frame_packed_color.hpp"

namespace halo2::native_update_common {
namespace attached_sound {
using moves::add_ss;
struct Vector { Word x, y, z; };
struct Attachment { Word node; Vector position, direction; };
struct Matrix { Word scale; Vector x, y, z; };
struct Location {
    std::uint8_t reserved[3], flags;
    Word prefix[2];
    Vector position;
    Word direction;
    Vector velocity;
    Word cluster, region;
};
static_assert(offsetof(Location, position) == 12 && offsetof(Location, region) == 44);
static_assert(offsetof(Attachment, direction) == 16 && offsetof(Matrix, z) == 28);
enum Outcome : unsigned { missing, suppressed, excluded, outside, resolved, character, structure, zone };

template<class State, class Route>
struct Placement : Calls<0x18f1a0, State, Route> {
    using Base = Calls<0x18f1a0, State, Route>;
    using Base::f;
    using Base::g;
    using Base::s;
    using Base::flags;
    using Base::call;

    bool available() {
        g[esp] = flags.minus(g[esp], 24, 4);
        f.push(0x18f1a3, g[ebx]);
        f.push(0x18f1a4, g[esi]);
        g[esi] = f.read(0x18f1a5, g[esp] + 36);
        f.push(0x18f1a9, g[edi]);
        f.push(0x18f1aa, moves::none);
        g[eax] = g[esi];
        s.set(ebx, flags.logic(0, 1), 1);
        call(0x18f1b0, 0xbcdf0);
        g[edi] = g[eax];
        if (!flags.logic(g[edi], 4)) { f.reached(missing); return false; }
        g[ecx] = g[esi];
        call(0x18f1c1, 0xbbd10);
        if (flags.logic(g[eax], 1)) { f.reached(suppressed); return false; }
        s.set(eax, f.read(0x18f1ce, g[edi] + 0x10a, 1), 1);
        s.set(eax, flags.right(s.reg(eax, 1), 2, 1, false), 1);
        if (flags.logic(g[eax] & 1, 1)) {
            g[ecx] = f.read(0x18f1db, g[esp] + 44);
            g[edx] = f.read(0x18f1df, 0x4f0414);
            g[ecx] = flags.shift(flags.logic(g[ecx] & 0xffff, 4), 4, 4);
            g[eax] = f.read(0x18f1ee, g[edx] + g[ecx] + 8);
            const auto index = std::bit_cast<std::int8_t>(std::uint8_t(f.read(0x18f1f2, g[eax] + 2, 1)));
            s.set(ecx, Word(std::int32_t(index)), 2);
            f.push(0x18f1f7, g[ecx]);
            call(0x18f1f8, 0x228220);
            g[edx] = flags.logic(0, 4);
            g[edx] = f.read(0x18f1ff, g[eax] + 10, 2);
            g[edx] = flags.right(g[edx], 11, 4, false);
            if (flags.logic(g[edx] & 1, 1)) { f.reached(excluded); return false; }
        }
        g[eax] = g[esp] + 16;
        g[ecx] = g[esi];
        if (!native_frame_root_words::transfer_port(f, 0x18f215u, 0x18f21au, g[ecx], g[eax]))
            call(0x18f215, 0xbc330);
        flags.minus(f.read(0x18f21a, g[esp] + 20, 2), moves::none, 2);
        if (flags.zf) { f.reached(outside); return false; }
        f.reached(resolved);
        return true;
    }

    void transform_position() {
        g[edi] = f.read(0x18f226, g[esp] + 48);
        g[eax] = flags.logic(g[esi] & 0xffff, 4);
        f.push(0x18f231, g[ebp]);
        g[ebp] = g[eax] * 3;
        g[eax] = f.read(0x18f235, 0x4ecbd0);
        g[ecx] = f.read(0x18f23a, g[eax] + 0x44);
        s.set(eax, f.read(0x18f23d, g[edi] + offsetof(Attachment, node), 1), 1);
        g[ebp] = flags.shift(g[ebp], 2, 4);
        flags.minus(s.reg(eax, 1), 0xff, 1);
        g[edx] = f.read(0x18f244, g[ecx] + g[ebp] + 3, 1);
        f.store(0x18f249, g[esp] + 16, g[edx]);
        g[eax] = flags.cf ? s.reg(eax, 1) : flags.logic(0, 4);
        f.push(0x18f256, g[eax]);
        g[eax] = g[esi];
        call(0x18f259, 0xbac00);
        g[ebx] = f.read(0x18f25e, g[esp] + 56);
        g[esi] = g[eax];
        g[edx] = g[ebx] + offsetof(Location, position);
        g[eax] = g[edi] + offsetof(Attachment, position);
        f.push(0x18f26a, g[esi]);
        call(0x18f26b, 0x145070);
    }

    void transform_direction() {
        auto &x = s.xmm;
        const auto lane = [&](Word site, const Fields &data, Word offset) {
            return _mm_set_ss(fp::f(f.field(site, data, offset)));
        };
        const Word vector = g[edi] + offsetof(Attachment, direction);
        {
            const Fields input(s.memory, vector, sizeof(Vector));
            x[1] = lane(0x18f270, input, offsetof(Vector, y));
            x[2] = lane(0x18f275, input, offsetof(Vector, z));
        }
        {
            const Fields basis(s.memory, g[esi], sizeof(Matrix));
            x[3] = lane(0x18f27a, basis, offsetof(Matrix, z));
            x[4] = lane(0x18f27f, basis, offsetof(Matrix, y));
        }
        x[0] = f.scalar(0x18f284, vector);
        x[3] = mul_ss(x[3], x[2]);
        x[4] = mul_ss(x[4], x[1]);
        x[3] = add_ss(x[3], x[4]);
        {
            const Fields basis(s.memory, g[esi], sizeof(Matrix));
            x[4] = lane(0x18f295, basis, offsetof(Matrix, x));
            x[4] = mul_ss(x[4], x[0]);
            x[3] = add_ss(x[3], x[4]);
            x[4] = lane(0x18f2a2, basis, offsetof(Matrix, y) + 4);
        }
        f.write_scalar(0x18f2a7, g[esp] + 28, x[3]);
        {
            const Fields basis(s.memory, g[esi], sizeof(Matrix));
            x[3] = lane(0x18f2ad, basis, offsetof(Matrix, z) + 4);
            x[3] = mul_ss(x[3], x[2]);
            x[4] = mul_ss(x[4], x[1]);
            x[3] = add_ss(x[3], x[4]);
            x[4] = lane(0x18f2be, basis, offsetof(Matrix, x) + 4);
            x[4] = mul_ss(x[4], x[0]);
            x[3] = add_ss(x[3], x[4]);
        }
        f.write_scalar(0x18f2cb, g[esp] + 32, x[3]);
        {
            const Fields basis(s.memory, g[esi], sizeof(Matrix));
            x[3] = lane(0x18f2d1, basis, offsetof(Matrix, z) + 8);
            x[3] = mul_ss(x[3], x[2]);
            x[2] = lane(0x18f2da, basis, offsetof(Matrix, y) + 8);
            x[2] = mul_ss(x[2], x[1]);
            x[1] = lane(0x18f2e3, basis, offsetof(Matrix, x) + 8);
        }
        x[3] = add_ss(x[3], x[2]);
        x[1] = mul_ss(x[1], x[0]);
        x[3] = add_ss(x[3], x[1]);
        g[eax] = g[esp] + 28;
        f.write_scalar(0x18f2f8, g[esp] + 36, x[3]);
        if (!native_frame_packed_color::transfer_port(f, 0x18f2feu, 0x18f303u))
            call(0x18f2fe, 0x18bbc0);
        g[edi] = f.read(0x18f303, g[esp] + 44);
        f.store(0x18f307, g[ebx] + offsetof(Location, direction), g[eax]);
        f.push(0x18f30a, 0);
        g[ecx] = g[ebx] + offsetof(Location, velocity);
        g[eax] = g[edi];
        if (!native_frame_object_velocity::transfer_port(f, 0x18f311u, 0x18f316u))
            call(0x18f311, 0xbc200);
    }

    void select_region() {
        g[esi] = f.read(0x18f316, g[esp] + 16);
        g[ecx] = g[esi];
        g[eax] = flags.shift(1, s.reg(ecx, 1), 4);
        if (flags.logic(g[eax] & 3, 1)) {
            f.reached(character);
            g[ecx] = g[edi];
            call(0x18f329, 0x11e010);
            if (flags.logic(g[eax], 1)) {
                g[edx] = g[ebx] + offsetof(Location, position);
                g[esi] = g[esp] + 20;
                call(0x18f33d, 0x11e600);
            }
            return;
        }
        if (flags.minus(g[esi], 7, 4)) return;
        f.reached(structure);
        f.object_table(0x18f350);
        g[ebp] = f.read(0x18f359, g[edx] + g[ebp] + 8);
        s.set(ebp, f.read(0x18f35d, g[ebp] + 0x1da, 2), 2);
        if (!flags.minus(s.reg(ebp, 2), moves::none, 2)) return;
        call(0x18f36a, 0x127e70);
        if (!flags.logic(g[eax], 4)) return;
        s.set(ecx, f.read(0x18f373, g[eax] + 6, 1), 1);
        if (!flags.logic(g[ecx], 1)) return;
        g[eax] = signed_word(f.read(0x18f37a, g[eax] + 4, 2));
        flags.minus(s.reg(eax, 2), 0xffff, 2);
        f.store(0x18f382, g[esp] + 52, g[eax]);
        if (flags.zf) return;
        g[esi] = f.read(0x18f388, 0x4ecc18);
        g[edi] = signed_word(g[ebp]);
        g[ecx] = g[esi];
        call(0x18f393, 0x253130);
        if (!flags.minus(g[eax], moves::none, 4)) return;
        g[ecx] = signed_word(f.read(0x18f39d, g[esp] + 52, 2));
        f.push(0x18f3a2, g[eax]);
        g[edx] = g[esi];
        call(0x18f3a5, 0x253170);
        if (!flags.minus(g[eax], moves::none, 4)) return;
        f.reached(zone);
        g[edx] = f.read(0x18f3af, g[esi] + 0x220);
        g[edx] = f.read(0x18f3b5, g[edx] + 12);
        g[ecx] = s.reg(ebp, 2);
        g[ecx] = signed_word(f.read(0x18f3bb, g[edx] + g[ecx] * 2, 2)) * 9;
        g[edx] = g[eax] + g[ecx] * 2;
        g[eax] = f.read(0x18f3c5, g[esi] + 0x60);
        s.set(ecx, f.read(0x18f3c8, g[eax] + g[edx] * 2, 2), 2);
        f.store(0x18f3cc, g[esp] + 24, g[ecx], 2);
    }

    void publish() {
        {
            const Fields stack(s.memory, g[esp], 48);
            g[eax] = f.field(0x18f3d1, stack, 24);
            g[ecx] = f.field(0x18f3d5, stack, 44);
            g[edx] = f.field(0x18f3d9, stack, 20);
        }
        f.store(0x18f3dd, g[ebx] + offsetof(Location, region), g[eax]);
        const Word offset = offsetof(Location, flags);
        s.set(eax, f.read(0x18f3e0, g[ebx] + offset, 1), 1);
        f.push(0x18f3e3, 0);
        f.push(0x18f3e5, g[ecx]);
        g[ecx] = f.read(0x18f3e6, g[esp] + 56);
        s.set(eax, flags.right(s.reg(eax, 1), 4, 1, true), 1);
        f.store(0x18f3ed, g[ebx] + offsetof(Location, cluster), g[edx]);
        call(0x18f3f0, 0x1902a0);
        const Word bits = g[ebx] + offset;
        {
            const Fields current(s.memory, bits, 1);
            s.set(edx, f.template field<1>(0x18f3f5, current, 0), 1);
            s.set(edx, flags.logic(g[edx] ^ g[eax], 1), 1);
            s.set(eax, f.template field<1>(0x18f3fa, current, 0), 1);
        }
        {
            const Fields saved(s.memory, g[esp], 8);
            g[ebp] = f.pop(0x18f3fd, saved);
            s.set(edx, flags.logic(g[edx] & 15, 1), 1);
            g[edi] = f.pop(0x18f401, saved);
        }
        s.set(eax, flags.logic(g[eax] ^ g[edx], 1), 1);
        f.store(0x18f404, bits, g[eax], 1);
        const Fields stack(s.memory, g[esp], 36);
        g[esi] = f.pop(0x18f407, stack);
        s.set(eax, 1, 1);
        g[ebx] = f.pop(0x18f40a, stack);
        f.finish(0x18f40e, 24, 16, stack);
    }
    Word run() {
        if (!available()) {
            const Fields stack(s.memory, g[esp], 40);
            g[edi] = f.pop(0x18f411, stack);
            g[esi] = f.pop(0x18f412, stack);
            s.set(eax, s.reg(ebx, 1), 1);
            g[ebx] = f.pop(0x18f415, stack);
            return f.finish(0x18f419, 24, 16, stack);
        }
        transform_position();
        transform_direction();
        select_region();
        publish();
        return 0;
    }
};
} // namespace attached_sound

template<class State, class Reference, class Route>
Word place_sound(State &s, Reference reference, Route route) {
    return execute<0x18f1a0>(s, reference, [&](moves::Frame<State> &frame) {
        return attached_sound::Placement<State, Route>{{frame, route}}.run();
    });
}
} // namespace halo2::native_update_common
