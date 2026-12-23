#pragma once

#include "physics/runtime/native_tu15_frame_orientation.hpp"
#include "physics/runtime/native_tu15_update_service.hpp"

namespace halo2::native_update_common::actions {
// These two unit updates are shared by the ordinary object pass and late
// actions. The direct and external child sets depend on the source owner.
template<Word Entry, class State, class Route>
struct UnitLifecycle : Service<Entry, State, Route> {
    using Base = Service<Entry, State, Route>;
    using Base::f; using Base::s; using Base::g; using Base::flags;
    using Base::pop; using Base::leave; using Base::call; using Base::tag;
    using Base::tag_offset; using Base::object_offset;
    static constexpr Word tags = moves::animation::globals::tag_instances;
    static constexpr Word objects = moves::object::globals::object_headers;

    struct Chamber {
        std::byte pad[8];
        std::int16_t current;
        std::byte rest[6];
    };
    struct Channel {
        std::uint8_t active;
        std::byte reserved;
        std::uint16_t state;
        std::byte rest[8];
    };
    static_assert(sizeof(Chamber) == 16 && sizeof(Channel) == 12);
    static constexpr Word chambers = 0x224, channels = 0x20c, on = 0x1a5;
    static constexpr Word chamber_data = 0x2c4, channel_count = 0x2c8;
    static constexpr Word element_count = 0x2d0, elements = 0x2d4;
    bool positive() const { return !flags.zf && flags.sf == flags.of; }

    bool begin_check() {
        g[esp] = flags.minus(g[esp], 8, 4);
        g[ecx] = f.read(0x1074a3, g[esp] + 12);
        g[eax] = flags.product(g[eax], 0xec);
        f.push(0x1074ad, g[ebp]);
        g[ecx] = flags.logic(g[ecx] & 0xffff, 4);
        f.push(0x1074b4, g[esi]);
        g[esi] = g[ecx] * 3;
        f.object_table(0x1074b8);
        g[esi] = flags.shift(g[esi], 2, 4);
        g[ecx] = f.read(0x1074c4, g[edx] + g[esi] + 8);
        g[edx] = flags.logic(f.read(0x1074c8, g[ecx]) & 0xffff, 4);
        f.push(0x1074d0, g[edi]);
        g[edi] = f.read(0x1074d1, tags);
        g[edx] = flags.shift(g[edx], 4, 4);
        g[edi] = tag(0x1074da, g[edi], g[edx]);
        g[eax] = flags.plus(g[eax], f.read(0x1074de, g[edi] + elements), 4);
        g[ebp] = g[eax];
        s.set(edx, f.read(0x1074e6, g[ebp] + 0x28, 2), 2);
        s.set(eax, 0, 1);
        flags.minus(g[edx], none, 2);
        f.store(0x1074f0, g[esp] + 12, g[ecx]);
        return !flags.zf;
    }

    bool check_reserve() {
        g[eax] = signed_word(g[edx]);
        f.push(0x1074fd, g[ebx]);
        g[ebx] = flags.product(g[eax], 0x5c);
        g[ebx] = flags.plus(g[ebx], f.read(0x107503, g[edi] + chamber_data), 4);
        g[eax] = flags.shift(g[eax], 4, 4);
        g[eax] += chambers + g[ecx];
        f.store(0x107513, g[esp] + 20, g[eax]);
        s.set(eax, f.read(0x107517, g[eax] + offsetof(Chamber, current), 2), 2);
        const Fields limits(s.memory, g[ebp], 0x2e);
        flags.minus(g[eax], f.template field<2>(0x10751b, limits, 0x2a), 2);
        if (flags.sf != flags.of) {
            g[ecx] = f.field(0x107521, limits, 0) >> 2;
            if (!flags.logic(g[ecx] & 1, 1)) return true;
        }
        flags.minus(g[eax], f.template field<2>(0x10752c, limits, 0x2c), 2);
        return flags.sf != flags.of || !flags.logic(g[eax], 2);
    }

    bool request_reserve() {
        g[eax] = signed_word(g[edx]);
        g[edx] = f.read(0x10753e, g[esp] + 28);
        f.push(0x107542, 0);
        f.push(0x107544, g[edx]);
        call(0x107545, 0x1059c0);
        flags.logic(g[eax], 4);
        if (!positive()) return false;
        g[eax] = f.read(0x10754e, g[esp] + 20);
        s.set(ecx, f.read(0x107552, g[eax] + offsetof(Chamber, current), 2), 2);
        flags.minus(g[ecx], f.read(0x107556, g[ebx] + 10, 2), 2);
        if (flags.sf == flags.of) return false;
        g[eax] = f.read(0x10755c, g[esp] + 16);
        s.set(edx, f.read(0x107560, g[eax] + 0x16e, 1) >> 5, 1);
        if (!flags.logic(g[edx] & 1, 1) && flags.minus(f.read(0x10756e, g[eax] + 20), none, 4)) {
            g[ecx] = f.read(0x107574, g[esp] + 28);
            g[eax] = flags.logic(0, 4);
            s.set(eax, f.read(0x10757a, g[ebp] + 0x28, 2), 2);
            f.push(0x10757e, g[eax]);
            f.push(0x10757f, g[ecx]);
            call(0x107580, 0x102c70);
        }
        return true;
    }

