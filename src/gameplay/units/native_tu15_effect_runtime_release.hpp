#pragma once

#include "gameplay/units/native_tu15_effect_runtime_call.hpp"

namespace halo2::native_effect_runtime {
// The event attachment callbacks run before the location datums, element
// list and slot array are released. Each stage may alter the following one.
template<Word Entry, class Base>
struct Release : Base {
    using Base::Base;
    using Base::s;
    using Base::gp;
    using Base::flags;
    using Base::read;
    using Base::load;
    using Base::slot;
    using Base::save;
    using Base::store;
    using Base::push;
    using Base::pop;
    using Base::finish;
    using Base::child;
    using Base::signed_short;
    using Base::index;
    using Base::offset;
    using Base::less;
    using Base::word;
    using Base::positive;
    using Row = typename Base::Row;

    void reset_attachments() {
        gp[eax] = slot(0x17a030, 4);
        gp[ecx] = load(0x17a034, gp[eax] + 4);
        gp[edx] = load(0x17a037, definition_table);
        gp[ecx] = index(gp[ecx]);
        gp[esp] = flags.minus(gp[esp], 8, 4);
        gp[ecx] = flags.shift(gp[ecx], 4, 4);
        push(0x17a049, gp[ebp]);
        gp[ebp] = load(0x17a04a, gp[ecx] + gp[edx] + 8);
        gp[eax] = flags.right(load(0x17a04e, gp[ebp]), 5, 4, false);
        if (flags.logic(gp[eax] & 1, 1)) {
            gp[ecx] = load(0x17a05c, gp[ebp] + 0x14);
            gp[eax] = flags.logic(0, 4);
            flags.minus(gp[ecx], gp[eax], 4);
            save(0x17a063, 8, gp[eax]);
            if (!flags.zf && !less()) events();
        }
        gp[ebp] = pop(0x17a0e3);
        gp[esp] = flags.plus(gp[esp], 8, 4);
        finish(0x17a0e7, 4);
    }
    void events() {
        s.xmm[4] = _mm_setzero_ps();
        push(0x17a06c, gp[ebx]);
        push(0x17a06d, gp[esi]);
        save(0x17a06e, 12, gp[eax]);
        push(0x17a072, gp[edi]);
        // Both event and part counts are live and can change at the call.
        do {
            gp[esi] = load(0x17a073, gp[ebp] + 0x18);
            gp[ecx] = slot(0x17a076, 0x10);
            gp[eax] = load(0x17a07a, gp[esi] + gp[ecx] + 0x18);
            gp[esi] = flags.plus(gp[esi], gp[ecx], 4);
            gp[ebx] = flags.logic(0, 4);
            if (positive(gp[eax])) parts();
            gp[eax] = slot(0x17a0c5, 0x14);
            gp[edx] = slot(0x17a0c9, 0x10);
            gp[ecx] = load(0x17a0cd, gp[ebp] + 0x14);
            gp[eax] = flags.increment(gp[eax], 4, false);
            gp[edx] = flags.plus(gp[edx], 0x38, 4);
            flags.minus(gp[eax], gp[ecx], 4);
            save(0x17a0d6, 0x14, gp[eax]);
            save(0x17a0da, 0x10, gp[edx]);
        } while (less());
        gp[edi] = pop(0x17a0e0);
        gp[esi] = pop(0x17a0e1);
        gp[ebx] = pop(0x17a0e2);
    }
    void parts() {
        gp[edi] = flags.logic(0, 4);
        do {
            gp[eax] = load(0x17a090, gp[esi] + 0x1c);
            bool reset{};
            {
                const Row part(*this, gp[eax] + gp[edi]);
                gp[ecx] = part.get(0x17a093, Field<Word>{12});
                gp[eax] = flags.plus(gp[eax], gp[edi], 4);
                flags.minus(gp[ecx], 0x7464746c, 4);
                if (flags.zf) {
                    gp[eax] = part.get(0x17a0a1, Field<Word>{16});
                    flags.minus(gp[eax], none, 4);
                    reset = !flags.zf;
                }
            }
            if (reset) {
                gp[ecx] = slot(0x17a0a9, 0x1c);
                gp[edx] = load(0x17a0ad, gp[ecx] + 0x48);
                push(0x17a0b0, gp[edx]);
                push(0x17a0b1, gp[eax]);
                s.xmm[1] = s.xmm[4];
                child(0x17a0b5, 0xc6120);
            }
            gp[eax] = load(0x17a0ba, gp[esi] + 0x18);
            gp[ebx] = flags.increment(gp[ebx], 4, false);
            gp[edi] = flags.plus(gp[edi], 0x38, 4);
            flags.minus(gp[ebx], gp[eax], 4);
        } while (less());
    }
    void reset_elements() {
        gp[eax] = slot(0x17a2f0, 4);
        push(0x17a2f4, gp[ebp]);
        gp[ebp] = gp[eax] + 0x100;
        push(0x17a2fb, gp[esi]);
        gp[esi] = load(0x17a2fc, gp[ebp]);
        gp[edx] = flags.logic(none, 4);
        flags.minus(gp[esi], gp[edx], 4);
        if (!flags.zf) {
            push(0x17a306, gp[ebx]);
            push(0x17a307, gp[edi]);
            gp[ebx] = gp[eax] + 0xfc;
            do {
                gp[eax] = load(0x17a310, element_pool);
                gp[edi] = load(0x17a315, gp[eax] + 0x44);
                gp[ecx] = offset(gp[esi], element_size);
                gp[ecx] = flags.plus(gp[ecx], gp[edi], 4);
                gp[edi] = load(0x17a325, gp[ecx] + 0x3c);
                push(0x17a328, gp[ebp]);
                child(0x17a329, 0x177fa0);
                push(0x17a32e, gp[esi]);
                child(0x17a32f, 0x177020);
                flags.minus(gp[edi], none, 4);
                gp[esi] = gp[edi];
            } while (!flags.zf);
            gp[eax] = slot(0x17a33b, 0x14);
            gp[edx] = flags.logic(gp[edx] | gp[edi], 4);
            gp[edi] = pop(0x17a341);
            gp[ebx] = pop(0x17a342);
        }
        gp[esi] = pop(0x17a343);
        store(0x17a344, gp[eax] + 0xfc, 4, gp[edx]);
        store(0x17a34a, gp[ebp], 4, gp[edx]);
        gp[eax] = flags.plus(gp[eax], 0x110, 4);
        gp[ecx] = 16;
        gp[ebp] = pop(0x17a357);
        do {
            store(0x17a360, gp[eax], 4, 0);
            store(0x17a366, gp[eax] + 4, 4, gp[edx]);
            gp[eax] = flags.plus(gp[eax], 8, 4);
            gp[ecx] = flags.increment(gp[ecx], 4, true);
        } while (!flags.zf);
        finish(0x17a36f, 4);
    }
    bool valid_salt() {
        gp[edi] = load(0x17a3a3, gp[ebx] + 0x24);
        gp[edi] = flags.product(gp[edi], gp[eax]);
        word(eax, read(0x17a3a9, gp[edi] + gp[edx], 2));
        gp[edi] = flags.plus(gp[edi], gp[edx], 4);
        if (!flags.logic(gp[eax] & 0xffff, 2)) return false;
        gp[edx] = signed_short(gp[eax] & 0xffff);
        gp[ecx] = flags.right(gp[esi], 16, 4, true);
        flags.minus(gp[edx], gp[ecx], 4);
        return flags.zf;
    }
    void release() {
        push(0x17a380, gp[esi]);
        gp[esi] = gp[eax];
        flags.minus(gp[esi], none, 4);
        if (!flags.zf) {
            push(0x17a38c, gp[ebx]);
            gp[ebx] = load(0x17a38d, effect_pool);
            gp[ecx] = load(0x17a393, gp[ebx] + 0x38);
            gp[eax] = index(gp[eax]);
            flags.minus(gp[eax], gp[ecx], 4);
            if (less()) {
                gp[edx] = load(0x17a39f, gp[ebx] + 0x44);
                push(0x17a3a2, gp[edi]);
                if (valid_salt()) return release_record();
                gp[edi] = pop(0x17a40d);
            }
            gp[ebx] = pop(0x17a40e);
        }
        gp[esi] = pop(0x17a40f);
        finish(0x17a410);
    }
    void release_record() {
        child(0x17a3c0, 0x17a420);
        gp[eax] = load(0x17a3c5, gp[edi] + 8);
        flags.minus(gp[eax], none, 4);
        if (!flags.zf) {
            gp[ecx] = load(0x17a3cd, 0x4f9b5c);
            gp[edx] = load(0x17a3d3, gp[ecx] + 0x44);
            gp[eax] = index(gp[eax]) * 3;
            const Word address = gp[edx] + gp[eax] * 8 + 4;
            const Word bits = read(0x17a3de, address, 1);
            store(0x17a3de, address, 1, flags.logic(bits | 2, 1));
            gp[eax] = address;
            store(0x17a3e7, gp[edi] + 8, 4, none);
        }
        push(0x17a3ee, gp[edi]);
        child(0x17a3ef, 0x17a030);
        gp[eax] = gp[esi];
        child(0x17a3f6, 0x17a230);
        push(0x17a3fb, gp[edi]);
        child(0x17a3fc, 0x17a2f0);
        gp[edi] = pop(0x17a401);
        gp[edx] = gp[ebx];
        gp[ebx] = pop(0x17a404);
        gp[eax] = gp[esi];
        gp[esi] = pop(0x17a407);
        // The final datum deletion owns the caller's return address.
        this->publish(0x17a408);
        this->in_child = true;
        this->route(s, 0x16e8a0, 0x17a408);
        this->in_child = false;
    }
    void execute() {
        if constexpr (Entry == 0x17a030) reset_attachments();
        else if constexpr (Entry == 0x17a2f0) reset_elements();
        else if constexpr (Entry == 0x17a380) release();
        else static_assert(Entry == 0);
    }
};
} // namespace halo2::native_effect_runtime
