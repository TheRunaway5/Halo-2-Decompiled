#pragma once
#include "gameplay/units/native_tu15_frame_damage_boundary.hpp"

namespace halo2::native_frame_damage {

// DCFF0. A section has a byte accumulator and a 16-bit fired mask. The
// upper 13 bits of its pending word are a delay in ticks. Multiple response
// records with equal thresholds are visited in definition order.
template<class State> void Delivery<State>::section_damage() {
    auto& [value, item, record, pending, stack, state, section, response] = gp;
    constexpr Word response_size = 0x50, fired = 0, accumulated = 2, delayed = 4;
    reserve(0x20);
    value = slot(0xdcff3, 0x28);
    item = read(0xdcff7, objects);
    record = read(0xdcffd, item + object_rows);
    item = slot(0xdd000, 0x24);
    value = index(value);
    push(0xdd009, section);
    section = slot(0xdd00a, 0x34);
    value *= 3;
    value = read(0xdd011, record + object_body + value * 4);
    record = flags.product(section, 0x38);
    push(0xdd01a, response);
    record = plus(record, read(0xdd01b, item + 0xc0));
    test(section);
    save(0xdd023, 0x10, record);

    const auto accumulate = [&]() {
        item = signed_short(half(0xdd03f, value + 0x122));
        x[2] = _mm_setzero_ps();
        x[0] = real(0xdd049, one);
        item = plus(item, value);
        value = read(0xdd053, record + 0xc);
        push(0xdd056, pending);
        push(0xdd057, state);
        state = item + section * 8;
        item = flags.logic(0, 4);
        test(value);
        x[1] = x[2];
        Word marker = 0xdd09d;
        if (!flags.zf && !less()) {
            response = half(0xdd064, state + fired);
            record = read(0xdd068, record + 0x10);
            do {
                pending = flags.shift(1, Byte(item), 4);
                if (!test(response & pending)) {
                    x[1] = real(0xdd08f, record + 8);
                    if (different(x[1], x[2])) marker = 0xdd0a4;
                    break;
                }
                x[0] = real(0xdd07b, record + 8);
                item = increase(item);
                record = plus(record, response_size);
                equal(item, value);
                if (!less()) marker = 0xdd088;
            } while (less());
        }
        store(marker, sp + 0x13, marker != 0xdd0a4, 1);
        x[0] = _mm_sub_ss(x[0], x[1]);
        x[1] = real(0xdd0ad, 0x46a0c4);
        if (greater(x[0], x[1])) x[1] = x[0];
        x[0] = local(0xdd0bd, 0x44);
        x[0] = _mm_div_ss(x[0], x[1]);
        if (greater(x[0], x[2])) {
            record = byte(0xdd0cc, state + accumulated);
            x[0] = product(x[0], real(0xdd0d0, 0x46a148));
            x[1] = _mm_cvtsi32_ss(x[1], fp::si(record));
            x[0] = sum(x[0], x[1]);
            value = Word(_mm_cvttss_si32(x[0]));
            test(value);
            if (less()) value = flags.logic(0, 4);
            else if (!equal(value, 255) && !less()) value = 255;
            store(0xdd0f8, state + accumulated, Byte(value), 1);
            value = read(0xdd0fb, clock);
            item = signed_short(half(0xdd100, value + 2));
            value = slot(0xdd104, 0x18);
            x[0] = _mm_cvtsi32_ss(x[0], fp::si(item));
            x[0] = product(x[0], real(0xdd10c, value + 0x24));
            spill(0xdd111, 0x20, x[0]);
            s.fp.push(extended(0xdd117, sp + 0x20));
            integer(0xdd11b, 0x1c);
            set_half(2, half(0xdd11f, sp + 0x1c));
            store(0xdd124, state + 6, Half(record), 2);
        } else value = slot(0xdd12a, 0x18);
    };
    const auto delay = [&]() {
        pending = slot(0xdd29a, 0x14);
        value = flags.logic(0, 4);
        set_half(0, half(0xdd2a0, state + delayed));
        if (test(value & 0xfff8)) {
            value = flags.logic(value & 7, 4);
            if (!equal(value, pending)) {
                record = slot(0xdd2b2, 0x3c);
                push(0xdd2b6, item);
                item = slot(0xdd2b7, 0x3c);
                push(0xdd2bb, section);
                push(0xdd2bc, record);
                record = slot(0xdd2bd, 0x40);
                push(0xdd2c1, item);
                push(0xdd2c2, record);
                call(0xdd2c3);
                x[2] = _mm_setzero_ps();
            }
        }
        item = read(0xdd2cb, clock);
        value = flags.logic(0, 4);
        set_byte(0, byte(0xdd2d3, state + delayed));
        set_byte(0, flags.logic(Byte(value) ^ Byte(pending), 1));
        value = flags.logic(value & 7, 4);
        store(0xdd2db, state + delayed, flags.logic(half(0xdd2db, state + delayed) ^ Half(value), 2), 2);
        record = signed_short(half(0xdd2df, item + 2));
        x[0] = _mm_cvtsi32_ss(x[0], fp::si(record));
        x[0] = product(x[0], real(0xdd2e7, response + 0x2c));
        spill(0xdd2ec, 0x24, x[0]);
        s.fp.push(extended(0xdd2f2, sp + 0x24));
        integer(0xdd2f6, 0x28);
        item = slot(0xdd2fa, 0x28);
        value = flags.logic(0, 4);
        set_byte(0, byte(0xdd300, state + delayed));
        record = item * 8;
        value = flags.logic(value & 7, 4);
        value = flags.logic(value | record, 4);
        store(0xdd30f, state + delayed, Half(value), 2);
        item = read(0xdd313, response + 0x34);
        if (equal(item, none)) return;
        record = slot(0xdd31b, 0x3c);
        value = read(0xdd31f, response + 4);
        push(0xdd322, record);
        push(0xdd323, item);
        item = read(0xdd324, response + 0x38);
        response = slot(0xdd327, 0x40);
        value = flags.right(value, 20, 4, false);
        set_byte(0, flags.logic(value & 1, 1));
        record = response;
        call(0xdd332);
        push(0xdd337, 1);
        push(0xdd339, pending);
        push(0xdd33a, section);
        section = response;
        call(0xdd33d);
        x[2] = _mm_setzero_ps();
        section = slot(0xdd345, 0x40);
    };

    const auto suppress_randomly = [&]() {
        x[0] = real(0xdd239, response + 0x44);
        if (!different(x[0], x[2])) return false;
        record = read(0xdd247, random_state);
        value = read(0xdd24d, record);
        value = plus(flags.product(value, 1664525), 1013904223);
        store(0xdd25a, record, value);
        value = flags.right(value, 16, 4, false);
        test(value);
        save(0xdd261, 0x2c, value);
        s.fp.push(static_cast<long double>(fp::si(slot(0xdd265, 0x2c))));
        if (less()) s.fp.st(0) = fp::add(s.fp.st(0), extended(0xdd26b, unsigned_bias));
        s.fp.st(0) = fp::mul(s.fp.st(0), extended(0xdd271, random_scale));
        s.fp.push(extended(0xdd277, response + 0x44));
        at(0xdd27a);
        s.compare_and_pop(s.fp.st(1));
        at(0xdd27c);
        s.fp.pop();
        return above();
    };
    const auto fire = [&]() {
        set_byte(0, byte(0xdd1ab, sp + 0x13));
        test(Byte(value), 1);
        set_byte(3, 1);
        if (!flags.zf) {
            record = slot(0xdd1b5, 0x18);
            if (test(byte(0xdd1b9, record + 4) & 4, 1)) {
                value = slot(0xdd1bf, 0x38);
                push(0xdd1c3, 0);
                push(0xdd1c5, 0);
                push(0xdd1c7, value);
                call(0xdd1c8);
                if (test(Byte(value), 1)) set_byte(3, flags.logic(0, 1));
            }
        }
        item = slot(0xdd1d3, 0x38);
        record = slot(0xdd1d7, 0x34);
        push(0xdd1db, item);
        item = slot(0xdd1dc, 0x18);
        value = section;
        call(0xdd1e2);
        if (!test(Byte(value), 1)) {
            set_byte(3, flags.logic(0, 1));
            store(0xdd1ed, sp + 0x11, 1, 1);
        }
        x[0] = local(0xdd1f2, 0x44);
        const bool exceeds = greater(x[0], real(0xdd1f8, response + 0x4c));
        value = read(0xdd1fc, response + 4);
        if (test(value & 0x200000) == exceeds) {
            set_byte(3, flags.logic(0, 1));
            store(0xdd213, sp + 0x11, 1, 1);
        }
        item = slot(0xdd218, 0x48);
        record = read(0xdd21c, item + 0x30);
        const Word mask = test((record >> 8) & 4, 1) ? 0x1000000 : 0x800000;
        if (test(value & mask)) {
            set_byte(3, flags.logic(0, 1));
            store(0xdd234, sp + 0x11, 1, 1);
        }
        if (suppress_randomly()) return true;
        if (test(Byte(pending), 1)) {
            x[0] = real(0xdd28c, response + 0x2c);
            if (greater(x[0], x[2])) delay();
            else {
                value = slot(0xdd34b, 0x3c);
                record = slot(0xdd34f, 0x34);
                push(0xdd353, item);
                item = slot(0xdd354, 0x3c);
                push(0xdd358, section);
                push(0xdd359, value);
                value = slot(0xdd35a, 0x20);
                push(0xdd35e, item);
                push(0xdd35f, record);
                call(0xdd360);
                x[2] = _mm_setzero_ps();
            }
            return false;
        }
        set_byte(0, byte(0xdd36a, sp + 0x11));
        return test(Byte(value), 1);
    };
    const auto respond = [&]() {
        if (!equal(byte(0xdd12e, state + accumulated), 255, 1)) return;
        store(0xdd138, state + accumulated, 0, 1);
        record = read(0xdd13c, value + 0xc);
        item = flags.logic(0, 4);
        equal(record, item);
        store(0xdd143, sp + 0x12, 0, 1);
        spill(0xdd148, 0x20, x[2]);
        save(0xdd14e, 0x14, item);
        if (flags.zf || less()) return;
        save(0xdd158, 0x1c, item);
        do {
            record = flags.shift(1, Byte(item), 4);
            item = half(0xdd167, state + fired);
            if (!test(item & record)) {
                response = read(0xdd173, value + 0x10);
                item = slot(0xdd176, 0x1c);
                set_byte(0, byte(0xdd17a, sp + 0x12));
                x[0] = real(0xdd17e, response + item + 8);
                response = plus(response, item);
                test(Byte(value), 1);
                store(0xdd188, sp + 0x11, 0, 1);
                if (flags.zf) {
                    store(0xdd18f, sp + 0x12, 1, 1);
                    spill(0xdd194, 0x20, x[0]);
                } else if (different(x[0], local(0xdd19c, 0x20))) return;
                if (fire()) {
                    item = slot(0xdd372, 0x14);
                    value = flags.shift(1, Byte(item), 4);
                    store(0xdd37d, state + fired, flags.logic(half(0xdd37d, state + fired) | Half(value), 2), 2);
                }
            }
            item = slot(0xdd381, 0x14);
            response = slot(0xdd385, 0x1c);
            value = slot(0xdd389, 0x18);
            record = read(0xdd38d, value + 0xc);
            item = increase(item);
            response = plus(response, response_size);
            equal(item, record);
            save(0xdd396, 0x14, item);
            save(0xdd39a, 0x1c, response);
        } while (less());
    };
    if (!less()) {
        item = signed_short(half(0xdd02d, value + 0x120));
        item = flags.right(item, 3, 4, false);
        equal(section, item);
        if (less()) {
            accumulate();
            respond();
            state = pop(0xdd3a4);
            pending = pop(0xdd3a5);
        }
    }
    response = pop(0xdd3a6);
    section = pop(0xdd3a7);
    release(0x20);
    finish(0xdd3ab, 24);
}
} // namespace halo2::native_frame_damage
