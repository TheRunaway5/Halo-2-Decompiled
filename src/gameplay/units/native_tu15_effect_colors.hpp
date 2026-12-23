#pragma once

#include "gameplay/units/native_tu15_effect_runtime_call.hpp"
#include "physics/runtime/native_tu15_frame_object_body.hpp"

namespace halo2::native_effect_combat {
using namespace native_object_tick_detail::boundary;
using native_effect_runtime::Word;
using native_effect_runtime::none;
using native_effect_runtime::Field;

// 17E460. Prefer explicit request colors, then the source object's colors,
// then sampling from the supplied point or a live effect location. Services
// may replace the request flags and the by-reference location while running.
template<class Base>
struct Colors : Base {
    using Base::Base;
    using Base::s;
    using Base::gp;
    using Base::flags;
    using Base::read;
    using Base::load;
    using Base::slot;
    using Base::save;
    using Base::store;
    using Base::scalar;
    using Base::spill;
    using Base::push;
    using Base::pop;
    using Base::finish;
    using Base::child;
    using Base::index;
    using Base::byte;
    using Base::low;
    using Row = typename Base::Row;
    static constexpr Field<Word> request_a{0x54}, request_b{0x58};
    static constexpr Field<Word> effect_a{0x104}, effect_b{0x108};
    static constexpr Word selected_slot = 0x58, location_slot = 0x5c;

    bool has_colors(Word scratch) {
        gp[eax] = load(scratch == eax ? 0x17e477 : 0x17e59e, gp[ebp]);
        gp[scratch] = flags.right(gp[eax], 3, 4, false);
        return flags.logic(gp[scratch] & 1, 1) != 0;
    }
    bool supplied() {
        if (!flags.zf && has_colors(eax)) {
            gp[ecx] = this->get(0x17e481, gp[ebp], request_a);
            this->put(0x17e484, gp[esi], effect_a, gp[ecx]);
            gp[edx] = this->get(0x17e48a, gp[ebp], request_b);
            this->put(0x17e48d, gp[esi], effect_b, gp[edx]);
            return true;
        }
        push(0x17e495, none);
        gp[eax] = gp[edi];
        if (!native_frame_object_body::transfer_port(*this, 0x17e499u, 0x17e49eu))
            child(0x17e499, 0xbcdf0);
        if (!flags.logic(gp[eax], 4)) return false;
        gp[ecx] = gp[edi];
        child(0x17e4a4, 0xbcfb0);
        push(0x17e4a9, gp[eax]);
        child(0x17e4aa, 0x3ddc0);
        if (!flags.minus(gp[eax], none, 4)) return false;
        gp[ecx] = load(0x17e4b4, 0x515f14);
        gp[edx] = load(0x17e4ba, gp[ecx] + 0x44);
        gp[eax] = flags.shift(index(gp[eax]), 8, 4);
        byte(ecx, 0x17e4c5, gp[eax] + gp[edx] + 2);
        gp[eax] = flags.plus(gp[eax], gp[edx], 4);
        if (!low(ecx)) return false;
        gp[edx] = load(0x17e4cf, gp[eax] + 0x2c);
        this->put(0x17e4d2, gp[esi], effect_a, gp[edx]);
        gp[eax] = load(0x17e4d8, gp[eax] + 0x28);
        this->put(0x17e4db, gp[esi], effect_b, gp[eax]);
        return true;
    }
    bool sample() {
        byte(eax, 0x17e4e6, gp[esp] + location_slot);
        if (!low()) return false;
        byte(eax, 0x17e4f2, gp[esp] + selected_slot);
        if (low()) return false;

        flags.logic(gp[ebp], 4);
        s.xmm[0] = _mm_setzero_ps();
        gp[ecx] = load(0x17e503, gp[esi] + 0x7c);
        gp[eax] = 0xff404040;
        spill(0x17e50b, 12, s.xmm[0]);
        spill(0x17e511, 16, s.xmm[0]);
        s.xmm[0] = scalar(0x17e517, 0x46a0dc);
        save(0x17e51f, location_slot, gp[ecx]);
        save(0x17e523, 24, gp[eax]);
        save(0x17e527, 28, gp[eax]);
        spill(0x17e52b, 20, s.xmm[0]);
        if (!flags.zf) {
            gp[eax] = load(0x17e533, gp[ebp] + 0x5c);
            if (flags.logic(gp[eax], 4)) {
                gp[edx] = gp[esp] + 12;
                push(0x17e53e, gp[edx]);
                child(0x17e53f, 0xd50f0);
                if (!flags.logic(gp[eax], 4)) return true;
            }
        }
        if (!this->location_iterator(0x17e550)) {
            push(0x17e548, 3);
            gp[eax] = gp[esp] + 0x60;
            push(0x17e54e, gp[eax]);
            push(0x17e54f, gp[esi]);
            child(0x17e550, 0x17dce0);
        }
        if (!flags.logic(gp[eax], 4)) return false;
        push(0x17e559, gp[ebx]);
        push(0x17e55a, 0);
        gp[edi] = gp[esp] + 0x28;
        gp[ebx] = gp[eax];
        child(0x17e562, 0x17ba50);
        push(0x17e567, 0);
        gp[ecx] = gp[esp] + 20;
        push(0x17e56d, gp[ecx]);
        push(0x17e56e, 0);
        push(0x17e570, none);
        gp[ebx] = gp[eax] + 40;
        push(0x17e575, 0);
        child(0x17e577, 0xd4f90);
        flags.logic(gp[eax], 4);
        gp[ebx] = pop(0x17e57e);
        return flags.zf;
    }
    void publish_request() {
        if (!flags.logic(gp[ebp], 4) || has_colors(ecx)) return;
        byte(ecx, 0x17e5ab, gp[esp] + selected_slot);
        if (!low(ecx)) return;
        gp[eax] = flags.logic(gp[eax] | 8, 4);
        store(0x17e5b6, gp[ebp], 4, gp[eax]);
        gp[edx] = this->get(0x17e5b9, gp[esi], effect_a);
        this->put(0x17e5bf, gp[ebp], request_a, gp[edx]);
        gp[eax] = this->get(0x17e5c2, gp[esi], effect_b);
        this->put(0x17e5c8, gp[ebp], request_b, gp[eax]);
    }
    void execute() {
        gp[esp] = flags.minus(gp[esp], 0x48, 4);
        push(0x17e463, gp[ebp]);
        gp[ebp] = slot(0x17e464, 0x50);
        flags.logic(gp[ebp], 4);
        push(0x17e46a, gp[esi]);
        push(0x17e46b, gp[edi]);
        gp[edi] = gp[eax];
        gp[esi] = gp[ecx];
        store(0x17e470, gp[esp] + selected_slot, 1, 0);
        if (supplied()) store(0x17e4e1, gp[esp] + selected_slot, 1, 1);
        if (sample()) {
            {
                const Row local(*this, gp[esp]);
                gp[edx] = local.get(0x17e581, Field<Word>{28});
                gp[eax] = local.get(0x17e585, Field<Word>{24});
            }
            store(0x17e589, gp[esp] + selected_slot, 1, 1);
            this->put(0x17e58e, gp[esi], effect_a, gp[edx]);
            this->put(0x17e594, gp[esi], effect_b, gp[eax]);
        }
        publish_request();
        gp[edi] = pop(0x17e5cb);
        gp[esi] = pop(0x17e5cc);
        gp[ebp] = pop(0x17e5cd);
        gp[esp] = flags.plus(gp[esp], 0x48, 4);
        finish(0x17e5d1, 8);
    }
};
} // namespace halo2::native_effect_combat
