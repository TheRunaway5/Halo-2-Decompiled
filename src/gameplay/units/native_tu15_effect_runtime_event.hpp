#pragma once

#include "gameplay/units/native_tu15_effect_runtime_call.hpp"

namespace halo2::native_effect_runtime {
// 17D210 iterates event parts, then walks the live location list for
// each accepted part. The list may change inside a dispatch.
template<class Base>
struct Event : Base {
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

    // Apply the queried node matrix to the point and the two directions.
    // Retain the X/Z spills because the output may alias the matrix.
    void world_point() {
        auto& x = s.xmm;
        gp[ecx] = gp[esp] + 0x58;
        gp[edx] = gp[edi];
        child(0x17d2ff, 0x17dd50);
        x[0] = local(0x17d304, 0x58);
        flags.scalar_compare(x[0], scalar(0x17d30a, one), true);
        {
            const Row location(*this, gp[esi]);
            x[2] = location.real(0x17d311, Field<Word>{0x30});
            x[6] = location.real(0x17d316, Field<Word>{0x38});
            x[5] = location.real(0x17d31b, Field<Word>{0x34});
        }
        const Word status = low_byte(flags.bits() | 2);
        gp[eax] = (gp[eax] & 0xffff00ff) | (status << 8);
        flags.logic(status & 0x44, 1);
        spill(0x17d324, 28, x[2]);
        spill(0x17d32a, 24, x[6]);
        if (flags.pf) {
            x[2] = product(x[0], x[2]);
            x[1] = x[0];
            x[0] = product(x[0], x[6]);
            x[1] = product(x[1], x[5]);
            x[6] = x[0];
            spill(0x17d34a, 28, x[2]);
            x[5] = x[1];
            spill(0x17d353, 24, x[6]);
        }
        x[0] = local(0x17d359, 0x74);
        x[3] = local(0x17d35f, 0x68);
        x[1] = product(x[0], x[6]);
        x[4] = product(x[3], x[5]);
        x[1] = sum(x[1], x[4]);
        x[4] = local(0x17d377, 0x5c);
        x[7] = product(x[4], x[2]);
        x[1] = sum(x[1], x[7]);
        x[1] = sum(x[1], local(0x17d388, 0x80));
        spill(0x17d391, 0x34, x[1]);
        x[1] = local(0x17d397, 0x78);
        x[7] = product(x[1], x[6]);
        x[6] = product(local(0x17d3a4, 0x6c), x[5]);
        x[7] = sum(x[7], x[6]);
        x[6] = product(local(0x17d3b2, 0x60), x[2]);
        x[7] = sum(x[7], x[6]);
        x[7] = sum(x[7], local(0x17d3c0, 0x84));
        x[2] = local(0x17d3c9, 0x7c);
        spill(0x17d3cf, 0x38, x[7]);
        x[7] = product(local(0x17d3d5, 0x70), x[5]);
        x[5] = local(0x17d3df, 0x64);
        x[5] = product(x[5], local(0x17d3e5, 28));
        x[6] = x[2];
        x[6] = product(x[6], local(0x17d3ee, 24));
        x[6] = sum(sum(x[6], x[7]), x[5]);
        x[6] = sum(x[6], local(0x17d3fc, 0x88));
        x[5] = scalar(0x17d405, gp[esi] + 16);
        spill(0x17d40a, 0x3c, x[6]);
    }
    void world_axes() {
        auto& x = s.xmm;
        x[6] = scalar(0x17d410, gp[esi] + 20);
        x[7] = product(x[0], x[6]);
        x[6] = product(x[3], x[5]);
        x[5] = scalar(0x17d423, gp[esi] + 12);
        x[7] = sum(x[7], x[6]);
        x[6] = product(x[4], x[5]);
        x[5] = scalar(0x17d433, gp[esi] + 20);
        x[7] = sum(x[7], x[6]);
        spill(0x17d43c, 0x40, x[7]);
        x[7] = local(0x17d442, 0x6c);
        x[6] = product(x[1], x[5]);
        x[5] = scalar(0x17d44f, gp[esi] + 16);
        x[7] = product(x[7], x[5]);
        x[5] = scalar(0x17d458, gp[esi] + 12);
        x[6] = sum(x[6], x[7]);
        x[7] = product(local(0x17d461, 0x60), x[5]);
        x[5] = scalar(0x17d46b, gp[esi] + 20);
        x[6] = sum(x[6], x[7]);
        x[7] = local(0x17d474, 0x70);
        spill(0x17d47a, 0x44, x[6]);
        x[6] = product(x[2], x[5]);
        x[5] = scalar(0x17d487, gp[esi] + 16);
        x[7] = product(x[7], x[5]);
        x[5] = scalar(0x17d490, gp[esi] + 12);
        x[6] = sum(x[6], x[7]);
        x[7] = product(local(0x17d499, 0x64), x[5]);
        x[5] = scalar(0x17d4a3, gp[esi] + 36);
        x[6] = sum(x[6], x[7]);
        x[7] = scalar(0x17d4ac, gp[esi] + 44);
        spill(0x17d4b1, 0x48, x[6]);
        x[6] = scalar(0x17d4b7, gp[esi] + 40);
        x[0] = product(x[0], x[7]);
        x[3] = product(x[3], x[6]);
        x[0] = sum(x[0], x[3]);
        x[4] = product(x[4], x[5]);
        x[0] = sum(x[0], x[4]);
        spill(0x17d4d0, 0x4c, x[0]);
        x[1] = product(x[1], x[7]);
        x[0] = product(local(0x17d4da, 0x6c), x[6]);
        x[1] = sum(x[1], x[0]);
        x[0] = product(local(0x17d4e8, 0x60), x[5]);
        x[1] = sum(x[1], x[0]);
        x[0] = product(local(0x17d4f6, 0x70), x[6]);
        x[2] = product(x[2], x[7]);
        x[2] = sum(x[2], x[0]);
        x[0] = product(local(0x17d508, 0x64), x[5]);
        x[2] = sum(x[2], x[0]);
        spill(0x17d516, 0x50, x[1]);
        spill(0x17d51c, 0x54, x[2]);
    }
    void local_axes() {
        gp[edx] = gp[esi] + 0x30;
        gp[eax] = load(0x17d527, gp[edx]);
        gp[ecx] = load(0x17d529, gp[edx] + 4);
        gp[edx] = load(0x17d52c, gp[edx] + 8);
        save(0x17d52f, 0x34, gp[eax]);
        save(0x17d533, 0x38, gp[ecx]);
        gp[eax] = gp[esi] + 12;
        gp[ecx] = load(0x17d53a, gp[eax]);
        save(0x17d53c, 0x40, gp[ecx]);
        save(0x17d540, 0x3c, gp[edx]);
        gp[edx] = load(0x17d544, gp[eax] + 4);
        gp[eax] = load(0x17d547, gp[eax] + 8);
        gp[ecx] = gp[esi] + 36;
        save(0x17d54d, 0x44, gp[edx]);
        gp[edx] = load(0x17d551, gp[ecx]);
        save(0x17d553, 0x48, gp[eax]);
        gp[eax] = load(0x17d557, gp[ecx] + 4);
        gp[ecx] = load(0x17d55a, gp[ecx] + 8);
        save(0x17d55d, 0x4c, gp[edx]);
        save(0x17d561, 0x50, gp[eax]);
        save(0x17d565, 0x54, gp[ecx]);
    }
    void reset_axes() {
        gp[eax] = load(0x17d575, 0x474d1c);
        gp[ecx] = load(0x17d57a, gp[eax]);
        gp[edx] = load(0x17d57c, gp[eax] + 4);
        gp[eax] = load(0x17d57f, gp[eax] + 8);
        save(0x17d582, 0x40, gp[ecx]);
        gp[ecx] = load(0x17d586, 0x474d08);
        save(0x17d58c, 0x44, gp[edx]);
        gp[edx] = load(0x17d590, gp[ecx]);
        save(0x17d592, 0x48, gp[eax]);
        gp[eax] = load(0x17d596, gp[ecx] + 4);
        gp[ecx] = load(0x17d599, gp[ecx] + 8);
        save(0x17d59c, 0x4c, gp[edx]);
        save(0x17d5a0, 0x50, gp[eax]);
        save(0x17d5a4, 0x54, gp[ecx]);
    }

