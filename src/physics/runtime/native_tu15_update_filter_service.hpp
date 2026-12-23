#pragma once
#include "physics/runtime/native_tu15_update_service.hpp"

namespace halo2::native_update_common::actions {

// Eligibility filters, point lookup and model queries used by D9A30.
template<Word Entry, class State, class Route>
struct FilterService : Service<Entry, State, Route> {
    using Base = Service<Entry, State, Route>;
    using Base::f; using Base::s; using Base::g; using Base::flags; using Base::pop; using Base::leave;
    using Base::object_offset; using Base::tag; using Base::tag_offset; using Base::call;
    static constexpr Word player = 0x13c, object_type = 0xaa;
    struct Hit { Word definition, flags, reserved, source; std::uint16_t team; };
    struct Section { std::uint16_t region, permutation; std::byte pad[16]; };

    Word eligible(bool allowed) {
        f.reached(allowed);
        const Word pc = allowed ? 0xd98f7 : 0xd9900;
        const Fields saved(s.memory, g[esp], 20);
        g[edi] = f.pop(pc, saved);
        g[esi] = f.pop(pc + 1, saved);
        g[ebp] = f.pop(pc + 2, saved);
        s.set(eax, allowed ? 1 : g[ebx], 1);
        g[ebx] = f.pop(pc + 5, saved);
        f.pop(pc + 6, saved);
        g[esp] += 4;
        return 0;
    }
    Word unit_only() {
        f.reached(2);
        f.push(0xd9886, 3);
        call(0xd9888, 0xbcdf0);
        g[ecx] = flags.logic(none, 4);
        if (flags.logic(g[eax], 4)) g[ecx] = f.read(0xd9894, g[eax] + player);
        const Fields saved(s.memory, g[esp], 20);
        g[edi] = f.pop(0xd989a, saved);
        g[esi] = f.pop(0xd989b, saved);
        flags.minus(g[ecx], none, 4);
        g[ebp] = f.pop(0xd989f, saved);
        s.set(eax, !flags.zf, 1);
        g[ebx] = f.pop(0xd98a3, saved);
        f.pop(0xd98a4, saved);
        g[esp] += 4;
        return 0;
    }
    Word filter_object() {
        g[edx] = f.read(0xd9830, moves::object::globals::object_headers);
        g[edx] = f.read(0xd9836, g[edx] + 0x44);
        f.push(0xd9839, g[ebx]);
        g[ecx] = flags.logic(g[eax] & 0xffff, 4);
        f.push(0xd9842, g[ebp]);
        g[ebp] = f.read(0xd9843, g[esp] + 12);
        g[ecx] = g[edx] + g[ecx]*12;
        g[edx] = flags.logic(f.read(0xd984d, g[ebp] + offsetof(Hit, definition)) & 0xffff, 4);
        f.push(0xd9856, g[esi]);
        g[esi] = f.read(0xd9857, moves::animation::globals::tag_instances);
        g[edx] = flags.shift(g[edx], 4, 4);
        g[esi] = tag(0xd9860, g[esi], g[edx]);
        s.set(edx, f.read(0xd9864, g[ecx] + 2, 1), 1);
        s.set(ebx, flags.logic(0, 1), 1);
        flags.logic(g[edx] & 16, 1);
        f.push(0xd986c, g[edi]);
        g[edi] = f.read(0xd986d, g[ecx] + 8);
        if (!flags.zf || flags.logic(f.read(0xd9876, g[edi] + 4, 1) & 1, 1))
            return eligible(false);
        if (flags.logic(f.read(0xd9880, g[esi] + 12, 1) & 2, 1))
            return unit_only();

        g[edx] = f.read(0xd98a7, g[esi] + 20);
        if (flags.logic(g[edx] & 1, 1) &&
            !flags.minus(g[eax], f.read(0xd98af, g[ebp] + offsetof(Hit, source)), 4))
            return eligible(false);
        s.set(ecx, f.read(0xd98b4, g[edi] + object_type, 1), 1);
        g[eax] = flags.shift(1, g[ecx] & 255, 4);
        if (!flags.logic(g[eax] & 3, 1)) return eligible(true);
        flags.logic(g[edx] >> 8, 1);
        if (flags.sf) {
            g[ecx] = f.read(0xd98c9, 0x4f3218);
            if (!flags.minus(f.read(0xd98cf, g[ecx] + 8), 1, 4) &&
                flags.minus(f.read(0xd98d5, g[edi] + player), none, 4))
                return eligible(false);
        }
        if (flags.logic(g[edx] & 8, 1)) {
            s.set(esi, f.read(0xd98e3, g[ebp] + offsetof(Hit, team), 2), 2);
            s.set(ecx, f.read(0xd98e7, g[edi] + 0x138, 2), 2);
            call(0xd98ee, 0x1e7810);
            if (!flags.logic(g[eax], 1)) return eligible(false);
        }
        return eligible(true);
    }

