#pragma once

#include "gameplay/units/native_tu15_effect_runtime_call.hpp"
#include "physics/runtime/native_tu15_frame_integer_queries.hpp"
#include "gameplay/units/native_tu15_effect_colors.hpp"
#include "gameplay/units/native_tu15_frame_weapon_events.hpp"
#include "gameplay/units/native_tu15_frame_emitters.hpp"
#include "gameplay/units/native_tu15_frame_object_reach.hpp"

namespace halo2::native_effect_combat {
using namespace native_object_tick_detail::boundary;
using native_effect_runtime::Word;
using native_effect_runtime::none;

// 17B880 resolves the first live effect location into a cluster, retaining
// both invalidation paths. The location iterator may edit the stack slot.
template<Word Entry, class Base>
struct Location : Base {
    using Base::Base;
    using Base::gp;
    using Base::flags;
    using Base::load;
    using Base::read;
    using Base::store;
    using Base::save;
    using Base::push;
    using Base::pop;
    using Base::finish;
    using Base::child;
    using Base::word;
    using Base::less;

    bool find() {
        push(0x17b880, gp[ecx]);
        gp[eax] = load(0x17b881, gp[esi] + 4);
        gp[ecx] = load(0x17b884, native_effect_runtime::definition_table);
        gp[eax] = this->definition_index(gp[eax]);
        gp[ecx] = load(0x17b892, gp[eax] + gp[ecx] + 8);
        gp[edx] = load(0x17b896, gp[ecx] + 12);
        push(0x17b899, gp[ebx]);
        gp[eax] = flags.logic(0, 4);
        gp[ebx] = flags.logic(none, 4);
        const bool locations = this->positive(gp[edx]);
        push(0x17b8a1, gp[edi]);
        if (!locations) return false;
        gp[ecx] = gp[esi] + 0x7c;
        do {
            gp[edi] = load(0x17b8a7, gp[ecx]);
            flags.minus(gp[edi], gp[ebx], 4);
            save(0x17b8ab, 8, gp[edi]);
            if (!flags.zf) {
                if (!this->location_iterator(0x17b8de)) {
                    push(0x17b8d6, 0);
                    gp[edx] = gp[esp] + 12;
                    push(0x17b8dc, gp[edx]);
                    push(0x17b8dd, gp[esi]);
                    child(0x17b8de, 0x17dce0);
                }
                return flags.logic(gp[eax], 4) != 0;
            }
            gp[eax] = flags.increment(gp[eax], 4, false);
            gp[ecx] = flags.plus(gp[ecx], 4, 4);
            flags.minus(gp[eax], gp[edx], 4);
        } while (less());
        return false;
    }
    void result(Word restore) {
        gp[edi] = pop(restore);
        set_low_byte(gp[eax], !flags.zf);
        gp[ebx] = pop(restore + 4);
        gp[ecx] = pop(restore + 5);
        finish(restore + 6);
    }
    void invalidate(bool missing) {
        if (missing) {
            word(eax, read(0x17b8b9, 0x474c24, 2));
            store(0x17b8bf, gp[esi] + 34, 2, gp[eax]);
            gp[eax] = flags.logic(0, 4);
        } else {
            gp[eax] = flags.logic(0, 4);
            store(0x17b8f5, gp[esi] + 34, 2, gp[edi]);
        }
        flags.minus(gp[ebx] & 0xffff, gp[ebx] & 0xffff, 2);
        const Word pc = missing ? 0x17b8c8 : 0x17b8fc;
        gp[edi] = pop(pc);
        store(pc + 1, gp[esi] + 28, 4, gp[ebx]);
        store(pc + 4, gp[esi] + 32, 2, gp[ebx]);
        set_low_byte(gp[eax], !flags.zf);
        gp[ebx] = pop(pc + 11);
        gp[ecx] = pop(pc + 12);
        finish(pc + 13);
    }
    void cluster() {
        if (!find()) return invalidate(true);
        word(edi, read(0x17b8e7, 0x474c24, 2));
        flags.minus(gp[edi] & 0xffff, gp[ebx] & 0xffff, 2);
        if (flags.zf) return invalidate(false);
        gp[ecx] = load(0x17b90a, 0x4ecc0c);
        gp[edx] = gp[eax] + 48;
        gp[eax] = flags.logic(0, 4);
        child(0x17b915, 0x14cdb0);
        flags.minus(gp[eax], gp[ebx], 4);
        store(0x17b91c, gp[esi] + 28, 4, gp[eax]);
        if (flags.zf) {
            gp[eax] = gp[ebx];
            store(0x17b945, gp[esi] + 32, 2, gp[eax]);
            store(0x17b949, gp[esi] + 34, 2, gp[edi]);
            gp[eax] = flags.logic(0, 4);
            flags.minus(read(0x17b94f, gp[esi] + 32, 2), gp[ebx] & 0xffff, 2);
            return result(0x17b953);
        }
        gp[ecx] = load(0x17b921, 0x4ecc18);
        gp[edx] = load(0x17b927, gp[ecx] + 48);
        gp[eax] = Base::signed_short(read(0x17b92a, gp[edx] + gp[eax] * 8, 2));
        store(0x17b92e, gp[esi] + 32, 2, gp[eax]);
        store(0x17b932, gp[esi] + 34, 2, gp[edi]);
        gp[eax] = flags.logic(0, 4);
        flags.minus(read(0x17b938, gp[esi] + 32, 2), gp[ebx] & 0xffff, 2);
        result(0x17b93c);
    }
    void execute() {
        if constexpr (Entry == 0x17b880) cluster();
        else if constexpr (Entry == 0x22ac90) {
            native_frame_integer_queries::effect_channel(gp[eax], gp[ecx],
                [&](Word pc, Word address) { return load(pc, address); });
            finish(0x22ac99);
        } else static_assert(Entry == 0, "Unknown TU1.5 combat effect");
    }
};

template<Word Entry, Word End, class State, class Route>
Word bridge(State& state, Route route, native_effect_runtime::Spill spill = nullptr) {
    static const bool disabled = native_small_queries_detail::flag("HALO2_REFERENCE_EFFECT_RUNTIME");
    if (disabled) return none;
    if constexpr (Entry == 0x17ef70) if (!spill) return none;
    using Base = native_effect_runtime::Call<Entry, End, State, Route>;
    using Owner = std::conditional_t<Entry == 0x17e460, Colors<Base>,
                  std::conditional_t<Entry == 0x17b880 || Entry == 0x22ac90,
                                     Location<Entry, Base>,
                  std::conditional_t<Entry == 0x17ed80 || Entry == 0x17eed0 || Entry == 0x17ef70 ||
                                     Entry == 0x1806a0 || Entry == 0x43810,
                                     Emitter<Entry, Base>,
                  std::conditional_t<Entry == 0x1af2e0 || Entry == 0xfcec0 || Entry == 0xc6920,
                                     Reach<Entry, Base>, WeaponEvent<Entry, Base>>>>>;
    Owner owner(state, spill, nullptr, route);
    return owner.run([&] { owner.execute(); });
}
} // namespace halo2::native_effect_combat
