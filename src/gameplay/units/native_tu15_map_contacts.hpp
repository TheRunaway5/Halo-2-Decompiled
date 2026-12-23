#pragma once

#include "gameplay/units/native_tu15_effect_runtime_call.hpp"
#include "halo2/source_projectile_effect_observer.hpp"
#include "pstencil/native_tu15_light_point_transform.hpp"

namespace halo2::native_map_contacts {
using namespace native_object_tick_detail::boundary;
using native_effect_runtime::Word;
using native_effect_runtime::none;

template<Word Entry, Word End, class Base>
struct Contact : Base {
    using Base::Base;
    using Base::gp;
    using Base::flags;
    using Base::s;
    using Base::at;
    using Base::load;
    using Base::store;
    using Base::slot;
    using Base::save;
    using Base::push;
    using Base::pop;
    using Base::finish;
    using Base::child;
    using Base::less;

    // Fetch the next link before releasing a datum. The release routine
    // may change the bank or the remaining chain while the caller waits.
    void release_chains() {
        gp[ecx] = load(0x17f710, 0x4f7214);
        gp[edx] = load(0x17f716, gp[ecx] + 0x44);
        push(0x17f719, gp[ebx]);
        push(0x17f71a, gp[ebp]);
        gp[eax] = gp[edx] + this->index(gp[eax]) * 0x48;
        gp[edx] = load(0x17f726, 0x4f7210);
        push(0x17f72c, gp[esi]);
        push(0x17f72d, gp[edi]);
        gp[edi] = gp[eax] + 0x38;
        gp[ebx] = gp[eax] + 0x30;
        gp[ebp] = 4;
        do {
            gp[eax] = load(0x17f740, gp[edi]);
            flags.minus(gp[eax], none, 4);
            while (!flags.zf) {
                gp[esi] = load(0x17f750, gp[edx] + 0x44);
                gp[ecx] = this->offset(gp[eax], 0x38);
                gp[esi] = load(0x17f75e, gp[ecx] + gp[esi] + 0x34);
                child(0x17f762, 0x16e8a0);
                flags.minus(gp[esi], none, 4);
                gp[eax] = gp[esi];
            }
            store(0x17f76e, gp[ebx], 2, 0);
            store(0x17f773, gp[edi], 4, none);
            gp[ebx] = flags.plus(gp[ebx], 2, 4);
            gp[edi] = flags.plus(gp[edi], 4, 4);
            gp[ebp] = flags.increment(gp[ebp], 4, true);
        } while (!flags.zf);
        gp[edi] = pop(0x17f782);
        gp[esi] = pop(0x17f783);
        gp[ebp] = pop(0x17f784);
        gp[ebx] = pop(0x17f785);
        finish(0x17f786);
    }

    void add_direction() {
        gp[ecx] = load(0x1794ad, gp[esi]);
        gp[edx] = load(0x1794af, gp[esi] + 4);
        gp[eax] = load(0x1794b2, gp[esi] + 8);
        save(0x1794b5, 0xb0, gp[ecx]);
        gp[ecx] = load(0x1794bc, gp[ebx]);
        save(0x1794be, 0xb4, gp[edx]);
        gp[edx] = load(0x1794c5, gp[ebx] + 4);
        save(0x1794c8, 0xb8, gp[eax]);
        gp[eax] = load(0x1794cf, gp[ebx] + 8);
        save(0x1794d2, 0xbc, gp[ecx]);
        save(0x1794d9, 0xc0, gp[edx]);
        save(0x1794e0, 0xc4, gp[eax]);
        save(0x1794e7, 0xc8, 0x30000d9);
        gp[edi] = 7;
    }

    // Capture sees the caller before the return push. Completion must run
    // after a successful creation, even if the child just enabled tracing.
    void create() {
        constexpr Word pc = 0x179520, next = pc + 5;
        at(pc);
        const auto capture = source_begin_projectile_contact_effect_tu15(s.memory, gp[ebp], gp[esp], pc);
        push(pc, next);
        this->enter(0x178e30, [&](auto& state) {
            this->in_child = true;
            this->route(state, 0x178e30, pc);
            this->in_child = false;
        });
        if (capture) source_complete_projectile_contact_effect_tu15(s.memory, *capture, gp[eax]);
        if (!native_move_contacts::admitted<Entry, End>(s, this->cursor)) throw typename Base::Resume{next};
    }