    Word result(bool allowed) {
        f.reached(allowed);
        const Word pc = allowed ? 0xd99f0 : 0xd99e3;
        const Fields saved(s.memory, g[esp], 16);
        g[ebp] = f.pop(pc, saved);
        g[edi] = f.pop(pc + 1, saved);
        s.set(eax, allowed ? 1 : g[ebx], 1);
        g[ebx] = f.pop(pc + 4, saved);
        f.pop(pc + 5, saved);
        g[esp] += 8;
        return 0;
    }
    Word filter_type() {
        f.object_table(0xd9910);
        {
            const Fields args(s.memory, g[esp] + 4, 8);
            g[eax] = f.field(0xd9919, args, 0);
            g[ecx] = f.field(0xd991d, args, 4);
        }
        g[ecx] = f.read(0xd9921, g[ecx] + offsetof(Hit, definition));
        g[eax] = flags.logic(g[eax] & 0xffff, 4);
        g[ecx] = flags.logic(g[ecx] & 0xffff, 4);
        g[eax] *= 3;
        g[eax] = f.body(0xd9931, g[edx], g[eax]);
        g[edx] = f.read(0xd9935, moves::animation::globals::tag_instances);
        f.push(0xd993b, g[ebx]);
        g[ecx] = flags.shift(g[ecx], 4, 4);
        f.push(0xd993f, g[edi]);
        g[edi] = tag(0xd9940, g[edx], g[ecx]);
        s.set(ecx, f.read(0xd9944, g[esi], 1), 1);
        s.set(ebx, flags.logic(0, 1), 1);
        if (flags.logic(g[ecx], 1)) {
            g[ecx] = f.read(0xd9950, g[edi] + 20);
            flags.logic((g[ecx] >> 8) & 16, 1);
        }
        if (flags.zf) {
            g[edi] = pop(0xd99f8);
            s.set(eax, g[ebx], 1);
            return leave(0xd99fb, 8, ebx);
        }
        f.push(0xd995c, g[ebp]);
        f.store(0xd995d, g[esi], g[ebx], 1);
        s.set(ecx, f.read(0xd995f, g[eax] + object_type, 1), 1);
        g[ebp] = flags.shift(1, g[ecx] & 255, 4);
        if (!flags.logic(g[ebp] & 0x1000, 4)) return result(false);
        g[eax] = tag_offset(f.read(0xd9974, g[eax]));
        g[ecx] = tag(0xd997e, g[edx], g[eax]);
        g[edx] = flags.right(f.read(0xd9982, g[ecx] + 0xbc), 1, 4, false);
        if (!flags.logic(g[edx] & 1, 1)) return result(false);
        {
            const Fields args(s.memory, g[esp] + 16, 8);
            g[ebp] = f.field(0xd998f, args, 4);
            g[eax] = f.field(0xd9993, args, 0);
        }
        if (!flags.minus(g[eax], f.read(0xd9997, g[ebp] + offsetof(Hit, source)), 4))
            return result(false);
        f.push(0xd999c, 8);
        call(0xd999e, 0x1f19b0);
        f.store(0xd99a3, g[esi], 1, 1);
        g[eax] = f.read(0xd99a6, g[edi] + 20);
        flags.logic((g[eax] >> 8) & 4, 1);
        f.write_scalar(0xd99ac, g[esp] + 16, s.xmm[0]);
        if (!flags.zf && flags.logic(f.read(0xd99b4, g[ebp] + offsetof(Hit, flags), 1) & 0x40, 1))
            f.store(0xd99ba, g[esi], g[ebx], 1);
        flags.scalar_compare(s.xmm[0], f.scalar(0xd99bc, 0x46a0e8), false);
        if (!flags.cf && !flags.zf) {
            g[ecx] = f.read(0xd99c5, 0x4f3cd8);
            call(0xd99cb, 0x25980);
            auto &st = s.fp;
            st.push(fp::ext(fp::f(f.read(0xd99d0, g[esp] + 16))));
            st.st(0) = fp::mul(st.st(0), fp::ext(fp::f(f.read(0xd99d4, 0x46a0cc))));
            f.position(0xd99da);
            s.compare_and_pop(st.st(1));
            f.position(0xd99dc);
            st.st(0) = st.st(0);
            st.pop();
            if (!flags.cf && !flags.zf) {
                f.store(0xd99e0, g[esi], 0, 1);
                return result(false);
            }
        }
        return result(flags.minus(f.read(0xd99eb, g[esi], 1), 0, 1) != 0);
    }

