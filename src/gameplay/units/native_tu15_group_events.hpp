#pragma once

#include "gameplay/units/native_tu15_effect_runtime_call.hpp"
#include <cstddef>

namespace halo2::native_tu15_group_events {
using namespace native_object_tick_detail::boundary;
using native_effect_runtime::Word;
using native_effect_runtime::none;

struct Group {
    std::uint16_t salt, flags;
    float value;
    Word reserved;
};
static_assert(sizeof(Group) == 12 && offsetof(Group, value) == 4);

template<Word Entry, class Base>
struct Event : Base {
    using Base::Base;
    using Base::gp;
    using Base::s;
    using Base::flags;
    using Base::load;
    using Base::read;
    using Base::store;
    using Base::save;
    using Base::slot;
    using Base::word;
    using Base::push;
    using Base::pop;
    using Base::child;
    using Base::less;
    using Base::finish;

    // Assemble the packed 24-byte event after its two object references.
    // The original clears unaligned words first. Interleaved argument reads
    // are significant for aliases, including data in the caller's frame.
    void publish_event() {
        gp[ebx] = flags.logic(0, 4);
        save(0xb266f, 22, 0);
        save(0xb2673, 26, 0);
        save(0xb2677, 12, gp[esi]);
        word(esi, read(0xb267b, gp[esp] + 48, 2));
        save(0xb2680, 30, 0);
        store(0xb2684, gp[esp] + 22, 2, gp[esi] & 0xffff);
        gp[esi] = load(0xb2689, gp[ecx]);
        save(0xb268b, 34, 0);
        flags.minus(gp[edx], gp[eax], 4);
        save(0xb2691, 24, gp[esi]);
        gp[esi] = load(0xb2695, gp[ecx] + 4);
        gp[ecx] = load(0xb2698, gp[ecx] + 8);
        save(0xb269b, 16, gp[edx]);
        set_low_byte(gp[edx], !flags.zf);
        flags.logic(gp[edi], 4);
        save(0xb26a4, 38, 0);
        store(0xb26a8, gp[esp] + 42, 2, 0);
        save(0xb26ad, 28, gp[esi]);
        save(0xb26b1, 32, gp[ecx]);
        store(0xb26b5, gp[esp] + 20, 1, low_byte(gp[edx]));
        if (flags.zf) {
            word(ecx, read(0xb26ca, 0x474c24, 2));
            save(0xb26d1, 36, gp[eax]);
            store(0xb26d5, gp[esp] + 40, 2, gp[eax] & 0xffff);
            store(0xb26da, gp[esp] + 42, 2, gp[ecx] & 0xffff);
        } else {
            gp[ecx] = load(0xb26bb, gp[edi]);
            gp[edx] = load(0xb26bd, gp[edi] + 4);
            save(0xb26c0, 36, gp[ecx]);
            save(0xb26c4, 40, gp[edx]);
        }
        gp[edx] = load(0xb26df, 0x4db638);
        push(0xb26e5, gp[edx]);
        gp[ecx] = gp[esp] + 24;
        push(0xb26ea, gp[ecx]);
        push(0xb26eb, 24);
        gp[edx] = gp[esp] + 24;
        push(0xb26f1, gp[edx]);
        push(0xb26f2, 2);
        push(0xb26f4, 3);
        child(0xb26f6, 0xb8050);
    }

    bool event_mode() {
        // Rejected modes leave the comparison flags live if restoring
        // the saved register faults. Only modes 4 and 5 reach subtraction.
        flags.minus(gp[eax], 4, 4);
        if (less()) return false;
        flags.minus(gp[eax], 5, 4);
        if (!flags.zf && !less()) return false;
        gp[eax] = flags.minus(gp[eax] - 2, 2, 4);
        return !flags.zf;
    }

