#pragma once

#include "gameplay/units/native_tu15_effect_runtime_call.hpp"
#include "physics/runtime/native_tu15_frame_packed_color.hpp"

namespace halo2::native_effect_runtime {
// TU1.5 17D730, effect part dispatch. The source tag group determines
// both the child ABI and the caller's restore addresses.
template<class Base>
struct Part : Base {
    using Base::Base;
    using Base::s;
    using Base::gp;
    using Base::flags;
    using Base::at;
    using Base::read;
    using Base::load;
    using Base::slot;
    using Base::save;
    using Base::store;
    using Base::scalar;
    using Base::write_scalar;
    using Base::spill;
    using Base::push;
    using Base::pop;
    using Base::finish;
    using Base::child;
    using Base::signed_short;
    using Base::index;
    using Base::offset;
    using Base::less;
    using Base::word;
    using Base::byte;
    using Base::low;
    using Base::local;
    using Base::single;
    using Base::extended;
    using Base::positive;
    using Base::definition_index;
    using Row = typename Base::Row;
    static constexpr Word skip = 0x17dc53;

    Word character() {
        flags.minus(load(0x17d781, gp[ebp] + 16), none, 4);
        if (flags.zf) return skip;
        word(eax, read(0x17d78b, gp[ecx] + 2, 2));
        flags.minus(gp[eax] & 0xffff, 0xffff, 2);
        if (!flags.zf) {
            flags.logic((gp[eax] >> 8) & 0xff, 1);
            if (flags.sf) return skip;
            flags.minus(gp[eax] & 0xffff, 0xffff, 2);
        }
        gp[eax] = flags.zf ? none : flags.logic(gp[eax] & 0x7fff, 4);
        gp[edx] = load(0x17d7af, gp[ebp] + 20);
        gp[ecx] = flags.plus(gp[ecx], 8, 4);
        push(0x17d7b5, gp[ecx]);
        gp[ecx] = load(0x17d7b6, gp[ebp] + 24);
        push(0x17d7b9, gp[ecx]);
        gp[ecx] = load(0x17d7ba, gp[ebx] + 0x64);
        push(0x17d7bd, gp[edx]);
        push(0x17d7be, gp[eax]);
        gp[eax] = load(0x17d7bf, gp[ebx] + 0x48);
        push(0x17d7c2, gp[eax]);
        push(0x17d7c3, gp[ecx]);
        child(0x17d7c4, 0x1494f0);
        gp[esi] = load(0x17d7c9, gp[ebp] + 16);
        push(0x17d7cc, gp[eax]);
        child(0x17d7cd, 0x1d2540);
        return 0x17d7d2;
    }
    Word collision() {
        gp[edx] = load(0x17d7df, gp[ebp] + 44);
        gp[eax] = load(0x17d7e2, gp[ebp] + 40);
        gp[ecx] = load(0x17d7e5, random_state);
        push(0x17d7eb, gp[edx]);
        push(0x17d7ec, gp[eax]);
        gp[ecx] = flags.plus(gp[ecx], 4, 4);
        child(0x17d7f0, 0x259b0);
        this->discard(0x17d7f5);
        return 0x17d7f7;
    }
    Word damage_event() {
        gp[ecx] = load(0x17d81a, gp[ebp] + 16);
        push(0x17d81d, gp[ecx]);
        gp[edx] = gp[esp] + 56;
        store(0x17d822, gp[esp] + 0xb4, 2, 0xffff);
        child(0x17d82c, 0xd8bb0);
        gp[edx] = gp[ebx] + 0x4c;
        {
            const Row origin(*this, gp[edx]);
            gp[eax] = origin.get(0x17d834, Field<Word>{0});
            gp[ecx] = origin.get(0x17d836, Field<Word>{4});
            gp[edx] = origin.get(0x17d839, Field<Word>{8});
        }
        save(0x17d83c, 0x3c, gp[eax]);
        gp[eax] = load(0x17d840, gp[ebx] + 28);
        save(0x17d843, 0x40, gp[ecx]);
        gp[ecx] = load(0x17d847, gp[ebx] + 32);
        save(0x17d84a, 0x44, gp[edx]);
        save(0x17d84e, 0x50, gp[eax]);
        gp[eax] = slot(0x17d852, 0x11c);
        save(0x17d859, 0x54, gp[ecx]);
        gp[edx] = gp[eax];
        gp[ecx] = load(0x17d85f, gp[edx]);
        s.xmm[0] = local(0x17d861, 0x124);
        save(0x17d86a, 0x64, gp[ecx]);
        gp[ecx] = load(0x17d86e, gp[edx] + 4);
        gp[edx] = load(0x17d871, gp[edx] + 8);
        save(0x17d874, 0x68, gp[ecx]);
        gp[ecx] = load(0x17d878, gp[eax]);
        save(0x17d87a, 0x6c, gp[edx]);
        gp[edx] = load(0x17d87e, gp[eax] + 4);
        gp[eax] = load(0x17d881, gp[eax] + 8);
        save(0x17d884, 0x58, gp[ecx]);
        save(0x17d888, 0x60, gp[eax]);
        gp[eax] = slot(0x17d88c, 0x120);
        save(0x17d893, 0x5c, gp[edx]);
        gp[ecx] = gp[eax];
        gp[edx] = load(0x17d899, gp[ecx]);
        save(0x17d89b, 0x70, gp[edx]);
        gp[edx] = load(0x17d89f, gp[ecx] + 4);
        gp[ecx] = load(0x17d8a2, gp[ecx] + 8);
        save(0x17d8a5, 0x74, gp[edx]);
        gp[edx] = load(0x17d8a9, gp[eax]);
        save(0x17d8ab, 0x78, gp[ecx]);
        gp[ecx] = load(0x17d8af, gp[eax] + 4);
        save(0x17d8b2, 0xa0, gp[edx]);
        gp[edx] = load(0x17d8b9, gp[eax] + 8);
        push(0x17d8bc, none);
        gp[eax] = gp[esp] + 56;
        push(0x17d8c2, gp[eax]);
        spill(0x17d8c3, 0x90, s.xmm[0]);
        save(0x17d8cc, 0xac, gp[ecx]);
        save(0x17d8d3, 0xb0, gp[edx]);
        child(0x17d8da, 0xd91d0);
        return 0x17d8df;
    }
    Word decal() {
        byte(ecx, 0x17d8ec, gp[ebp] + 6);
        gp[esi] = load(0x17d8ef, random_state);
        set_low_byte(gp[ecx], flags.right(low_byte(gp[ecx]), 4, 1, false));
        if (!flags.logic(gp[ecx] & 1, 1)) {
            gp[edi] = slot(0x17d8fd, 0x11c);
            s.xmm[0] = scalar(0x17d904, 0x46a118);
            gp[eax] = 1;
            child(0x17d911, 0x1755b0);
            if (!low()) {
                gp[ecx] = gp[esi] + 4;
                child(0x17d91d, 0x25980);
                this->extend(0x17d922, 0x46a130);
                this->compare_pop(0x17d928);
                this->discard(0x17d92a);
                if (flags.cf || flags.zf) return skip;
            }
        }
        {
            const Row part(*this, gp[ebp]);
            gp[edx] = part.get(0x17d932, Field<Word>{52});
            gp[eax] = part.get(0x17d935, Field<Word>{48});
            gp[ecx] = part.get(0x17d938, Field<Word>{28});
        }
        push(0x17d93b, gp[edx]);
        gp[edx] = load(0x17d93c, gp[ebp] + 24);
        push(0x17d93f, gp[eax]);
        gp[eax] = load(0x17d940, gp[ebp] + 20);
        push(0x17d943, gp[ecx]);
        push(0x17d944, gp[edx]);
        push(0x17d945, gp[eax]);
        gp[eax] = slot(0x17d946, 0x134);
        gp[ecx] = gp[esp] + 0x118;
        push(0x17d954, gp[ecx]);
        gp[edx] = gp[esp] + 0x110;
        push(0x17d95c, gp[edx]);
        push(0x17d95d, gp[eax]);
        gp[esi] = flags.plus(gp[esi], 4, 4);
        push(0x17d961, gp[esi]);
        gp[eax] = gp[ebx];
        child(0x17d964, 0x17aba0);
        gp[ecx] = load(0x17d969, gp[ebp] + 44);
        gp[edx] = load(0x17d96c, gp[ebp] + 40);
        push(0x17d96f, 0);
        push(0x17d971, none);
        push(0x17d973, 0);
        push(0x17d975, gp[ecx]);
        push(0x17d976, gp[edx]);
        gp[ecx] = gp[esi];
        child(0x17d979, 0x259b0);
        gp[edx] = slot(0x17d97e, 0x128);
        push(0x17d985, gp[ecx]);
        gp[ecx] = load(0x17d986, gp[ebp] + 16);
        single(0x17d989, gp[esp]);
        gp[eax] = gp[esp] + 0x114;
        push(0x17d993, gp[eax]);
        push(0x17d994, gp[ecx]);
        gp[ecx] = load(0x17d995, 0x51df78);
        child(0x17d99b, 0x181500);
        return 0x17d9a0;
    }

