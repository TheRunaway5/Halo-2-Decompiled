#pragma once
#include "physics/runtime/native_tu15_update_service.hpp"

namespace halo2::native_update_common::actions {
using moves::add_ss;
template<Word Entry, class State, class Route>
struct PlayerEventService : Service<Entry, State, Route> {
    using Base = Service<Entry, State, Route>;
    using Base::f; using Base::s; using Base::g; using Base::flags; using Base::call; using Base::leave;
    static constexpr Word player = 0x13c, team = 0x138, actor = 0x12c;
    static constexpr Word time_globals = 0x51df54;

    bool same_team() {
        s.set(ecx, f.read(0x1f128e, g[esi] + 170, 1), 1);
        g[edx] = flags.shift(1, g[ecx] & 255, 4);
        if (!flags.logic(g[edx] & 3, 1)) return false;
        s.set(ecx, Word(std::int8_t(f.read(0x1f12a0, g[eax] + 192, 1))), 2);
        s.set(esi, f.read(0x1f12a8, g[esi] + team, 2), 2);
        call(0x1f12af, 0x1e7810);
        return flags.logic(g[eax], 1);
    }
    Word timer() {
        g[esi] = f.read(0x1f12b8, 0x52be64);
        g[edi] = flags.product(g[edi], 0x1b0);
        s.set(ebx, flags.logic(g[ebx] & 63, 1), 1);
        s.set(eax, g[ebx], 1);
        g[edi] = flags.plus(g[edi], g[esi], 4);
        if (!flags.minus(g[eax], 21, 1) || !flags.minus(g[eax], 22, 1)) {
            g[ecx] = f.read(0x1f130c, time_globals);
            s.set(edx, f.read(0x1f1312, g[ecx] + 2, 1), 1);
            f.store(0x1f1315, g[edi] + 408, g[edx], 1);
        } else if (!flags.minus(g[eax], 3, 1)) {
            g[eax] = f.read(0x1f12d7, time_globals);
            s.set(ecx, f.read(0x1f12dc, g[eax] + 2, 1), 1);
            f.store(0x1f12df, g[edi] + 409, g[ecx], 1);
            return leave(0x1f12e5, 0, edi, esi, ebx);
        } else {
            const auto within = [&](Word first, Word last) {
                flags.minus(g[eax], first, 1);
                if (flags.cf) return false;
                flags.minus(g[eax], last, 1);
                return flags.cf || flags.zf;
            };
            if (within(5, 19) || within(39, 40)) {
                g[edx] = f.read(0x1f12f9, time_globals);
                s.set(eax, f.read(0x1f12ff, g[edx] + 2, 1), 1);
                f.store(0x1f1302, g[edi] + 410, g[eax], 1);
                return leave(0x1f1308, 0, edi, esi, ebx);
            }
        }
        return leave(0x1f131b, 0, edi, esi, ebx);
    }
    Word refresh() {
        g[eax] = flags.product(flags.logic(g[eax] & 0xffff, 4), 0x21c);
        f.push(0x1f125b, g[ebx]);
        s.set(ebx, g[edx], 1);
        g[edx] = f.read(0x1f125e, 0x4f54f4);
        f.push(0x1f1264, g[esi]);
        g[esi] = f.read(0x1f1265, g[edx] + 68);
        g[edx] = f.read(0x1f1268, 0x4ecbd0);
        g[edx] = f.read(0x1f126e, g[edx] + 68);
        g[eax] = flags.plus(g[eax], g[esi], 4);
        f.push(0x1f1273, g[edi]);
        g[edi] = signed_word(f.read(0x1f1274, g[eax] + 40, 2));
        g[ecx] = flags.logic(g[ecx] & 0xffff, 4);
        flags.minus(g[edi], none, 4);
        g[ecx] *= 3;
        g[esi] = f.body(0x1f1284, g[edx], g[ecx]);
        if (!flags.zf && same_team()) return timer();
        return leave(0x1f131b, 0, edi, esi, ebx);
    }
    void accumulate() {
        g[ecx] = f.read(0x1d1fc4, 0x50eef0);
        g[esi] = f.read(0x1d1fca, g[ecx] + 68);
        g[eax] = flags.product(flags.logic(g[eax] & 0xffff, 4), 60);
        g[eax] = flags.plus(g[eax], g[esi], 4);
        g[esi] = g[eax]; g[ecx] = g[esi];
        call(0x1d1fdb, 0x267450);
        g[ecx] = f.read(0x1d1fe0, g[esi] + 8);
        g[edx] = f.read(0x1d1fe3, 0x50eef4);
        g[esi] = f.read(0x1d1fe9, g[edx] + 68);
        g[ecx] = flags.product(flags.logic(g[ecx] & 0xffff, 4), 196);
        g[ecx] = flags.plus(g[ecx], g[esi], 4);
        auto &x = s.xmm;
        if (flags.logic(g[eax], 4)) {
            x[1] = f.scalar(0x1d1ffe, g[eax] + 84);
            x[1] = add_ss(x[1], f.scalar(0x1d2003, 0x46a16c));
            f.write_scalar(0x1d200b, g[eax] + 84, x[1]);
        }
        x[0] = add_ss(x[0], f.scalar(0x1d2010, g[ecx] + 40));
        f.write_scalar(0x1d2015, g[ecx] + 40, x[0]);
    }
    void source() {
        g[eax] = f.read(0x1d1faa, g[edi] + actor);
        if (!flags.minus(g[eax], none, 4)) return;
        f.push(0x1d1fb9, g[esi]);
        call(0x1d1fba, 0x267480);
        if (flags.minus(g[eax], none, 4)) accumulate();
        if (!flags.minus(f.read(0x1d201a, g[edi] + player), none, 4) ||
            !flags.minus(f.read(0x1d2023, g[ebp] + 0x1fc, 2), none, 2)) return;
        s.set(esi, f.read(0x1d202d, g[ebp] + team, 2), 2);
        s.set(ecx, f.read(0x1d2034, g[edi] + team, 2), 2);
        call(0x1d203b, 0x1e7810);
        if (flags.logic(g[eax], 1)) return;
        g[ebx] = f.read(0x1d2044, g[edi] + player);
        call(0x1d204a, 0x1d0430);
        g[esi] = g[eax];
        if (flags.logic(g[esi], 4)) {
            g[eax] = f.read(0x1d2055, time_globals);
            g[ecx] = f.read(0x1d205a, g[eax] + 8);
            f.store(0x1d205d, g[esi] + 16, g[ecx]);
            g[eax] = f.read(0x1d2060, g[ebp] + 20);
            call(0x1d2063, 0xbcf70);
            f.store(0x1d2068, g[esi] + 20, g[eax]);
        }
        g[ebx] = f.read(0x1d206b, g[esp] + 16);
    }
    void target() {
        g[eax] = f.read(0x1d206f, g[ebp] + actor);
        if (!flags.minus(g[eax], none, 4)) return;
        s.set(ecx, f.read(0x1d207a, g[esp] + 36, 1), 1);
        if (!flags.logic(g[ecx], 1)) {
            g[ecx] = f.read(0x1d2082, g[esp] + 24);
            if (flags.minus(g[ecx], 1, 2)) {
                g[edx] = f.read(0x1d208c, g[esp] + 32);
                f.push(0x1d2090, g[edx]);
                g[edx] = f.read(0x1d2091, g[esp] + 32);
                f.push(0x1d2095, g[edx]); f.push(0x1d2096, g[ebx]);
                f.push(0x1d2097, g[ecx]); f.push(0x1d2098, g[eax]);
                call(0x1d2099, 0x1ea820);
            }
        }
        if (!flags.logic(g[edi], 4)) return;
        s.set(ebx, f.read(0x1d20a2, g[ebp] + team, 2), 2);
        s.set(edi, f.read(0x1d20a9, g[edi] + team, 2), 2);
        call(0x1d20b0, 0x1e7c00);
    }
    Word publish() {
        f.push(0x1d1f30, g[ecx]); f.push(0x1d1f31, g[esi]);
        g[esi] = g[eax];
        g[eax] = f.read(0x1d1f34, 0x5020a8);
        s.set(ecx, f.read(0x1d1f39, g[eax] + 1, 1), 1);
        if (!flags.logic(g[ecx], 1)) return leave(0x1d20b8, 16, esi, ecx);
        s.xmm[0] = f.scalar(0x1d1f44, g[esp] + 16);
        flags.scalar_compare(s.xmm[0], f.scalar(0x1d1f4a, 0x46a0e8), false);
        if (flags.cf) return leave(0x1d20b8, 16, esi, ecx);
        flags.minus(f.read(0x1d1f57, g[esp] + 12, 2), 9, 2);
        f.push(0x1d1f5d, g[ebx]); s.set(ecx, !flags.zf, 1);
        f.push(0x1d1f61, g[edi]); g[edi] = g[edx]; f.push(0x1d1f64, g[ecx]);
        call(0x1d1f65, 0x1d1830);
        g[ecx] = f.read(0x1d1f6a, 0x4ecbd0);
        g[ebx] = g[eax];
        flags.minus(g[ebx], none, 4);
        f.store(0x1d1f75, g[esp] + 12, g[ebx]);
        if (flags.zf) g[edi] = flags.logic(0, 4);
        else {
            g[eax] = flags.logic(g[ebx] & 0xffff, 4);
            g[edx] = g[eax]*3;
            g[eax] = f.read(0x1d1f89, g[ecx] + 68);
            g[edi] = f.body(0x1d1f8c, g[eax], g[edx]);
        }
        g[eax] = flags.logic(g[esi] & 0xffff, 4);
        flags.logic(g[edi], 4);
        g[edx] = g[eax]*3;
        g[eax] = f.read(0x1d1f9c, g[ecx] + 68);
        f.push(0x1d1f9f, g[ebp]);
        g[ebp] = f.body(0x1d1fa0, g[eax], g[edx]);
        if (!flags.zf) source();
        target();
        return leave(0x1d20b5, 16, ebp, edi, ebx, esi, ecx);
    }
    Word run() {
        if constexpr (Entry == 0x1f1250) return refresh();
        else { static_assert(Entry == 0x1d1f30); return publish(); }
    }
};
} // namespace halo2::native_update_common::actions
