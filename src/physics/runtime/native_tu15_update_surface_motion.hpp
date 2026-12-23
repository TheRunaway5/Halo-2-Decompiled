#pragma once

// TU1.5 10EAB0, update velocity for an object standing on a moving
// surface. The related 10EEB0 query supplies inherited velocity to E9E50.
#include "physics/runtime/native_tu15_update_common.hpp"

namespace halo2::native_update_common::actions {
using moves::add_ss;
using moves::none;
namespace object = moves::object;

struct Surface {
    struct Vector { Word x, y, z; };
    Vector previous, current, previous_velocity, velocity, previous_angular, angular;
    std::byte reserved[0xb0 - 6*sizeof(Vector)];
    std::byte transform[0x34];
    std::uint8_t active, valid;
    std::byte padding[2];
};
static_assert(sizeof(Surface) == 0xe8 && offsetof(Surface, active) == 0xe4);

template<class State, class Route>
struct SurfaceMotion : Calls<0x10eab0, State, Route> {
    using Base = Calls<0x10eab0, State, Route>;
    using Base::f; using Base::s; using Base::g; using Base::flags; using Base::call;
    static constexpr Word locals = 0x88, accepted = 0xf, definition = 0x10, handle = 0x98;
    static constexpr Word velocity = 0x88;
    decltype((s.xmm)) x = s.xmm;

    // The item changes frame, angular velocity and center between samples.
    // Borrow both complete records together or keep ordered scalar reads.
    struct Sample {
        Fields point, surface;
        Sample(State &state, Word position, Word row, Word extent = 12)
            : point(state.memory, position, extent), surface(state.memory, row, 0x48) {
            if (point.bytes.size() != extent || surface.bytes.size() != 0x48)
                point.bytes = surface.bytes = {};
        }
    };

    __m128 component(Word pc, const Fields &record, Word offset) {
        return _mm_set_ss(fp::f(f.field(pc, record, offset)));
    }
    bool find_surface() {
        g[edx] = flags.plus(g[edx], offsetof(object::PlayerRoots, handles), 4);
        const Word count = g[ecx];
        const Fields handles(s.memory, g[edx], std::min(count, Word{32}) * 4);
        for (;;) {
            const auto candidate = (count <= 32) ? f.field(0x10eb17, handles, g[esi] * 4)
                                                 : f.read(0x10eb17, g[edx]);
            if (!flags.minus(candidate, g[eax], 4)) return true;
            g[esi] = flags.increment(g[esi], 4, false);
            g[edx] = flags.plus(g[edx], 4, 4);
            flags.minus(g[esi], count, 4);
            if (flags.sf == flags.of) return false;
        }
    }
    bool available() {
        g[edx] = f.read(0x10eb33, object::globals::player_roots);
        g[esi] = flags.product(g[esi], sizeof(Surface));
        {
            const Fields state(s.memory, g[esi] + g[edx] + offsetof(Surface, active), 2);
            s.set(ecx, f.template field<1>(0x10eb3f, state, 0), 1);
            g[esi] = flags.plus(g[esi], g[edx], 4);
            if (!flags.logic(g[ecx], 1)) return false;
            s.set(ecx, f.template field<1>(0x10eb50, state, 1), 1);
            if (!flags.logic(g[ecx], 1)) return false;
        }
        if (flags.minus(f.read(0x10eb5e, g[edi] + offsetof(object::ObjectData, parent)), none, 4))
            return false;
        g[edx] = f.read(0x10eb68, g[esp] + definition);
        g[eax] = flags.logic(g[eax] & 0xffff, 4);
        g[ecx] = g[eax] * 3;
        g[eax] = f.body(0x10eb74, g[edx], g[ecx]);
        g[ecx] = f.read(0x10eb78, g[eax]);
        g[edx] = f.read(0x10eb7a, moves::animation::globals::tag_instances);
        g[eax] = f.read(0x10eb80, g[eax] + offsetof(object::ObjectData, cluster));
        g[ecx] = flags.shift(flags.logic(g[ecx] & 0xffff, 4), 4, 4);
        flags.minus(g[eax], none, 4);
        g[ecx] = f.read(0x10eb92, g[ecx] + g[edx] + 8);
        f.store(0x10eb96, g[esp] + definition, g[ecx]);
        if (flags.zf) return false;
        g[edx] = f.read(0x10eba0, 0x52be5c);
        g[eax] = flags.logic(g[eax] & 0xffff, 4);
        g[ecx] = g[eax] * 5;
        g[eax] = f.read(0x10ebae, g[edx] + 0x44);
        g[ecx] = flags.plus(flags.shift(g[ecx], 5, 4), g[eax], 4);
        call(0x10ebb6, 0xb87d0);
        return flags.minus(g[eax], 0xffff, 2) != 0;
    }
    bool use_rotation() {
        g[eax] = g[esp] + 0x2c;
        f.push(0x10ebc9, g[eax]);
        g[eax] = f.read(0x10ebca, g[esp] + 0x9c);
        call(0x10ebd1, 0xbc190);
        s.set(eax, f.read(0x10ebd6, g[esp] + 0xa0, 1), 1);
        if (!flags.logic(g[eax], 1)) return false;
        g[ecx] = f.read(0x10ebe5, g[esp] + definition);
        s.set(edx, flags.right(f.read(0x10ebe9, g[ecx] + 2, 1), 7, 1, false), 1);
        return flags.logic(g[edx] & 1, 1) != 0;
    }

