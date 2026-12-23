#pragma once
#include "physics/runtime/native_tu15_update_service.hpp"
#include "physics/runtime/native_tu15_frame_component_velocities.hpp"

namespace halo2::native_update_common::actions {

// Cluster creation, initialization and the two object-type tables. Read
// selector bytes and targets from the live image, including the original
// required-owner tail transfer for a zero entry.
template<Word Entry, class State, class Route>
struct ClusterService : Service<Entry, State, Route> {
    using Base = Service<Entry, State, Route>;
    using Base::f; using Base::s; using Base::g; using Base::flags; using Base::pop; using Base::leave;
    using Base::object_offset; using Base::call;
    static constexpr Word cluster_table = 0x52be5c, active_count = 0x52be44;
    struct Array { Word items, count, capacity; };
    struct Cluster {
        Word id, flags, object, parent, timer;
        float speed;
        std::byte metadata[88];
        Array bodies, constraints, groups;
        Word extra[3];
    };
    static_assert(sizeof(Cluster) == 160 && offsetof(Cluster, bodies) == 112);

    Word create() {
        g[edx] = f.read(0x1d7360, cluster_table);
        f.push(0x1d7366, g[esi]);
        f.push(0x1d7367, g[edi]);
        g[esi] = g[eax];
        call(0x1d736a, 0x16e6a0);
        g[ecx] = f.read(0x1d736f, g[edx] + 68);
        g[edi] = g[eax];
        g[eax] = flags.shift(flags.logic(g[eax] & 0xffff, 4)*5, 5, 4);
        g[eax] = flags.plus(g[eax], g[ecx], 4);
        if (!flags.zf) {
            g[edx] = g[esi];
            call(0x1d7385, 0x1d7c00);
        }
        f.object_table(0x1d738a);
        g[esi] = flags.logic(g[esi] & 0xffff, 4);
        g[eax] = g[esi]*3;
        g[eax] = f.body(0x1d739c, g[edx], g[eax]);
        s.set(edx, f.read(0x1d73a0, g[eax] + 0xc0, 1), 1);
        g[ecx] = 1;
        if (!flags.logic(g[ecx] & g[edx], 1)) {
            f.reached(1);
            const Word address = g[eax] + 0xc0;
            f.store(0x1d73af, address, flags.logic(f.read(0x1d73af, address, 2) | 1, 2), 2);
            g[eax] = f.read(0x1d73b6, active_count);
            f.store(0x1d73bb, g[eax], flags.increment(f.read(0x1d73bb, g[eax]), 4, false));
        }
        g[eax] = g[edi];
        return leave(0x1d73bf, 0, edi, esi);
    }
    Word initialize() {
        g[esp] = flags.minus(g[esp], 8, 4);
        f.store(0x1d7c03, g[eax] + offsetof(Cluster, object), g[edx]);
        f.push(0x1d7c06, g[esi]);
        g[esi] = f.read(0x1d7c07, 0x51df54);
        g[ecx] = flags.logic(0, 4);
        g[edx] = flags.logic(none, 4);
        f.store(0x1d7c12, g[eax] + offsetof(Cluster, flags), 0);
        f.store(0x1d7c15, g[eax] + offsetof(Cluster, parent), none);
        g[esi] = signed_word(f.read(0x1d7c18, g[esi] + 2, 2));
        auto &time = s.xmm[0];
        time = _mm_cvtsi32_ss(time, std::bit_cast<std::int32_t>(g[esi]));
        time = mul_ss(time, f.scalar(0x1d7c20, 0x46a238));
        f.write_scalar(0x1d7c28, g[esp] + 4, time);
        s.fp.push(fp::ext(fp::f(f.read(0x1d7c2e, g[esp] + 4))));
        f.store(0x1d7c32, g[esp] + 8, physics_contact_runtime_detail::integer_spill(s.fp.st(0), s.fp.status));
        s.fp.pop();
        g[esi] = f.read(0x1d7c36, g[esp] + 8);
        time = _mm_setzero_ps();
        f.store(0x1d7c3d, g[eax] + 24, none, 1);
        f.store(0x1d7c40, g[eax] + 25, none, 1);
        f.store(0x1d7c43, g[eax] + 32, none);
        f.write_scalar(0x1d7c46, g[eax] + offsetof(Cluster, speed), time);
        for (Word i = 0; i < 3; ++i) f.store(0x1d7c4b + 3*i, g[eax] + 26 + i, 0, 1);
        g[esi] = flags.minus(0, g[esi], 4);
        f.store(0x1d7c56, g[eax] + offsetof(Cluster, timer), g[esi]);
        f.store(0x1d7c59, g[eax] + 112, 0);
        f.store(0x1d7c5c, g[eax] + 116, 0);
        g[edx] = 0x80000000;
        f.store(0x1d7c64, g[eax] + 120, g[edx]);
        f.store(0x1d7c67, g[eax] + 124, 0);
        for (Word i = 0; i < 8; ++i)
            f.store(0x1d7c6a + 6*i, g[eax] + 128 + 4*i, i == 1 || i == 4 ? g[edx] : 0);
        g[esi] = pop(0x1d7c9a);
        return f.finish(0x1d7c9e, 8, 0, Fields(s.memory, g[esp] + 8, 4));
    }
    void required(Word pc) {
        f.enter(0, [&](State &v) { v.required(pc, 0, true); });
    }
    template<class Branch>
    Word activate(Branch branch) {
        f.push(0x1d73d0, g[ecx]);
        g[edx] = f.read(0x1d73d1, moves::object::globals::object_headers);
        g[eax] = flags.logic(g[eax] & 0xffff, 4);
        f.push(0x1d73dc, g[ebx]);
        f.push(0x1d73dd, g[esi]);
        g[esi] = g[eax]*5;
        g[eax] = f.read(0x1d73e1, cluster_table);
        f.push(0x1d73e6, g[edi]);
        g[edi] = f.read(0x1d73e7, g[eax] + 68);
        g[esi] = flags.shift(g[esi], 5, 4);
        g[eax] = f.read(0x1d73ed, g[esi] + g[edi] + offsetof(Cluster, object));
        g[esi] = flags.plus(g[esi], g[edi], 4);
        g[eax] = flags.logic(g[eax] & 0xffff, 4);
        g[ecx] = g[eax]*3;
        g[eax] = f.read(0x1d73fb, g[edx] + 68);
        g[ebx] = f.body(0x1d73fe, g[eax], g[ecx]);
        g[eax] += g[ecx]*4;
        s.set(eax, f.read(0x1d7405, g[eax] + 2, 1), 1);
        g[ecx] = tick::sx8(f.read(0x1d7408, g[ebx] + 0xaa, 1));
        g[edx] = f.read(0x1d740f, 0x1d74bc + g[ecx], 1);
        s.set(eax, flags.logic(g[eax] & 1, 1), 1);
        f.store(0x1d7418, g[esp] + 15, g[eax], 1);
        switch (branch(f.read(0x1d741c, 0x1d74a4 + 4*g[edx]), s.image)) {
        case 0: required(0x1d741c); return 0;
        case 0x1d7423: call(0x1d7423, 0x1dd950); break;
        case 0x1d742a: g[edi] = g[esi]; call(0x1d742c, 0x1dee30); break;
        case 0x1d7433: call(0x1d7433, 0x1def50); break;
        case 0x1d743a:
            g[eax] = f.read(0x1d743a, g[esi] + 4);
            f.push(0x1d743d, 0);
            f.push(0x1d743f, 1);
            f.push(0x1d7441, 0);
            g[eax] = flags.logic(g[eax] | 0x80, 4);
            f.push(0x1d7448, g[esi]);
            f.store(0x1d7449, g[esi] + 4, g[eax]);
            call(0x1d744c, 0x1ddbf0);
            f.store(0x1d7451, g[esi] + 28, g[eax], 1);
            break;
        case 0x1d7456:
            g[eax] = g[esi];
            call(0x1d7458, 0x1dd9a0);
            break;
        default: throw std::runtime_error("Required original solver dispatch target unavailable");
        }
        g[eax] = g[ebx] + 0x94;
        f.push(0x1d7463, 0);
        f.push(0x1d7465, g[eax]);
        g[eax] = f.read(0x1d7466, g[esi] + 8);
        g[ebx] = flags.plus(g[ebx], 0x88, 4);
        if (!native_frame_component_velocities::transfer_port(f, 0x1d746fu, 0x1d7474u, g[eax]))
            call(0x1d746f, 0x1cd6a0);
        g[edx] = f.read(0x1d7474, g[esi] + 4);
        s.set(ecx, f.read(0x1d7477, g[esp] + 15, 1), 1);
        g[edx] = flags.logic(g[edx] | 1, 4);
        flags.logic(g[ecx], 1);
        f.store(0x1d7480, g[esi] + 4, g[edx]);
        const bool active = !flags.zf;
        f.reached(active);
        g[eax] = flags.logic(active ? g[edx] | 0x20000 : g[edx] & ~0x20000u, 4);
        g[edi] = pop(active ? 0x1d748c : 0x1d7499);
        f.store(active ? 0x1d748d : 0x1d749a, g[esi] + 4, g[eax]);
        return leave(active ? 0x1d7490 : 0x1d749d, 0, esi, ebx, ecx);
    }

