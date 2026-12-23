#pragma once
#include "physics/runtime/native_tu15_update_service.hpp"

namespace halo2::native_update_common::actions {
using moves::mul_ss;
using moves::add_ss;

// The object pair is checked again after the cluster lookup. The pair
// predicate is also a separate callable entry, with distinct registers
// and flags on each of its two rejection paths.
template<Word Entry, class State, class Route>
struct ImpactService : Service<Entry, State, Route> {
    using Base = Service<Entry, State, Route>;
    using Base::f; using Base::s; using Base::g; using Base::flags; using Base::pop; using Base::leave;
    using Base::object_offset; using Base::tag; using Base::tag_offset; using Base::call;
    decltype((s.xmm)) x = s.xmm;
    static constexpr Word mode = 0x3dc, cluster = 0xb4, clusters = 0x52be5c, linked = 0x12c;
    static constexpr Word first_argument = 0xb8;
    struct ImpactRange { float lower, upper, minimum, maximum; };
    struct Cluster {
        std::byte prefix[8];
        Word object;
        std::byte reserved[8];
        float speed;
        std::byte pad[0x58];
        Word bodies, count;
        std::byte tail[0x28];
    };
    static_assert(sizeof(Cluster) == 0xa0 && offsetof(Cluster, bodies) == 0x70);

    Word single() {
        g[ecx] = f.read(0x1e2eb0, moves::object::globals::object_headers);
        g[ecx] = f.read(0x1e2eb6, g[ecx] + 0x44);
        g[eax] = object_offset(g[eax]);
        f.push(0x1e2ec1, g[ebx]);
        g[eax] = g[ecx] + g[eax]*4;
        s.set(ecx, f.read(0x1e2ec5, g[eax] + 3, 1), 1);
        g[ebx] = flags.shift(1, g[ecx] & 255, 4);
        s.set(edx, flags.logic(0, 1), 1);
        flags.logic(g[ebx] & 1, 1);
        g[ebx] = pop(0x1e2ed4);
        if (!flags.zf) {
            g[eax] = f.read(0x1e2ed7, g[eax] + 8);
            if (!flags.minus(f.read(0x1e2eda, g[eax] + mode, 1), 6, 1))
                s.set(edx, 1, 1);
        }
        g[eax] = flags.logic(0, 4);
        flags.logic(g[edx], 1);
        g[eax] = flags.zf;
        f.reached(g[eax]);
        return leave(0x1e2eec, 0);
    }
    bool first_blocked() {
        g[eax] *= 3;
        s.set(ecx, f.read(0x1e2f05, g[edx] + g[eax]*4 + 3, 1), 1);
        g[esi] = g[edx] + g[eax]*4;
        g[eax] = flags.shift(1, g[ecx] & 255, 4);
        if (!flags.logic(g[eax] & 1, 1)) return false;
        g[ecx] = f.read(0x1e2f17, g[esi] + 8);
        return !flags.minus(f.read(0x1e2f1a, g[ecx] + mode, 1), 6, 1);
    }
    bool second_blocked() {
        g[edi] = flags.logic(g[edi] & 0xffff, 4);
        g[eax] = g[edi]*3;
        s.set(ecx, f.read(0x1e2f2e, g[edx] + g[eax]*4 + 3, 1), 1);
        g[eax] = g[edx] + g[eax]*4;
        g[edx] = flags.shift(1, g[ecx] & 255, 4);
        if (!flags.logic(g[edx] & 1, 1)) return false;
        g[eax] = f.read(0x1e2f41, g[eax] + 8);
        return !flags.minus(f.read(0x1e2f44, g[eax] + mode, 1), 6, 1);
    }
    Word pair() {
        f.push(0x1e2ef0, g[esi]);
        g[eax] = flags.logic(g[eax] & 0xffff, 4);
        f.push(0x1e2ef6, g[edi]);
        g[edi] = g[ecx];
        f.object_table(0x1e2ef9);
        const bool blocked = first_blocked() || second_blocked();
        f.reached(blocked);
        const Fields saved(s.memory, g[esp], 12);
        g[edi] = f.pop(blocked ? 0x1e2f55 : 0x1e2f4d, saved);
        g[eax] = blocked ? flags.logic(0, 4) : 1;
        g[esi] = f.pop(blocked ? 0x1e2f58 : 0x1e2f53, saved);
        f.pop(blocked ? 0x1e2f59 : 0x1e2f54, saved);
        return 0;
    }
    Word linked_pair() {
        f.push(0x1d1eb0, g[esi]);
        g[esi] = g[eax];
        g[eax] = f.read(0x1d1eb3, 0x5020a8);
        s.set(ecx, f.read(0x1d1eb8, g[eax] + 1, 1), 1);
        if (!flags.logic(g[ecx], 1) || !flags.minus(g[esi], none, 4))
            return leave(0x1d1f2d, 0, esi);
        f.push(0x1d1ec4, 3);
        g[eax] = g[esi];
        call(0x1d1ec8, 0xbcdf0);
        if (!flags.logic(g[eax], 4)) return leave(0x1d1f2d, 0, esi);
        g[eax] = f.read(0x1d1ed1, g[eax] + 0x248);
        if (!flags.minus(g[eax], none, 4)) g[eax] = g[esi];
        if (!flags.minus(g[eax], none, 4)) return leave(0x1d1f2d, 0, esi);
        f.object_table(0x1d1ee2);
        g[ecx] = object_offset(g[eax]);
        g[esi] = f.body(0x1d1ef6, g[edx], g[ecx]);
        g[ecx] = object_offset(g[edi]);
        g[edx] = f.body(0x1d1f05, g[edx], g[ecx]);
        g[ecx] = f.read(0x1d1f09, g[edx] + linked);
        if (flags.minus(g[ecx], none, 4)) {
            f.reached(0);
            f.push(0x1d1f14, g[ecx]);
            call(0x1d1f15, 0x2044d0);
        }
        g[esi] = f.read(0x1d1f1a, g[esi] + linked);
        if (flags.minus(g[esi], none, 4)) {
            f.reached(1);
            f.push(0x1d1f25, g[esi]);
            g[eax] = g[edi];
            call(0x1d1f28, 0x2044d0);
        }
        return leave(0x1d1f2d, 0, esi);
    }

