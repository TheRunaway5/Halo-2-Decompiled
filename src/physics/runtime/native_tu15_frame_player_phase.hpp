#pragma once

#include "physics/runtime/native_tu15_frame_player_boundary.hpp"
#include "campaign/native_campaign_bsp_trigger_tu15.hpp"

namespace halo2::native_frame_player {
// 1503D0 runs after effects and before the clock advances. It visits the
// occupied player datums in index order. The population may change during
// a child, so each iteration resolves the current limit and bitset again.
template<class State, class Services>
struct Phase : Frame<State, Services, 0x1503d0, 0x1508d2> {
    using Base = Frame<State, Services, 0x1503d0, 0x1508d2>;
    using Base::Base;
    using Base::s;
    using Base::gp;
    using Base::flags;
    using Base::slot;
    using Base::push;
    using Base::pop;
    using Base::read;
    using Base::write;
    using Base::byte;
    using Base::word;
    using Base::call;
    using Base::equal;
    using Base::positive;
    using Base::greater;
    using Base::result;
    using Base::cursor;

    static constexpr Word context = 0x4f54f0, engine = 0x4f63b8, scenario = 0x4ecc20;
    static constexpr Word engine_types = 0x56dfa0, local_timers = 0x50ebf8, selected_bsp = 0x474c24;
    Word player(Word field) const { return gp[esi] + field; }
    Word unit() const { return player(offsetof(Player, unit)); }

    bool next_player() {
        gp[eax] = read(0x1503f4, slot(32));
        gp[eax] = flags.increment(gp[eax], 4, false);
        if (flags.sf) return false;
        const auto list = this->template ordinary<DataArray>(gp[ebp]);
        gp[esi] = list ? Word(list->first_unallocated) : read(0x1503fb, gp[ebp] + offsetof(DataArray, first_unallocated));
        flags.minus(gp[eax], gp[esi], 4);
        if (flags.sf == flags.of) return false;
        gp[edx] = list ? list->in_use_bits : read(0x150402, gp[ebp] + offsetof(DataArray, in_use_bits));
        do {
            gp[ecx] = flags.logic(gp[eax] & 31, 4);
            gp[ebx] = flags.shift(1, gp[ecx], 4);
            gp[ecx] = flags.right(gp[eax], 5, 4, true);
            if (flags.logic(read(0x150416, gp[edx] + gp[ecx] * 4) & gp[ebx], 4))
                return !equal(gp[eax], gp[edi]);
            gp[eax] = flags.increment(gp[eax], 4, false);
            flags.minus(gp[eax], gp[esi], 4);
        } while (flags.sf != flags.of);
        return false;
    }
    void select_player() {
        const auto list = this->template ordinary<DataArray>(gp[ebp]);
        gp[esi] = list ? Word(list->datum_size) : read(0x15045c, gp[ebp] + offsetof(DataArray, datum_size));
        gp[ebx] = list ? list->data : read(0x15045f, gp[ebp] + offsetof(DataArray, data));
        gp[esi] = flags.product(gp[esi], gp[eax]);
        gp[ebp] = widen16(read(0x150465, gp[esi] + gp[ebx], 2));
        gp[esi] = flags.plus(gp[esi], gp[ebx], 4);
        gp[ebp] = flags.logic(flags.shift(gp[ebp], 16, 4) | gp[eax], 4);
        flags.logic(read(0x150470, player(offsetof(Player, options)), 1) & 0x20, 1);
        write(0x150474, slot(32), gp[eax]);
        write(0x150478, slot(28), gp[ebp]);
        if (!flags.zf) {
            gp[edx] = read(0x15047e, globals);
            gp[eax] = read(0x150484, gp[edx] + 0x134);
            gp[edx] = read(0x15048a, unit());
            flags.logic(gp[edx], 4);
            gp[eax] = read(0x15048f, gp[eax] + 0xb4);
            if (!flags.zf && !equal(gp[eax], gp[edi])) {
                s.xmm[0] = _mm_setzero_ps();
                push(0x15049e, 0);
                push(0x1504a0, 0);
                push(0x1504a2, 0);
                push(0x1504a4, gp[eax]);
                gp[ebx] = flags.logic(0, 4);
                call(0x1504a7, 0x179610);
            }
            const auto options = player(offsetof(Player, options));
            write(0x1504ac, options, flags.logic(read(0x1504ac, options, 1) & 0xdf, 1), 1);
        }
    }

