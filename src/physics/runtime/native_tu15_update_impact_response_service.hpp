#pragma once
#include "physics/runtime/native_tu15_update_service.hpp"
#include "physics/runtime/native_tu15_frame_stores.hpp"
#include "physics/runtime/native_tu15_frame_packed_color.hpp"
#include "halo2/source_effect_compiled_symbols_tu15.hpp"
#include "halo2/source_projectile_effect_observer.hpp"

namespace halo2::native_update_common::actions {
template<Word Entry, class State, class Route>
struct ImpactResponseService : Service<Entry, State, Route> {
    using Base = Service<Entry, State, Route>;
    using Base::f; using Base::s; using Base::g; using Base::flags;
    using Base::call; using Base::pop; using Base::leave;
    Word at(Word offset) const { return g[esp] + offset; }
    void publish(std::initializer_list<native_frame_stores::Field> fields) {
        native_frame_stores::publish(f, g[esp], fields);
    }
    void read_point(Word pc, Word base, auto a, auto b, auto c) {
        const Fields data(s.memory, base, 12);
        g[a] = f.field(pc, data, 0);
        g[b] = f.field(pc + 2, data, 4);
        g[c] = f.field(pc + 5, data, 8);
    }
    // REP STOSD and MOVSD expose progress on a partial mapping. Leave
    // EDI, ESI and ECX at the first transfer that has not completed.
    void clear(Word pc, Word offset, Word words) {
        g[eax] = flags.logic(0, 4);
        g[ecx] = words;
        g[edi] = at(offset);
        const Word step = s.other_flags & 1024 ? Word(-4) : 4;
        while (g[ecx]) {
            f.store(pc, g[edi], 0);
            g[edi] += step;
            --g[ecx];
        }
    }

    void locations() {
        auto &x = s.xmm;
        for (Word i = 0; i < 3; ++i) {
            const Word pc = 0x101bdd + 22*i, slot = 92 - 28*i;
            g[edi] = g[eax];
            g[ebx] = f.read(pc, g[edi]);
            f.store(pc + 2, at(slot), g[ebx]);
            {
                const Fields pair(s.memory, g[edi] + 4, 8);
                g[ebx] = f.field(pc + 6, pair, 0);
                g[edi] = f.field(pc + 9, pair, 4);
            }
            f.store(pc + 12, at(slot + 8), g[edi]);
            if (i < 2) {
                g[edi] = g[eax];
                f.store(pc + 18, at(slot + 4), g[ebx]);
            }
        }
        for (Word i = 0; i < 4; ++i) {
            const Word pc = 0x101c19 + 25*i;
            constexpr Word slots[]{8, 20, 48, 76};
            g[edi] = f.read(pc, g[eax]);
            f.store(pc + 2, at(slots[i]), g[edi]);
            {
                const Fields pair(s.memory, g[eax] + 4, 8);
                g[edi] = f.field(pc + 6, pair, 0);
                g[eax] = f.field(pc + 9, pair, 4);
            }
            if (i == 3) break;
            f.store(pc + 12, at(slots[i] + 8), g[eax]);
            if (!i) {
                x[0] = _mm_setzero_ps();
                f.store(0x101c2c, at(12), g[edi]);
                g[eax] = g[ecx];
            } else {
                g[eax] = f.read(pc + 16, i == 1 ? 0x474d1c : 0x474d10);
                f.store(pc + 21, at(slots[i] + 4), g[edi]);
            }
        }
        x[1] = x[0];
        x[1] = _mm_sub_ss(x[1], f.scalar(0x101c73, g[ecx]));
        f.store(0x101c77, at(40), g[ebx]);
        f.store(0x101c7b, at(84), g[eax]);
        s.set(eax, f.read(0x101c7f, at(220), 1), 1);
        f.write_scalar(0x101c86, at(104), x[1]);
        x[1] = x[0];
        x[1] = _mm_sub_ss(x[1], f.scalar(0x101c8f, g[ecx] + 4));
        x[0] = _mm_sub_ss(x[0], f.scalar(0x101c94, g[ecx] + 8));
        g[ebx] = flags.logic(0, 4);
        flags.minus(g[eax], g[ebx], 1);
        f.store(0x101c9d, at(80), g[edi]);
        f.write_scalar(0x101ca1, at(108), x[1]);
        f.write_scalar(0x101ca7, at(112), x[0]);
        f.position(0x101cad);
        f.store(0x101cad, at(32), source_projectile_explosion_location_symbol_tu15(s.memory, 0x101cad, 0x700054c));
        f.store(0x101cb5, at(60), 0x70000c0);
        f.store(0x101cbd, at(88), 0x20000ca);
        f.position(0x101cc5);
        f.store(0x101cc5, at(116), source_projectile_explosion_location_symbol_tu15(s.memory, 0x101cc5, 0x8000550));
    }