    void stop_active() {
        g[ecx] = f.read(0x107591, g[edi] + channel_count);
        g[ebx] = g[eax] = 0;
        flags.minus(g[ecx], 0, 4);
        if (positive()) do {
            // Each store may rebind the table used by the next iteration.
            g[edx] = f.read(0x1075a0, objects);
            g[ecx] = f.read(0x1075a6, g[edx] + 0x44);
            g[edx] = f.read(0x1075a9, g[ecx] + g[esi] + 8);
            g[ecx] = g[edx] + signed_word(g[eax]) * Word(sizeof(Channel));
            f.store(0x1075b6, g[ecx] + channels, 0, 1);
            f.store(0x1075bd, g[ecx] + channels + offsetof(Channel, state), g[ebx], 2);
            g[ecx] = f.read(0x1075c4, g[edi] + channel_count);
            ++g[eax];
            flags.minus(g[eax], g[ecx], 4);
        } while (flags.sf != flags.of);
        g[eax] = f.read(0x1075cf, g[edi] + element_count);
        g[esi] = 0;
        flags.minus(g[eax], g[ebx], 4);
        if (!positive()) return;
        g[ebx] = flags.plus(f.read(0x1075db, g[esp] + 16), on, 4);
        do {
            if (!flags.minus(f.read(0x1075e5, g[ebx], 1), 1, 1)) {
                g[eax] = f.read(0x1075ea, g[esp] + 28);
                f.push(0x1075ee, g[esi]);
                call(0x1075ef, 0x108f30);
            }
            g[eax] = f.read(0x1075f4, g[edi] + element_count);
            ++g[esi];
            g[ebx] += 0x34;
            flags.minus(g[esi], g[eax], 4);
        } while (flags.sf != flags.of);
    }

    Word update_trigger() {
        if (begin_check()) {
            if (check_reserve()) {
                if (request_reserve()) {
                    f.reached(3);
                    const Fields stack(s.memory, g[esp], 28);
                    g[ebx] = f.pop(0x107585, stack);
                    g[edi] = f.pop(0x107586, stack);
                    g[esi] = f.pop(0x107587, stack);
                    s.set(eax, 1, 1);
                    g[ebp] = f.pop(0x10758a, stack);
                    return f.finish(0x10758e, 8, 4, stack);
                }
                f.reached(2);
                stop_active();
            } else f.reached(1);
            s.set(eax, flags.logic(0, 1), 1);
            g[ebx] = pop(0x107604);
        } else f.reached(0);
        const Fields stack(s.memory, g[esp], 24);
        g[edi] = f.pop(0x107605, stack);
        g[esi] = f.pop(0x107606, stack);
        g[ebp] = f.pop(0x107607, stack);
        return f.finish(0x10760b, 8, 4, stack);
    }

    static constexpr Word forward = 0x70, up = 0x7c, parent = 0x14;
    bool needs_alignment() {
        const Word base = g[ebx];
        {
            const Fields object(s.memory, base, parent + 4);
            const auto gate = native_frame_orientation::integer_tests(g,flags,
                [&](Word pc,Word offset){ return f.field(pc,object,offset); },
                [&](Word pc,Word at,unsigned width){ return f.read(pc,at,width); });
            if (gate != native_frame_orientation::Gate::floating) return false;
        }
        return native_frame_orientation::floating_test(s,base,
            [&](Word pc,Word at){return f.read(pc,at);});
    }

