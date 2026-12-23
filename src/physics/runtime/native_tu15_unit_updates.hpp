#pragma once

#include "physics/runtime/native_tu15_motion_call.hpp"
#include "physics/runtime/native_tu15_frame_vehicle_contact_active.hpp"

// TU1.5 C9010 invokes all three owners on the selected live unit. Keep the
// input datum across callbacks, but reload mutable fields after each call.
namespace halo2::native_object_motion_tail::unit {
enum Path : unsigned {
    clock_expired, reset_clock, no_event, new_event, create_handle,
    queue_event, waiting, signal_early, signal_late, close_handle, consume_event,
    clamp_low, clamp_high, in_range,
    no_player, other_mode, toggle_on, toggle_off, cancel, rising, full, falling, empty,
    alternate, change_state, expire_first, expire_second,
    reset_aim, parent_aim, local_aim, keep_aim, timed_controls, pulse_on, pulse_off,
    primary_action, primary_special, primary_copy, primary_skip,
    secondary_action, secondary_special, secondary_player, secondary_direction,
    secondary_flags, secondary_skip, skip_controls, stamp_controls, query_active,
    transition_decay, transition_stop, transition_advance, transition_partial,
    transition_full, sync_owners, same_player, drop_player, bind_player, stale_player,
    unbound_player, same_secondary, drop_secondary, bind_secondary, skip_sync, path_count
};
static_assert(path_count <= 64);
inline std::atomic<std::uint64_t> coverage{};

template<Word Entry, class State, class Route> struct UnitUpdate : MotionCall<State, Route> {
    using MotionCall<State, Route>::MotionCall;
    using MotionCall<State, Route>::s;
    using MotionCall<State, Route>::gp;
    using MotionCall<State, Route>::flags;
    using MotionCall<State, Route>::reached;
    using MotionCall<State, Route>::read;
    using MotionCall<State, Route>::store;
    using MotionCall<State, Route>::push;
    using MotionCall<State, Route>::pop;
    using MotionCall<State, Route>::child;
    using MotionCall<State, Route>::signed_byte;
    using MotionCall<State, Route>::signed_short;
    using MotionCall<State, Route>::less;
    using MotionCall<State, Route>::load;
    using MotionCall<State, Route>::slot;
    using MotionCall<State, Route>::save;
    using MotionCall<State, Route>::scalar;
    using MotionCall<State, Route>::spill;
    using MotionCall<State, Route>::extend;
    using MotionCall<State, Route>::round_time;
    using MotionCall<State, Route>::finish;
    using MotionCall<State, Route>::write_scalar;

    bool positive(Word pc, Word offset) {
        flags.minus(read(pc, gp[edi] + offset, 2), 0, 2);
        return !flags.zf && !less();
    }

    // The counter is signed for admission and decremented in a zero-extended
    // register. Some paths also test the resulting low word before storing.
    bool countdown(Word offset, Word fetch, Word write, bool test_result = false) {
        gp[eax] = flags.logic(0, 4);
        gp[eax] = read(fetch, gp[edi] + offset, 2);
        flags.logic(gp[eax], 2);
        if (flags.zf || less()) return false;
        gp[eax] = flags.increment(gp[eax], 4, true);
        if (test_result) flags.logic(gp[eax] & 0xffff, 2);
        store(write, gp[edi] + offset, 2, gp[eax]);
        return true;
    }
    void update_clocks() {
        gp[eax] = flags.logic(0, 4);
        gp[eax] = read(0x117368, gp[edi] + 0x3c, 2);
        flags.logic(gp[eax], 2);
        save(0x11736f, 0xc, gp[edx]);
        const bool expired = gp[eax] == 1;
        if (!flags.zf && !less()) {
            gp[eax] = flags.increment(gp[eax], 4, true);
            flags.logic(gp[eax] & 0xffff, 2);
            store(0x117379, gp[edi] + 0x3c, 2, gp[eax]);
        }
        if (expired) {
            reached(clock_expired);
            if (countdown(0x3e, 0x117381, 0x11738b)) {
                reached(reset_clock);
                gp[eax] = load(0x11738f, 0x51df54);
                gp[ecx] = signed_short(read(0x117394, gp[eax] + 2, 2));
                auto &rate = s.xmm[0];
                rate = _mm_cvtsi32_ss(rate, std::int32_t(gp[ecx]));
                rate = _mm_mul_ss(rate, scalar(0x11739c, 0x449fd4));
                spill(0x1173a4, 0x10, rate);
                round_time(0x1173aa, 0x10, 0x1173ae, 0x14);
                gp[eax] = (gp[eax] & 0xffff0000) | read(0x1173b2, gp[esp] + 0x14, 2);
                store(0x1173b7, gp[edi] + 0x3c, 2, gp[eax]);
            }
        }
        countdown(0x42, 0x1173bd, 0x1173c7);
        countdown(0x40, 0x1173cd, 0x1173d7);
    }

    void begin_event() {
        reached(new_event);
        gp[eax] = load(0x1173ef, gp[edi] + 0x10);
        this->compare32(gp[eax], ~0u);
        if (!flags.zf) {
            this->compare32(load(0x1173f7, gp[edi] + 0x1c), ~0u);
            push(0x1173fb, gp[ebp]);
            gp[ebp] = load(0x1173fc, gp[edi] + 8);
            if (flags.zf) {
                reached(create_handle);
                push(0x117401, 0);
                gp[ecx] = gp[edi] + 0x18;
                push(0x117406, gp[ecx]);
                child(0x117407, 0x11740c, 0x213410);
            }
            reached(queue_event);
            gp[edx] = load(0x11740c, gp[edi] + 0x10);
            s.xmm[0] = scalar(0x11740f, 0x46a0d0);
            gp[eax] = gp[edi] + 0x18;
            gp[ecx] = gp[esp] + 0x1c;
            save(0x11741e, 0x28, gp[eax]);
            push(0x117422, gp[ecx]);
            gp[eax] = 0x4000095;
            save(0x117428, 0x24, gp[edx]);
            spill(0x11742c, 0x28, s.xmm[0]);
            save(0x117432, 0x20, gp[ebp]);
            child(0x117436, 0x11743b, 0x18bfc0);
            store(0x11743b, gp[edi] + 0x54, 4, gp[eax]);
            gp[ebp] = pop(0x11743e);
        }
        gp[eax] = flags.logic(0, 4);
        gp[eax] = read(0x117441, gp[edi] + 0xe, 2);
        gp[edx] = gp[edi] + 0x20;
        push(0x117448, gp[edx]);
        push(0x117449, gp[eax]);
        gp[eax] = load(0x11744a, gp[edi] + 0x1c);
        push(0x11744d, gp[esi]);
        child(0x11744e, 0x117453, 0x2154f0);
        gp[edx] = slot(0x117453, 0xc);
        store(0x117457, gp[edi] + 0x48, 1, gp[ebx]);
    }
    void update_event() {
        set_low_byte(gp[eax], read(0x1173e8, gp[edi] + 0x48, 1));
        this->test8(gp[eax]);
        if (flags.zf) begin_event();
        countdown(0x4e, 0x11745c, 0x117466);
        if (countdown(0x4c, 0x11746c, 0x117479, true)) {
            reached(waiting);
            if (flags.zf) store(0x11747f, gp[edi] + 0x54, 4, ~0u);
        } else {
            set_low_byte(gp[eax], read(0x117488, gp[edi] + 0x4a, 1));
            this->test8(gp[eax]);
            if (flags.zf) store(0x11748f, gp[edi] + 0x4a, 1, gp[ebx]);
            countdown(0x50, 0x117494, 0x11749e);
        }
        if (!positive(0x1174a2, 0xc)) return;
        flags.minus(read(0x1174a9, gp[edi] + 0x4e, 2), 0, 2);
        if (flags.zf) {
            set_low_byte(gp[eax], read(0x1174b0, gp[edi] + 0x49, 1));
            this->test8(gp[eax]);
            if (flags.zf) {
                reached(signal_early);
                gp[eax] = load(0x1174b7, gp[edi] + 0x1c);
                gp[edx] = (gp[edx] & 0xffff0000) | read(0x1174ba, gp[edi] + 0xe, 2);
                gp[ecx] = gp[edi] + 0x20;
                push(0x1174c1, gp[ecx]);
                push(0x1174c2, gp[esi]);
                child(0x1174c3, 0x1174c8, 0x215840);
                gp[edx] = slot(0x1174c8, 0xc);
                store(0x1174cc, gp[edi] + 0x49, 1, gp[ebx]);
            }
        }
        if (!positive(0x1174cf, 0xc)) return;
        flags.minus(read(0x1174d6, gp[edi] + 0x4c, 2), 0, 2);
        if (!flags.zf) return;
        flags.minus(read(0x1174dd, gp[edi] + 0x50, 2), 0, 2);
        if (!flags.zf) return;
        set_low_byte(gp[eax], read(0x1174e4, gp[edi] + 0x49, 1));
        this->test8(gp[eax]);
        if (flags.zf) {
            reached(signal_late);
            gp[eax] = load(0x1174eb, gp[edi] + 0x1c);
            gp[edx] = gp[edi] + 0x20;
            push(0x1174f1, gp[edx]);
            gp[edx] = (gp[edx] & 0xffff0000) | read(0x1174f2, gp[edi] + 0xe, 2);
            push(0x1174f6, gp[esi]);
            child(0x1174f7, 0x1174fc, 0x215840);
            gp[edx] = slot(0x1174fc, 0xc);
            store(0x117500, gp[edi] + 0x49, 1, gp[ebx]);
        }
        gp[ecx] = load(0x117503, gp[edi] + 0x1c);
        this->compare32(gp[ecx], ~0u);
        if (!flags.zf) {
            reached(close_handle);
            gp[eax] = gp[esi];
            child(0x11750d, 0x117512, 0x218020);
            gp[edx] = slot(0x117512, 0xc);
        }
        reached(consume_event);
        store(0x117516, gp[edi] + 0xc, 2, 0);
    }

    void event_tick() {
        gp[esp] = flags.minus(gp[esp], 0x1c, 4);
        gp[ecx] = load(0x117343, 0x4ecbd0);
        gp[edx] = load(0x117349, gp[ecx] + 0x44);
        push(0x11734c, gp[ebx]);
        push(0x11734d, gp[esi]);
        gp[esi] = gp[eax];
        gp[eax] = flags.logic(gp[eax] & 0xffff, 4) * 3;
        gp[edx] = load(0x117358, gp[edx] + gp[eax] * 4 + 8);
        push(0x11735c, gp[edi]);
        gp[edi] = signed_short(read(0x11735d, gp[edx] + 0x342, 2));
        gp[edi] = flags.plus(gp[edi], gp[edx], 4);
        update_clocks();
        const auto active = positive(0x1173db, 0xc);
        set_low_byte(gp[ebx], 1);
        if (active) update_event();
        else reached(no_event);

        // The original applies a bounded delta. Retain both loads and the
        // ordered COMISS path, including the behavior of unordered operands.
        auto &delta = s.xmm[0];
        auto &value = s.xmm[1];
        delta = _mm_sub_ss(_mm_setzero_ps(), scalar(0x11751f, gp[edx] + 0x208));
        value = scalar(0x117527, 0x4502c4);
        flags.scalar_compare(value, delta, false);
        gp[edi] = pop(0x117532);
        gp[esi] = pop(0x117533);
        gp[ebx] = pop(0x117534);
        if (!flags.cf && !flags.zf) {
            reached(clamp_low);
            delta = value;
        } else {
            value = scalar(0x117537, 0x46a178);
            flags.scalar_compare(delta, value, false);
            if (!flags.cf && !flags.zf) {
                reached(clamp_high);
                delta = value;
            } else reached(in_range);
        }
        value = scalar(0x117547, gp[edx] + 0x208);
        value = _mm_add_ss(value, delta);
        write_scalar(0x117553, gp[edx] + 0x208, value);
        gp[esp] = flags.plus(gp[esp], 0x1c, 4);
        finish(0x11755e);
    }

    // Both fade directions fold UCOMISS through AH and test the parity of
    // ZF | PF. Unordered and equal are separate outcomes of this sequence.
    bool unequal(__m128 a, __m128 b) {
        flags.scalar_compare(a, b, true);
        const Word status = (flags.bits() | 2) & 0xff;
        gp[eax] = (gp[eax] & 0xffff00ff) | (status << 8);
        flags.logic(status & 0x44, 1);
        return flags.pf;
    }
    void clear_mode(Word pc) {
        const Word value = load(pc, gp[edi] + 0x134);
        store(pc, gp[edi] + 0x134, 4, flags.logic(value & 0xdfffffff, 4));
    }
    void toggle_mode() {
        gp[edx] = flags.right(load(0xc75f9, gp[edi] + 0x134), 29, 4, false);
        this->test8(gp[edx] & 1);
        if (!flags.zf) {
            reached(toggle_off);
            child(0xc7607, 0xc760c, 0xc7d70);
            clear_mode(0xc760c);
        } else {
            reached(toggle_on);
            gp[eax] = 5;
            child(0xc761d, 0xc7622, 0xc7d70);
            gp[eax] = load(0xc7622, gp[edi] + 0x134);
            s.xmm[0] = scalar(0xc7628, 0x46a120);
            gp[eax] = flags.logic(gp[eax] | 0x20000000, 4);
            store(0xc7635, gp[edi] + 0x134, 4, gp[eax]);
            write_scalar(0xc763b, gp[edi] + 0x268, s.xmm[0]);
        }
    }
    bool mode_ended() {
        this->compare32(load(0xc7684, gp[edi] + 0x14), ~0u);
        if (!flags.zf) return true;
        const auto mask = read(0xc768a, gp[edi] + 0x10a, 1);
        set_low_byte(gp[edx], flags.right(mask, 2, 1, false));
        this->test8(gp[edx] & 1);
        if (!flags.zf) return true;
        gp[eax] = load(0xc7698, 0x51dae8);
        flags.minus(read(0xc769d, gp[eax], 1), 0, 1);
        if (!flags.zf) return false;
        s.xmm[0] = scalar(0xc76a2, gp[edi] + 0x268);
        return !unequal(s.xmm[0], s.xmm[1]);
    }
    Word raise_level() {
        auto &level = s.xmm[0];
        auto &limit = s.xmm[1];
        level = scalar(0xc7657, gp[edi] + 0x268);
        flags.scalar_compare(level, limit, false);
        gp[ecx] = load(0xc7662, 0x51df54);
        if (!flags.cf && !flags.zf) {
            level = _mm_sub_ss(level, scalar(0xc766a, gp[ecx] + 4));
            flags.scalar_compare(limit, level, false);
            write_scalar(0xc7672, gp[edi] + 0x268, level);
            if (!flags.cf) write_scalar(0xc767c, gp[edi] + 0x268, limit);
        }
        if (mode_ended()) {
            reached(cancel);
            clear_mode(0xc76b3);
        }
        level = scalar(0xc76bd, gp[edi] + 0x264);
        limit = scalar(0xc76c5, 0x46a0d0);
        if (!unequal(level, limit)) return 0xc780b;
        reached(rising);
        gp[ecx] = signed_short(read(0xc76da, gp[ecx] + 2, 2));
        level = _mm_cvtsi32_ss(level, std::int32_t(gp[ecx]));
        level = _mm_mul_ss(level, scalar(0xc76e2, 0x46a16c));
        spill(0xc76ea, 8, level);
        round_time(0xc76f0, 8, 0xc76f4, 0xc);
        auto &duration = s.xmm[2];
        duration = _mm_cvtsi32_ss(duration, std::int32_t(slot(0xc76f8, 0xc)));
        level = _mm_div_ss(limit, duration);
        level = _mm_add_ss(level, scalar(0xc7705, gp[edi] + 0x264));
        flags.scalar_compare(level, limit, false);
        write_scalar(0xc7710, gp[edi] + 0x264, level);
        if (flags.cf || flags.zf) return 0xc780b;
        reached(full);
        write_scalar(0xc771e, gp[edi] + 0x264, limit);
        return 0xc7726;
    }
    Word lower_level() {
        auto &level = s.xmm[0];
        const auto zero = s.xmm[1];
        level = scalar(0xc772c, gp[edi] + 0x264);
        if (!unequal(level, zero)) return 0xc780b;
        reached(falling);
        gp[edx] = load(0xc7741, 0x51df54);
        gp[eax] = signed_short(read(0xc7747, gp[edx] + 2, 2));
        level = _mm_cvtsi32_ss(level, std::int32_t(gp[eax]));
        level = _mm_mul_ss(level, scalar(0xc774f, 0x456910));
        spill(0xc7757, 0xc, level);
        round_time(0xc775d, 0xc, 0xc7761, 8);
        level = _mm_cvtsi32_ss(level, std::int32_t(slot(0xc7765, 8)));
        auto &delta = s.xmm[2];
        delta = _mm_div_ss(scalar(0xc776b, 0x46a0d0), level);
        level = _mm_sub_ss(scalar(0xc7777, gp[edi] + 0x264), delta);
        flags.scalar_compare(zero, level, false);
        write_scalar(0xc7786, gp[edi] + 0x264, level);
        if (flags.cf || flags.zf) return 0xc780b;
        reached(empty);
        write_scalar(0xc7790, gp[edi] + 0x264, zero);
        return 0xc7798;
    }
    Word timed_mode() {
        reached(alternate);
        this->test8(read(0xc779e, gp[edi] + 0x148, 1) & 4);
        if (!flags.zf) {
            flags.minus(read(0xc77a7, gp[edi] + 0x2bc, 1), 1, 1);
            if (!flags.zf) {
                reached(change_state);
                push(0xc77b0, 1);
                gp[eax] = gp[esi];
                child(0xc77b4, 0xc77b9, 0xc7c20);
            }
            auto value = load(0xc77b9, gp[edi] + 0x134);
            store(0xc77b9, gp[edi] + 0x134, 4, flags.logic(value ^ 0x8000, 4));
        }
        if (!countdown(0x2be, 0xc77c5, 0xc77d5, true) || !flags.zf) return 0xc780b;
        gp[eax] = signed_byte(read(0xc77de, gp[edi] + 0x2bc, 1));
        gp[eax] = flags.increment(gp[eax], 4, true);
        if (flags.zf) {
            reached(expire_first);
            push(0xc7802, 0);
            gp[eax] = gp[esi];
            child(0xc7806, 0xc780b, 0xc7c20);
            return 0xc780b;
        }
        gp[eax] = flags.increment(gp[eax], 4, true);
        if (!flags.zf) return 0xc780b;
        reached(expire_second);
        gp[eax] = 3;
        child(0xc77f0, 0xc77f5, 0xc7d70);
        store(0xc77f5, gp[edi] + 0x2bc, 1, 0);
        return 0xc77fc;
    }
    Word select_mode() {
        gp[eax] = load(0xc759c, gp[edi] + 0x13c);
        this->compare32(gp[eax], ~0u);
        if (flags.zf) {
            reached(no_player);
            return 0xc780b;
        }
        gp[ecx] = load(0xc75ab, 0x4f3218);
        this->compare32(load(0xc75b1, gp[ecx] + 8), 1);
        if (!flags.zf) {
            reached(other_mode);
            return 0xc780b;
        }
        gp[edx] = load(0xc75bb, 0x4f54f4);
        gp[ecx] = load(0xc75c1, gp[edx] + 0x44);
        gp[eax] = flags.product(flags.logic(gp[eax] & 0xffff, 4), 0x21c);
        flags.minus(read(0xc75cf, gp[ecx] + gp[eax] + 0x88, 1), 1, 1);
        if (flags.zf) return timed_mode();
        set_low_byte(gp[eax], read(0xc75dd, 0x5020b4, 1));
        this->test8(gp[eax]);
        if (!flags.zf) return timed_mode();
        set_low_byte(gp[ecx], read(0xc75ea, gp[edi] + 0x148, 1));
        gp[eax] = 4;
        this->test8(gp[ecx] & 4);
        if (!flags.zf) toggle_mode();
        gp[eax] = load(0xc7643, gp[edi] + 0x134);
        s.xmm[1] = _mm_setzero_ps();
        gp[eax] = flags.right(gp[eax], 29, 4, false);
        this->test8(gp[eax] & 1);
        return flags.zf ? lower_level() : raise_level();
    }
    void mode_tick() {
        gp[ecx] = load(0xc7580, 0x4ecbd0);
        gp[edx] = load(0xc7586, gp[ecx] + 0x44);
        gp[esp] = flags.minus(gp[esp], 8, 4);
        push(0xc758c, gp[esi]);
        gp[esi] = gp[eax];
        gp[eax] = flags.logic(gp[eax] & 0xffff, 4) * 3;
        push(0xc7597, gp[edi]);
        gp[edi] = load(0xc7598, gp[edx] + gp[eax] * 4 + 8);
        const Word restore = select_mode();
        gp[edi] = pop(restore);
        gp[esi] = pop(restore + 1);
        gp[esp] = flags.plus(gp[esp], 8, 4);
        finish(restore + 5);
    }


    // C6E90 refreshes the unit's control vectors from its own direction or
    // the parent node. Offsets are signed and axis storage
    // can alias live object data. Read the next component at its use site.
    void reset_direction() {
        reached(reset_aim);
        gp[esi] = gp[edi] + 0x150;
        gp[eax] = gp[ebx];
        child(0xc6ef0, 0xc6ef5, 0xd25c0);
        gp[eax] = gp[esi];
        gp[ecx] = load(0xc6ef7, gp[eax]);
        gp[edx] = gp[edi] + 0x15c;
        store(0xc6eff, gp[edx], 4, gp[ecx]);
        gp[ecx] = load(0xc6f01, gp[eax] + 4);
        gp[eax] = load(0xc6f04, gp[eax] + 8);
        store(0xc6f07, gp[edx] + 4, 4, gp[ecx]);
        store(0xc6f0a, gp[edx] + 8, 4, gp[eax]);
        gp[edx] = load(0xc6f0d, gp[esi]);
        gp[eax] = load(0xc6f0f, gp[esi] + 4);
        gp[ecx] = gp[edi] + 0x180;
        store(0xc6f18, gp[ecx], 4, gp[edx]);
        gp[edx] = load(0xc6f1a, gp[esi] + 8);
        store(0xc6f1d, gp[ecx] + 4, 4, gp[eax]);
        store(0xc6f20, gp[ecx] + 8, 4, gp[edx]);
        gp[ecx] = load(0xc6f23, 0x474d08);
        gp[edx] = load(0xc6f29, gp[ecx]);
        gp[eax] = gp[edi] + 0x1b0;
        store(0xc6f31, gp[eax], 4, gp[edx]);
        gp[edx] = load(0xc6f33, gp[ecx] + 4);
        store(0xc6f36, gp[eax] + 4, 4, gp[edx]);
        gp[ecx] = load(0xc6f39, gp[ecx] + 8);
        store(0xc6f3c, gp[eax] + 8, 4, gp[ecx]);
        store(0xc6f3f, gp[esp] + 0x13, 1, 1);
    }

    void parent_direction() {
        reached(parent_aim);
        auto &v = s.xmm;
        gp[esi] = signed_byte(read(0xc6f80, gp[ecx] + 0x18, 1));
        v[1] = scalar(0xc6f84, gp[ecx] + 0x74);
        gp[esi] = flags.product(gp[esi], 0x34);
        v[2] = scalar(0xc6f8c, gp[ecx] + 0x78);
        v[0] = scalar(0xc6f91, gp[ecx] + 0x70);
        gp[eax] = flags.logic(gp[eax] & 0xffff, 4) * 3;
        gp[edx] = load(0xc6f9e, gp[edx] + gp[eax] * 4 + 8);
        gp[eax] = signed_short(read(0xc6fa2, gp[edx] + 0x116, 2));
        gp[esi] = flags.plus(gp[esi], gp[edx], 4);
        v[3] = scalar(0xc6fab, gp[eax] + gp[esi] + 0x1c);
        v[4] = scalar(0xc6fb1, gp[eax] + gp[esi] + 0x10);
        const Word matrix = gp[eax] = flags.plus(gp[eax], gp[esi], 4);
        v[3] = _mm_mul_ss(v[3], v[2]);
        v[4] = _mm_mul_ss(v[4], v[1]);
        v[3] = _mm_add_ss(v[3], v[4]);
        v[4] = _mm_mul_ss(scalar(0xc6fc5, matrix + 4), v[0]);
        v[3] = _mm_add_ss(v[3], v[4]);
        v[4] = scalar(0xc6fd2, matrix + 0x14);
        spill(0xc6fd7, 0x20, v[3]);
        v[3] = scalar(0xc6fdd, matrix + 0x20);
        gp[ecx] = slot(0xc6fe2, 0x20);
        v[3] = _mm_mul_ss(v[3], v[2]);
        v[4] = _mm_mul_ss(v[4], v[1]);
        v[3] = _mm_add_ss(v[3], v[4]);
        v[4] = _mm_mul_ss(scalar(0xc6ff2, matrix + 8), v[0]);
        v[3] = _mm_add_ss(v[3], v[4]);
        spill(0xc6fff, 0x24, v[3]);
        v[3] = _mm_mul_ss(scalar(0xc7005, matrix + 0x24), v[2]);
        v[2] = _mm_mul_ss(scalar(0xc700e, matrix + 0x18), v[1]);
        v[1] = scalar(0xc7017, matrix + 0xc);
        gp[eax] = slot(0xc701c, 0x24);
        v[3] = _mm_add_ss(v[3], v[2]);
        v[1] = _mm_mul_ss(v[1], v[0]);
        v[3] = _mm_add_ss(v[3], v[1]);
        spill(0xc702c, 0x28, v[3]);
        gp[edx] = slot(0xc7032, 0x28);
    }
    void write_direction(Word offset, Word first) {
        gp[esi] = gp[edi] + offset;
        store(first, gp[esi], 4, gp[ecx]);
        store(first + 2, gp[esi] + 4, 4, gp[eax]);
        store(first + 5, gp[esi] + 8, 4, gp[edx]);
    }
    void local_direction() {
        gp[edx] = load(0xc6f59, 0x4ecbd0);
        gp[edx] = load(0xc6f5f, gp[edx] + 0x44);
        gp[ecx] = load(0xc6f62, gp[edx] + gp[esi] + 8);
        gp[eax] = load(0xc6f66, gp[ecx] + 0x14);
        this->compare32(gp[eax], ~0u);
        if (!flags.zf) parent_direction();
        else {
            reached(local_aim);
            gp[edx] = flags.plus(gp[ecx], 0x70, 4);
            gp[ecx] = load(0xc6f73, gp[edx]);
            gp[eax] = load(0xc6f75, gp[edx] + 4);
            gp[edx] = load(0xc6f78, gp[edx] + 8);
        }
        write_direction(0x180, 0xc703c);
        write_direction(0x15c, 0xc704a);
        write_direction(0x150, 0xc7058);
        gp[edx] = load(0xc7060, 0x474d04);
        gp[eax] = load(0xc7066, gp[edx]);
        gp[ecx] = gp[edi] + 0x1b0;
        store(0xc706e, gp[ecx], 4, gp[eax]);
        gp[eax] = load(0xc7070, gp[edx] + 4);
        store(0xc7073, gp[ecx] + 4, 4, gp[eax]);
        gp[edx] = load(0xc7076, gp[edx] + 8);
        store(0xc7079, gp[ecx] + 8, 4, gp[edx]);
    }
    void direction() {
        gp[eax] = load(0xc6ed8, gp[edi] + 0x134);
        gp[ecx] = flags.right(gp[eax], 21, 4, false);
        this->test8(gp[ecx] & 1);
        if (!flags.zf) reset_direction();
        else {
            gp[eax] = flags.right(gp[eax], 1, 4, false);
            this->test8(gp[eax] & 1);
            if (!flags.zf) {
                reached(keep_aim);
                store(0xc6f4f, gp[esp] + 0x13, 1, 1);
                return;
            }
            local_direction();
        }
        store(0xc707c, gp[edi] + 0x148, 4, 0);
    }
    void apply_timed_controls() {
        reached(timed_controls);
        gp[eax] = load(0xc70b1, gp[edi] + 0x1f0);
        gp[esi] = load(0xc70b7, gp[edi] + 0x148);
        gp[esi] = flags.logic(gp[esi] | gp[eax], 4);
        this->test32(gp[eax] & 0x10000);
        store(0xc70c4, gp[edi] + 0x148, 4, gp[esi]);
        auto &value = s.xmm[0];
        if (!flags.zf) {
            gp[ecx] = load(0xc70cc, 0x51df54);
            gp[edx] = signed_short(read(0xc70d2, gp[ecx] + 2, 2));
            value = _mm_cvtsi32_ss(value, std::int32_t(gp[edx]));
            value = _mm_mul_ss(value, scalar(0xc70da, 0x46a130));
            spill(0xc70e2, 0x18, value);
            round_time(0xc70e8, 0x18, 0xc70ec, 0x1c);
            gp[ecx] = load(0xc70f0, gp[edi] + 0x1ec);
            const Word period = slot(0xc70f9, 0x1c);
            // Use the same signed CDQ/IDIV owner, including its fault on
            // a zero period or a quotient outside the signed 32-bit range.
            s.gp[eax] = gp[ecx];
            s.gp[edx] = std::int32_t(gp[ecx]) < 0 ? ~0u : 0;
            s.quotient(period, true);
            gp[edx] = s.gp[edx];
            gp[eax] = load(0xc70fd, gp[edi] + 0x148);
            this->test32(gp[edx]);
            if (flags.zf) {
                reached(pulse_on);
                value = scalar(0xc7107, 0x46a0d0);
                gp[eax] = flags.logic(gp[eax] | 0x10000, 4);
                store(0xc7114, gp[edi] + 0x148, 4, gp[eax]);
            } else {
                reached(pulse_off);
                value = scalar(0xc711c, 0x46a0d0);
                gp[eax] = flags.logic(gp[eax] & 0xfffeffff, 4);
                store(0xc7129, gp[edi] + 0x148, 4, gp[eax]);
            }
        } else value = _mm_setzero_ps();
        gp[ecx] = flags.increment(gp[ecx], 4, true);
        write_scalar(0xc7135, gp[edi] + 0x1c0, value);
        store(0xc713d, gp[edi] + 0x1ec, 4, gp[ecx]);
        if (flags.zf) store(0xc7145, gp[edi] + 0x1f0, 4, 0);
        store(0xc714f, gp[esp] + 0x13, 1, 1);
    }

    bool control_blocked(Word pc) {
        const Word mask = read(pc, gp[edi] + 0x10a, 1);
        set_low_byte(gp[eax], flags.right(mask, 2, 1, false));
        this->test8(gp[eax] & 1);
        return !flags.zf;
    }
    bool special_action() {
        this->compare32(gp[ebp], 0x400004a);
        if (!flags.zf) this->compare32(gp[ebp], 0x80000c4);
        return flags.zf;
    }
    void action_state(Word at) {
        push(at, 1);
        gp[eax] = gp[esi];
        child(at + 4, at + 9, 0x111e00);
    }
    bool inherit_primary() {
        gp[eax] = gp[esi];
        child(0xc7195, 0xc719a, 0x111cd0);
        gp[ecx] = gp[esi];
        gp[ebp] = gp[eax];
        child(0xc719e, 0xc71a3, 0xc9550);
        this->test8(gp[eax]);
        if (!flags.zf) {
            reached(primary_action);
            action_state(0xc71a7);
            this->compare32(load(0xc71b0, gp[ebx] + 0x13c), ~0u);
            if (!flags.zf) {
                gp[ecx] = load(0xc71b9, 0x4f54f0);
                set_low_byte(gp[edx], read(0xc71bf, gp[ecx] + 6, 1));
                this->test8(gp[edx]);
                if (flags.zf) {
                    this->compare32(gp[eax], 2);
                    set_low_byte(gp[eax], !flags.zf);
                    this->test8(gp[eax]);
                    return !flags.zf;
                }
            }
            this->compare32(gp[eax], 1);
        } else {
            if (!special_action()) return true;
            reached(primary_special);
            action_state(0xc71e3);
            this->compare32(gp[eax], 2);
        }
        set_low_byte(gp[eax], flags.zf);
        this->test8(gp[eax]);
        return !flags.zf;
    }
    void primary_controls() {
        gp[esi] = load(0xc715c, gp[edi] + 0x248);
        this->compare32(gp[esi], ~0u);
        if (flags.zf || control_blocked(0xc716b)) return;
        gp[edx] = load(0xc717c, 0x4ecbd0);
        gp[eax] = flags.logic(gp[esi] & 0xffff, 4);
        gp[ecx] = gp[eax] * 3;
        gp[eax] = load(0xc718c, gp[edx] + 0x44);
        gp[ebx] = load(0xc718f, gp[eax] + gp[ecx] * 4 + 8);
        if (inherit_primary()) {
            reached(primary_copy);
            gp[edx] = load(0xc71f6, gp[ebx] + 0x148);
            gp[eax] = load(0xc71fc, gp[edi] + 0x148);
            gp[edx] = flags.logic(gp[edx] & 0xffff, 4);
            gp[eax] = flags.logic(gp[eax] | gp[edx], 4);
            store(0xc720a, gp[edi] + 0x148, 4, gp[eax]);
            gp[eax] = gp[ebx] + 0x150;
            gp[edx] = load(0xc7216, gp[eax]);
            gp[ecx] = gp[edi] + 0x150;
            store(0xc721e, gp[ecx], 4, gp[edx]);
            gp[edx] = load(0xc7220, gp[eax] + 4);
            store(0xc7223, gp[ecx] + 4, 4, gp[edx]);
            gp[eax] = load(0xc7226, gp[eax] + 8);
            store(0xc7229, gp[ecx] + 8, 4, gp[eax]);
            gp[ebx] = flags.plus(gp[ebx], 0x1b0, 4);
            gp[edx] = load(0xc7232, gp[ebx]);
            gp[ecx] = gp[edi] + 0x1b0;
            store(0xc723a, gp[ecx], 4, gp[edx]);
            gp[eax] = load(0xc723c, gp[ebx] + 4);
            store(0xc723f, gp[ecx] + 4, 4, gp[eax]);
            gp[edx] = load(0xc7242, gp[ebx] + 8);
            store(0xc7245, gp[ecx] + 8, 4, gp[edx]);
        } else reached(primary_skip);
        gp[ebp] = slot(0xc7248, 0x14);
        store(0xc724c, gp[esp] + 0x13, 1, 1);
    }
    void secondary_action_state() {
        gp[esi] = load(0xc7280, gp[edi] + 0x24c);
        gp[edx] = load(0xc7286, 0x4ecbd0);
        gp[eax] = flags.logic(gp[esi] & 0xffff, 4);
        gp[ecx] = gp[eax] * 3;
        gp[eax] = load(0xc7296, gp[edx] + 0x44);
        gp[ecx] = load(0xc7299, gp[eax] + gp[ecx] * 4 + 8);
        gp[eax] = gp[esi];
        save(0xc729f, 0x1c, gp[ecx]);
        child(0xc72a3, 0xc72a8, 0x111cd0);
        gp[ecx] = gp[esi];
        gp[ebp] = gp[eax];
        store(0xc72ac, gp[esp] + 0x13, 1, 0);
        set_low_byte(gp[ebx], flags.logic(0, 1));
        child(0xc72b3, 0xc72b8, 0xc9550);
        this->test8(gp[eax]);
        if (!flags.zf) {
            reached(secondary_action);
            action_state(0xc72bc);
            this->compare32(gp[eax], 2);
            if (!flags.zf) this->test32(gp[eax]);
            if (flags.zf) store(0xc72d4, gp[esp] + 0x13, 1, 1);
            else store(0xc72ce, gp[esp] + 0x13, 1, gp[ebx]);
        } else if (special_action()) {
            reached(secondary_special);
            action_state(0xc72eb);
            this->compare32(gp[eax], 1);
            if (!flags.zf) this->test32(gp[eax]);
            if (flags.zf) set_low_byte(gp[ebx], 1);
            else set_low_byte(gp[ebx], flags.logic(0, 1));
        }
    }
    bool secondary_components() {
        gp[ecx] = slot(0xc7303, 0x1c);
        this->compare32(load(0xc7307, gp[ecx] + 0x13c), ~0u);
        if (!flags.zf) {
            gp[edx] = load(0xc7310, 0x4f54f0);
            set_low_byte(gp[eax], read(0xc7316, gp[edx] + 6, 1));
            this->test8(gp[eax]);
            if (flags.zf) {
                reached(secondary_player);
                this->test8(gp[ebx]);
                set_low_byte(gp[eax], flags.zf);
                if (flags.zf) {
                    set_low_byte(gp[edx], read(0xc7326, gp[esp] + 0x13, 1));
                    this->test8(gp[edx]);
                }
                if (flags.zf) set_low_byte(gp[edx], 1);
                else set_low_byte(gp[edx], flags.logic(0, 1));
                return true;
            }
        }
        this->test8(gp[ebx]);
        if (flags.zf) {
            set_low_byte(gp[eax], read(0xc7336, gp[esp] + 0x13, 1));
            this->test8(gp[eax]);
            if (flags.zf) {
                set_low_byte(gp[eax], 1);
                set_low_byte(gp[edx], 1);
                return true;
            }
        }
        set_low_byte(gp[eax], flags.logic(0, 1));
        this->test8(gp[ebx]);
        if (!flags.zf) return false;
        set_low_byte(gp[edx], read(0xc7348, gp[esp] + 0x13, 1));
        this->test8(gp[edx]);
        if (!flags.zf) return false;
        set_low_byte(gp[edx], 1);
        return true;
    }
    void copy_secondary() {
        this->test8(gp[eax]);
        if (!flags.zf) {
            reached(secondary_direction);
            gp[ebx] = gp[eax] = gp[ecx] + 0x15c;
            gp[ebp] = load(0xc735e, gp[ebx]);
            gp[esi] = gp[edi] + 0x15c;
            store(0xc7366, gp[esi], 4, gp[ebp]);
            gp[ebp] = load(0xc7368, gp[ebx] + 4);
            store(0xc736b, gp[esi] + 4, 4, gp[ebp]);
            gp[ebx] = load(0xc736e, gp[ebx] + 8);
            store(0xc7371, gp[esi] + 8, 4, gp[ebx]);
            gp[ebx] = load(0xc7374, gp[eax]);
            gp[esi] = gp[edi] + 0x180;
            store(0xc737c, gp[esi], 4, gp[ebx]);
            gp[ebx] = load(0xc737e, gp[eax] + 4);
            store(0xc7381, gp[esi] + 4, 4, gp[ebx]);
            gp[eax] = load(0xc7384, gp[eax] + 8);
            store(0xc7387, gp[esi] + 8, 4, gp[eax]);
        }
        this->test8(gp[edx]);
        if (!flags.zf) {
            reached(secondary_flags);
            gp[edx] = load(0xc738e, gp[ecx] + 0x148);
            gp[ebp] = load(0xc7394, gp[edi] + 0x148);
            gp[edx] = flags.logic(gp[edx] & 0xffff0000, 4);
            gp[ebp] = flags.logic(gp[ebp] | gp[edx], 4);
            store(0xc73a2, gp[edi] + 0x148, 4, gp[ebp]);
            gp[edx] = load(0xc73a8, gp[ecx] + 0x148);
            gp[eax] = gp[ebp];
            gp[edx] = flags.logic(gp[edx] & 0x20, 4);
            gp[edx] = flags.logic(gp[edx] | gp[eax], 4);
            store(0xc73b5, gp[edi] + 0x148, 4, gp[edx]);
            gp[eax] = load(0xc73bb, gp[ecx] + 0x1c0);
            store(0xc73c1, gp[edi] + 0x1c0, 4, gp[eax]);
        }
    }
    void secondary_controls() {
        this->compare32(load(0xc7251, gp[edi] + 0x24c), ~0u);
        if (flags.zf || control_blocked(0xc725e)) return;
        gp[eax] = slot(0xc726f, 0x30);
        child(0xc7273, 0xc7278, 0x116ab0);
        this->test8(gp[eax]);
        if (flags.zf) return;
        secondary_action_state();
        if (secondary_components()) copy_secondary();
        else reached(secondary_skip);
        gp[ebp] = slot(0xc73c7, 0x14);
        store(0xc73cb, gp[esp] + 0x13, 1, 1);
    }

    void controls() {
        gp[eax] = flags.right(load(0xc7086, gp[ebp] + 0xbc), 11, 4, false);
        this->test8(gp[eax] & 1);
        if (!flags.zf) {
            reached(skip_controls);
            return;
        }
        gp[ebx] = load(0xc7097, gp[edi] + 0x134);
        gp[ecx] = load(0xc709d, gp[edi] + 0x1ec);
        gp[ebx] = flags.right(gp[ebx], 22, 4, false);
        set_low_byte(gp[ebx], flags.logic(gp[ebx] & 1, 1));
        this->test32(gp[ecx]);
        if (!flags.zf && !less()) apply_timed_controls();
        this->test8(gp[ebx]);
        if (flags.zf) {
            primary_controls();
            secondary_controls();
            this->test32(load(0xc73d0, gp[edi] + 0x148) & 0xffff0000);
            if (!flags.zf) {
                reached(stamp_controls);
                gp[ecx] = load(0xc73dc, 0x51df54);
                gp[edx] = load(0xc73e2, gp[ecx] + 8);
                store(0xc73e5, gp[edi] + 0x244, 4, gp[edx]);
                store(0xc73eb, gp[esp] + 0x13, 1, 1);
            }
        }
        gp[ebx] = slot(0xc73f0, 0x30);
    }
    bool active_request() {
        flags.minus(read(0xc73f4, gp[edi] + 0xaa, 1), 1, 1);
        if (flags.zf) {
            reached(query_active);
            gp[eax] = gp[ebx];
            if (!native_frame_vehicle_contact_active::transfer_port(*this, 0xc73ffu, 0xc7404u, gp[eax]))
                child(0xc73ff, 0xc7404, 0xf6850);
            this->test8(gp[eax]);
            if (!flags.zf) return true;
        }
        gp[eax] = load(0xc7408, gp[edi] + 0x148);
        this->test8((gp[eax] >> 8) & 8);
        return !flags.zf;
    }
    Word control_transition() {
        if (active_request()) set_low_byte(gp[ecx], 1);
        else set_low_byte(gp[ecx], flags.logic(0, 1));
        gp[eax] = flags.right(load(0xc7419, gp[ebp] + 0xbc), 28, 4, false);
        this->test8(gp[eax] & 1);
        if (flags.zf) return 0xc756f;
        this->test8(gp[ecx]);
        auto &v = s.xmm;
        v[1] = _mm_setzero_ps();
        if (flags.zf) {
            v[0] = scalar(0xc7431, gp[edi] + 0x334);
            flags.scalar_compare(v[0], v[1], false);
            if (flags.cf || flags.zf) return 0xc756f;
        }
        v[0] = scalar(0xc7442, gp[edi] + 0x338);
        if (unequal(v[0], v[1])) {
            reached(transition_decay);
            v[0] = scalar(0xc7533, gp[edi] + 0x334);
            gp[edx] = load(0xc753b, 0x51df54);
            v[0] = _mm_sub_ss(v[0], scalar(0xc7541, gp[edx] + 4));
            flags.scalar_compare(v[1], v[0], false);
            write_scalar(0xc7549, gp[edi] + 0x334, v[0]);
            if (!flags.cf) {
                reached(transition_stop);
                write_scalar(0xc7553, gp[edi] + 0x334, v[1]);
                write_scalar(0xc755b, gp[edi] + 0x338, v[1]);
            }
            return 0xc7563;
        }
        this->test8(gp[ecx]);
        v[2] = scalar(0xc7459, gp[ebp] + 0x1d8);
        v[2] = _mm_add_ss(v[2], scalar(0xc7461, gp[ebp] + 0x1d4));
        if (!flags.zf) {
            gp[ecx] = load(0xc746b, 0x51df54);
            v[0] = scalar(0xc7471, gp[ecx] + 4);
            v[0] = _mm_add_ss(v[0], scalar(0xc7476, gp[edi] + 0x334));
            flags.scalar_compare(v[2], v[0], false);
            write_scalar(0xc7481, gp[edi] + 0x334, v[0]);
            if (!flags.cf && !flags.zf) {
                reached(transition_advance);
                return 0xc7563;
            }
        }
        flags.scalar_compare(v[2], scalar(0xc748f, gp[edi] + 0x334), false);
        if (!flags.cf && !flags.zf) {
            reached(transition_partial);
            v[0] = scalar(0xc7498, gp[ebp] + 0x1d4);
            flags.scalar_compare(v[0], scalar(0xc74a0, gp[edi] + 0x334), false);
            if (!flags.cf && !flags.zf) {
                v[1] = scalar(0xc74a9, gp[edi] + 0x334);
                v[1] = _mm_div_ss(v[1], v[0]);
                v[1] = _mm_mul_ss(v[1], scalar(0xc74b5, gp[ebp] + 0x1dc));
            } else v[1] = scalar(0xc74bf, gp[ebp] + 0x1dc);
            v[0] = scalar(0xc74c7, gp[edi] + 0x334);
            v[3] = scalar(0xc74cf, gp[ebp] + 0x1dc);
            v[0] = _mm_add_ss(v[0], v[1]);
            v[0] = _mm_mul_ss(v[0], scalar(0xc74db, gp[ebp] + 0x1e0));
            v[3] = _mm_add_ss(v[3], v[2]);
            v[0] = _mm_div_ss(v[0], v[3]);
        } else {
            reached(transition_full);
            v[1] = scalar(0xc74ed, gp[ebp] + 0x1dc);
            v[0] = scalar(0xc74f5, gp[ebp] + 0x1e0);
        }
        gp[eax] = gp[ebx];
        child(0xc74ff, 0xc7504, 0xce860);
        this->test8(gp[eax]);
        if (!flags.zf) v[0] = scalar(0xc7508, 0x46a0ec);
        v[2] = _mm_add_ss(v[0], v[1]);
        write_scalar(0xc7517, gp[edi] + 0x334, v[2]);
        write_scalar(0xc751f, gp[edi] + 0x338, v[0]);
        return 0xc7527;
    }

    void control_tick() {
        gp[esp] = flags.minus(gp[esp], 0x1c, 4);
        push(0xc6e93, gp[ebx]);
        gp[ebx] = slot(0xc6e94, 0x24);
        push(0xc6e98, gp[ebp]);
        push(0xc6e99, gp[esi]);
        gp[esi] = flags.logic(gp[ebx] & 0xffff, 4) * 3;
        gp[eax] = load(0xc6ea4, 0x4ecbd0);
        gp[ecx] = load(0xc6ea9, gp[eax] + 0x44);
        gp[eax] = load(0xc6eac, 0x4f0414);
        push(0xc6eb1, gp[edi]);
        gp[esi] = flags.shift(gp[esi], 2, 4);
        gp[edi] = load(0xc6eb5, gp[ecx] + gp[esi] + 8);
        gp[edx] = flags.logic(load(0xc6eb9, gp[edi]) & 0xffff, 4);
        gp[edx] = flags.shift(gp[edx], 4, 4);
        gp[ebp] = load(0xc6ec4, gp[edx] + gp[eax] + 8);
        gp[eax] = gp[ebx];
        save(0xc6eca, 0x14, gp[ebp]);
        store(0xc6ece, gp[esp] + 0x13, 1, 0);
        child(0xc6ed3, 0xc6ed8, 0xd3260);
        direction();
        controls();
        Word restore = control_transition();
        const bool prior = restore == 0xc756f;
        if (prior) {
            set_low_byte(gp[eax], read(0xc756f, gp[esp] + 0x13, 1));
            restore = 0xc7573;
        }
        gp[edi] = pop(restore);
        gp[esi] = pop(restore + 1);
        gp[ebp] = pop(restore + 2);
        if (!prior) set_low_byte(gp[eax], 1);
        gp[ebx] = pop(restore + (prior ? 3 : 5));
        gp[esp] = flags.plus(gp[esp], 0x1c, 4);
        finish(restore + (prior ? 7 : 9), 4);
    }

    // D3260 synchronizes both owner handles in mode 4 only. A release
    // callback can change the pending handle, so read it again afterwards.
    void synchronize_owner() {
        push(0xd3260, gp[edi]);
        gp[edi] = gp[eax];
        gp[eax] = load(0xd3263, 0x4f3218);
        flags.minus(read(0xd3268, gp[eax] + 12, 1), 4, 1);
        if (flags.zf) {
            reached(sync_owners);
            gp[edx] = load(0xd3272, 0x4ecbd0);
            gp[ecx] = flags.logic(gp[edi] & 0xffffu, 4) * 3;
            gp[eax] = load(0xd3282, gp[edx] + 0x44);
            push(0xd3285, gp[ebx]);
            gp[ebx] = load(0xd3286, gp[eax] + 4 * gp[ecx] + 8);
            gp[eax] = load(0xd328a, gp[ebx] + 0x13c);
            flags.minus(gp[eax], load(0xd3290, gp[ebx] + 0x2a8), 4);
            if (!flags.zf) change_player();
            else reached(same_player);
            gp[eax] = load(0xd32cd, gp[ebx] + 0x130);
            flags.minus(gp[eax], load(0xd32d3, gp[ebx] + 0x2ac), 4);
            if (!flags.zf) {
                flags.minus(gp[eax], ~0u, 4);
                if (!flags.zf) {
                    reached(drop_secondary);
                    gp[edx] = gp[edi];
                    child(0xd32e2, 0xd32e7, 0xb1df0);
                }
                gp[ebx] = load(0xd32e7, gp[ebx] + 0x2ac);
                flags.minus(gp[ebx], ~0u, 4);
                if (!flags.zf) {
                    reached(bind_secondary);
                    child(0xd32f2, 0xd32f7, 0xb3730);
                }
            } else reached(same_secondary);
            gp[ebx] = pop(0xd32f7);
        } else reached(skip_sync);
        gp[edi] = pop(0xd32f8);
        finish(0xd32f9);
    }

    void change_player() {
        flags.minus(gp[eax], ~0u, 4);
        if (!flags.zf) {
            reached(drop_player);
            gp[eax] = gp[edi];
            child(0xd329f, 0xd32a4, 0xb36e0);
        }
        push(0xd32a4, gp[ebp]);
        gp[ebp] = load(0xd32a5, gp[ebx] + 0x2a8);
        flags.minus(gp[ebp], ~0u, 4);
        if (!flags.zf) {
            push(0xd32b0, gp[esi]);
            gp[esi] = load(0xd32b1, 0x4f54f4);
            gp[eax] = gp[ebp];
            child(0xd32b9, 0xd32be, 0x16e940);
            flags.logic(gp[eax], 4);
            if (!flags.zf) {
                reached(bind_player);
                gp[esi] = gp[ebp];
                gp[eax] = gp[edi];
                child(0xd32c6, 0xd32cb, 0xb3670);
            } else reached(stale_player);
            gp[esi] = pop(0xd32cb);
        } else reached(unbound_player);
        gp[ebp] = pop(0xd32cc);
    }

    void run() {
        if constexpr (Entry == 0xd3260) synchronize_owner();
        else if constexpr (Entry == 0xc6e90) control_tick();
        else if constexpr (Entry == 0x117340) event_tick();
        else if constexpr (Entry == 0xc7580) mode_tick();
        else static_assert(Entry == 0, "Unknown TU1.5 unit update");
    }
};
} // namespace halo2::native_object_motion_tail::unit