    bool collect_velocity() {
        g[esi] = f.read(0x1e29f2, g[edi] + cluster);
        if (!flags.minus(g[esi], none, 4)) return false;
        g[eax] = f.read(0x1e2a01, g[esp] + first_argument);
        call(0x1e2a08, 0x1e2eb0);
        if (!flags.logic(g[eax], 1)) return false;
        g[eax] = f.read(0x1e2a15, clusters);
        g[edx] = f.read(0x1e2a1a, g[eax] + 0x44);
        g[eax] = f.read(0x1e2a1d, g[esp] + first_argument);
        g[esi] = flags.shift(flags.logic(g[esi] & 0xffff, 4)*5, 5, 4);
        g[ecx] = f.read(0x1e2a30, g[esi] + g[edx] + offsetof(Cluster, object));
        g[esi] = flags.plus(g[esi], g[edx], 4);
        call(0x1e2a36, 0x1e2ef0);
        if (!flags.logic(g[eax], 1)) return false;
        g[eax] = f.read(0x1e2a43, g[esi] + offsetof(Cluster, count));
        flags.logic(g[eax], 4);
        if (flags.zf || flags.sf != flags.of) return false;
        g[ecx] = f.read(0x1e2a4e, g[edi]);
        g[eax] = f.read(0x1e2a50, g[esi] + offsetof(Cluster, bodies));
        g[ecx] = flags.logic(g[ecx] & 0xffff, 4);
        g[eax] = flags.plus(g[eax], 12, 4);
        g[edx] = f.read(0x1e2a5c, g[eax]);
        g[ecx] = flags.shift(g[ecx], 4, 4);
        g[edi] = tag(0x1e2a61, g[ebp], g[ecx]);
        g[ecx] = f.read(0x1e2a65, g[eax] + 4);
        f.store(0x1e2a68, g[esp] + 32, g[edx]);
        g[edx] = f.read(0x1e2a6c, g[eax] + 8);
        g[eax] = g[esp] + 32;
        f.store(0x1e2a73, g[esp] + 36, g[ecx]);
        f.store(0x1e2a77, g[esp] + 40, g[edx]);
        call(0x1e2a7b, 0x24570);
        f.position(0x1e2a80);
        f.store(0x1e2a80, g[esp] + 24, fp::u(fp::spill(s.fp.st(0))));
        s.fp.pop();
        x[1] = f.scalar(0x1e2a84, 0x46a0d0);
        g[edx] = g[esi];
        call(0x1e2a8e, 0x1d80a0);
        return true;
    }