    // Only poll once in sixteen ticks until the counter starts running.
    // TU1.5 rounds the float tick threshold through the current x87 mode.
    void update_counter() {
        const auto counter = player(offsetof(Player, counter));
        gp[eax] = read(0x1504b0, unit());
        flags.minus(gp[eax], gp[edi], 4);
        gp[ebx] = 4;
        if (!flags.zf) {
            gp[ecx] = read(0x1504c0, game);
            flags.minus(read(0x1504c6, gp[ecx] + 12, 1), gp[ebx], 1);
        }
        if (flags.zf) {
            write(0x150576, counter, 0, 1);
            return;
        }
        gp[ecx] = read(0x1504cf, clock_data);
        gp[ecx] = read(0x1504d5, gp[ecx] + 8);
        gp[edx] = widen16(gp[ebp]);
        gp[ecx] = flags.plus(gp[ecx], gp[edx], 4);
        gp[ecx] = flags.logic(gp[ecx] & 0x8000000f, 4);
        if (flags.sf) {
            gp[ecx] = flags.increment(gp[ecx], 4, true);
            gp[ecx] = flags.logic(gp[ecx] | 0xfffffff0, 4);
            gp[ecx] = flags.increment(gp[ecx], 4, false);
        }
        bool poll = flags.zf;
        if (!poll) {
            byte(ecx, read(0x1504ec, counter, 1));
            poll = flags.logic(gp[ecx], 1);
        }
        if (poll) {
            push(0x1504f3, gp[eax]);
            call(0x1504f4, 0xce940);
            poll = result();
        }
        if (!poll) gp[eax] = flags.logic(0, 4);
        else {
            gp[eax] = read(0x1504fd, player(offsetof(Player, counter)), 1);
            gp[eax] = flags.increment(gp[eax], 4, false);
            flags.minus(gp[eax], 254, 4);
            if (greater()) gp[eax] = 254;
        }
        gp[edx] = read(0x150512, clock_data);
        write(0x150518, player(offsetof(Player, counter)), gp[eax], 1);
        gp[eax] = widen16(read(0x15051b, gp[edx] + 2, 2));
        auto &value = s.xmm[0];
        value = _mm_cvtsi32_ss(value, fp::si(gp[eax]));
        value = mul_ss(value, scalar(read(0x150523, 0x46a0cc)));
        write(0x15052b, slot(40), bits(value));
        s.fp.push(fp::ext(fp::f(read(0x150531, slot(40)))));
        this->integer(0x150535, 36);
        gp[ecx] = read(0x150539, player(offsetof(Player, counter)), 1);
        flags.minus(gp[ecx], read(0x15053d, slot(36)), 4);
        if (!greater()) return;
        gp[eax] = read(0x150543, unit());
        if (equal(gp[eax], gp[edi])) return;
        gp[ecx] = flags.logic(handle_index(gp[eax]), 4);
        gp[edx] = 3 * gp[ecx];
        gp[ecx] = read(0x150555, objects);
        gp[ecx] = read(0x15055b, gp[ecx] + offsetof(DataArray, data));
        gp[ecx] = read(0x15055e, gp[ecx] + 4 * gp[edx] + offsetof(ObjectHeader, object));
        const Word state = gp[ecx] + 0x10a;
        write(0x150562, state, flags.logic(read(0x150562, state, 1) | 32, 1), 1);
        gp[ecx] = flags.plus(gp[ecx], 0x10a, 4);
        call(0x15056f, 0xb9390);
    }