    Word effect() {
        g[esp] = flags.minus(g[esp], 208, 4);
        f.push(0x101bc6, g[ebx]); f.push(0x101bc7, g[edi]);
        g[edi] = f.read(0x101bc8, 0x4f0414);
        g[edx] = this->tag_offset(g[edx]);
        g[edx] = this->tag(0x101bd7, g[edi], g[edx]);
        locations();
        if (!flags.zf) g[edx] = f.read(0x101ccf, g[edx] + 0x114);
        else if (flags.minus(f.read(0x101cd7, at(224), 1), g[ebx], 1)) g[edx] = f.read(0x101ce0, g[edx] + 0xf4);
        else g[edx] = f.read(0x101ce8, g[edx] + 0xfc);
        s.xmm[0] = f.scalar(0x101cee, 0x46a0d0);
        clear(0x101d01, 120, 24);
        g[eax] = flags.logic(none, 4);
        publish({{0x101d06,144,2,none}, {0x101d0e,128,4,none}, {0x101d15,136,4,none},
                 {0x101d1c,132,4,none}, {0x101d23,140,2,none}});
        g[eax] = 0xff808080;
        f.store(0x101d30, at(204), g[eax]); f.store(0x101d37, at(208), g[eax]);
        g[eax] = 4;
        g[ecx] = at(8);
        g[edi] = pop(0x101d47);
        publish({{0x101d48,168,4,0}, {0x101d4f,172,4,0}, {0x101d56,176,2,0},
                 {0x101d5e,164,4,0}, {0x101d65,208,4,0}});
        flags.minus(g[esi], g[ebx], 4);
        f.write_scalar(0x101d6e, at(180), s.xmm[0]);
        f.write_scalar(0x101d77, at(184), s.xmm[0]);
        publish({{0x101d80,120,4,g[edx]}, {0x101d84,148,4,4}, {0x101d8b,144,4,g[ecx]}, {0x101d92,116,4,4}});
        g[ebx] = pop(0x101d96);
        if (!flags.zf) {
            read_point(0x101d99, g[esi], edx, eax, ecx);
            publish({{0x101da1,124,4,g[edx]}, {0x101da5,128,4,g[eax]}, {0x101dac,132,4,g[ecx]}});
        }
        g[edx] = at(112);
        f.push(0x101db7, g[edx]);
        call(0x101db8, 0x178e30);
        return f.finish(0x101dc3, 208, 8, Fields(s.memory, at(208), 4));
    }

