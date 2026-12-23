#pragma once
#include "gameplay/units/native_tu15_frame_damage_boundary.hpp"

namespace halo2::native_frame_damage {

// 116B80. Resolve the authored sound for this unit and message index.
// The sentinel output test reads the destination, even on a missing tag.
template<class State> void Delivery<State>::voice_sound() {
    auto& [value, tag_data, message, count, stack, saved, sound, result] = gp;
    tag_data = read(0x116b80, objects);
    tag_data = read(0x116b86, tag_data + object_rows);
    value = index(value) * 3;
    value = read(0x116b91, tag_data + object_body + value * 4);
    tag_data = signed_short(half(0x116b95, value + 0x342));
    tag_data = plus(tag_data, value);
    tag_data = read(0x116b9e, tag_data);
    push(0x116ba0, sound);
    sound = flags.logic(none, 4);
    set_byte(0, flags.logic(0, 1));
    if (!equal(tag_data, none)) {
        tag_data = index(tag_data);
        push(0x116bb1, count);
        count = read(0x116bb2, definitions);
        tag_data = flags.shift(tag_data, 4, 4);
        test(Half(message), 2);
        tag_data = read(0x116bbe, tag_data + count + 8);
        if (!less()) {
            count = read(0x116bc4, tag_data + 12);
            message = signed_short(message);
            equal(message, count);
            if (less()) {
                tag_data = read(0x116bce, tag_data + 16);
                message = flags.shift(message, 4, 4);
                sound = read(0x116bd4, message + tag_data + 12);
                if (!equal(sound, none)) {
                    value = sound;
                    call(0x116bdf);
                    set_byte(0, flags.minus(0, Byte(value), 1));
                    set_byte(0, flags.borrow(Byte(value), Byte(value), 1));
                    set_byte(0, flags.increment(Byte(value), 1, false));
                }
            }
        }
        count = pop(0x116bea);
    }
    if (!equal(read(0x116beb, result), 0)) store(0x116bf0, result, sound);
    sound = pop(0x116bf2);
    finish(0x116bf3);
}

// 116C00. Priorities 13 and 14 permit equality. Priority 12 also
// considers the active voice flag before comparing the old priority.
template<class State> void Delivery<State>::voice_priority() {
    auto& [value, field, priority, allowed, stack, voice, body, sound] = gp;
    push(0x116c00, field);
    push(0x116c01, allowed);
    push(0x116c02, voice);
    push(0x116c03, body);
    body = read(0x116c04, objects);
    body = read(0x116c0a, body + object_rows);
    field = index(value) * 3;
    body = read(0x116c18, body + object_body + field * 4);
    voice = signed_short(half(0x116c1c, body + 0x342));
    field = slot(0x116c23, 0x1c);
    push(0x116c27, sound);
    sound = flags.logic(none, 4);
    voice = plus(voice, body);
    set_byte(3, flags.logic(0, 1));
    test(field);
    save(0x116c31, 16, sound);
    const auto choose = [&]() {
        if (!flags.zf) {
            sound = read(0x116c37, field);
            equal(sound, none);
            save(0x116c3c, 16, sound);
        }
        if (flags.zf && !equal(Half(priority), none, 2)) {
            sound = sp + 16;
            call(0x116c4c);
            sound = slot(0x116c51, 16);
            if (equal(sound, none)) return;
        }
        set_byte(2, byte(0x116c5a, body + 0x10a));
        set_byte(2, flags.right(Byte(priority), 2, 1, false));
        test(priority & 1, 1);
        set_half(2, half(0x116c66, sp + 0x18));
        if (!flags.zf && !equal(Half(priority), 15, 2)) return;
        set_half(0, half(0x116c73, voice + 12));
        if (!test(Half(value), 2)) {
            set_byte(3, 1);
            return;
        }
        field = signed_short(priority);
        if (equal(field, 12)) {
            equal(Half(value), 10, 2);
            if (!less()) {
                set_byte(1, byte(0x116c9d, voice + 0x49));
                if (!test(Byte(field), 1)) {
                    set_byte(3, flags.logic(0, 1));
                    return;
                }
            }
        } else if (!less() && (equal(field, 14) || less())) {
            equal(Half(priority), Half(value), 2);
            set_byte(3, !less());
            return;
        }
        equal(Half(priority), Half(value), 2);
        set_byte(3, !flags.zf && !less());
    };
    choose();
    value = slot(0x116cae, 0x20);
    if (test(value)) store(0x116cb6, value, sound);
    value = slot(0x116cb8, 0x1c);
    if (test(value)) {
        field = read(0x116cc0, voice + 0x44);
        store(0x116cc3, value, field);
    }
    sound = pop(0x116cc5);
    body = pop(0x116cc6);
    voice = pop(0x116cc7);
    set_byte(0, Byte(allowed));
    allowed = pop(0x116cca);
    field = pop(0x116ccb);
    finish(0x116ccc, 12);
}

template<class State> void Delivery<State>::damage_voice() {
    auto& [value, field, message, priority, stack, type, voice, sound] = gp;
    reserve(0x34);
    message = read(0x116ec3, objects);
    message = read(0x116ec9, message + object_rows);
    push(0x116ecc, priority);
    set_byte(3, Byte(value));
    value = index(slot(0x116ecf, 0x3c));
    push(0x116ed8, type);
    value *= 3;
    value = read(0x116edc, message + object_body + value * 4);
    push(0x116ee0, voice);
    voice = signed_short(half(0x116ee1, value + 0x342));
    voice = plus(voice, value);
    type = flags.logic(0, 4);
    set_byte(2, flags.logic(0, 1));
    equal(field, none);
    push(0x116ef1, sound);
    store(0x116ef2, sp + 0x13, 0, 1);
    store(0x116ef7, sp + 0x12, 0, 1);
    if (!flags.zf) {
        message = read(0x116efe, definitions);
        field = tag(field);
        field = read(0x116f0d, field + message + 8);
        message = read(0x116f11, field + 0x14);
        set_half(5, half(0x116f14, field + 0x12));
        message = flags.right(message, 7, 4, false);
        set_byte(2, flags.logic(message & 1, 1));
    }
    const auto fatal_voice = [&]() {
        sound = read(0x116f26, value + 0x12c);
        set_byte(1, flags.logic(0, 1));
        if (!equal(sound, none)) {
            value = read(0x116f33, 0x5020c8);
            field = read(0x116f38, value + object_rows);
            sound = flags.product(index(sound), 0x888);
            equal(half(0x116f47, sound + field + 0x86), 5, 2);
            set_byte(1, !less());
        } else {
            x[0] = local(0x116f55, 0x50);
            x[0] = sum(x[0], real(0x116f5b, 0x46a16c));
            x[1] = real(0x116f63, value + 0x100);
            if (greater(x[1], x[0])) set_byte(1, 1);
        }
        if (equal(Half(type), 7, 2) || test(Byte(message), 1)) message = 3;
        else if (equal(Half(type), 1, 2)) {
            value = read(0x116f82, game_options);
            set_byte(1, byte(0x116f87, value + 0xc));
            message = flags.logic(0, 4);
            set_byte(2, !equal(Byte(field), 4, 1));
        } else if (equal(Half(type), 3, 2) || equal(Half(type), 4, 2) || equal(Half(type), 9, 2)) message = 2;
        else if (!test(Byte(field), 1) && equal(Half(type), 6, 2)) message = 5;
        else {
            set_byte(2, byte(0x116fbd, sp + 0x4c));
            set_byte(2, flags.minus(0, Byte(message), 1));
            message = flags.borrow(message, message, 4);
            message = flags.logic(message & 4, 4);
        }
        return true;
    };

    const auto random_below = [&](Word pc, Word threshold) {
        field = read(pc, random_state);
        call(pc + 6);
        s.fp.push(extended(pc + 11, threshold));
        at(pc + 17);
        s.compare_and_pop(s.fp.st(1));
        at(pc + 19);
        s.fp.pop();
        return above();
    };
    const auto pain_voice = [&]() {
        if (!equal(half(0x116fe1, voice + 0x42), 0, 2)) return false;
        x[0] = real(0x116fec, value + 0x100);
        greater(x[0], real(0x116ff4, 0x46a0e8));
        store(0x116ffb, sp + 0x4c, 1, 1);
        if (!above()) store(0x117002, sp + 0x4c, 0, 1);
        field = slot(0x117007, 0x50);
        message = slot(0x11700b, 0x54);
        value = slot(0x11700f, 0x48);
        push(0x117013, field);
        push(0x117014, message);
        sound = sp + 0x58;
        call(0x117019);
        set_byte(0, equal(slot(0x11701e, 0x50), 2));
        equal(Half(type), 1, 2);
        store(0x11702a, sp + 0x12, Byte(value), 1);
        if (flags.zf) message = 11;
        else if (test(Byte(value), 1)) {
            set_byte(0, byte(0x11703b, sp + 0x4c));
            if (!test(Byte(value), 1)) message = 10;
            else message = random_below(0x117043, 0x44aa48) ? 8 : 9;
        } else {
            if (!equal(half(0x11706f, voice + 0x40), 0, 2)) return false;
            equal(half(0x11707a, voice + 0x3e), 3, 2);
            if (!less()) return false;
            if (!equal(half(0x117085, voice + 12), 0, 2) && !random_below(0x11708c, 0x46a240)) return false;
            set_byte(2, byte(0x1170a7, sp + 0x4c));
            set_byte(2, flags.minus(0, Byte(message), 1));
            message = flags.borrow(message, message, 4);
            message = flags.logic(message & 0xfffffffd, 4);
            message = plus(message, 10);
        }
        return true;
    };
    const auto request = [&]() {
        if (!(test(Byte(priority), 1) ? fatal_voice() : pain_voice())) return false;
        set_byte(3, flags.minus(0, Byte(priority), 1));
        save(0x1170b7, 0x4c, none);
        priority = flags.borrow(priority, priority, 4);
        priority = flags.logic(priority & 3, 4);
        priority = plus(priority, 12);
        call(0x1170c7);
        type = value;
        if (equal(Half(type), none, 2)) return false;
        value = sp + 0x4c;
        push(0x1170dc, value);
        value = slot(0x1170dd, 0x4c);
        push(0x1170e1, 0);
        push(0x1170e3, priority);
        message = type;
        call(0x1170e6);
        if (!test(Byte(value), 1)) return false;
        message = read(0x1170f3, clock);
        value = flags.logic(0, 4);
        field = 12;
        sound = sp + 0x14;
        transfer(0x117104);
        value = signed_short(half(0x117106, message + 2));
        field = slot(0x11710a, 0x4c);
        x[0] = _mm_cvtsi32_ss(x[0], fp::si(value));
        x[0] = product(x[0], real(0x117112, 0x46a130));
        store(0x11711a, sp + 0x14, Half(priority), 2);
        store(0x11711f, sp + 0x16, Half(type), 2);
        save(0x117124, 0x18, field);
        spill(0x117128, 0x4c, x[0]);
        s.fp.push(extended(0x11712e, sp + 0x4c));
        integer(0x117132, 0x50);
        set_half(1, half(0x117136, sp + 0x50));
        value = flags.logic(none, 4);
        save(0x11713e, 0x24, value);
        store(0x117142, sp + 0x28, Half(value), 2);
        save(0x117147, 0x2c, value);
        value = slot(0x11714b, 0x48);
        priority = sp + 0x14;
        store(0x117153, sp + 0x1e, Half(field), 2);
        save(0x117158, 0x30, 0);
        call(0x117160);
        set_byte(0, byte(0x117165, sp + 0x12));
        test(Byte(value), 1);
        store(0x11716b, sp + 0x13, 1, 1);
        return true;
    };
    if (request()) {
        const auto ticks = [&](Word pc, Word& rate, Word address, Word duration, unsigned target) {
            rate = signed_short(half(pc, address + 2));
            x[0] = _mm_cvtsi32_ss(x[0], fp::si(rate));
            x[0] = product(x[0], real(pc + 8, duration));
            spill(pc + 16, 0x4c, x[0]);
            s.fp.push(extended(pc + 22, sp + 0x4c));
            integer(pc + 26, 0x48);
            set_half(target, half(pc + 30, sp + 0x48));
        };
        if (!flags.zf) {
            message = read(0x117172, clock);
            ticks(0x117178, value, message, 0x46a11c, 1);
            set_byte(0, byte(0x11719b, sp + 0x13));
            sound = pop(0x11719f);
            store(0x1171a0, voice + 0x42, Half(field), 2);
            voice = pop(0x1171a4);
            type = pop(0x1171a5);
            priority = pop(0x1171a6);
            release(0x34);
            finish(0x1171aa, 16);
            return;
        }
        value = read(0x1171ad, clock);
        ticks(0x1171b2, message, value, 0x46a0cc, 1);
        store(0x1171d5, voice + 0x40, Half(field), 2);
        ticks(0x1171d9, message, value, 0x449fd4, 1);
        store(0x1171fc, voice + 0x3e, flags.increment(half(0x1171fc, voice + 0x3e), 2, false), 2);
        equal(half(0x117200, voice + 0x3e), 3, 2);
        store(0x117205, voice + 0x3c, Half(field), 2);
        if (flags.zf) {
            ticks(0x11720b, message, value, 0x46a11c, 0);
            store(0x11722e, voice + 0x40, Half(value), 2);
        }
    }
    set_byte(0, byte(0x117232, sp + 0x13));
    sound = pop(0x117236);
    voice = pop(0x117237);
    type = pop(0x117238);
    priority = pop(0x117239);
    release(0x34);
    finish(0x11723d, 16);
}
} // namespace halo2::native_frame_damage