    void project() {
        auto& f = s.fp;
        gp[ecx] = load(0x17d5b6, random_state);
        this->extend(0x17d5bc, gp[ebp] + 0x2c);
        gp[eax] = load(0x17d5bf, gp[ecx] + 4);
        this->extend(0x17d5c2, gp[ebp] + 0x28);
        gp[eax] = flags.product(gp[eax], 0x19660d);
        gp[eax] = flags.plus(gp[eax], 0x3c6ef35f, 4);
        store(0x17d5d0, gp[ecx] + 4, 4, gp[eax]);
        gp[eax] = flags.right(gp[eax], 16, 4, false);
        flags.logic(gp[eax], 4);
        save(0x17d5d8, 0x2c, gp[eax]);
        const auto sample = std::bit_cast<std::int32_t>(slot(0x17d5dc, 0x2c));
        f.push(static_cast<long double>(sample));
        if (less()) f.st(0) = fp::add(f.st(0), extended(0x17d5e2, 0x46a0c8));
        f.st(0) = fp::mul(f.st(0), extended(0x17d5e8, 0x46a160));
        gp[eax] = load(0x17d5ee, gp[edi] + 0x48);
        flags.minus(gp[eax], none, 4);
        std::swap(f.st(0), f.st(2));
        f.st(0) = fp::sub(f.st(0), f.st(1));
        f.st(2) = fp::mul(f.st(2), f.st(0));
        f.pop();
        std::swap(f.st(0), f.st(1));
        f.st(0) = fp::add(f.st(0), f.st(1));
        single(0x17d5fe, gp[esp] + 0x2c);
        this->discard(0x17d602);
        if (!flags.zf) child(0x17d606, 0xbcf70);
        gp[ecx] = gp[esp] + 0x2c;
        push(0x17d60f, gp[ecx]);
        gp[edx] = gp[esp] + 0x38;
        push(0x17d614, gp[edx]);
        push(0x17d615, none);
        push(0x17d617, gp[eax]);
        gp[eax] = slot(0x17d618, 0x3c);
        push(0x17d61c, gp[eax]);
        gp[ecx] = gp[edx];
        push(0x17d61f, gp[ecx]);
        push(0x17d620, 0xd800005);
        child(0x17d625, 0x16d740);
        set_low_byte(gp[ebx], 1);
    }
    bool environment() {
        gp[edx] = signed_short(read(0x17d62c, gp[ebp], 2));
        const auto target = load(0x17d630, 0x17d718 + 4 * gp[edx]);
        const auto pc = this->resolve(target, s.image);
        switch (pc) {
        case 0x17d637:
        case 0x17d654:
            gp[ecx] = slot(pc, 0x90);
            push(pc + 7, 0);
            gp[edi] = gp[esp] + 0x38;
            gp[ecx] = flags.plus(gp[ecx], 28, 4);
            child(pc + 16, 0x11e850);
            if (pc == 0x17d637) {
                set_low_byte(gp[eax], flags.minus(0, low_byte(gp[eax]), 1));
                set_low_byte(gp[eax], flags.borrow(low_byte(gp[eax]), low_byte(gp[eax]), 1));
                set_low_byte(gp[eax], flags.increment(low_byte(gp[eax]), 1, false));
            }
            low();
            gp[edi] = slot(0x17d66b, 0x90);
            return !flags.zf;
        case 0x17d674: return true;
        case 0x17d6dc: return false;
        default: throw std::runtime_error("Required original solver dispatch target unavailable");
        }
    }
    void dispatch_part() {
        auto& x = s.xmm;
        flags.logic(read(0x17d674, gp[ebp] + 0x30, 1) & 0x20, 1);
        x[0] = scalar(0x17d678, one);
        spill(0x17d680, 20, x[0]);
        if (!flags.zf) {
            x[0] = scalar(0x17d688, gp[edi] + 0x6c);
            spill(0x17d68d, 20, x[0]);
        }
        if (flags.logic(read(0x17d693, gp[ebp] + 0x34, 1) & 0x20, 1)) {
            x[1] = product(scalar(0x17d699, gp[edi] + 0x70), x[0]);
            spill(0x17d6a2, 20, x[1]);
        }
        gp[eax] = flags.logic(0, 4);
        gp[eax] = flags.right(read(0x17d6aa, gp[edi] + 2, 2), 10, 4, false);
        if (flags.logic(gp[eax] & 1, 1)) {
            flags.minus(load(0x17d6b5, gp[ebp] + 8), 0x6f626a65, 4);
            if (flags.zf) return;
        }
        gp[ecx] = slot(0x17d6be, 20);
        push(0x17d6c2, gp[ecx]);
        gp[edx] = gp[esp] + 0x44;
        push(0x17d6c7, gp[edx]);
        gp[eax] = gp[esp] + 0x3c;
        push(0x17d6cc, gp[eax]);
        push(0x17d6cd, gp[ebp]);
        push(0x17d6ce, gp[edi]);
        gp[eax] = gp[esp] + 0x60;
        set_low_byte(gp[edx], gp[ebx]);
        gp[ecx] = gp[esi];
        child(0x17d6d7, 0x17d730);
    }
    void process_location() {
        byte(ebx, 0x17d2e0, gp[ebp] + 6);
        set_low_byte(gp[ebx], flags.right(low_byte(gp[ebx]), 2, 1, false));
        gp[eax] = flags.logic(0, 4);
        gp[eax] = read(0x17d2e8, gp[esi] + 2, 2);
        set_low_byte(gp[ebx], flags.logic(gp[ebx] & 1, 1));
        flags.minus(gp[eax], 0xffff, 2);
        if (flags.zf) local_axes();
        else {
            world_point();
            world_axes();
        }
        byte(edx, 0x17d569, gp[ebp] + 6);
        set_low_byte(gp[edx], flags.logic(gp[edx] & 1, 1));
        store(0x17d56f, gp[esp] + 19, 1, gp[edx]);
        if (!flags.zf) reset_axes();
        byte(edx, 0x17d5a8, gp[ebp] + 6);
        set_low_byte(gp[edx], flags.right(low_byte(gp[edx]), 1, 1, false));
        set_low_byte(gp[edx], flags.logic(gp[edx] & 1, 1));
        store(0x17d5b0, gp[esp] + 19, 1, gp[edx]);
        if (!flags.zf) project();
        if (environment()) dispatch_part();
    }
    void part() {
        gp[esi] = load(0x17d260, gp[ebx] + 28);
        gp[ebp] = flags.product(gp[ebp], 56);
        word(eax, read(0x17d266, gp[ebp] + gp[esi] + 4, 2));
        gp[ebp] = flags.plus(gp[ebp], gp[esi], 4);
        flags.logic(gp[eax] & 0xffff, 2);
        if (less()) return;
        gp[esi] = load(0x17d276, gp[edx] + 12);
        gp[ecx] = signed_short(gp[eax] & 0xffff);
        flags.minus(gp[ecx], gp[esi], 4);
        if (!less()) return;
        flags.minus(load(0x17d284, gp[ebp] + 16), none, 4);
        if (flags.zf) return;
        flags.minus(gp[eax] & 0xffff, 0xffff, 2);
        if (flags.zf) return;
        byte(edx, 0x17d298, gp[edi] + 2);
        word(eax, read(0x17d29b, gp[ebp] + 2, 2));
        set_low_byte(gp[edx], flags.right(low_byte(gp[edx]), 5, 1, false));
        set_low_byte(gp[edx], flags.logic(gp[edx] & 1, 1));
        store(0x17d2a5, gp[esp] + 19, 1, gp[edx]);
        flags.minus(gp[eax] & 0xffff, flags.zf ? 2 : 1, 2);
        set_low_byte(gp[eax], !flags.zf);
        if (!low()) return;
        gp[eax] = load(0x17d2c0, gp[edi] + 0x7c + 4 * gp[ecx]);
        push(0x17d2c4, 0);
        gp[ecx] = gp[esp] + 0x24;
        push(0x17d2ca, gp[ecx]);
        push(0x17d2cb, gp[edi]);
        save(0x17d2cc, 0x2c, gp[eax]);
        child(0x17d2d0, 0x17dce0);
        gp[esi] = gp[eax];
        if (!flags.logic(gp[esi], 4)) return;
        do {
            process_location();
            push(0x17d6dc, 0);
            gp[ecx] = gp[esp] + 0x24;
            push(0x17d6e2, gp[ecx]);
            push(0x17d6e3, gp[edi]);
            child(0x17d6e4, 0x17dce0);
            gp[esi] = gp[eax];
        } while (flags.logic(gp[esi], 4));
        gp[ebx] = slot(0x17d6f3, 0x30);
    }
    void execute() {
        gp[esp] = flags.minus(gp[esp], 0x7c, 4);
        gp[ecx] = load(0x17d213, definition_table);
        push(0x17d219, gp[ebx]);
        push(0x17d21a, gp[ebp]);
        push(0x17d21b, gp[edi]);
        gp[edi] = slot(0x17d21c, 0x8c);
        gp[ebx] = signed_short(read(0x17d223, gp[edi] + 0x5c, 2));
        gp[eax] = load(0x17d227, gp[edi] + 4);
        gp[ebx] = flags.product(gp[ebx], 56);
        gp[eax] = definition_index(gp[eax]);
        gp[edx] = load(0x17d235, gp[eax] + gp[ecx] + 8);
        gp[ecx] = load(0x17d239, gp[edx] + 24);
        gp[eax] = load(0x17d23c, gp[ebx] + gp[ecx] + 24);
        gp[ebx] = flags.plus(gp[ebx], gp[ecx], 4);
        gp[ebp] = flags.logic(0, 4);
        flags.minus(gp[eax], gp[ebp], 4);
        save(0x17d246, 0x24, gp[edx]);
        save(0x17d24a, 0x2c, gp[ebx]);
        save(0x17d24e, 0x20, gp[ebp]);
        if (!flags.zf && !less()) {
            push(0x17d258, gp[esi]);
            for (;;) {
                part();
                gp[eax] = slot(0x17d6f7, 0x24);
                gp[eax] = flags.increment(gp[eax], 4, false);
                gp[ebp] = signed_short(gp[eax] & 0xffff);
                save(0x17d6ff, 0x24, gp[eax]);
                flags.minus(gp[ebp], load(0x17d703, gp[ebx] + 24), 4);
                if (!less()) break;
                gp[edx] = slot(0x17d25b, 0x28);
            }
            gp[esi] = pop(0x17d70c);
        }
        gp[edi] = pop(0x17d70d);
        gp[ebp] = pop(0x17d70e);
        gp[ebx] = pop(0x17d70f);
        gp[esp] = flags.plus(gp[esp], 0x7c, 4);
        finish(0x17d713, 4);
    }
};
} // namespace halo2::native_effect_runtime