    void remove_previous_velocity() {
        g[eax] = g[esp] + 0x60;
        g[ecx] = g[esi] + offsetof(Surface, transform);
        f.push(0x10ec02, g[eax]);
        g[edx] = g[esp] + 0x30;
        call(0x10ec07, 0x145560);
        {
            const Sample sample(s, g[esp] + 0x54, g[esi]);
            const auto &surface = sample.surface, &point = sample.point;
            x[3] = component(0x10ec0c, surface, 0x34);
            x[4] = component(0x10ec11, surface, 0x38);
            x[0] = component(0x10ec16, point, 4);
            x[0] = _mm_sub_ss(x[0], component(0x10ec1c, surface, 4));
            x[1] = component(0x10ec21, point, 8);
            x[1] = _mm_sub_ss(x[1], component(0x10ec27, surface, 8));
            x[2] = component(0x10ec2c, point, 0);
            x[2] = _mm_sub_ss(x[2], component(0x10ec32, surface, 0));
            x[4] = mul_ss(x[4], x[0]);
            x[0] = mul_ss(x[0], component(0x10ec3a, surface, 0x30));
            x[3] = mul_ss(x[3], x[1]);
            x[1] = mul_ss(x[1], component(0x10ec43, surface, 0x30));
            x[3] = _mm_sub_ss(x[3], x[4]);
            x[4] = mul_ss(component(0x10ec4c, surface, 0x38), x[2]);
            x[4] = _mm_sub_ss(x[4], x[1]);
            x[1] = mul_ss(component(0x10ec59, surface, 0x34), x[2]);
            x[2] = component(0x10ec62, surface, 0x1c);
            x[0] = _mm_sub_ss(x[0], x[1]);
            x[1] = component(0x10ec6b, surface, 0x18);
            g[edi] = flags.plus(g[edi], velocity, 4);
            x[1] = add_ss(x[1], x[3]);
            x[3] = add_ss(component(0x10ec7a, surface, 0x20), x[0]);
        }
        x[0] = _mm_sub_ss(f.scalar(0x10ec83, g[edi]), x[1]);
        f.write_scalar(0x10ec8b, g[edi], x[0]);
        x[0] = f.scalar(0x10ec8f, g[edi] + 4);
        x[2] = add_ss(x[2], x[4]);
        x[0] = _mm_sub_ss(x[0], x[2]);
        f.write_scalar(0x10ec9c, g[edi] + 4, x[0]);
        x[0] = _mm_sub_ss(f.scalar(0x10eca1, g[edi] + 8), x[3]);
        g[edx] = g[eax] = g[edi];
        f.write_scalar(0x10ecae, g[edi] + 8, x[0]);
        call(0x10ecb3, 0x145140);
    }