    Word any_body() {
        f.push(0xd9a00, g[esi]);
        g[esi] = f.read(0xd9a01, g[ecx] + 0x74);
        s.set(eax, flags.logic(0, 1), 1);
        g[edx] = flags.logic(0, 4);
        flags.logic(g[esi], 4);
        if (flags.zf || flags.sf != flags.of) return leave(0xd9a2d, 0, esi);
        g[ecx] = f.read(0xd9a0c, g[ecx] + 0x70);
        f.push(0xd9a0f, g[ebx]);
        g[ecx] = flags.plus(g[ecx], 64, 4);
        f.push(0xd9a13, g[edi]);
        do {
            g[edi] = f.read(0xd9a14, g[ecx]);
            s.set(ebx, f.read(0xd9a16, g[edi] + 64, 1), 1);
            if (flags.logic(g[ebx], 1)) {
                f.reached(1);
                g[edi] = pop(0xd9a29);
                s.set(eax, 1, 1);
                return leave(0xd9a2c, 0, ebx, esi);
            }
            g[edx] = flags.increment(g[edx], 4, false);
            g[ecx] = flags.plus(g[ecx], 0x60, 4);
            flags.minus(g[edx], g[esi], 4);
        } while (flags.sf != flags.of);
        f.reached(0);
        return leave(0xd9a25, 0, edi, ebx, esi);
    }
    Word object_position() {
        f.object_table(0xbd020);
        g[eax] = object_offset(g[eax]);
        f.push(0xbd031, g[esi]);
        g[esi] = f.body(0xbd032, g[edx], g[eax]);
        g[ecx] = f.read(0xbd036, g[esi] + 0xb4);
        if (flags.minus(g[ecx], none, 4)) {
            g[eax] = f.read(0xbd041, g[esp] + 8);
            f.push(0xbd045, g[edi]);
            f.push(0xbd046, g[ebx]);
            call(0xbd047, 0x186780);
            if (flags.logic(g[eax], 1)) {
                f.reached(1);
                return leave(0xbd078, 4, esi);
            }
        }
        // Source and output are allowed to overlap. Each write precedes
        // the next component read, including the default vector.
        f.reached(0);
        g[esi] = flags.plus(g[esi], 48, 4);
        g[eax] = f.read(0xbd053, g[esi]);
        f.store(0xbd055, g[ebx], g[eax]);
        g[ecx] = f.read(0xbd057, g[esi] + 4);
        g[eax] = f.read(0xbd05a, 0x474d10);
        f.store(0xbd05f, g[ebx] + 4, g[ecx]);
        g[edx] = f.read(0xbd062, g[esi] + 8);
        f.store(0xbd065, g[ebx] + 8, g[edx]);
        g[ecx] = f.read(0xbd068, g[eax]);
        f.store(0xbd06a, g[edi], g[ecx]);
        g[edx] = f.read(0xbd06c, g[eax] + 4);
        f.store(0xbd06f, g[edi] + 4, g[edx]);
        g[eax] = f.read(0xbd072, g[eax] + 8);
        f.store(0xbd075, g[edi] + 8, g[eax]);
        return leave(0xbd078, 4, esi);
    }
    Word model_section() {
        f.push(0xdda90, g[esi]);
        g[esi] = g[eax];
        f.push(0xdda93, g[edi]);
        g[ecx] = g[esi];
        call(0xdda96, 0xd80a0);
        g[ecx] = f.read(0xdda9b, moves::object::globals::object_headers);
        g[ecx] = f.read(0xddaa1, g[ecx] + 0x44);
        g[edx] = g[eax];
        g[esi] = flags.logic(g[esi] & 0xffff, 4);
        g[eax] = g[esi]*3;
        g[edi] = f.body(0xddaaf, g[ecx], g[eax]);
        s.set(eax, flags.logic(0, 1), 1);
        if (!flags.logic(g[edx], 4)) return leave(0xddb05, 8, edi, esi);
        g[esi] = f.read(0xddab9, g[edx] + 0xe0);
        g[ecx] = flags.logic(0, 4);
        flags.logic(g[esi], 4);
        if (flags.zf || flags.sf != flags.of) return leave(0xddb05, 8, edi, esi);
        g[edx] = f.read(0xddac5, g[edx] + 0xe4);
        f.push(0xddacb, g[ebx]);
        g[edx] = flags.plus(g[edx], 16, 4);
        do {
            g[ebx] = signed_word(f.read(0xddad0, g[edx] + offsetof(Section, permutation), 2));
            if (!flags.minus(g[ebx], f.read(0xddad4, g[esp] + 20), 4)) {
                g[ebx] = signed_word(f.read(0xddada, g[edx] + offsetof(Section, region), 2));
                if (!flags.minus(g[ebx], f.read(0xddadd, g[esp] + 16), 4)) {
                    f.reached(1);
                    g[edx] = f.read(0xddaf1, g[edi] + 0xe2, 2);
                    g[eax] = flags.shift(1, g[ecx] & 255, 4);
                    g[ebx] = pop(0xddaff);
                    flags.logic(g[eax] & g[edx], 4);
                    s.set(eax, !flags.zf, 1);
                    return leave(0xddb05, 8, edi, esi);
                }
            }
            g[ecx] = flags.increment(g[ecx], 4, false);
            g[edx] = flags.plus(g[edx], sizeof(Section), 4);
            flags.minus(g[ecx], g[esi], 4);
        } while (flags.sf != flags.of);
        f.reached(0);
        return leave(0xddaeb, 8, ebx, edi, esi);
    }
    Word run() {
        if constexpr (Entry == 0xd9830) return filter_object();
        else if constexpr (Entry == 0xd9910) return filter_type();
        else if constexpr (Entry == 0xd9a00) return any_body();
        else if constexpr (Entry == 0xbd020) return object_position();
        else { static_assert(Entry == 0xdda90); return model_section(); }
    }
};
} // namespace halo2::native_update_common::actions