    void publish_timeout() {
        gp[eax] = flags.logic(0, 4);
        gp[edx] = slot(0x2c);
        write(0x1505f7, slot(0x2c), gp[eax]);
        write(0x1505fb, slot(0x30), 0x2e);
        write(0x150603, slot(0x34), gp[edi]);
        write(0x150607, slot(0x38), gp[edi]);
        write(0x15060b, slot(0x3c), gp[edi]);
        write(0x15060f, slot(0x44), gp[edi]);
        write(0x150613, slot(0x48), gp[eax]);
        write(0x150617, slot(0x4c), gp[edi], 2);
        write(0x15061c, slot(0x40), gp[ebp]);
        call(0x150620, 0xb1e80);
        gp[edi] = slot(0x2c);
        call(0x150629, 0x1a8740);
        gp[eax] = read(0x15062e, globals);
        gp[ecx] = read(0x150633, gp[eax] + 0x144);
        write(0x150639, slot(0xcc), 0xffff, 2);
        gp[edx] = read(0x150643, gp[ecx] + 0x28);
        push(0x150646, gp[edx]);
        gp[edx] = slot(0x54);
        call(0x15064b, 0xd8bb0);
        gp[edx] = read(0x150650, slot(0x54));
        gp[ecx] = read(0x150654, unit());
        gp[eax] = slot(0x58);
        push(0x15065b, gp[eax]);
        gp[edx] = flags.logic(gp[edx] | gp[ebx], 4);
        push(0x15065e, gp[ecx]);
        write(0x15065f, slot(0xdc), 0x29, 1);
        write(0x150667, slot(0x5c), gp[edx]);
        call(0x15066b, 0xd8c20);
        gp[edx] = read(0x150670, unit());
        push(0x150673, 0);
        push(0x150675, none);
        push(0x150677, none);
        push(0x150679, none);
        push(0x15067b, gp[edx]);
        gp[eax] = slot(0x64);
        push(0x150680, gp[eax]);
        call(0x150681, 0xda0d0);
    }

    void advance_timeout() {
        gp[ecx] = read(0x15058e, player(offsetof(Player, timeout)));
        gp[edx] = read(0x150594, clock_data);
        gp[ecx] = flags.increment(gp[ecx], 4, false);
        write(0x15059b, player(offsetof(Player, timeout)), gp[ecx]);
        auto &x = s.xmm;
        x[0] = scalar(read(0x1505a1, gp[edx] + 4));
        x[1] = _mm_cvtsi32_ss(x[1], fp::si(gp[ecx]));
        x[0] = mul_ss(x[0], x[1]);
        flags.scalar_compare(x[0], scalar(read(0x1505ae, 0x46a0e4)), false);
        if (flags.cf) {
            x[0] = mul_ss(x[0], scalar(read(0x15068f, 0x46a174)));
            push(0x150697, gp[ecx]);
            gp[ecx] = widen16(read(0x150698, player(offsetof(Player, local)), 2));
            write(0x15069c, slot(0), bits(x[0]));
            call(0x1506a1, 0x156700);
        } else {
            gp[ecx] = read(0x1505bb, objects);
            gp[edx] = read(0x1505c1, gp[ecx] + offsetof(DataArray, data));
            gp[eax] = 3 * flags.logic(handle_index(gp[eax]), 4);
            gp[eax] = read(0x1505cc, gp[edx] + 4 * gp[eax] + offsetof(ObjectHeader, object));
            byte(ecx, read(0x1505d0, gp[eax] + 0x10a, 1));
            byte(ecx, flags.right(gp[ecx], 5, 1, false));
            if (!flags.logic(gp[ecx] & 1, 1)) {
                gp[edx] = read(0x1505e2, game);
                if (!equal(read(0x1505e8, gp[edx] + 12, 1), gp[ebx], 1)) publish_timeout();
                gp[eax] = gp[ebp];
                call(0x150688, 0x156800);
            }
        }
        gp[ecx] = read(0x1506a6, game);
        if (!equal(read(0x1506ac, gp[ecx] + 12, 1), gp[ebx], 1)) {
            const auto options = player(offsetof(Player, flags));
            write(0x1506b1, options, flags.logic(read(0x1506b1, options, 1) & 0xfb, 1), 1);
        }
    }
    template<bool grace> void notify() {
        gp[edx] = read(grace ? 0x1506fd : 0x150867, gp[edi] + 0xc14);
        gp[eax] = read(grace ? 0x150703 : 0x15086d, engine_types + 4 * gp[edx]);
        if (!flags.logic(gp[eax], 4)) return;
        gp[eax] = widen16(gp[ebp]);
        gp[eax] = read(grace ? 0x150711 : 0x15087b, gp[edi] + 0x2c + gp[eax] * 4);
        if (equal(gp[eax], none)) return;
        push(grace ? 0x15071a : 0x150884, grace ? 0x100 : 8);
        push(grace ? 0x15071f : 0x150886, gp[eax]);
        call(grace ? 0x150720 : 0x150887, 0xb7e50);
    }
    void clear_timeout() {
        gp[edi] = read(0x150861, engine);
        notify<false>();
        gp[edx] = read(0x15088c, players);
        gp[eax] = read(0x150892, gp[edx] + offsetof(DataArray, data));
        gp[ecx] = flags.product(flags.logic(handle_index(gp[ebp]), 4), sizeof(Player));
        gp[eax] = widen16(read(0x1508a3, gp[eax] + gp[ecx] + offsetof(Player, local), 2));
        if (equal(gp[eax], none)) return;
        gp[ecx] = read(0x1508b1, local_timers);
        gp[eax] = flags.product(gp[eax], 0x88);
        s.xmm[0] = _mm_setzero_ps();
        gp[eax] = flags.plus(gp[eax], gp[ecx], 4);
        write(0x1508c2, gp[eax] + 0x80, 0);
        write(0x1508ca, gp[eax] + 0x84, 0);
    }
    void update_timeout() {
        if (flags.logic(read(0x15057a, player(offsetof(Player, flags)), 1) & gp[ebx], 1)) {
            gp[eax] = read(0x150583, unit());
            if (!equal(gp[eax], gp[edi])) {
                advance_timeout();
                gp[edi] = read(0x1506b5, engine);
                return;
            }
        }
        gp[eax] = read(0x150846, player(offsetof(Player, timeout)));
        if (positive(gp[eax])) {
            gp[eax] = flags.increment(gp[eax], 4, true);
            write(0x150855, player(offsetof(Player, timeout)), gp[eax]);
            if (flags.zf) {
                clear_timeout();
                return;
            }
        }
        gp[edi] = read(0x1506b5, engine);
    }
    void countdown(Word address, Word get, Word put) {
        byte(eax, read(get, address, 1));
        if (positive(gp[eax], 1)) {
            byte(eax, flags.increment(gp[eax], 1, true));
            write(put, address, gp[eax], 1);
        }
    }
    void timers() {
        countdown(player(offsetof(Player, timer_a)), 0x1506bb, 0x1506c4);
        countdown(player(offsetof(Player, timer_b)), 0x1506c7, 0x1506d0);
        gp[ecx] = read(0x1506d3, game);
        if (equal(read(0x1506d9, gp[ecx] + 12, 1), gp[ebx], 1)) return;
        gp[eax] = flags.logic(0, 4);
        const auto grace = player(offsetof(Player, grace));
        word(eax, read(0x1506e0, grace, 2));
        if (!positive(gp[eax], 2)) return;
        gp[eax] = flags.increment(gp[eax], 4, true);
        flags.logic(gp[eax], 2);
        write(0x1506f0, grace, gp[eax], 2);
        if (flags.zf) {
            const auto options = player(offsetof(Player, options));
            write(0x1506f9, options, flags.logic(read(0x1506f9, options, 1) & 0xf7, 1), 1);
            notify<true>();
        }
    }