    bool impact_strength() {
        flags.logic(g[eax], 1);
        x[6] = f.scalar(0x1e2a95, 0x46a180);
        x[3] = f.scalar(0x1e2a9d, g[esp] + 20);
        if (!flags.zf) {
            flags.scalar_compare(x[3], x[6], false);
            x[0] = f.scalar(0x1e2aa8, g[esi] + offsetof(Cluster, speed));
            x[0] = add_ss(x[0], f.scalar(0x1e2aad, g[esp] + 24));
            if (!flags.cf) {
                x[1] = f.scalar(0x1e2ab5, g[esi] + offsetof(Cluster, speed));
                x[1] = _mm_div_ss(add_ss(x[1], x[3]), x[3]);
            }
        } else x[0] = f.scalar(0x1e2ac4, g[esp] + 24);

        x[4] = f.scalar(0x1e2aca, g[esp] + first_argument + 4);
        flags.scalar_compare(x[4], x[0], false);
        x[2] = !flags.cf && !flags.zf ? x[4] : x[0];
        x[5] = f.scalar(0x1e2ade, 0x449fd4);
        flags.scalar_compare(x[5], x[4], false);
        if (!flags.cf && !flags.zf) {
            flags.scalar_compare(x[5], x[0], false);
            if (!flags.cf && !flags.zf) return false;
        }
        flags.scalar_compare(x[2], x[6], false);
        x[0] = _mm_div_ss(x[0], x[2]);
        x[0] = mul_ss(x[0], f.scalar(0x1e2afb, g[edi] + 0x6c));
        x[0] = mul_ss(mul_ss(x[0], x[1]), x[3]);
        x[1] = x[0];
        if (flags.cf) return false;

        const Fields range(s.memory, g[ebx] + 0x70, sizeof(ImpactRange));
        const auto read = [&](Word pc, Word offset) {
            return _mm_set_ss(fp::f(f.field(pc, range, offset)));
        };
        flags.scalar_compare(x[1], read(0x1e2b11, offsetof(ImpactRange, lower)), false);
        if (flags.cf || flags.zf) return false;
        x[0] = read(0x1e2b1b, offsetof(ImpactRange, upper));
        x[0] = _mm_sub_ss(x[0], read(0x1e2b20, offsetof(ImpactRange, lower)));
        flags.scalar_compare(x[0], x[6], false);
        return !flags.cf;
    }
    void prepare() {
        g[eax] = f.read(0x1e2b2e, 0x4ecc1c);
        g[ecx] = f.read(0x1e2b33, g[eax] + 0xbc);
        g[edx] = f.read(0x1e2b39, g[ecx] + 4);
        {
            const Fields range(s.memory, g[ebx] + 0x70, sizeof(ImpactRange));
            x[4] = _mm_set_ss(fp::f(f.field(0x1e2b3c, range, offsetof(ImpactRange, maximum))));
            x[2] = _mm_set_ss(fp::f(f.field(0x1e2b41, range, offsetof(ImpactRange, minimum))));
        }
        f.push(0x1e2b46, g[edx]);
        g[edx] = g[esp] + 48;
        x[3] = _mm_sub_ss(x[4], x[2]);
        f.store(0x1e2b52, g[esp] + 0xac, 0xffff, 2);
        call(0x1e2b5c, 0xd8bb0);
        g[eax] = f.read(0x1e2b61, g[edi] + 0x38);
        flags.minus(g[eax], none, 4);
        f.store(0x1e2b67, g[esp] + 0xb0, 2, 1);
        if (flags.zf) return;
        g[eax] = tag_offset(g[eax]);
        g[eax] = tag(0x1e2b79, g[ebp], g[eax]);
        g[ecx] = f.read(0x1e2b7d, g[eax] + 0x60);
        if (!flags.logic(g[ecx], 4)) return;
        g[eax] = f.read(0x1e2b84, g[eax] + 0x64);
        s.set(eax, f.read(0x1e2b87, g[eax] + 16, 1), 1);
        if (flags.logic(g[eax], 1)) {
            s.set(eax, flags.logic(g[eax] | 0xc0, 1), 1);
            f.store(0x1e2b90, g[esp] + 0xb0, g[eax], 1);
        }
    }
    void clamp() {
        {
            const Fields range(s.memory, g[ebx] + 0x70, sizeof(ImpactRange));
            const auto read = [&](Word pc, Word offset) {
                return _mm_set_ss(fp::f(f.field(pc, range, offset)));
            };
            x[1] = _mm_sub_ss(x[1], read(0x1e2b97, offsetof(ImpactRange, lower)));
            x[0] = read(0x1e2b9c, offsetof(ImpactRange, upper));
            x[0] = _mm_sub_ss(x[0], read(0x1e2ba1, offsetof(ImpactRange, lower)));
        }
        x[1] = add_ss(_mm_div_ss(mul_ss(x[1], x[3]), x[0]), x[2]);
        flags.scalar_compare(x[2], x[1], false);
        if (!flags.cf && !flags.zf) {
            f.reached(2);
            f.write_scalar(0x1e2bb7, g[esp] + 0x80, x[2]);
        } else {
            f.reached(3);
            flags.scalar_compare(x[1], x[4], false);
            f.write_scalar(0x1e2bc5, g[esp] + 0x80, x[4]);
            if (flags.cf || flags.zf) f.write_scalar(0x1e2bd0, g[esp] + 0x80, x[1]);
        }
    }
    void apply() {
        g[ecx] = f.read(0x1e2bd9, g[esi] + offsetof(Cluster, object));
        g[eax] = g[esp] + 52;
        f.push(0x1e2be0, g[eax]);
        f.push(0x1e2be1, g[ecx]);
        call(0x1e2be2, 0xd8c20);
        {
            const Fields args(s.memory, g[esp] + 48, first_argument - 48 + 4);
            g[ecx] = f.field(0x1e2be7, args, 0);
            g[ebp] = f.field(0x1e2beb, args, first_argument - 48);
        }
        g[edx] = f.read(0x1e2bf2, g[esi] + offsetof(Cluster, object));
        f.push(0x1e2bf5, 0);
        f.push(0x1e2bf7, none);
        f.push(0x1e2bf9, none);
        f.push(0x1e2bfb, none);
        f.push(0x1e2bfd, g[ebp]);
        g[eax] = g[esp] + 64;
        g[ecx] = flags.logic(g[ecx] | 0x101, 4);
        f.push(0x1e2c08, g[eax]);
        f.store(0x1e2c09, g[esp] + 88, g[edx]);
        f.store(0x1e2c0d, g[esp] + 72, g[ecx]);
        call(0x1e2c11, 0xda0d0);
    }
    void notify(Word site) {
        g[edx] = g[esi];
        call(site, 0x1d80a0);
        if (flags.logic(g[eax], 1)) {
            f.push(site + 9, g[esi]);
            call(site + 10, 0x1d80e0);
        }
    }
    void notify_pair() {
        notify(0x1e2c18);
        g[ecx] = f.read(0x1e2c27, g[esp] + 28);
        g[eax] = f.read(0x1e2c2b, g[ecx] + cluster);
        if (flags.minus(g[eax], none, 4)) {
            g[edx] = f.read(0x1e2c36, clusters);
            g[eax] = flags.logic(g[eax] & 0xffff, 4);
            g[esi] = g[eax]*5;
            g[eax] = f.read(0x1e2c44, g[edx] + 0x44);
            g[esi] = flags.shift(g[esi], 5, 4);
            g[esi] = flags.plus(g[esi], g[eax], 4);
            notify(0x1e2c4e);
        }
        if (!flags.minus(f.read(0x1e2c5d, g[ebx], 2), 0, 2) &&
            !flags.minus(f.read(0x1e2c63, g[edi], 2), 1, 2)) {
            g[ebx] = g[ebp];
            call(0x1e2c6b, 0xe6450);
        }
        f.store(0x1e2c70, g[esp] + 19, 1, 1);
    }

