#pragma once
#include "physics/runtime/native_tu15_update_service.hpp"
#include "physics/runtime/native_tu15_frame_collision_ray.hpp"

namespace halo2::native_update_common::actions {

// D94E0. A point query uses a single segment. For an extended target the
// source also tests the four offsets along two perpendicular axes.
template<Word Entry, class State, class Route>
struct OcclusionService : Service<Entry, State, Route> {
    static_assert(Entry == 0xd94e0);
    using Base = Service<Entry, State, Route>;
    using Base::f; using Base::s; using Base::g; using Base::flags;
    using Base::object_offset; using Base::tag; using Base::tag_offset; using Base::call;
    decltype((s.xmm)) x = s.xmm;
    static constexpr Word origin = 48, result = 76, vector = 8, index = 24;
    static constexpr Word first = 28, second = 40, radius = 24, source = 24;

    bool extended() {
        g[esp] = flags.minus(g[esp], 160, 4);
        g[ecx] = f.read(0xd94e6, moves::animation::globals::tag_instances);
        f.push(0xd94ec, g[ebp]);
        g[ebp] = f.read(0xd94ed, g[esp] + 168);
        g[eax] = tag_offset(f.read(0xd94f4, g[ebp]));
        f.push(0xd94ff, g[edi]);
        g[edi] = tag(0xd9500, g[ecx], g[eax]);
        g[eax] = flags.logic(g[ebx] & 0xffff, 4);
        g[edx] = g[eax]*3;
        g[eax] = f.read(0xd950e, moves::object::globals::object_headers);
        g[ecx] = f.read(0xd9513, g[eax] + 68);
        g[edx] = f.body(0xd9516, g[ecx], g[edx]);
        s.set(ecx, f.read(0xd951a, g[edx] + 0xaa, 1), 1);
        g[eax] = flags.shift(1, g[ecx] & 255, 4);
        f.store(0xd9527, g[esp] + 20, g[edi]);
        if (!flags.logic(g[eax] & 3, 1)) return false;
        x[0] = f.scalar(0xd9533, g[edi] + radius);
        flags.scalar_compare(x[0], f.scalar(0xd9538, 0x46a0ec), false);
        return !flags.cf && !flags.zf;
    }
    void axes() {
        x[0] = f.scalar(0xd9545, g[esi]);
        x[0] = _mm_sub_ss(x[0], f.scalar(0xd9549, g[ebp] + origin));
        g[edi] = g[ebp] + origin;
        f.write_scalar(0xd9551, g[esp] + vector, x[0]);
        x[0] = f.scalar(0xd9557, g[esi] + 4);
        x[0] = _mm_sub_ss(x[0], f.scalar(0xd955c, g[edi] + 4));
        f.write_scalar(0xd9561, g[esp] + vector + 4, x[0]);
        x[0] = f.scalar(0xd9567, g[esi] + 8);
        x[0] = _mm_sub_ss(x[0], f.scalar(0xd956c, g[edi] + 8));
        g[eax] = g[esp] + first;
        g[ecx] = g[esp] + vector;
        f.write_scalar(0xd9579, g[esp] + vector + 8, x[0]);
        call(0xd957f, 0x11f9c0);
        call(0xd9584, 0x30bd0);
        {
            const Fields axes(s.memory, g[esp] + vector, 32);
            const auto component = [&](Word pc, Word offset) {
                return _mm_set_ss(fp::f(f.field(pc, axes, offset - vector)));
            };
            x[4] = component(0xd9589, first + 8);
            x[0] = component(0xd958f, vector + 8);
            x[1] = component(0xd9595, vector + 4);
            x[3] = component(0xd959b, first + 4);
            x[5] = mul_ss(x[0], x[3]);
            x[2] = _mm_sub_ss(mul_ss(x[4], x[1]), x[5]);
            x[5] = x[4];
            x[4] = component(0xd95b6, vector);
        }
        f.write_scalar(0xd95bc, g[esp] + second, x[2]);
        x[2] = f.scalar(0xd95c2, g[esp] + first);
        x[0] = mul_ss(x[0], x[2]);
        x[5] = mul_ss(x[5], x[4]);
        x[3] = mul_ss(x[3], x[4]);
        x[1] = mul_ss(x[1], x[2]);
        x[0] = _mm_sub_ss(x[0], x[5]);
        x[3] = _mm_sub_ss(x[3], x[1]);
        g[eax] = g[esp] + second;
        f.write_scalar(0xd95e4, g[esp] + second + 4, x[0]);
        f.write_scalar(0xd95ea, g[esp] + second + 8, x[3]);
        call(0xd95f0, 0x30bd0);
        g[eax] = flags.logic(0, 4);
        f.store(0xd95f7, g[esp] + index, g[eax]);
    }