    // Keep the installed campaign queue owner. Multiplayer instead walks
    // the unit parents and tests the authored trigger records directly.
    bool campaign() {
        const auto claimed = native_campaign_bsp_trigger_detail::scan(s, [&](State &state) {
            this->services(state, 0x11eba0, 0x1507de);
        });
        if (claimed && (this->trace || !admissible(s, cursor, Base::begin_pc, Base::end_pc)))
            throw Resume{0x150829};
        return claimed;
    }
    bool can_transition() {
        gp[eax] = read(0x150732, unit());
        if (equal(gp[eax], none)) return false;
        gp[ecx] = read(0x15073e, objects);
        gp[edx] = read(0x150744, gp[ecx] + offsetof(DataArray, data));
        do {
            gp[ecx] = gp[eax];
            gp[eax] = 3 * flags.logic(handle_index(gp[eax]), 4);
            gp[eax] = read(0x15075a, gp[edx] + gp[eax] * 4 + offsetof(ObjectHeader, object));
            gp[eax] = read(0x15075e, gp[eax] + 20);
        } while (!equal(gp[eax], none));
        gp[ecx] = 3 * flags.logic(handle_index(gp[ecx]), 4);
        gp[edx] = read(0x15076f, gp[edx] + gp[ecx] * 4 + offsetof(ObjectHeader, object));
        gp[eax] = read(0x150773, gp[edx] + 4);
        gp[eax] = flags.right(gp[eax], 18, 4, false);
        return !flags.logic(gp[eax] & 1, 1);
    }
    void try_transition() {
        gp[ecx] = read(0x1507ba, unit());
        flags.minus(gp[ecx], none, 4);
        gp[eax] = widen16(read(0x1507c0, gp[ebx], 2));
        if (flags.zf) return;
        gp[ecx] = flags.logic(handle_index(gp[ecx]), 4);
        gp[edx] = 3 * gp[ecx];
        gp[ecx] = read(0x1507ce, objects);
        gp[ecx] = read(0x1507d4, gp[ecx] + offsetof(DataArray, data));
        gp[edi] = read(0x1507d7, gp[ecx] + gp[edx] * 4 + offsetof(ObjectHeader, object));
        gp[edi] = flags.plus(gp[edi], offsetof(ObjectBounds, center), 4);
        call(0x1507de, 0x11eba0);
        if (result()) {
            gp[eax] = read(0x1507e7, context);
            gp[edx] = read(0x1507ec, slot(28));
            write(0x1507f0, gp[eax] + 0xa4, gp[ebp], 2);
            write(0x1507f7, gp[eax] + 0xa6, 0, 2);
            write(0x150800, gp[eax] + 0xa8, gp[edx]);
            word(eax, read(0x150806, gp[ebx] + 4, 2));
            call(0x15080a, 0x12e360);
        }
        gp[edx] = read(0x15080f, slot(16));
    }
    void transitions() {
        if (campaign() || !can_transition()) return;
        gp[edx] = read(0x150781, scenario);
        gp[eax] = read(0x150787, gp[edx] + 0x130);
        gp[ebp] = flags.logic(0, 4);
        flags.logic(gp[eax], 4);
        write(0x150791, slot(16), gp[edx]);
        if (greater()) {
            gp[eax] = flags.logic(0, 4);
            do {
                gp[ecx] = read(0x1507a0, gp[edx] + 0x134);
                gp[eax] = flags.product(gp[eax], 14);
                gp[eax] = flags.plus(gp[eax], gp[ecx], 4);
                gp[ebx] = gp[eax];
                word(ecx, read(0x1507ad, gp[ebx] + 2, 2));
                if (equal(gp[ecx], read(0x1507b1, selected_bsp, 2), 2)) try_transition();
                gp[ecx] = read(0x150813, gp[edx] + 0x130);
                gp[ebp] = flags.increment(gp[ebp], 4, false);
                gp[eax] = widen16(gp[ebp]);
                flags.minus(gp[eax], gp[ecx], 4);
            } while (flags.sf != flags.of);
        }
        gp[ebp] = read(0x150825, slot(28));
    }

