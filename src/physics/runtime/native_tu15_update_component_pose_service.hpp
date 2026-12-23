#pragma once
#include "physics/runtime/native_tu15_update_service.hpp"

namespace halo2::native_update_common::actions {

template<Word Entry, class State, class Route>
struct ComponentPoseService : Service<Entry, State, Route> {
    using Base = Service<Entry, State, Route>;
    using Base::f; using Base::s; using Base::g; using Base::flags; using Base::call;
    using Base::leave; using Base::pop;
    struct Transform { float value[13]; };
    struct Vector { Word x, y, z; };
    struct Pose { Word mask[2]; Transform transforms[64]; Vector linear[64], angular[64]; };
    static_assert(offsetof(Pose, linear) == 0xd08 && offsetof(Pose, angular) == 0x1008);
    static constexpr Word slots = 112, count = 116, stride = 96, zero = 0x474d04;
    static Word widen(Word value) { return Word(std::int8_t(value)); }

    // Both arrays are indexed by the authored node number, not the body
    // slot. Read the slot separately for each velocity, as the matrix
    // callback or an ordered store may have replaced the motion.
    void copy_motion(bool angular) {
        const Word base = angular ? 0x1d9db6 : 0x1d9d68;
        const Word offset = angular ? 80 : 64;
        g[ecx] = f.read(base, g[ecx] + 60);
        {
            const Fields vector(s.memory, g[ecx] + offset, sizeof(Vector));
            if (angular) g[edx] = f.field(0x1d9db9, vector, 0);
            s.xmm[0] = _mm_set_ss(fp::f(f.field(angular ? 0x1d9dbc : 0x1d9d6b, vector, 8)));
            s.xmm[1] = _mm_set_ss(fp::f(f.field(angular ? 0x1d9dc1 : 0x1d9d70, vector, 4)));
            g[ecx] = flags.plus(g[ecx], offset, 4);
            if (!angular) g[ecx] = f.field(0x1d9d78, vector, 0);
        }
        f.store(angular ? 0x1d9dc9 : 0x1d9d7a, g[eax], angular ? g[edx] : g[ecx]);
        f.write_scalar(angular ? 0x1d9dcb : 0x1d9d7c, g[eax] + 4, s.xmm[1]);
        f.write_scalar(angular ? 0x1d9dd0 : 0x1d9d81, g[eax] + 8, s.xmm[0]);
    }
    void velocities() {
        g[edx] = f.read(0x1d9d47, g[esp] + 20);
        g[esi] = f.read(0x1d9d4b, zero);
        g[ecx] = offsetof(Pose, linear)/4 + 3*g[edi];
        g[eax] = g[ebx] + 4*g[ecx];
        g[ecx] = f.read(0x1d9d5b, g[ebp] + slots);
        g[ecx] = f.read(0x1d9d5e, g[ecx] + g[edx] + 64);
        if (!flags.minus(f.read(0x1d9d62, g[ecx] + 64, 1), 0, 1)) {
            copy_motion(false);
        } else {
            g[ecx] = f.read(0x1d9d88, g[esi]);
            f.store(0x1d9d8a, g[eax], g[ecx]);
            g[ecx] = f.read(0x1d9d8c, g[esi] + 4);
            f.store(0x1d9d8f, g[eax] + 4, g[ecx]);
            g[ecx] = f.read(0x1d9d92, g[esi] + 8);
            g[esi] = f.read(0x1d9d95, zero);
            f.store(0x1d9d9b, g[eax] + 8, g[ecx]);
        }
        g[ecx] = f.read(0x1d9d9e, g[ebp] + slots);
        g[ecx] = f.read(0x1d9da1, g[ecx] + g[edx] + 64);
        s.set(edx, f.read(0x1d9da5, g[ecx] + 64, 1), 1);
        flags.logic(g[edx], 1);
        g[eax] = g[ebx] + offsetof(Pose, angular) + 12*g[edi];
        if (flags.zf) copy_motion(true);
        else {
            g[ecx] = f.read(0x1d9dd7, g[esi]);
            f.store(0x1d9dd9, g[eax], g[ecx]);
            g[edx] = f.read(0x1d9ddb, g[esi] + 4);
            f.store(0x1d9dde, g[eax] + 4, g[edx]);
            g[ecx] = f.read(0x1d9de1, g[esi] + 8);
            f.store(0x1d9de4, g[eax] + 8, g[ecx]);
        }
    }
    void capture_body() {
        g[ecx] = f.read(0x1d9cf8, g[ebp] + slots);
        g[eax] = flags.plus(g[eax], g[ecx], 4);
        g[ecx] = flags.logic(f.read(0x1d9cfd, g[eax] + 76), 4);
        if (flags.zf || flags.sf) return;
        g[eax] = f.read(0x1d9d08, g[eax] + 72);
        g[edi] = flags.logic(widen(f.read(0x1d9d0b, g[eax], 1)), 4);
        if (flags.sf) return;
        flags.minus(g[edi], 64, 4);
        if (flags.sf == flags.of) return;
        g[ecx] = flags.right(g[edi], 5, 4, true);
        g[eax] = g[ebx] + g[ecx]*4;
        g[ecx] = flags.logic(g[edi] & 31, 4);
        g[esi] = flags.shift(1, g[ecx], 4);
        f.store(0x1d9d33, g[eax], flags.logic(f.read(0x1d9d33, g[eax]) | g[esi], 4));
        g[eax] = flags.product(g[edi], sizeof(Transform));
        g[esi] = g[ebx] + offsetof(Pose, transforms) + g[eax];
        g[eax] = g[edx]; g[ecx] = g[ebp];
        call(0x1d9d42, 0x1d8b90);
        velocities();
    }
    Word capture() {
        f.push(0x1d9cd0, g[ecx]);
        g[eax] = flags.logic(0, 4); g[ecx] = g[ebx];
        f.store(0x1d9cd5, g[ecx], g[eax]);
        f.push(0x1d9cd7, g[ebp]);
        g[ebp] = f.read(0x1d9cd8, g[esp] + 12);
        f.store(0x1d9cdc, g[ecx] + 4, g[eax]);
        g[eax] = f.read(0x1d9cdf, g[ebp] + count);
        g[edx] = flags.logic(0, 4);
        flags.logic(g[eax], 4);
        f.store(0x1d9ce6, g[esp] + 4, g[edx]);
        if (!flags.zf && !flags.sf) {
            g[eax] = flags.logic(0, 4);
            f.push(0x1d9cf2, g[esi]);
            f.store(0x1d9cf3, g[esp] + 16, g[eax]);
            f.push(0x1d9cf7, g[edi]);
            do {
                capture_body();
                {
                    const Fields cursor(s.memory, g[esp] + 12, 12);
                    g[edx] = f.field(0x1d9de7, cursor, 0);
                    g[eax] = f.field(0x1d9deb, cursor, 8);
                }
                g[ecx] = f.read(0x1d9def, g[ebp] + count);
                g[edx] = flags.increment(g[edx], 4, false);
                g[eax] = flags.plus(g[eax], stride, 4);
                flags.minus(g[edx], g[ecx], 4);
                f.store(0x1d9df8, g[esp] + 12, g[edx]);
                f.store(0x1d9dfc, g[esp] + 20, g[eax]);
            } while (flags.sf != flags.of);
            g[edi] = pop(0x1d9e06); g[esi] = pop(0x1d9e07);
        }
        return leave(0x1d9e08, 4, ebp, ecx);
    }
    void restore_body() {
        g[ecx] = f.read(0x1d9e30, g[edi] + slots);
        g[eax] = flags.plus(g[eax], g[ecx], 4);
        g[ecx] = flags.logic(f.read(0x1d9e35, g[eax] + 76), 4);
        if (flags.zf || flags.sf) return;
        g[edx] = f.read(0x1d9e3c, g[eax] + 72);
        g[esi] = flags.logic(widen(f.read(0x1d9e3f, g[edx], 1)), 4);
        if (flags.sf) return;
        flags.minus(g[esi], 64, 4);
        if (flags.sf == flags.of) return;
        g[ecx] = flags.logic(g[esi] & 31, 4);
        g[eax] = flags.shift(1, g[ecx], 4);
        g[ecx] = flags.right(g[esi], 5, 4, true);
        if (!flags.logic(f.read(0x1d9e5c, g[ebp] + 4*g[ecx]) & g[eax], 4)) return;
        g[edx] = flags.product(g[esi], sizeof(Transform));
        g[eax] = g[ebp] + offsetof(Pose, transforms) + g[edx];
        f.push(0x1d9e6b, g[edi]); g[ecx] = g[ebx];
        call(0x1d9e6e, 0x1d8ed0);
        g[eax] = g[ebp] + offsetof(Pose, linear) + 12*g[esi];
        f.push(0x1d9e7e, g[edi]); g[ecx] = g[ebx];
        call(0x1d9e81, 0x1d9080);
        g[ecx] = g[ebp] + offsetof(Pose, angular) + 12*g[esi];
        f.push(0x1d9e91, g[edi]); g[eax] = g[ebx];
        call(0x1d9e94, 0x1d9100);
    }
    Word restore() {
        g[eax] = f.read(0x1d9e10, g[edi] + count);
        f.push(0x1d9e13, g[ebx]);
        g[ebx] = flags.logic(0, 4);
        flags.logic(g[eax], 4);
        f.push(0x1d9e18, g[ebp]);
        g[ebp] = f.read(0x1d9e19, g[esp] + 12);
        if (!flags.zf && !flags.sf) {
            g[eax] = flags.logic(0, 4);
            f.store(0x1d9e25, g[esp] + 12, g[eax]);
            f.push(0x1d9e29, g[esi]);
            do {
                restore_body();
                g[eax] = f.read(0x1d9e99, g[esp] + 16);
                g[ecx] = f.read(0x1d9e9d, g[edi] + count);
                g[ebx] = flags.increment(g[ebx], 4, false);
                g[eax] = flags.plus(g[eax], stride, 4);
                flags.minus(g[ebx], g[ecx], 4);
                f.store(0x1d9ea6, g[esp] + 16, g[eax]);
            } while (flags.sf != flags.of);
            g[esi] = pop(0x1d9eac);
        }
        return leave(0x1d9ead, 4, ebp, ebx);
    }
    Word run() {
        if constexpr (Entry == 0x1d9cd0) return capture();
        else { static_assert(Entry == 0x1d9e10); return restore(); }
    }
};

} // namespace halo2::native_update_common::actions