    void scale(Word target) {
        switch (target) {
        case 0xd9619:
            g[edx] = f.read(0xd9619, g[esp] + 20);
            x[0] = f.scalar(0xd961d, g[edx] + radius);
            break;
        case 0xd964a:
            g[eax] = f.read(0xd964a, g[esp] + 20);
            x[0] = _mm_setzero_ps();
            x[0] = _mm_sub_ss(x[0], f.scalar(0xd9651, g[eax] + radius));
            break;
        case 0xd967e:
            g[edx] = f.read(0xd967e, g[esp] + 20);
            x[0] = f.scalar(0xd9682, g[edx] + radius);
            break;
        case 0xd9689:
            g[eax] = f.read(0xd9689, g[esp] + 20);
            x[0] = _mm_setzero_ps();
            x[0] = _mm_sub_ss(x[0], f.scalar(0xd9690, g[eax] + radius));
            break;
        default: throw std::runtime_error("Required original solver dispatch target unavailable");
        }
        if (target == 0xd9619 || target == 0xd964a) {
            const Word pc = target == 0xd9619 ? 0xd9622 : 0xd9656;
            x[1] = f.scalar(pc, g[esp] + first);
            x[1] = mul_ss(x[1], x[0]);
            f.write_scalar(pc + 10, g[esp] + vector, x[1]);
            x[1] = f.scalar(pc + 16, g[esp] + first + 4);
            x[1] = mul_ss(x[1], x[0]);
            f.write_scalar(pc + 26, g[esp] + vector + 4, x[1]);
            x[1] = f.scalar(pc + 32, g[esp] + first + 8);
        } else {
            x[1] = x[0];
            x[1] = mul_ss(x[1], f.scalar(0xd9698, g[esp] + second));
            f.write_scalar(0xd969e, g[esp] + vector, x[1]);
            x[1] = f.scalar(0xd96a4, g[esp] + second + 4);
            x[1] = mul_ss(x[1], x[0]);
            f.write_scalar(0xd96ae, g[esp] + vector + 4, x[1]);
            x[1] = f.scalar(0xd96b4, g[esp] + second + 8);
        }
        x[1] = mul_ss(x[1], x[0]);
        f.write_scalar(0xd96be, g[esp] + vector + 8, x[1]);
    }
    void root(Word pc) {
        do {
            g[ecx] = g[eax];
            g[eax] = object_offset(g[eax]);
            g[eax] = f.body(pc, g[edx], g[eax]);
            g[eax] = f.read(pc + 4, g[eax] + 20);
        } while (flags.minus(g[eax], none, 4));
    }
    void cast_segment(Word site, Word mask, Word start, Word delta, Word first_ignore, Word second_ignore) {
        f.push(site, site + 5);
        f.enter(0x16c620u, [&](State &v) {
            const native_frame_collision_ray::Arguments args{
                g[esp], mask, start, delta, first_ignore, second_ignore, g[edx]};
            if (!native_frame_collision_ray::Scope::invoke(v, site, args, f.trace != nullptr))
                this->route(v, 0x16c620u, site);
        });
        if (!admitted<Entry>(s, f.cursor)) throw moves::Resume{site + 5};
    }
    void offset_point() {
        flags.minus(g[ebx], g[ecx], 4);
        g[eax] = g[ebx];
        if (!flags.zf) {
            f.object_table(0xd96ca);
            root(0xd96dd);
        }
        g[eax] = f.read(0xd96e9, g[ebp] + source);
        g[edx] = g[esp] + result;
        f.push(0xd96f0, g[edx]);
        f.push(0xd96f1, g[eax]);
        const auto ignored_object = g[ecx];
        f.push(0xd96f2, g[ecx]);
        g[ecx] = g[esp] + 20;
        f.push(0xd96f7, g[ecx]);
        f.push(0xd96f8, g[edi]);
        f.push(0xd96f9, 0x4a08c2d);
        cast_segment(0xd96fe, 0x4a08c2d, g[edi], g[ecx], ignored_object, g[eax]);
        {
            const Fields point(s.memory, g[esp] + result + 8, 12);
            g[ecx] = f.field(0xd9703, point, 8);
            g[eax] = f.field(0xd9707, point, 4);
            g[edx] = f.field(0xd970b, point, 0);
        }
        f.store(0xd970f, g[esp] + 72, g[ecx]);
        g[ecx] = flags.logic(none, 4);
        flags.minus(g[ebx], none, 4);
        f.store(0xd9719, g[esp] + 68, g[eax]);
        f.store(0xd971d, g[esp] + 64, g[edx]);
        g[eax] = g[ebx];
        if (!flags.zf) {
            g[edx] = f.read(0xd9725, moves::object::globals::object_headers);
            g[edx] = f.read(0xd972b, g[edx] + 68);
            root(0xd973a);
        }
    }