    Word impact() {
        g[esp] = flags.minus(g[esp], 0xa4, 4);
        g[eax] = f.read(0x1e2986, moves::object::globals::object_headers);
        g[edx] = f.read(0x1e298b, g[eax] + 0x44);
        g[eax] = f.read(0x1e298e, g[esp] + 0xa8);
        f.push(0x1e2995, g[ebx]);
        g[eax] = flags.logic(g[eax] & 0xffff, 4);
        g[ecx] = flags.logic(g[ecx] & 0xffff, 4);
        f.push(0x1e29a1, g[ebp]);
        g[ebp] = f.read(0x1e29a2, moves::animation::globals::tag_instances);
        g[eax] *= 3;
        g[eax] = f.body(0x1e29ab, g[edx], g[eax]);
        g[ecx] *= 3;
        f.push(0x1e29b2, g[edi]);
        g[edi] = f.body(0x1e29b3, g[edx], g[ecx]);
        g[edx] = tag_offset(f.read(0x1e29b7, g[eax]));
        flags.scalar_compare(x[0], x[1], false);
        g[ebx] = tag(0x1e29c5, g[ebp], g[edx]);
        f.store(0x1e29c9, g[esp] + 24, g[eax]);
        f.write_scalar(0x1e29cd, g[esp] + 16, x[0]);
        if (flags.cf || flags.zf) f.write_scalar(0x1e29d5, g[esp] + 16, x[1]);
        x[0] = mul_ss(x[0], f.scalar(0x1e29db, 0x46a130));
        flags.scalar_compare(x[1], x[0], false);
        f.store(0x1e29e6, g[esp] + 15, 0, 1);
        if (!flags.cf && !flags.zf) {
            f.reached(0);
            f.push(0x1e29f1, g[esi]);
            if (collect_velocity() && impact_strength()) {
                f.reached(1);
                prepare();
                clamp();
                apply();
                notify_pair();
            }
            g[esi] = pop(0x1e2c75);
        }
        const Fields saved(s.memory, g[esp], 16);
        s.set(eax, f.template field<1>(0x1e2c76, saved, 15), 1);
        g[edi] = f.pop(0x1e2c7a, saved);
        g[ebp] = f.pop(0x1e2c7b, saved);
        g[ebx] = f.pop(0x1e2c7c, saved);
        return f.finish(0x1e2c83, 0xa4, 8, Fields(s.memory, g[esp] + 0xa4, 4));
    }
    Word run() {
        if constexpr (Entry == 0x1e2eb0) return single();
        if constexpr (Entry == 0x1e2ef0) return pair();
        if constexpr (Entry == 0x1d1eb0) return linked_pair();
        static_assert(Entry == 0x1e2eb0 || Entry == 0x1e2ef0 || Entry == 0x1d1eb0 || Entry == 0x1e2980);
        return impact();
    }
};
} // namespace halo2::native_update_common::actions