    void object_transform() {
        gp[eax] = slot(0x17d9f8, 0x11c);
        gp[edx] = load(0x17d9ff, gp[eax]);
        gp[ecx] = load(0x17da01, gp[eax] + 4);
        save(0x17da04, 0x50, gp[edx]);
        gp[edx] = load(0x17da08, gp[eax] + 8);
        gp[eax] = slot(0x17da0b, 0x120);
        save(0x17da12, 0x54, gp[ecx]);
        save(0x17da16, 0x58, gp[edx]);
        gp[esi] = load(0x17da1a, random_state);
        gp[ecx] = gp[eax];
        gp[edx] = load(0x17da22, gp[ecx]);
        save(0x17da24, 0x5c, gp[edx]);
        gp[edx] = load(0x17da28, gp[ecx] + 4);
        gp[ecx] = load(0x17da2b, gp[ecx] + 8);
        save(0x17da2e, 0x60, gp[edx]);
        gp[edx] = load(0x17da32, gp[edi]);
        save(0x17da34, 0x64, gp[ecx]);
        gp[ecx] = load(0x17da38, gp[edi] + 4);
        save(0x17da3b, 0x68, gp[edx]);
        gp[edx] = load(0x17da3f, gp[edi] + 8);
        save(0x17da42, 0x6c, gp[ecx]);
        gp[ecx] = load(0x17da46, gp[ebp] + 52);
        push(0x17da49, gp[ecx]);
        gp[ecx] = load(0x17da4a, gp[ebp] + 28);
        save(0x17da4d, 0x74, gp[edx]);
        gp[edx] = load(0x17da51, gp[ebp] + 48);
        push(0x17da54, gp[edx]);
        gp[edx] = load(0x17da55, gp[ebp] + 24);
        push(0x17da58, gp[ecx]);
        gp[ecx] = load(0x17da59, gp[ebp] + 20);
        push(0x17da5c, gp[edx]);
        push(0x17da5d, gp[ecx]);
        gp[edx] = gp[esp] + 0x88;
        push(0x17da65, gp[edx]);
        gp[ecx] = gp[esp] + 0x110;
        push(0x17da6d, gp[ecx]);
        push(0x17da6e, gp[eax]);
        push(0x17da6f, gp[esi]);
        gp[eax] = gp[ebx];
        child(0x17da72, 0x17aba0);
    }
    Word object() {
        gp[eax] = load(0x17d9d4, gp[ebx] + 0x48);
        gp[ecx] = load(0x17d9d7, gp[ebp] + 16);
        gp[edx] = gp[ebx] + 0x4c;
        push(0x17d9dd, gp[edx]);
        push(0x17d9de, gp[eax]);
        push(0x17d9df, gp[ecx]);
        gp[esi] = gp[esp] + 0x40;
        child(0x17d9e4, 0xb9960);
        gp[eax] = gp[esi];
        child(0x17d9eb, 0xb1840);
        if (!low()) return skip;
        object_transform();
        auto& x = s.xmm;
        gp[edx] = load(0x17da77, gp[ebp] + 36);
        x[0] = scalar(0x17da7a, gp[ebx] + 48);
        x[0] = sum(x[0], local(0x17da7f, 0x74));
        gp[eax] = load(0x17da85, gp[ebp] + 32);
        gp[edi] = load(0x17da88, gp[ebp] + 52);
        push(0x17da8b, gp[edx]);
        spill(0x17da8c, 0x78, x[0]);
        x[0] = scalar(0x17da92, gp[ebx] + 52);
        x[0] = sum(x[0], local(0x17da97, 0x7c));
        push(0x17da9d, gp[eax]);
        gp[ecx] = gp[esp] + 0x88;
        spill(0x17daa5, 0x80, x[0]);
        x[0] = scalar(0x17daae, gp[ebx] + 56);
        x[0] = sum(x[0], local(0x17dab3, 0x84));
        push(0x17dabc, gp[ecx]);
        push(0x17dabd, gp[esi]);
        gp[esi] = load(0x17dabe, gp[ebp] + 48);
        spill(0x17dac1, 0x8c, x[0]);
        child(0x17daca, 0x17adf0);
        gp[edx] = gp[esp] + 52;
        push(0x17dad3, gp[edx]);
        child(0x17dad4, 0xb9b70);
        gp[esi] = gp[eax];
        flags.minus(gp[esi], none, 4);
        if (flags.zf) return skip;
        push(0x17dae4, 0);
        push(0x17dae6, 1);
        child(0x17dae8, 0xbd980);
        push(0x17daed, gp[esi]);
        child(0x17daee, 0xb1a70);
        return 0x17daf3;
    }