    void spawn_contact() {
        g[edx] = f.read(0x101f20, g[ebp] + 24);
        g[ecx] = f.read(0x101f23, g[ebp] + 8);
        f.push(0x101f26, g[edx]);
        g[edx] = f.read(0x101f27, g[ebp] + 12);
        g[eax] = at(188);
        call(0x101f31, 0x179230);
        s.xmm[0] = f.scalar(0x101f36, 0x46a0d0);
        clear(0x101f49, 24, 24);
        g[eax] = flags.logic(none, 4);
        publish({{0x101f4e,48,2,none}, {0x101f53,32,4,none}, {0x101f57,40,4,none},
                 {0x101f5b,36,4,none}, {0x101f5f,44,2,none}});
        g[eax] = 0xff808080;
        f.store(0x101f69, at(108), g[eax]); f.store(0x101f6d, at(112), g[eax]);
        g[eax] = at(184);
        f.store(0x101f78, at(52), g[eax]);
        g[eax] = f.read(0x101f7c, g[ebp] + 16);
        flags.minus(g[eax], g[ebx], 4);
        f.store(0x101f81, at(76), g[ebx]); f.store(0x101f85, at(80), g[ebx]);
        f.write_scalar(0x101f89, at(88), s.xmm[0]);
        f.write_scalar(0x101f8f, at(92), s.xmm[0]);
        publish({{0x101f95,84,2,g[ebx]}, {0x101f9a,72,4,g[ebx]}, {0x101f9e,116,4,g[ebx]},
                 {0x101fa2,28,4,g[esi]}, {0x101fa6,56,4,6}, {0x101fae,24,4,4}});
        if (!flags.zf) {
            read_point(0x101fb8, g[eax], ecx, edx, eax);
            publish({{0x101fc0,36,4,g[ecx]}, {0x101fc4,40,4,g[edx]}, {0x101fc8,44,4,g[eax]}});
        }
        g[ecx] = at(24);
        f.push(0x101fd0, g[ecx]);
        f.position(0x101fd1);
        const auto capture = source_begin_projectile_contact_effect_tu15(s.memory, g[ebp], g[esp], 0x101fd1);
        f.push(0x101fd1, 0x101fd6);
        f.enter(0x178e30, [&](State &v) { this->route(v, 0x178e30, 0x101fd1); });
        if (capture) source_complete_projectile_contact_effect_tu15(s.memory, *capture, g[eax]);
        if (!admitted<Entry>(s, f.cursor)) throw moves::Resume{0x101fd6};
        g[eax] = f.read(0x101fd6, at(12));
    }