    void object_event() {
        gp[esp] = flags.minus(gp[esp], 32, 4);
        push(0xb2613, gp[esi]);
        gp[esi] = gp[eax];
        gp[eax] = load(0xb2616, 0x4f3218);
        gp[eax] = this->signed_byte(read(0xb261b, gp[eax] + 12, 1));
        if (event_mode()) {
            push(0xb2643, gp[ebx]);
            gp[ebx] = load(0xb2644, 0x4ecbd0);
            gp[ebx] = load(0xb264a, gp[ebx] + 0x44);
            gp[eax] = this->object_index(gp[esi]);
            gp[ebx] = load(0xb2657, gp[ebx] + 4 * gp[eax] + 8);
            push(0xb265b, gp[ebp]);
            gp[ebp] = load(0xb265c, gp[ebx] + 0xd4);
            gp[eax] = flags.logic(none, 4);
            flags.minus(gp[ebp], gp[eax], 4);
            if (!flags.zf) publish_event();
            gp[ebp] = pop(0xb26fb);
            gp[ebx] = pop(0xb26fc);
        }
        gp[esi] = pop(0xb26fd);
        gp[esp] = flags.plus(gp[esp], 32, 4);
        finish(0xb2701, 4);
    }

    void clamp_value() {
        auto& x = s.xmm;
        x[1] = _mm_setzero_ps();
        x[0] = this->local(0x10c293, 8);
        gp[esp] = flags.minus(gp[esp], 20, 4);
        this->clear_low(gp[edx]);
        flags.scalar_compare(x[1], x[0], false);
        push(0x10c2a1, gp[ebp]);
        gp[ebp] = slot(0x10c2a2, 28);
        if (!flags.cf && !flags.zf) this->spill(0x10c2a8, 32, x[1]);
        else {
            x[2] = this->scalar(0x10c2b0, native_effect_runtime::one);
            flags.scalar_compare(x[0], x[2], false);
            if (flags.cf || flags.zf) return;
            this->spill(0x10c2bd, 32, x[2]);
        }
        x[0] = this->local(0x10c2c3, 32);
    }

    bool accept_change() {
        flags.minus(gp[ebp], none, 4);
        if (flags.zf) return false;
        gp[ecx] = load(0x10c2d2, 0x4ecbf8);
        gp[ecx] = load(0x10c2d8, gp[ecx] + 0x44);
        gp[eax] = this->object_index(gp[ebp]);
        const Word group = gp[ecx] + gp[eax] * 4;
        s.xmm[2] = this->scalar(0x10c2e5, group + offsetof(Group, value));
        gp[ecx] = group;
        // LAHF followed by TEST AH,44h distinguishes equality from an
        // unordered comparison. Do not turn a NaN into a clamped endpoint.
        flags.scalar_compare(s.xmm[2], s.xmm[0], true);
        gp[eax] = (gp[eax] & ~0xff00u) | (((flags.bits() | 2u) & 255) << 8);
        flags.logic((gp[eax] >> 8) & 0x44, 1);
        if (!flags.pf) return false;
        gp[eax] = flags.logic(0, 4);
        word(eax, read(0x10c2fd, group + offsetof(Group, flags), 2));
        if (flags.logic(gp[eax] & 1, 1) && flags.logic(gp[eax] & 2, 1)) return false;
        return true;
    }