    // These two attachment paths share an eligibility test. Light creation
    // uses the required-owner callback, while sounds use world dispatch.
    bool attached(Word pc) {
        gp[esi] = load(pc, gp[ebx] + 0x48);
        flags.minus(gp[esi], none, 4);
        return !flags.zf && !low(edx);
    }
    Word light() {
        if (attached(0x17db00)) {
            word(eax, read(0x17db0c, gp[ecx] + 2, 2));
            flags.minus(gp[eax] & 0xffff, 0xffff, 2);
            gp[eax] = flags.zf ? none : flags.logic(gp[eax] & 0x7fff, 4);
            s.xmm[0] = local(0x17db22, 0x124);
            gp[edx] = gp[ecx] + 36;
            push(0x17db2e, gp[edx]);
            push(0x17db2f, gp[eax]);
            gp[eax] = load(0x17db30, gp[ebp] + 16);
            push(0x17db33, gp[esi]);
            gp[edi] = gp[ecx] + 12;
            gp[ebx] = gp[ecx] + 48;
            push(0x17db3a, gp[eax]);
            child(0x17db3b, 0xc2380);
            return 0x17db40;
        }
        gp[ecx] = load(0x17db4d, gp[ebp] + 16);
        gp[ebx] = slot(0x17db50, 0x11c);
        s.xmm[0] = local(0x17db57, 0x124);
        push(0x17db60, gp[edi]);
        gp[edi] = slot(0x17db61, 0x124);
        push(0x17db68, none);
        push(0x17db6a, none);
        push(0x17db6c, gp[ecx]);
        child(0x17db6d, 0xc2380);
        return 0x17db72;
    }
    Word sound() {
        if (attached(0x17db7f)) {
            word(eax, read(0x17db8b, gp[ecx] + 2, 2));
            flags.minus(gp[eax] & 0xffff, 0xffff, 2);
            if (flags.zf) gp[edx] = flags.logic(none, 4);
            else {
                gp[eax] = flags.logic(gp[eax] & 0x7fff, 4);
                gp[edx] = gp[eax];
            }
            gp[eax] = slot(0x17dba1, 0x124);
            gp[ebx] = load(0x17dba8, gp[ebp] + 16);
            push(0x17dbab, gp[eax]);
            push(0x17dbac, gp[edx]);
            gp[eax] = gp[ecx] + 12;
            gp[ecx] = flags.plus(gp[ecx], 48, 4);
            push(0x17dbb3, gp[esi]);
            child(0x17dbb4, 0x18be50);
            return 0x17dbb9;
        }
        gp[eax] = slot(0x17dbc6, 0x11c);
        gp[ecx] = load(0x17dbcd, gp[eax]);
        gp[edx] = load(0x17dbcf, gp[eax] + 4);
        gp[eax] = load(0x17dbd2, gp[eax] + 8);
        save(0x17dbd5, 24, gp[eax]);
        gp[eax] = slot(0x17dbd9, 0x120);
        save(0x17dbe0, 16, gp[ecx]);
        save(0x17dbe4, 20, gp[edx]);
        if (!native_frame_packed_color::transfer_port(*this, 0x17dbe8u, 0x17dbedu))
            child(0x17dbe8, 0x18bbc0);
        gp[ecx] = load(0x17dbed, 0x474d04);
        gp[edx] = load(0x17dbf3, gp[ecx]);
        s.xmm[0] = local(0x17dbf5, 0x124);
        save(0x17dbfe, 28, gp[eax]);
        gp[eax] = load(0x17dc02, gp[ecx] + 4);
        gp[ecx] = load(0x17dc05, gp[ecx] + 8);
        save(0x17dc08, 32, gp[edx]);
        gp[edx] = load(0x17dc0c, gp[ebx] + 28);
        save(0x17dc0f, 40, gp[ecx]);
        gp[ecx] = load(0x17dc13, gp[ebp] + 16);
        save(0x17dc16, 36, gp[eax]);
        gp[eax] = load(0x17dc1a, gp[ebx] + 32);
        save(0x17dc1d, 44, gp[edx]);
        push(0x17dc21, gp[ecx]);
        gp[edx] = gp[esp] + 20;
        save(0x17dc26, 52, gp[eax]);
        child(0x17dc2a, 0x18c3e0);
        return 0x17dc2f;
    }
    Word other() {
        byte(eax, 0x17dc43, 0x56e226);
        if (!low()) store(0x17dc4c, 0x56e226, 1, 1);
        return skip;
    }
    Word select() {
        const auto group = gp[eax];
        flags.minus(group, 0x6c656e73, 4);
        if (flags.zf) return skip;
        if (flags.cf) {
            flags.minus(group, 0x636f6c6e, 4);
            if (flags.zf) return collision();
            if (flags.cf) {
                flags.minus(group, 0x4d475332, 4);
                if (flags.zf) return skip;
                flags.minus(group, 0x63686172, 4);
                return flags.zf ? character() : other();
            }
            flags.minus(group, 0x64656361, 4);
            if (flags.zf) return decal();
            flags.minus(group, 0x6a707421, 4);
            return flags.zf ? damage_event() : other();
        }
        flags.minus(group, sound_group, 4);
        if (flags.zf) return sound();
        if (flags.cf) {
            flags.minus(group, 0x6c696768, 4);
            if (flags.zf) return light();
            flags.minus(group, 0x6f626a65, 4);
            return flags.zf ? object() : other();
        }
        flags.minus(group, 0x7464746c, 4);
        return flags.zf ? skip : other();
    }
    void execute() {
        gp[esp] = flags.minus(gp[esp], 0x100, 4);
        push(0x17d736, gp[ebx]);
        gp[ebx] = slot(0x17d737, 0x108);
        push(0x17d73e, gp[ebp]);
        gp[ebp] = slot(0x17d73f, 0x110);
        push(0x17d746, gp[esi]);
        push(0x17d747, gp[edi]);
        gp[edi] = gp[eax];
        gp[eax] = load(0x17d74a, gp[ebp] + 8);
        const auto pc = select();
        gp[edi] = pop(pc);
        gp[esi] = pop(pc + 1);
        gp[ebp] = pop(pc + 2);
        gp[ebx] = pop(pc + 3);
        gp[esp] = flags.plus(gp[esp], 0x100, 4);
        finish(pc + 10, 20);
    }
};
} // namespace halo2::native_effect_runtime