    void projectile_effect() {
        gp[esp] = flags.minus(gp[esp], 0x124, 4);
        push(0x179476, gp[ebp]);
        gp[ebp] = slot(0x179477, 0x12c);
        flags.minus(gp[ebp], none, 4);
        if (!flags.zf && flags.logic(gp[esi], 4)) {
            push(0x17948f, gp[edi]);
            push(0x179490, gp[eax]);
            gp[eax] = gp[esp] + 12;
            gp[edx] = gp[ebx];
            gp[ecx] = gp[esi];
            gp[edi] = 6;
            child(0x17949e, 0x179230);
            flags.minus(slot(0x1794a3, 0x134), 1, 4);
            if (flags.zf) add_direction();
            gp[ecx] = slot(0x1794f7, 0x138);
            push(0x1794fe, gp[ecx]);
            gp[edx] = gp[esp] + 12;
            push(0x179503, gp[edx]);
            push(0x179504, gp[edi]);
            push(0x179505, gp[ebp]);
            gp[edx] = gp[esp] + 0xdc;
            save(0x17950d, 0xdc, 0);
            child(0x179518, 0x1798e0);
            gp[eax] = gp[edx];
            push(0x17951f, gp[eax]);
            create();
            gp[edi] = pop(0x179525);
        }
        gp[eax] = flags.logic(none, 4);
        gp[ebp] = pop(0x179529);
        gp[esp] = flags.plus(gp[esp], 0x124, 4);
        finish(0x179530, 12);
    }

    // Reversing an agent pair changes only contacts newly appended by
    // the child. Re-read the array and count at each observable write.
    void reverse_normals() {
        push(0x2f1a50, gp[ebp]);
        gp[ebp] = gp[esp];
        gp[esp] = flags.logic(gp[esp] & 0xfffffff0u, 4);
        gp[esp] = flags.minus(gp[esp], 8, 4);
        gp[edx] = load(0x2f1a59, gp[ebp] + 16);
        push(0x2f1a5c, gp[esi]);
        push(0x2f1a5d, gp[edi]);
        gp[edi] = load(0x2f1a5e, gp[ebp] + 20);
        gp[eax] = load(0x2f1a61, gp[edi]);
        gp[esi] = load(0x2f1a63, gp[eax] + 4);
        gp[eax] = load(0x2f1a66, gp[ebp] + 8);
        push(0x2f1a69, gp[edi]);
        push(0x2f1a6a, gp[edx]);
        gp[edx] = load(0x2f1a6b, gp[ebp] + 12);
        push(0x2f1a6e, gp[eax]);
        push(0x2f1a6f, gp[edx]);
        child(0x2f1a70, 0x2f0f10);
        gp[eax] = load(0x2f1a75, gp[edi]);
        flags.minus(gp[esi], load(0x2f1a77, gp[eax] + 4), 4);
        if (less()) {
            gp[ecx] = flags.shift(gp[esi] * 3, 4, 4);
            do {
                gp[eax] = load(0x2f1a82, gp[eax]);
                at(0x2f1a84);
                s.xmm[1] = physics_step_detail::v(s.memory, gp[eax] + gp[ecx] + 16);
                at(0x2f1a89);
                s.xmm[0] = physics_step_detail::v(s.memory, 0x461960);
                gp[eax] += gp[ecx] + 16;
                s.xmm[1] = _mm_xor_ps(s.xmm[1], s.xmm[0]);
                at(0x2f1a97);
                physics_step_detail::vw(s.memory, s.observe, 0x2f1a97, gp[eax], s.xmm[1]);
                gp[eax] = load(0x2f1a9a, gp[edi]);
                gp[edx] = load(0x2f1a9c, gp[eax] + 4);
                gp[esi] = flags.increment(gp[esi], 4, false);
                gp[ecx] = flags.plus(gp[ecx], 0x30, 4);
                flags.minus(gp[esi], gp[edx], 4);
            } while (less());
        }
        gp[edi] = pop(0x2f1aa7);
        gp[esi] = pop(0x2f1aa8);
        gp[esp] = gp[ebp];
        gp[ebp] = pop(0x2f1aab);
        finish(0x2f1aac, 16);
    }

    void execute() {
        if constexpr (Entry == 0x17f710) release_chains();
        else if constexpr (Entry == 0x179470) projectile_effect();
        else if constexpr (Entry == 0x2f1a50) reverse_normals();
        else static_assert(Entry == 0, "Unexpected map contact entry");
    }
};

template<Word Entry, Word End, class State, class Route>
Word bridge(State& state, Route route) {
    static const bool reference = native_small_queries_detail::flag("HALO2_REFERENCE_MAP_CONTACTS");
    if (reference) return none;
    if constexpr (Entry == 0x1454d0) {
#if defined(__x86_64__) && !defined(_MSC_VER)
        Word* cursor{};
        if (!native_move_contacts::admitted<Entry, End>(state, cursor)) return none;
        native_light_visibility_detail::Noop noop;
        // CombatAction commits ESP before attempting the saved EBP write.
        native_mopp_ray_caller_detail::HostedMemory before{noop};
        native_light_point_transform_detail::Adapter<State, decltype(before)> adapter(state, before);
        native_light_point_transform::transform(adapter);
        return 0;
#else
        return none;
#endif
    } else {
        using Base = native_effect_runtime::Call<Entry, End, State, Route>;
        Contact<Entry, End, Base> contact(state, nullptr, nullptr, route);
        return contact.run([&] { contact.execute(); });
    }
}
} // namespace halo2::native_map_contacts