    bool test_offset() {
        g[eax] = f.read(0xd9746, g[ebp] + source);
        x[0] = f.scalar(0xd9749, g[esi]);
        x[0] = _mm_sub_ss(x[0], f.scalar(0xd974d, g[esp] + 64));
        g[edx] = g[esp] + result;
        f.push(0xd9757, g[edx]);
        const auto secondary = g[eax], ignored_object = g[ecx];
        f.push(0xd9758, g[eax]);
        f.push(0xd9759, g[ecx]);
        f.write_scalar(0xd975a, g[esp] + 64, x[0]);
        x[0] = f.scalar(0xd9760, g[esi] + 4);
        x[0] = _mm_sub_ss(x[0], f.scalar(0xd9765, g[esp] + 80));
        g[eax] = g[esp] + 64;
        f.push(0xd976f, g[eax]);
        g[ecx] = g[esp] + 80;
        f.write_scalar(0xd9774, g[esp] + 72, x[0]);
        x[0] = f.scalar(0xd977a, g[esi] + 8);
        x[0] = _mm_sub_ss(x[0], f.scalar(0xd977f, g[esp] + 88));
        f.push(0xd9785, g[ecx]);
        f.push(0xd9786, 0x14a08c2d);
        f.write_scalar(0xd978b, g[esp] + 84, x[0]);
        cast_segment(0xd9791, 0x14a08c2d, g[ecx], g[eax], ignored_object, secondary);
        return flags.logic(g[eax], 1) != 0;
    }
    void test_center() {
        g[edi] = f.read(0xd97b7, g[ebp] + source);
        g[ecx] = g[ebx];
        f.store(0xd97bc, g[esp] + 112, 0xffff, 2);
        call(0xd97c3, 0xbcfb0);
        x[0] = f.scalar(0xd97c8, g[esi]);
        x[0] = _mm_sub_ss(x[0], f.scalar(0xd97cc, g[ebp] + origin));
        g[edx] = g[esp] + result;
        f.push(0xd97d5, g[edx]);
        f.push(0xd97d6, g[edi]);
        g[ecx] = g[ebp] + origin;
        const auto ignored_object = g[eax];
        f.push(0xd97da, g[eax]);
        f.write_scalar(0xd97db, g[esp] + 64, x[0]);
        x[0] = f.scalar(0xd97e1, g[esi] + 4);
        x[0] = _mm_sub_ss(x[0], f.scalar(0xd97e6, g[ecx] + 4));
        g[eax] = g[esp] + 64;
        f.push(0xd97ef, g[eax]);
        f.write_scalar(0xd97f0, g[esp] + 72, x[0]);
        x[0] = f.scalar(0xd97f6, g[esi] + 8);
        x[0] = _mm_sub_ss(x[0], f.scalar(0xd97fb, g[ecx] + 8));
        f.push(0xd9800, g[ecx]);
        f.push(0xd9801, 0x14a08c2d);
        f.write_scalar(0xd9806, g[esp] + 84, x[0]);
        cast_segment(0xd980c, 0x14a08c2d, g[ecx], g[eax], ignored_object, g[edi]);
    }
    Word finish(Word pc) {
        const Fields saved(s.memory, g[esp], 8);
        g[edi] = f.pop(pc, saved);
        g[ebp] = f.pop(pc + 1, saved);
        return f.finish(pc + 8, 160, 4, Fields(s.memory, g[esp] + 160, 4));
    }
    template<class Branch>
    Word probe(Branch branch) {
        if (!extended()) {
            f.reached(0);
            test_center();
            return finish(0xd9811);
        }
        axes();
        while (true) {
            g[ecx] = flags.logic(none, 4);
            flags.minus(g[eax], 3, 4);
            f.store(0xd9607, g[esp] + 112, g[ecx], 2);
            if (flags.cf || flags.zf) {
                f.reached(g[eax] + 1);
                scale(branch(f.read(0xd9612, 0xd981c + g[eax]*4), s.image));
            }
            offset_point();
            if (!test_offset()) return finish(0xd9811);
            g[ecx] = f.read(0xd979a, g[esp] + index);
            g[ecx] = flags.increment(g[ecx], 4, false);
            flags.minus(g[ecx], 4, 4);
            f.store(0xd97a2, g[esp] + index, g[ecx]);
            if (flags.sf == flags.of) return finish(0xd97ac);
            g[eax] = f.read(0xd95fd, g[esp] + index);
        }
    }
};
template<class State, class Reference, class Route, class Branch>
Word radial_occlusion(State &s, Reference reference, Route route, Branch branch) {
    return execute<0xd94e0>(s, reference, [&](moves::Frame<State> &frame) {
        return OcclusionService<0xd94e0, State, Route>{{{frame, route}}}.probe(branch);
    });
}
} // namespace halo2::native_update_common::actions