    Word code(Word pc, Word value) {
        const Fields saved(s.memory, g[esp], 16);
        g[esi] = f.pop(pc, saved);
        g[ebp] = f.pop(pc + 1, saved);
        g[eax] = value;
        g[ebx] = f.pop(pc + 7, saved);
        f.pop(pc + 8, saved);
        g[esp] += 8;
        return 0;
    }
    Word shape_flags(Word pc, Word shift) {
        g[eax] = flags.logic(f.read(pc, g[esi] + 24, 1) & 8, 4);
        const Fields saved(s.memory, g[esp], 16);
        g[esi] = f.pop(pc + 7, saved);
        g[eax] = flags.logic(g[eax] | 48, 4);
        g[ebp] = f.pop(pc + 11, saved);
        g[eax] = flags.right(g[eax], shift, 4, false);
        g[ebx] = f.pop(pc + 15, saved);
        f.pop(pc + 16, saved);
        g[esp] += 8;
        return 0;
    }
    template<class Branch>
    Word classify(Branch branch) {
        g[edx] = f.read(0x1dec80, moves::object::globals::object_headers);
        g[edx] = f.read(0x1dec86, g[edx] + 68);
        f.push(0x1dec89, g[ebx]);
        g[ebx] = f.read(0x1dec8a, g[esp] + 12);
        f.push(0x1dec8e, g[ebp]);
        g[ebp] = f.read(0x1dec8f, g[esp] + 12);
        g[ebp] = f.read(0x1dec93, g[ebp] + 72);
        g[ebp] = f.read(0x1dec96, g[ebp] + 60);
        f.push(0x1dec99, g[esi]);
        g[esi] = g[ecx];
        g[ecx] = f.read(0x1dec9c, g[eax] + 8);
        g[esi] *= 9;
        g[eax] = flags.logic(g[ecx] & 0xffff, 4);
        g[esi] = flags.shift(g[esi], 4, 4);
        g[eax] *= 3;
        g[eax] = f.read(0x1decaf, g[edx] + g[eax]*4 + 3, 1);
        g[esi] = flags.plus(g[esi], g[ebp], 4);
        if (!flags.minus(g[edi], 7, 4)) {
            g[eax] = flags.increment(g[eax], 4, true);
            return flags.zf ? code(0x1decc9, 12) : code(0x1decbe, 1);
        }
        g[eax] = f.read(0x1decd4, 0x1ded74 + g[eax], 1);
        switch (branch(f.read(0x1decdb, 0x1ded60 + g[eax]*4), s.image)) {
        case 0: required(0x1decdb); return 0;
        case 0x1dece2:
            flags.minus(g[ebx], 1, 4);
            if (flags.zf || flags.sf != flags.of) return code(0x1dece7, 4);
            g[eax] = flags.logic(0, 4);
            flags.minus(g[ebx], 5, 4);
            g[eax] = flags.sf == flags.of;
            g[esi] = pop(0x1decfa);
            g[ebp] = pop(0x1decfb);
            g[ebx] = pop(0x1decfc);
            g[eax] = 3 + g[eax]*2;
            return leave(0x1ded01, 8);
        case 0x1ded04: return shape_flags(0x1ded04, 2);
        case 0x1ded17:
            g[ecx] = flags.logic(g[ecx] & 0xffff, 4);
            g[eax] = flags.logic(0, 4);
            g[ecx] *= 3;
            g[edx] = f.body(0x1ded22, g[edx], g[ecx]);
            g[eax] = f.read(0x1ded26, g[edx] + 0x10a, 1);
            g[eax] = flags.right(g[eax], 2, 1, false);
            g[esi] = pop(0x1ded2f);
            g[ebp] = pop(0x1ded30);
            g[ebx] = pop(0x1ded31);
            g[eax] = flags.shift(flags.logic(g[eax] & 1, 4), 1, 4);
            g[eax] = flags.logic(g[eax] | 9, 4);
            return leave(0x1ded3a, 8);
        case 0x1ded3d:
            if (!flags.minus(g[edi], 6, 4)) return code(0x1ded42, 8);
            return shape_flags(0x1ded4d, 3);
        default: throw std::runtime_error("Required original solver dispatch target unavailable");
        }
    }
    Word run() {
        if constexpr (Entry == 0x1d7360) return create();
        else { static_assert(Entry == 0x1d7c00); return initialize(); }
    }
};
template<Word Entry, class State, class Reference, class Route, class Branch>
Word cluster_branch(State &s, Reference reference, Route route, Branch branch) {
    return execute<Entry>(s, reference, [&](moves::Frame<State> &frame) {
        ClusterService<Entry, State, Route> cluster{{{frame, route}}};
        if constexpr (Entry == 0x1d73d0) return cluster.activate(branch);
        else { static_assert(Entry == 0x1dec80); return cluster.classify(branch); }
    });
}
} // namespace halo2::native_update_common::actions
