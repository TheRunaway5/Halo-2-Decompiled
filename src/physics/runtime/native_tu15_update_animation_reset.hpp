#pragma once
#include "physics/runtime/native_tu15_frame_descriptor_nodes.hpp"
#include "physics/runtime/native_tu15_update_service.hpp"
#include "physics/runtime/native_tu15_frame_animation_systems.hpp"

namespace halo2::native_update_common::actions {
namespace animation_layout = native_frame_animation::logic;

// The channel graph, index and reset flag are distinct fields. A child
// may change any of them before its siblings or parent resume.
template<Word Entry, class State, class Route>
struct AnimationReset : Service<Entry, State, Route> {
    using Base = Service<Entry, State, Route>;
    using Base::s; using Base::g; using Base::flags; using Base::f;
    using Base::leave; using Base::call; using Base::tag; using Base::tag_offset;
    using Manager = animation_layout::Manager;
    using Channel = animation_layout::Channel;
    decltype((s.xmm)) x = s.xmm;

    // 115E20 asks for the same action on the two outer channels. The
    // middle channel's key is read after both requests have completed.
    Word refresh() {
        f.object_table(0x115e20);
        f.push(0x115e29, g[ebx]);
        g[eax] = flags.logic(g[eax] & 0xffff, 4);
        f.push(0x115e2f, g[esi]);
        g[eax] *= 3;
        g[eax] = f.body(0x115e33, g[edx], g[eax]);
        g[ebx] = signed_word(f.read(0x115e37, g[eax] + 0x12a, 2));
        f.push(0x115e3e, g[edi]);
        g[edi] = signed_word(f.read(0x115e3f, g[eax] + 0x33e, 2));
        g[edi] = flags.plus(g[edi], g[eax], 4);
        g[ebx] = flags.plus(g[ebx], g[eax], 4);
        for (const auto offset : {0x9cu, 0xdcu}) {
            const Word pc = offset == 0x9c ? 0x115e55 : 0x115e68;
            g[edx] = 0x7000101;
            g[esi] = g[edi] + offset;
            f.push(pc, g[ebx]);
            g[ecx] = g[edx];
            call(pc + 3, 0x1d34e0);
        }
        g[edx] = f.read(0x115e70, g[edi] + 0x98);
        g[esi] = g[edi] + 0xbc;
        f.push(0x115e7c, g[ebx]);
        g[ecx] = 0x400054b;
        call(0x115e82, 0x1d34e0);
        return leave(0x115e87, 0, edi, esi, ebx);
    }
    // 1D4350 probes three fallback activities for the manager's current
    // keys. Only the upper half of the returned index selects a match.
    void fetch_keys(Word pc, unsigned item, unsigned category, unsigned mode) {
        const Fields keys(s.memory, g[esi] + offsetof(Manager, keys), 12);
        g[item] = f.field(pc, keys, 8);
        g[category] = f.field(pc + 3, keys, 4);
        g[mode] = f.field(pc + 6, keys, 0);
    }
    void lookup(Word pc, unsigned item, unsigned category, unsigned mode, Word activity) {
        f.push(pc, g[item]);
        f.push(pc + 1, g[category]);
        f.push(pc + 2, g[mode]);
        g[item] = g[esp] + 0x1c;
        f.push(pc + 7, g[item]);
        f.push(pc + 8, g[edi]);
        g[eax] = activity;
        call(pc + 14, 0x1e3f30);
    }
    void defaults(Word pc) {
        f.push(pc, 0);
        f.push(pc + 2, 0);
        f.push(pc + 4, 0);
    }
    void check_index(Word handle) {
        g[eax] = flags.right(handle, 16, 4, false);
        flags.minus(g[eax], 0xffff, 2);
    }
    Word find_activity() {
        f.push(0x1d4350, g[ecx]);
        g[eax] = f.read(0x1d4351, g[esi] + offsetof(Manager, graph));
        g[ecx] = f.read(0x1d4354, animation_layout::tags);
        g[edx] = f.read(0x1d435a, g[esi] + offsetof(Manager, keys) + 8);
        f.push(0x1d435d, g[edi]);
        f.push(0x1d435e, 0); f.push(0x1d4360, 0);
        g[eax] = flags.logic(g[eax] & 0xffff, 4);
        f.push(0x1d4367, 0);
        g[eax] = flags.shift(g[eax], 4, 4);
        g[edi] = tag(0x1d436c, g[ecx], g[eax]);
        {
            const Fields keys(s.memory, g[esi] + offsetof(Manager, keys), 8);
            g[eax] = f.field(0x1d4370, keys, 4);
            g[ecx] = f.field(0x1d4373, keys, 0);
        }
        lookup(0x1d4376, edx, eax, ecx, 0xe000044);
        if (!flags.minus(f.read(0x1d4389, g[esp] + 6, 2), none, 2)) {
            fetch_keys(0x1d4391, eax, ecx, edx);
            defaults(0x1d439a);
            lookup(0x1d43a0, eax, ecx, edx, 0xe000045);
            g[ecx] = f.read(0x1d43b3, g[eax]);
            check_index(g[ecx]);
            f.store(0x1d43be, g[esp] + 4, g[ecx]);
            if (flags.zf) {
                fetch_keys(0x1d43c4, edx, eax, ecx);
                defaults(0x1d43cd);
                lookup(0x1d43d3, edx, eax, ecx, 0xb000046);
                g[eax] = f.read(0x1d43e6, g[eax]);
                f.store(0x1d43e8, g[esp] + 4, g[eax]);
            }
        }
        check_index(f.read(0x1d43ec, g[esp] + 4));
        s.set(eax, !flags.zf, 1);
        return leave(0x1d43fa, 0, edi, ecx);
    }