    void process_player() {
        select_player();
        update_counter();
        update_timeout();
        timers();
        if (!equal(read(0x150725, unit()), none)) {
            gp[eax] = gp[ebp];
            call(0x15072d, 0x154d00);
        } else if (cursor) *cursor = 0x150729;
        transitions();
        push(0x150829, gp[ebp]);
        call(0x15082a, 0x153360);
        if (!equal(read(0x15082f, player(offsetof(Player, local)), 2), none, 2)) {
            gp[eax] = gp[ebp];
            call(0x15083c, 0x1eee80);
        }
    }
    void finish() {
        gp[eax] = read(0x150420, context);
        if (!equal(read(0x150425, gp[eax] + 0xa8), gp[edi])) {
            const Word age = gp[eax] + 0xa6;
            write(0x15042d, age, flags.increment(read(0x15042d, age, 2), 2, false), 2);
            flags.minus(read(0x150434, age, 2), 12, 2);
            if (greater()) {
                write(0x15043e, gp[eax] + 0xa8, gp[edi]);
                write(0x150444, gp[eax] + 0xa6, 0, 2);
            }
        }
        gp[edi] = pop(0x15044d);
        gp[esi] = pop(0x15044e);
        gp[ebp] = pop(0x15044f);
        gp[ebx] = pop(0x150450);
        this->return_to(0x150457, 0xc8, 0);
    }
    void run() {
        gp[esp] = flags.minus(gp[esp], 0xc8, 4);
        push(0x1503d6, gp[ebx]);
        push(0x1503d7, gp[ebp]);
        gp[ebp] = read(0x1503d8, players);
        push(0x1503de, gp[esi]);
        push(0x1503df, gp[edi]);
        gp[edi] = flags.logic(none, 4);
        write(0x1503e3, slot(24), gp[ebp]);
        write(0x1503e7, slot(32), gp[edi]);
        while (next_player()) {
            process_player();
            gp[ebp] = read(0x1503ed, slot(24));
            gp[edi] = flags.logic(none, 4);
        }
        finish();
    }
};

template<class State, class Replay, class Services>
Word phase(State &s, Replay replay, Services services) {
    return run<Phase<State, Services>>(s, replay, services);
}
} // namespace halo2::native_frame_player