    void set_current_velocity() {
        {
            const Sample sample(s, g[esp] + 0x88, g[esi], 0x14);
            const auto &surface = sample.surface, &point = sample.point;
            x[4] = component(0x10ecb8, surface, 0x40);
            x[1] = component(0x10ecbd, point, 4);
            x[1] = _mm_sub_ss(x[1], component(0x10ecc6, surface, 0x10));
            x[0] = component(0x10eccb, point, 0);
            x[0] = _mm_sub_ss(x[0], component(0x10ecd4, surface, 0xc));
            x[3] = component(0x10ecd9, point, 8);
            x[3] = _mm_sub_ss(x[3], component(0x10ece2, surface, 0x14));
            g[ecx] = f.field(0x10ece7, point, 0x10);
            x[4] = mul_ss(x[4], x[0]);
            x[0] = mul_ss(x[0], component(0x10ecf2, surface, 0x44));
            x[2] = x[1];
            x[2] = mul_ss(x[2], component(0x10ecfa, surface, 0x3c));
            x[1] = mul_ss(x[1], component(0x10ecff, surface, 0x44));
            x[2] = _mm_sub_ss(x[2], x[4]);
            x[4] = x[3];
            x[4] = mul_ss(x[4], component(0x10ed0b, surface, 0x3c));
            x[0] = _mm_sub_ss(x[0], x[4]);
            x[4] = component(0x10ed14, surface, 0x40);
        }
        // Publish the cross product before adding the linear component.
        // The output can alias the velocity record on the next read.
        f.write_scalar(0x10ed19, g[ebp] + 4, x[0]);
        f.write_scalar(0x10ed1e, g[ebp] + 8, x[2]);
        x[4] = _mm_sub_ss(mul_ss(x[4], x[3]), x[1]);
        f.write_scalar(0x10ed2b, g[ebp], x[4]);
        x[1] = add_ss(f.scalar(0x10ed30, g[esi] + 0x24), x[4]);
        f.write_scalar(0x10ed39, g[ebp], x[1]);
        x[1] = add_ss(f.scalar(0x10ed3e, g[esi] + 0x28), x[0]);
        f.push(0x10ed47, 0);
        f.write_scalar(0x10ed49, g[ebp] + 4, x[1]);
        x[0] = f.scalar(0x10ed4e, g[esi] + 0x2c);
        f.push(0x10ed53, 0);
        x[0] = add_ss(x[0], x[2]);
        f.push(0x10ed59, g[ecx]);
        f.write_scalar(0x10ed5a, g[ebp] + 8, x[0]);
        g[edx] = g[esp] + 0x88;
        g[ecx] = g[esp] + 0x70;
        g[eax] = g[esp] + 0x94;
        call(0x10ed71, 0xb95d0);
    }

    Word rotated() {
        remove_previous_velocity();
        set_current_velocity();
        g[edx] = f.read(0x10ed76, g[edi]);
        f.store(0x10ed78, g[ebx], g[edx]);
        g[eax] = f.read(0x10ed7a, g[edi] + 4);
        f.store(0x10ed7d, g[ebx] + 4, g[eax]);
        g[ecx] = f.read(0x10ed80, g[edi] + 8);
        g[esi] = f.pop(0x10ed83, Fields(s.memory, g[esp], 4));
        f.store(0x10ed84, g[esp] + 0xb, 1, 1);
        {
            const Fields saved(s.memory, g[esp], 12);
            s.set(eax, f.template field<1>(0x10ed89, saved, 0xb), 1);
            g[edi] = f.pop(0x10ed8d, saved);
        }
        f.store(0x10ed8e, g[ebx] + 8, g[ecx]);
        const Fields stack(s.memory, g[esp], locals + 8);
        g[ebp] = f.pop(0x10ed91, stack);
        return f.finish(0x10ed98, locals, 12, stack);
    }

    void displacement() {
        g[esi] = flags.plus(g[esi], offsetof(Surface, transform), 4);
        f.push(0x10eda1, g[esi]);
        g[edx] = g[esp] + 0x24;
        g[eax] = g[esp] + 0x58;
        call(0x10edaa, 0x145070);
        g[edx] = f.read(0x10edaf, 0x51df54);
        g[eax] = signed_word(f.read(0x10edb5, g[edx] + 2, 2));
        {
            const Fields stack(s.memory, g[esp], handle + 4);
            g[ecx] = f.field(0x10edb9, stack, handle);
            x[2] = component(0x10edc0, stack, 0x54);
            x[0] = component(0x10edc6, stack, 0x58);
            x[1] = component(0x10edcc, stack, 0x5c);
            x[2] = _mm_sub_ss(x[2], component(0x10edd2, stack, 0x20));
            x[0] = _mm_sub_ss(x[0], component(0x10edd8, stack, 0x24));
            x[1] = _mm_sub_ss(x[1], component(0x10edde, stack, 0x28));
        }
        f.push(0x10ede4, 0);
        x[3] = _mm_cvtsi32_ss(x[3], fp::si(g[eax]));
        f.push(0x10edea, 0);
        x[4] = x[3];
        f.push(0x10edef, g[ecx]);
        x[4] = mul_ss(x[4], x[2]);
        x[0] = mul_ss(x[0], x[3]);
        x[1] = mul_ss(x[1], x[3]);
        g[edx] = flags.logic(0, 4);
        g[ecx] = flags.logic(0, 4);
        g[eax] = g[esp] + 0x2c;
        f.write_scalar(0x10ee04, g[esp] + 0x20, x[4]);
        f.write_scalar(0x10ee0a, g[esp] + 0x24, x[0]);
        f.write_scalar(0x10ee10, g[esp] + 0x28, x[1]);
        call(0x10ee16, 0xb95d0);
        x[0] = f.scalar(0x10ee1b, g[esp] + 0x14);
        g[edx] = g[eax] = g[edi] + velocity;
        g[ecx] = f.read(0x10ee29, g[edx]);
        f.store(0x10ee2b, g[ebx], g[ecx]);
        g[ecx] = f.read(0x10ee2d, g[edx] + 4);
        f.store(0x10ee30, g[ebx] + 4, g[ecx]);
        g[edx] = f.read(0x10ee33, g[edx] + 8);
        f.store(0x10ee36, g[ebx] + 8, g[edx]);
        x[1] = x[0];
        x[1] = add_ss(x[1], f.scalar(0x10ee3c, g[eax]));
        f.write_scalar(0x10ee40, g[eax], x[1]);
        x[2] = f.scalar(0x10ee44, g[eax] + 4);
        x[1] = f.scalar(0x10ee49, g[esp] + 0x18);
        x[2] = add_ss(x[2], x[1]);
        f.write_scalar(0x10ee53, g[eax] + 4, x[2]);
        x[3] = f.scalar(0x10ee58, g[eax] + 8);
        x[2] = f.scalar(0x10ee5d, g[esp] + 0x1c);
        x[3] = add_ss(x[3], x[2]);
        f.write_scalar(0x10ee67, g[eax] + 8, x[3]);
        x[3] = f.scalar(0x10ee6c, 0x46a0dc);
        for (unsigned i = 0; i < 3; ++i) x[i] = mul_ss(x[i], x[3]);
        for (unsigned i = 0; i < 3; ++i) f.write_scalar(0x10ee80 + 5*i, g[ebp] + 4*i, x[i]);
        f.store(0x10ee8f, g[esp] + accepted, 1, 1);
    }