    void notify_device() {
        gp[eax] = load(0x10c360, gp[esi]);
        gp[ecx] = load(0x10c362, native_effect_runtime::definition_table);
        gp[edi] = slot(0x10c368, 28);
        gp[eax] = this->definition_index(gp[eax]);
        gp[eax] = load(0x10c374, gp[ecx] + gp[eax] + 8);
        flags.minus(load(0x10c378, gp[esi] + 0x130), gp[ebp], 4);
        if (flags.zf) {
            flags.scalar_compare(s.xmm[0], s.xmm[1], false);
            if (!flags.cf && !flags.zf) gp[eax] = load(0x10c385, gp[eax] + 0x108);
            else gp[eax] = load(0x10c38d, gp[eax] + 0x100);
            gp[edx] = gp[edi];
            child(0x10c395, 0x10ca30);
            gp[eax] = gp[edi];
            child(0x10c39c, 0xb9390);
            s.xmm[1] = _mm_setzero_ps();
            s.xmm[0] = this->local(0x10c3a4, 44);
        }
        flags.minus(load(0x10c3aa, gp[esi] + 0x13c), gp[ebp], 4);
        if (flags.zf) {
            gp[eax] = this->index(gp[edi]);
            gp[edx] = gp[eax] * 3;
            gp[eax] = load(0x10c3bc, 0x4ecbd0);
            gp[ecx] = load(0x10c3c1, gp[eax] + 0x44);
            gp[eax] = load(0x10c3c4, gp[ecx] + gp[edx] * 4 + 8);
            gp[eax] = load(0x10c3c8, gp[eax] + 0xd4);
            flags.minus(gp[eax], none, 4);
            if (!flags.zf) {
                push(0x10c3d3, 0x800);
                push(0x10c3d8, gp[eax]);
                child(0x10c3d9, 0xb7e50);
            }
            gp[eax] = gp[edi];
            child(0x10c3e0, 0xb9390);
        }
    }

    void group_change() {
        clamp_value();
        if (!accept_change()) {
            set_low_byte(gp[eax], low_byte(gp[edx]));
            gp[ebp] = pop(0x10c416);
            gp[esp] = flags.plus(gp[esp], 20, 4);
            return finish(0x10c41a, 8);
        }
        push(0x10c30d, gp[ebx]);
        push(0x10c30e, gp[esi]);
        gp[edx] = gp[esp] + 16;
        gp[eax] = flags.logic(gp[eax] | 2, 4);
        push(0x10c316, gp[edx]);
        store(0x10c317, gp[ecx] + offsetof(Group, flags), 2, gp[eax] & 0xffff);
        this->write_scalar(0x10c31b, gp[ecx] + offsetof(Group, value), s.xmm[0]);
        set_low_byte(gp[ebx], 1);
        save(0x10c322, 32, 0x86868686);
        save(0x10c32a, 20, 0x380);
        store(0x10c332, gp[esp] + 24, 1, 0);
        store(0x10c337, gp[esp] + 26, 2, 0);
        save(0x10c33e, 28, none);
        child(0x10c346, 0xbcee0);
        gp[esi] = gp[eax];
        flags.logic(gp[esi], 4);
        save(0x10c34f, 12, gp[esi]);
        const bool any = !flags.zf;
        if (any) {
            push(0x10c359, gp[edi]);
            do {
                notify_device();
                gp[edx] = gp[esp] + 20;
                push(0x10c3e9, gp[edx]);
                child(0x10c3ea, 0xbcee0);
                gp[esi] = gp[eax];
                flags.logic(gp[esi], 4);
                save(0x10c3f3, 16, gp[esi]);
            } while (!flags.zf);
            gp[edi] = pop(0x10c3fd);
        }
        gp[esi] = pop(any ? 0x10c3fe : 0x10c409);
        set_low_byte(gp[eax], low_byte(gp[ebx]));
        gp[ebx] = pop(any ? 0x10c401 : 0x10c40c);
        gp[ebp] = pop(any ? 0x10c402 : 0x10c40d);
        gp[esp] = flags.plus(gp[esp], 20, 4);
        finish(any ? 0x10c406 : 0x10c411, 8);
    }
};

template<Word Entry, Word End, class State, class Route>
Word bridge(State& state, Route route) {
    static const bool reference = native_small_queries_detail::flag("HALO2_REFERENCE_GROUP_EVENTS");
    if (reference) return none;
    using Base = native_effect_runtime::Call<Entry, End, State, Route>;
    Event<Entry, Base> event(state, nullptr, nullptr, route);
    return event.run([&] {
        if constexpr (Entry == 0xb2610) event.object_event();
        else if constexpr (Entry == 0x10c290) event.group_change();
        else static_assert(Entry == 0, "Unknown TU1.5 event entry");
    });
}
} // namespace halo2::native_tu15_group_events
