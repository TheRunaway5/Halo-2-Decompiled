#pragma once

#include "gameplay/units/native_tu15_effect_runtime_call.hpp"

namespace halo2::native_effect_runtime {
constexpr Word object_headers = 0x4ecbd0;
constexpr Field<Word> transition_id{0x250}, sequence_id{0x254}, progress{0x258};

// Ancillary object, animation and notification paths in the same unit.
// Dynamic targets are read at the original call site after the argument push.
template<Word Entry, class Base>
struct Transition : Base {
    using Base::Base;
    using Base::s;
    using Base::gp;
    using Base::flags;
    using Base::read;
    using Base::load;
    using Base::slot;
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
    using Base::less;
    using Base::word;
    using Base::byte;
    using Base::low;
    using Base::local;
    using Row = typename Base::Row;
    using Base::signed_byte;

    void notify_release() {
        push(0x1e10f0, gp[ecx]);
        push(0x1e10f1, gp[esi]);
        gp[eax] = gp[esp] + 7;
        push(0x1e10f6, gp[eax]);
        gp[esi] = gp[ecx];
        child(0x1e10f9, 0x315c90);
        flags.minus(read(0x1e10fe, gp[eax], 1), 0, 1);
        if (flags.zf) {
            gp[eax] = load(0x1e1103, gp[esi] + 0x44);
            if (flags.logic(gp[eax], 4)) {
                gp[ecx] = gp[esi];
                child(0x1e110c, 0x315cb0);
            }
        }
        gp[ecx] = load(0x1e1111, gp[esi] + 0x3c);
        gp[eax] = slot(0x1e1114, 12);
        gp[edx] = load(0x1e1118, gp[ecx]);
        push(0x1e111a, gp[eax]);
        const Word target = load(0x1e111b, gp[edx] + 0x50);
        push(0x1e111b, 0x1e111e);
        this->enter(target, [&](auto& state) {
            this->in_child = true;
            this->route(state, target, 0x1e111b);
            this->in_child = false;
        });
        if (!admitted<Entry, 0x1e1120>(s, this->cursor)) throw typename Base::Resume{0x1e111e};
        gp[esi] = pop(0x1e111e);
        gp[ecx] = pop(0x1e111f);
        finish(0x1e1120, 4);
    }
    void unlink_object() {
        flags.minus(load(0xc0680, gp[edx]), none, 4);
        if (!flags.zf) {
            gp[eax] = load(0xc0685, object_headers);
            push(0xc068a, gp[esi]);
            gp[esi] = load(0xc068b, gp[eax] + 0x44);
            do {
                gp[ecx] = load(0xc0690, gp[edx]);
                gp[eax] = index(gp[ecx]);
                flags.minus(gp[ecx], gp[edi], 4);
                gp[eax] *= 3;
                gp[eax] = load(0xc069e, gp[esi] + 8 + 4 * gp[eax]);
                if (flags.zf) {
                    gp[ecx] = load(0xc06ae, gp[eax] + 12);
                    store(0xc06b1, gp[edx], 4, gp[ecx]);
                    store(0xc06b3, gp[eax] + 12, 4, none);
                    gp[esi] = pop(0xc06ba);
                    return finish(0xc06bb);
                }
                gp[edx] = gp[eax] + 12;
                flags.minus(load(0xc06a7, gp[edx]), none, 4);
            } while (!flags.zf);
            gp[esi] = pop(0xc06ac);
            return finish(0xc06ad);
        }
        finish(0xc06bb);
    }
    void filter_state() {
        gp[edx] = load(0x10a8d0, object_headers);
        gp[edx] = load(0x10a8d6, gp[edx] + 0x44);
        gp[eax] = this->object_index(gp[ecx]);
        gp[eax] = load(0x10a8e3, gp[edx] + 8 + 4 * gp[eax]);
        gp[eax] = load(0x10a8e7, gp[eax] + 0x178);
        flags.minus(gp[eax], 7, 4);
        if (!less()) {
            flags.minus(gp[eax], 8, 4);
            if (flags.zf || less()) return finish(0x10a906);
            flags.minus(gp[eax], 10, 4);
            if (flags.zf) return finish(0x10a906);
        }
        push(0x10a8fc, 1);
        push(0x10a8fe, 0);
        push(0x10a900, gp[ecx]);
        child(0x10a901, 0x10a980);
        finish(0x10a906);
    }
    void update_sequence() {
        gp[eax] = slot(0x10af40, 4);
        gp[ecx] = load(0x10af44, object_headers);
        gp[edx] = load(0x10af4a, gp[ecx] + 0x44);
        gp[esp] = flags.minus(gp[esp], 0xb0, 4);
        gp[eax] = index(gp[eax]);
        push(0x10af58, gp[ebx]);
        gp[eax] *= 3;
        push(0x10af5c, gp[ebp]);
        gp[ebp] = load(0x10af5d, gp[edx] + 8 + 4 * gp[eax]);
        gp[eax] = load(0x10af61, gp[ebp] + transition_id.offset);
        push(0x10af67, gp[esi]);
        gp[esi] = flags.logic(none, 4);
        this->clear_low(gp[ebx]);
        flags.minus(gp[eax], gp[esi], 4);
        if (!flags.zf) {
            flags.minus(read(0x10af75, gp[ebp] + sequence_id.offset + 2, 2), gp[esi] & 0xffff, 2);
            if (!flags.zf) evaluate();
        }
        gp[esi] = pop(0x10b04c);
        gp[ebp] = pop(0x10b04d);
        set_low_byte(gp[eax], low_byte(gp[ebx]));
        gp[ebx] = pop(0x10b050);
        gp[esp] = flags.plus(gp[esp], 0xb0, 4);
        finish(0x10b057, 4);
    }
    void evaluate() {
        push(0x10af82, gp[edi]);
        gp[eax] = gp[esp] + 0x30;
        child(0x10af87, 0x1d3180);
        gp[edi] = load(0x10af8c, gp[ebp] + transition_id.offset);
        gp[edx] = gp[esi];
        push(0x10af94, 1);
        gp[esi] = gp[eax];
        child(0x10af98, 0x1d3380);
        const bool ready = low();
        gp[edi] = pop(0x10af9f);
        if (!ready || !sample()) {
            gp[eax] = slot(0x10b037, 0xc0);
            child(0x10b03e, 0x10acb0);
        }
        gp[eax] = gp[esp] + 0x2c;
        child(0x10b047, 0x1d3350);
    }
    bool sample() {
        gp[ecx] = gp[esp] + 12;
        child(0x10afaa, 0x1ce5d0);
        gp[ecx] = slot(0x10afaf, 0x94);
        flags.minus(gp[ecx], none, 4);
        gp[eax] = load(0x10afb9, gp[ebp] + sequence_id.offset);
        if (flags.zf) return false;
        for (Word pc = 0x10afc1; pc < 0x10afc9; pc += 2) push(pc, none);
        push(0x10afc9, gp[eax]);
        gp[edx] = 0x4201;
        gp[eax] = gp[esp] + 0x20;
        child(0x10afd3, 0x1ce720);
        if (!low()) return false;
        auto& time = s.xmm[0];
        time = scalar(0x10afdc, gp[ebp] + progress.offset);
        time = product(time, scalar(0x10afe4, 0x46a20c));
        push(0x10afec, gp[ecx]);
        gp[eax] = gp[esp] + 0x10;
        spill(0x10aff1, 0, time);
        child(0x10aff6, 0x1ce810);
        gp[eax] = slot(0x10affb, 0xc0);
        push(0x10b002, gp[eax]);
        push(0x10b003, 0x10ae90);
        gp[edx] = gp[esp] + 0x14;
        gp[ecx] = gp[esi];
        child(0x10b00e, 0x1d3860);
        byte(ebx, 0x10b013, gp[esp] + 0x1d);
        time = local(0x10b017, 0x28);
        time = product(time, scalar(0x10b01d, 0x46a17c));
        const Word done = flags.right(low_byte(gp[ebx]), 3, 1, false);
        set_low_byte(gp[ebx], flags.logic(~done & 1, 1));
        write_scalar(0x10b02d, gp[ebp] + progress.offset, time);
        return !flags.zf;
    }
    void notify_hands() {
        gp[eax] = slot(0xcc1e0, 12);
        flags.logic(gp[eax], 4);
        push(0xcc1e6, gp[ebp]);
        gp[ebp] = slot(0xcc1e7, 12);
        if (!flags.zf) {
            gp[eax] = slot(0xcc1f1, 8);
            push(0xcc1f5, gp[esi]);
            gp[eax] = index(gp[eax]);
            gp[esi] = gp[eax] * 3;
            push(0xcc1fe, gp[edi]);
            gp[edi] = load(0xcc1ff, object_headers);
            gp[eax] = load(0xcc205, gp[edi] + 0x44);
            gp[esi] = flags.shift(gp[esi], 2, 4);
            if (select_hand()) notify_action();
            gp[edi] = pop(0xcc303);
            gp[esi] = pop(0xcc304);
        }
        gp[ebp] = pop(0xcc305);
        finish(0xcc306, 12);
    }
    bool select_hand() {
        gp[ecx] = load(0xcc20b, gp[eax] + gp[esi] + 8);
        {
            const Row unit(*this, gp[ecx]);
            word(edx, signed_byte(unit.get(0xcc20f, Field<std::uint8_t>{0x212})));
            gp[eax] = flags.logic(none, 4);
            flags.minus(gp[edx] & 0xffff, none, 2);
            if (!flags.zf) {
                gp[edx] = signed_short(gp[edx] & 0xffff);
                gp[eax] = unit.get(0xcc223, Field<Word>{0x218 + 4 * gp[edx]});
            }
        }
        flags.minus(gp[ebp], gp[eax], 4);
        gp[eax] = load(0xcc22c, gp[edi] + 0x44);
        gp[eax] = load(0xcc22f, gp[eax] + gp[esi] + 8);
        word(ecx, signed_byte(read(0xcc233, gp[eax] + 0x213, 1)));
        push(0xcc23b, gp[ebx]);
        set_low_byte(gp[ebx], flags.zf);
        gp[edx] = flags.logic(none, 4);
        flags.minus(gp[ecx] & 0xffff, none, 2);
        if (!flags.zf) {
            gp[ecx] = signed_short(gp[ecx] & 0xffff);
            gp[edx] = load(0xcc24b, gp[eax] + 0x218 + 4 * gp[ecx]);
        }
        flags.minus(gp[ebp], gp[edx], 4);
        set_low_byte(gp[eax], flags.zf);
        const bool primary = low(ebx);
        gp[ebx] = pop(0xcc259);
        if (!primary && !low()) return false;
        gp[eax] = slot(primary ? 0xcc25c : 0xcc29f, 0x18);
        gp[eax] = flags.increment(gp[eax], 4, true);
        flags.minus(gp[eax], 7, 4);
        if (!flags.cf && !flags.zf) return false;
        const Word target = load(primary ? 0xcc26a : 0xcc2a9,
                                 (primary ? 0xcc30c : 0xcc32c) + 4 * gp[eax]);
        const Word branch = this->resolve(target, s.image);
        if (branch == 0xcc303) return false;
        // Keep the two authored dispatch tables distinct, including their
        // shared return target and rejection of a cross-table target.
        constexpr Word ids[]{4, 5, 2, 3, 6, 7};
        const Word offset = branch - (primary ? 0xcc271 : 0xcc2b0);
        if (offset % 7 || offset / 7 >= std::size(ids))
            throw std::runtime_error("Required original solver dispatch target unavailable");
        gp[edi] = ids[offset / 7] + (primary ? 0 : 10);
        return true;
    }
    void notify_action() {
        gp[edx] = slot(0xcc2d8, 0x10);
        push(0xcc2dc, gp[edx]);
        gp[ecx] = gp[edi];
        child(0xcc2df, 0xe8e10);
        gp[eax] = load(0xcc2e4, object_headers);
        gp[ecx] = load(0xcc2e9, gp[eax] + 0x44);
        gp[esi] = load(0xcc2ec, gp[ecx] + gp[esi] + 8);
        gp[eax] = load(0xcc2f0, gp[esi] + 0x24c);
        flags.minus(gp[eax], none, 4);
        if (!flags.zf) {
            push(0xcc2fb, gp[eax]);
            gp[ecx] = gp[edi];
            child(0xcc2fe, 0xe8e10);
        }
    }
    void execute() {
        if constexpr (Entry == 0x1e10f0) notify_release();
        else if constexpr (Entry == 0xc0680) unlink_object();
        else if constexpr (Entry == 0x10a8d0) filter_state();
        else if constexpr (Entry == 0x10af40) update_sequence();
        else if constexpr (Entry == 0xcc1e0) notify_hands();
        else static_assert(Entry == 0);
    }
};
} // namespace halo2::native_effect_runtime