    Word run() {
        g[esp] = flags.minus(g[esp], locals, 4);
        g[eax] = f.read(0x10eab6, object::globals::object_headers);
        g[ecx] = f.read(0x10eabb, g[eax] + 0x44);
        g[eax] = flags.logic(f.read(0x10eabe, g[esp] + 0x8c) & 0xffff, 4);
        f.push(0x10eaca, g[ebp]);
        g[ebp] = f.read(0x10eacb, g[esp] + 0x94);
        g[edx] = g[eax] * 3;
        f.push(0x10ead5, g[edi]);
        g[edi] = f.body(0x10ead6, g[ecx], g[edx]);
        s.set(eax, flags.right(f.read(0x10eada, g[edi] + offsetof(object::ObjectData, update_flags), 1),
                               2, 1, false), 1);
        flags.logic(g[eax] & 1, 1);
        f.store(0x10eae5, g[esp] + 12, g[ecx]);
        f.store(0x10eae9, g[esp] + 11, 0, 1);
        if (!flags.zf) {
            g[edx] = f.read(0x10eaf4, object::globals::player_roots);
            g[ecx] = f.read(0x10eafa, g[edx] + offsetof(object::PlayerRoots, count));
            g[eax] = f.read(0x10eb00, g[edi] + 0xb8);
            f.push(0x10eb06, g[esi]);
            g[esi] = flags.logic(0, 4);
            flags.logic(g[ecx], 4);
            if (!flags.zf && flags.sf == flags.of) {
                if (!find_surface()) {
                    f.reached(1);
                    const Fields stack(s.memory, g[esp], locals + 16);
                    s.set(eax, f.template field<1>(0x10eb23, stack, accepted), 1);
                    g[esi] = f.pop(0x10eb27, stack);
                    g[edi] = f.pop(0x10eb28, stack);
                    g[ebp] = f.pop(0x10eb29, stack);
                    return f.finish(0x10eb30, locals, 12, stack);
                }
                if (available()) {
                    if (use_rotation()) { f.reached(2); return rotated(); }
                    f.reached(3);
                    displacement();
                }
            }
            g[esi] = f.pop(0x10ee94, Fields(s.memory, g[esp], 4));
        } else f.reached(0);
        const Fields stack(s.memory, g[esp], locals + 12);
        s.set(eax, f.template field<1>(0x10ee95, stack, 11), 1);
        g[edi] = f.pop(0x10ee99, stack);
        g[ebp] = f.pop(0x10ee9a, stack);
        return f.finish(0x10eea1, locals, 12, stack);
    }
};

template<class State, class Reference, class Route>
Word surface_motion(State &s, Reference reference, Route route) {
    return execute<0x10eab0>(s, reference, [&](moves::Frame<State> &frame) {
        return SurfaceMotion<State, Route>{{frame, route}}.run();
    });
}
} // namespace halo2::native_update_common::actions