    void spawn_surface() {
        g[eax] = f.read(0x101ffd, g[ebp] + 8);
        g[ecx] = f.read(0x102000, g[eax]);
        f.store(0x102002, at(148), g[ecx]);
        {
            const Fields coordinates(s.memory, g[eax] + 4, 8);
            g[ecx] = f.field(0x102009, coordinates, 0);
            g[eax] = f.field(0x10200c, coordinates, 4);
        }
        f.store(0x10200f, at(156), g[eax]);
        g[eax] = f.read(0x102016, g[ebp] + 12);
        f.store(0x102019, at(152), g[ecx]);
        if (!native_frame_packed_color::transfer_port(f, 0x102020u, 0x102025u))
            call(0x102020, 0x18bbc0);
        g[ecx] = f.read(0x102025, 0x474d04);
        s.xmm[0] = f.scalar(0x10202b, 0x46a0d0);
        f.store(0x102033, at(160), g[eax]);
        g[eax] = f.read(0x10203a, g[ecx]);
        f.store(0x10203c, at(164), g[eax]);
        {
            const Fields coordinates(s.memory, g[ecx] + 4, 8);
            g[eax] = f.field(0x102043, coordinates, 0);
            g[ecx] = f.field(0x102046, coordinates, 4);
        }
        f.store(0x102049, at(168), g[eax]);
        g[eax] = f.read(0x102050, at(16));
        f.store(0x102054, at(172), g[ecx]);
        g[ecx] = f.read(0x10205b, at(20));
        f.store(0x10205f, at(176), g[eax]);
        f.store(0x102066, at(180), g[ecx]);
        g[eax] = flags.logic(none, 4);
        f.store(0x102070, at(26), g[ebx], 1);
        f.store(0x102074, at(24), g[ebx], 2);
        g[ecx] = 9;
        g[esi] = at(148);
        g[edi] = at(36);
        const Word step = s.other_flags & 1024 ? Word(-4) : 4;
        while (g[ecx]) {
            f.store(0x102089, g[edi], f.read(0x102089, g[esi]));
            g[esi] += step;
            g[edi] += step;
            --g[ecx];
        }
        f.store(0x10208b, at(96), g[eax]);
        f.store(0x10208f, at(92), g[eax]);
        f.push(0x102093, g[edx]);
        g[eax] = at(28);
        f.write_scalar(0x102098, at(32), s.xmm[0]);
        publish({{0x10209e,31,1,17}, {0x1020a3,36,4,g[ebx]}, {0x1020a7,108,4,g[ebx]},
                 {0x1020ab,104,4,g[ebx]}, {0x1020af,112,4,g[ebx]}});
        call(0x1020b3, 0x18cdd0);
        g[eax] = f.read(0x1020b8, at(12));
    }
    Word contact() {
        f.push(0x101ea0, g[ebp]);
        g[ebp] = g[esp];
        g[esp] = flags.logic(g[esp] & ~7u, 4);
        g[esp] = flags.minus(g[esp], 340, 4);
        g[ecx] = f.read(0x101eac, 0x4f0414);
        f.push(0x101eb2, g[ebx]);
        g[ebx] = f.read(0x101eb3, g[ebp] + 8);
        f.push(0x101eb6, g[esi]);
        g[eax] = this->tag_offset(g[eax]);
        f.push(0x101ebf, g[edi]);
        g[edi] = this->tag(0x101ec0, g[ecx], g[eax]);
        g[edx] = g[ebx];
        g[esi] = at(16);
        call(0x101eca, 0x11e600);
        g[ecx] = f.read(0x101ecf, g[ebp] + 20);
        g[edx] = at(132);
        f.push(0x101ed9, g[edx]);
        g[eax] = at(140);
        f.push(0x101ee1, g[eax]);
        f.push(0x101ee2, g[ecx]); f.push(0x101ee3, 15);
        f.push(0x101ee5, g[edi]); f.push(0x101ee6, g[ebx]);
        g[edi] = at(152); g[esi] = at(148);
        g[edx] = at(168); g[ecx] = at(164);
        call(0x101f03, 0x102740);
        g[ebx] = flags.logic(0, 4);
        g[eax] = flags.logic(0, 4);
        f.store(0x101f0c, at(12), g[eax]);
        do {
            g[esi] = f.read(0x101f10, at(136 + 4*g[eax]));
            if (flags.minus(g[esi], none, 4)) spawn_contact();
            g[eax] = flags.increment(g[eax], 4, false);
            flags.minus(g[eax], 3, 4);
            f.store(0x101fde, at(12), g[eax]);
        } while (flags.cf);
        g[eax] = flags.logic(0, 4);
        f.store(0x101fea, at(12), g[eax]);
        do {
            g[edx] = f.read(0x101ff0, at(124 + 4*g[eax]));
            if (flags.minus(g[edx], none, 4)) spawn_surface();
            g[eax] = flags.increment(g[eax], 4, false);
            flags.minus(g[eax], 3, 4);
            f.store(0x1020c0, at(12), g[eax]);
        } while (flags.cf);
        const Fields saved(s.memory, g[esp], 12);
        g[edi] = f.pop(0x1020ca, saved); g[esi] = f.pop(0x1020cb, saved);
        g[ebx] = f.pop(0x1020cc, saved);
        g[esp] = g[ebp];
        return leave(0x1020cf, 20, ebp);
    }
    Word resolve() {
        g[eax] = f.read(0x102740, at(20));
        f.push(0x102744, g[ebx]);
        g[ebx] = f.read(0x102745, at(12));
        g[ebx] = f.read(0x102749, g[ebx] + 88);
        flags.minus(g[ebx], none, 4);
        f.push(0x10274f, g[ebp]);
        g[ebp] = f.read(0x102750, at(32));
        if (flags.zf) {
            constexpr Word stores[]{0x102787, 0x102791, 0x10279b, 0x1027a5, 0x1027af, 0x1027b9};
            constexpr auto slots = std::array{eax, ecx, edx, esi, edi, ebp};
            for (Word i = 0; i < slots.size(); ++i) {
                const auto address = g[slots[i]];
                if (flags.logic(address, 4)) f.store(stores[i], address, none);
            }
            return leave(0x1027c0, 24, ebp, ebx);
        }
        f.push(0x102756, g[edx]); f.push(0x102757, g[ebp]);
        f.push(0x102758, g[ecx]);
        g[ecx] = f.read(0x102759, at(36));
        f.push(0x10275d, g[edi]); f.push(0x10275e, g[eax]);
        g[eax] = f.read(0x10275f, at(40));
        f.push(0x102763, g[esi]); f.push(0x102764, 0);
        g[edx] = flags.logic(0, 4);
        s.set(edx, f.read(0x102768, 0x48a0b0, 2), 2);
        f.push(0x10276f, g[eax]);
        g[eax] = f.read(0x102770, at(44));
        f.push(0x102774, g[ecx]); f.push(0x102775, g[edx]);
        f.push(0x102776, g[eax]); f.push(0x102777, 0);
        call(0x102779, 0x18b1d0);
        return leave(0x10277e, 24, ebp, ebx);
    }
    bool recordable() {
        if (flags.sf != flags.of) return false;
        flags.minus(g[eax], 5, 4);
        if (!flags.zf && flags.sf == flags.of) return false;
        g[eax] = flags.minus(g[eax], 2, 4);
        if (flags.zf) return false;
        g[eax] = flags.minus(g[eax], 2, 4);
        if (flags.zf) return false;
        g[edx] = f.read(0xb2745, 0x4ecbd0);
        g[eax] = flags.logic(g[ebp] & 0xffff, 4);
        g[ecx] = 3*g[eax];
        g[eax] = f.read(0xb2755, g[edx] + 68);
        g[edx] = f.body(0xb2758, g[eax], g[ecx]);
        return flags.minus(f.read(0xb275c, g[edx] + 0xd4), none, 4);
    }
    void send() {
        f.push(0xb2765, g[esi]); f.push(0xb2766, g[edi]);
        clear(0xb2772, 24, 12);
        g[ecx] = f.read(0xb2774, g[edx]);
        g[esi] = at(28);
        g[eax] = g[ebp];
        f.store(0xb277c, at(24), g[ecx]);
        call(0xb2780, 0xbbe00);
        g[edi] = at(12); g[esi] = at(40);
        g[eax] = g[ebp];
        call(0xb278f, 0xbbff0);
        flags.logic(g[ebx] & 4, 1);
        g[edi] = pop(0xb2797);
        f.store(0xb2798, at(48), g[ebx]);
        g[esi] = pop(0xb279c);
        if (!flags.zf) {
            g[edx] = f.read(0xb279f, at(72));
            s.set(eax, f.read(0xb27a3, g[edx], 2), 2);
            f.store(0xb27a6, at(60), g[eax], 2);
            g[eax] = f.read(0xb27ab, at(76));
            read_point(0xb27af, g[eax], ecx, edx, eax);
            publish({{0xb27b7,48,4,g[ecx]}, {0xb27bb,52,4,g[edx]}, {0xb27bf,56,4,g[eax]}});
        }
        g[ecx] = f.read(0xb27c3, 0x4db64c);
        f.push(0xb27c9, g[ecx]);
        g[edx] = at(20);
        f.push(0xb27ce, g[edx]); f.push(0xb27cf, 48);
        f.push(0xb27d1, 0); f.push(0xb27d3, 0); f.push(0xb27d5, 4);
        g[eax] = flags.logic(none, 4);
        call(0xb27da, 0xb8050);
    }
    Word record() {
        g[eax] = f.read(0xb2710, 0x4f3218);
        const auto mode = std::uint8_t(f.read(0xb2715, g[eax] + 12, 1));
        g[eax] = Word(std::int32_t(std::bit_cast<std::int8_t>(mode)));
        g[esp] = flags.minus(g[esp], 60, 4);
        flags.minus(g[eax], 4, 4);
        f.push(0xb271f, g[ebp]);
        g[ebp] = f.read(0xb2720, at(68));
        if (recordable()) send();
        g[ebp] = pop(0xb27df);
        return f.finish(0xb27e3, 60, 12, Fields(s.memory, at(60), 4));
    }

    Word run() {
        if constexpr (Entry == 0x101bc0) return effect();
        else if constexpr (Entry == 0x101ea0) return contact();
        else if constexpr (Entry == 0x102740) return resolve();
        else { static_assert(Entry == 0xb2710); return record(); }
    }
};
} // namespace halo2::native_update_common::actions