    // 1CE7B0 advances a channel to the end of the authored frame range.
    // The NONE path still accesses +14 of the resulting null record.
    Word advance() {
        g[eax] = flags.logic(0, 4);
        if (flags.minus(f.read(0x1ce7b2, g[esi] + offsetof(Channel, animation), 2), none, 2)) {
            g[eax] = f.read(0x1ce7b9, g[esi]);
            g[ecx] = f.read(0x1ce7bb, animation_layout::tags);
            g[eax] = tag_offset(g[eax]);
            g[edx] = tag(0x1ce7c9, g[ecx], g[eax]);
            g[eax] = f.read(0x1ce7cd, g[esi] + offsetof(Channel, child));
            if (!native_frame_descriptor_nodes::lookup(f, g[edx], g[eax], 0x1ce7d6)) {
                f.push(0x1ce7d0, g[eax]);
                call(0x1ce7d1, 0x1e3150);
            }
        }
        g[ecx] = signed_word(f.read(0x1ce7d6, g[eax] + animation_layout::frame_count, 2));
        x[1] = _mm_setzero_ps();
        g[ecx] = flags.increment(g[ecx], 4, true);
        x[0] = _mm_cvtsi32_ss(x[0], fp::si(g[ecx]));
        x[0] = moves::add_ss(x[0], f.scalar(0x1ce7e2, animation_layout::frame_epsilon));
        flags.scalar_compare(x[1], x[0], false);
        if (!flags.cf && !flags.zf) x[0] = x[1];
        s.set(eax, f.read(0x1ce7f2, g[esi] + offsetof(Channel, state), 1), 1);
        s.set(eax, flags.logic(g[eax] | 0xa, 1), 1);
        f.write_scalar(0x1ce7f7, g[esi] + offsetof(Channel, frame), x[0]);
        f.store(0x1ce7fc, g[esi] + offsetof(Channel, state), g[eax], 1);
        f.store(0x1ce7ff, g[esi] + offsetof(Channel, delay), 0, 1);
        return leave(0x1ce803, 0);
    }
    void clear_transition() {
        const auto out = g[edi] + offsetof(Manager, transition);
        const auto set = [&](Word pc, Word offset, Word bits, Word width = 4) { f.store(pc, out + offset, bits, width); };
        set(0x1d6207, 0, g[ebx]);
        set(0x1d620a, 4, g[ebx], 2); set(0x1d620e, 6, g[ebx], 2);
        g[eax] = flags.logic(0, 4);
        f.write_scalar(0x1d6214, out + offsetof(Channel, frame), x[0]);
        x[0] = f.scalar(0x1d6219, animation_layout::one);
        set(0x1d6221, 16, 0, 1); set(0x1d6225, 17, 0, 1); set(0x1d6229, 18, 0, 2);
        f.write_scalar(0x1d622d, out + offsetof(Channel, rate), x[0]);
        set(0x1d6232, 20, 0, 2); set(0x1d6236, 22, 0, 2);
        set(0x1d623a, 8, none);
        set(0x1d623d, 12, none, 1); set(0x1d6240, 13, none, 1); set(0x1d6243, 14, none, 2);
    }
    bool enabled(Word channel, Word start, Word index, Word controls, bool transition) {
        const Fields row(s.memory, channel, sizeof(Channel));
        flags.minus(f.template field<4>(start, row, 0), g[ebx], 4);
        if (transition) s.set(eax, 1, 1);
        if (flags.zf || !flags.minus(f.template field<2>(index, row, offsetof(Channel, animation)), g[ebx], 2))
            return false;
        return flags.logic(f.template field<1>(controls, row, offsetof(Channel, controls)) & g[eax], 1);
    }
    void enable(Word channel, Word pc) {
        const auto address = channel + offsetof(Channel, state);
        const auto bits = flags.logic(f.read(pc, address, 1) | (g[eax] & 255), 1);
        f.store(pc, address, bits, 1);
    }
    Word reset() {
        x[0] = _mm_setzero_ps();
        f.push(0x1d6203, g[ebx]);
        g[ebx] = flags.logic(none, 4);
        clear_transition();
        flags.minus(f.read(0x1d6247, g[edi]), g[ebx], 4);
        f.push(0x1d6249, g[esi]);
        if (!flags.zf && flags.minus(f.read(0x1d624c, g[edi] + 6, 2), g[ebx], 2)) {
            g[esi] = g[edi];
            call(0x1d6254, 0x1ce7b0);
        }
        g[eax] = f.read(0x1d6259, g[edi] + offsetof(Manager, blend));
        flags.minus(g[eax], g[ebx], 4);
        g[esi] = g[edi] + offsetof(Manager, blend);
        if (!flags.zf && flags.minus(f.read(0x1d6263, g[esi] + 6, 2), g[ebx], 2))
            call(0x1d6269, 0x1ce7b0);
        f.store(0x1d626e, g[edi] + 0x65, 0, 1);
        f.store(0x1d6272, g[edi] + 0x64, 0, 1);
        f.store(0x1d6276, g[edi] + 0x67, 0, 1);
        const Word transition = g[edi] + offsetof(Manager, transition);
        if (enabled(transition, 0x1d627a, 0x1d6281, 0x1d6287, true)) enable(transition, 0x1d628c);
        if (enabled(g[edi], 0x1d628f, 0x1d6293, 0x1d6299, false)) enable(g[edi], 0x1d629e);
        if (enabled(g[esi], 0x1d62a1, 0x1d62a5, 0x1d62ab, false)) enable(g[esi], 0x1d62b0);
        return leave(0x1d62b3, 0, esi, ebx);
    }
    Word run() {
        static_assert(Entry == 0x1d4350 || Entry == 0x1d6200 || Entry == 0x115e20 || Entry == 0x1ce7b0);
        if constexpr (Entry == 0x1d4350) return find_activity();
        if constexpr (Entry == 0x1d6200) return reset();
        if constexpr (Entry == 0x115e20) return refresh();
        return advance();
    }
};
} // namespace halo2::native_update_common::actions