    // Reproject the forward vector onto the plane perpendicular to the
    // chosen up vector. Keep TU1.5's cross-product order, including the
    // argument save between the two runs of field reads.
    void align_forward() {
        g[ecx] = f.read(0xfa935, 0x474d10);
        g[eax] = f.read(0xfa93b, g[ecx]);
        f.push(0xfa93d, g[esi]);
        g[esi] = g[edx] = g[ebx] + up;
        f.store(0xfa943, g[edx], g[eax]);
        g[eax] = f.read(0xfa945, g[ecx] + 4);
        f.store(0xfa948, g[edx] + 4, g[eax]);
        g[ecx] = f.read(0xfa94b, g[ecx] + 8);
        f.store(0xfa94e, g[edx] + 8, g[ecx]);

        auto &x = s.xmm;
        const auto start = g[ebx] + forward;
        const auto component = [&](Word pc, const Fields &vectors, int index) {
            return _mm_set_ss(fp::f(f.field(pc, vectors, 4 * index)));
        };
        {
            const Fields v(s.memory, start, 24);
            x[0] = component(0xfa951, v, 2);
            x[0] = mul_ss(x[0], component(0xfa956, v, 4));
            x[1] = component(0xfa95b, v, 5);
            x[1] = mul_ss(x[1], component(0xfa960, v, 1));
            x[2] = component(0xfa965, v, 2);
            x[2] = mul_ss(x[2], component(0xfa96a, v, 3));
            x[3] = component(0xfa96e, v, 0);
            x[3] = mul_ss(x[3], component(0xfa973, v, 4));
            x[5] = component(0xfa978, v, 5);
            x[4] = component(0xfa97d, v, 3);
            x[0] = _mm_sub_ss(x[0], x[1]);
            x[1] = component(0xfa985, v, 5);
            x[1] = mul_ss(x[1], component(0xfa98a, v, 0));
        }
        f.push(0xfa98f, g[edi]);
        g[edi] = start;
        x[1] = _mm_sub_ss(x[1], x[2]);
        {
            const Fields v(s.memory, start, 24);
            x[2] = component(0xfa997, v, 3);
            x[2] = mul_ss(x[2], component(0xfa99b, v, 1));
            x[2] = _mm_sub_ss(x[2], x[3]);
            x[3] = component(0xfa9a4, v, 4);
            x[4] = mul_ss(x[4], x[1]);
            x[3] = mul_ss(x[3], x[0]);
            x[5] = mul_ss(x[5], x[0]);
            x[0] = component(0xfa9b5, v, 5);
            x[3] = _mm_sub_ss(x[3], x[4]);
            x[4] = component(0xfa9be, v, 3);
            x[0] = mul_ss(x[0], x[1]);
            x[1] = component(0xfa9c6, v, 4);
        }
        x[4] = mul_ss(x[4], x[2]);
        x[1] = mul_ss(x[1], x[2]);
        x[4] = _mm_sub_ss(x[4], x[5]);
        x[0] = _mm_sub_ss(x[0], x[1]);
        g[eax] = g[edi];
        f.write_scalar(0xfa9dd, g[edi], x[0]);
        f.write_scalar(0xfa9e1, g[edi] + 4, x[4]);
        f.write_scalar(0xfa9e6, g[edi] + 8, x[3]);
    }

    void apply_alignment() {
        call(0xfa9eb, 0x30bd0);
        flags.scalar_compare(s.xmm[0], f.scalar(0xfa9f0, 0x46a0e8), true);
        s.set(eax, flags.bits() | 2, 1, 8);
        flags.logic((g[eax] >> 8) & 0x44, 1);
        if (!flags.pf) {
            f.reached(2);
            g[edx] = f.read(0xfa9fd, 0x474d08);
            g[ecx] = f.read(0xfaa03, g[edx]);
            g[eax] = g[edi];
            f.store(0xfaa07, g[eax], g[ecx]);
            g[ecx] = f.read(0xfaa09, g[edx] + 4);
            f.store(0xfaa0c, g[eax] + 4, g[ecx]);
            g[edx] = f.read(0xfaa0f, g[edx] + 8);
            f.store(0xfaa12, g[eax] + 8, g[edx]);
        }
        f.push(0xfaa15, 0);
        g[eax] = g[ebx] + 0x28;
        f.push(0xfaa1a, g[eax]);
        g[eax] = g[ebx] + 0x64;
        f.push(0xfaa1e, g[ebp]);
        g[edx] = g[esi];
        g[ecx] = g[edi];
        call(0xfaa23, 0xb95d0);
        const Fields saved(s.memory, g[esp], 8);
        g[edi] = f.pop(0xfaa28, saved);
        g[esi] = f.pop(0xfaa29, saved);
    }

    Word update_orientation() {
        f.object_table(0xfa8c0);
        f.push(0xfa8c9, g[ebx]);
        f.push(0xfa8ca, g[ebp]);
        g[ebp] = f.read(0xfa8cb, g[esp] + 12);
        g[eax] = object_offset(g[ebp]);
        g[ebx] = f.body(0xfa8d9, g[edx], g[eax]);
        if (needs_alignment()) {
            f.reached(1);
            align_forward();
            apply_alignment();
        } else f.reached(0);
        return leave(0xfaa2a, 4, ebp, ebx);
    }

    Word run() {
        if constexpr (Entry == 0x1074a0) return update_trigger();
        if constexpr (Entry == 0xfa8c0) return update_orientation();
    }
};
} // namespace halo2::native_update_common::actions
