#pragma once

#include "physics/runtime/native_tu15_frame_update_islands.hpp"

namespace halo2::native_frame_callbacks {
struct UpdatePairs : UpdateIslands {
    void remove_pair();
    void merge_pairs();
    void merge_islands();

    void choose_capacity(Word needed) const {
        auto& capacity = gp[0];
        capacity = plus(capacity, capacity);
        equal(needed, capacity);
        if (!less()) capacity = needed;
    }
};

// 320260. Look first in the sorted pending range, then in the two
// unsorted deferred lists, then in the surviving island's active pairs.
// Pending and active entries own two interfaces with ordered release.
inline void UpdatePairs::remove_pair() {
    auto& [row, field, data, first, stack, second, owner, index] = gp;
    data = slot(0x320260, 4);
    reserve(8);
    push(0x320267, first);
    push(0x320268, second);
    push(0x320269, owner);
    push(0x32026a, index);
    index = field;
    row = read(0x32026d, index + 0x80);
    first = read(0x320273, index + 0x84);
    equal(row, first);
    store(0x32027b, index + 12, 1, 1);
    if (flags.cf) {
        field = read(0x320281, data);
        owner = read(0x320283, field + 4);
        do {
            field = read(0x320286, row);
            field = read(0x320288, field + 4);
            equal(field, owner);
            if (!flags.cf) {
                if (!flags.zf) break;
                field = read(0x320291, row + 4);
                field = read(0x320294, field + 4);
                second = read(0x320297, data + 4);
                equal(field, read(0x32029a, second + 4));
                set_byte(1, flags.cf);
                if (!test(Byte(field), 1)) break;
            }
            field = read(0x3202a4, index + 0x84);
            row = plus(row, 16);
            equal(row, field);
        } while (flags.cf);
        equal(row, first);
    }
    const auto pending_match = [&] {
        if (flags.zf) return false;
        field = read(0x3202b9, row);
        owner = read(0x3202bb, data);
        field = read(0x3202bd, field + 4);
        if (!equal(field, read(0x3202c0, owner + 4))) return false;
        field = read(0x3202c9, row + 4);
        owner = read(0x3202cc, data + 4);
        field = read(0x3202cf, field + 4);
        return equal(field, read(0x3202d2, owner + 4));
    };
    const auto done = [&](Word pc) {
        index = pop(pc);
        owner = pop(pc + 1);
        second = pop(pc + 2);
        first = pop(pc + 3);
        release(8);
        finish(pc + 7, 4);
    };
    if (pending_match()) {
        equal(read(0x3202db, index + 0x80), row);
        while (flags.cf) {
            data = read(0x3202f0, index + 0x80);
            owner = read(0x3202f6, data);
            field = read(0x3202f8, index + 0x88);
            store(0x3202fe, field, owner);
            owner = read(0x320300, data + 4);
            store(0x320303, field + 4, owner);
            owner = read(0x320306, data + 8);
            store(0x320309, field + 8, owner);
            data = read(0x32030c, data + 12);
            store(0x32030f, field + 12, data);
            data = read(0x320312, index + 0x80);
            owner = read(0x320318, index + 0x88);
            field = 16;
            data = plus(data, field);
            owner = plus(owner, field);
            field = data;
            equal(field, row);
            store(0x32032b, index + 0x88, owner);
            store(0x320331, index + 0x80, data);
        }
        row = read(0x320339, index + 0x80);
        field = read(0x32033f, row + 8);
        if (test(field)) {
            row = read(0x320346, field);
            owner = read(0x320348, field + 8);
            call(0x32034b, read(0x32034b, row + 20), 3);
            data = read(0x32034e, owner);
            field = owner;
            call(0x320352, read(0x320352, data + 16), 3);
        }
        store(0x320355, index + 0x80, plus(read(0x320355, index + 0x80), 16));
        done(0x32035c);
        return;
    }
    const auto remove_deferred = [&] {
        owner = read(0x3203d4, row + 4);
        owner = decrement(owner);
        store(0x3203d8, row + 4, owner);
        row = read(0x3203db, data + owner * 8);
        index = pop(0x3203de);
        store(0x3203df, data + field * 8, row);
        row = read(0x3203e2, data + owner * 8 + 4);
        owner = pop(0x3203e6);
        second = pop(0x3203e7);
        store(0x3203e8, data + field * 8 + 4, row);
        first = pop(0x3203ec);
        release(8);
        finish(0x3203f0, 4);
    };
    first = read(0x320366, data);
    test(first);
    save(0x32036a, 20, first);
    row = !flags.zf ? first - 16 : flags.logic(0, 4);
    row = read(0x320377, row + 32);
    row = read(0x32037a, row + 68);
    owner = read(0x32037d, row + 0x78);
    row = plus(row, 0x74);
    field = flags.logic(0, 4);
    test(owner);
    if (positive()) {
        owner = read(0x320389, first + 4);
        data = read(0x32038c, row);
        save(0x32038e, 16, owner);
        owner = data;
        do {
            first = read(0x320394, owner);
            second = slot(0x320396, 16);
            if (equal(read(0x32039a, first + 4), second)) {
                first = read(0x32039f, owner + 4);
                second = slot(0x3203a2, 28);
                second = read(0x3203a6, second + 4);
                first = read(0x3203a9, first + 4);
                if (equal(first, read(0x3203ac, second + 4))) {
                    remove_deferred();
                    return;
                }
            }
            first = read(0x3203b1, row + 4);
            field = increment(field);
            owner = plus(owner, 8);
            equal(field, first);
        } while (less());
        data = slot(0x3203bc, 28);
        first = slot(0x3203c0, 20);
    }
    second = read(0x3203c4, data + 4);
    test(second);
    save(0x3203c9, 28, second);
    row = !flags.zf ? second - 16 : flags.logic(0, 4);
    field = read(0x3203f5, row + 32);
    row = read(0x3203f8, field + 68);
    data = read(0x3203fb, row + 0x78);
    row = plus(row, 0x74);
    field = flags.logic(0, 4);
    test(data);
    if (positive()) {
        owner = read(0x320407, first + 4);
        data = read(0x32040a, row);
        save(0x32040c, 16, owner);
        owner = data;
        do {
            second = slot(0x320412, 16);
            first = read(0x320416, owner);
            equal(read(0x320418, first + 4), second);
            second = slot(0x32041b, 28);
            if (flags.zf) {
                first = read(0x320421, owner + 4);
                first = read(0x320424, first + 4);
                if (equal(first, read(0x320427, second + 4))) {
                    remove_deferred();
                    return;
                }
            }
            first = read(0x32042c, row + 4);
            field = increment(field);
            owner = plus(owner, 8);
            equal(field, first);
        } while (less());
        first = slot(0x320437, 20);
    }
    row = test(first) ? first - 16 : flags.logic(0, 4);
    field = read(0x320446, row + 32);
    owner = read(0x320449, field + 68);
    index = plus(index, -28u);
    if (equal(owner, index)) {
        row = test(second) ? second - 16 : flags.logic(0, 4);
        data = read(0x32045e, row + 32);
        owner = read(0x320461, data + 68);
    }
    row = read(0x320464, owner + 0x6c);
    index = flags.logic(0, 4);
    test(row);
    if (positive()) {
        field = read(0x320471, owner + 0x68);
        first = read(0x320474, first + 4);
        row = field;
        bool found = false;
        do {
            data = read(0x320480, row);
            if (equal(read(0x320482, data + 4), first)) {
                data = read(0x320487, row + 4);
                data = read(0x32048a, data + 4);
                if (equal(data, read(0x32048d, second + 4))) {
                    found = true;
                    break;
                }
            }
            data = read(0x320492, owner + 0x6c);
            index = increment(index);
            row = plus(row, 16);
            equal(index, data);
        } while (less());
        if (!found) {
            done(0x32049d);
            return;
        }
        first = flags.shift(index, 4, 4);
        field = read(0x3204ac, field + first + 8);
        if (test(field)) {
            row = read(0x3204b4, field);
            second = read(0x3204b6, field + 8);
            call(0x3204b9, read(0x3204b9, row + 20), 3);
            data = read(0x3204bc, second);
            field = second;
            call(0x3204c1, read(0x3204c1, data + 16), 3);
        }
        second = read(0x3204c4, owner + 0x6c);
        second = decrement(second);
        row = second;
        equal(index, row);
        store(0x3204cc, owner + 0x6c, second);
        field = index;
        if (less()) {
            data = first;
            do {
                row = read(0x3204d5, owner + 0x68);
                row = plus(row, data);
                index = row + 16;
                first = read(0x3204dd, index);
                store(0x3204df, row, first);
                first = read(0x3204e1, index + 4);
                store(0x3204e4, row + 4, first);
                first = read(0x3204e7, index + 8);
                store(0x3204ea, row + 8, first);
                index = read(0x3204ed, index + 12);
                store(0x3204f0, row + 12, index);
                row = read(0x3204f3, owner + 0x6c);
                field = increment(field);
                data = plus(data, 16);
                equal(field, row);
            } while (less());
        }
    }
    done(0x3204fe);
}

// 318DE0. Merge sorted 16-byte rows, preferring the original on equal
// endpoint keys. Duplicates release both interfaces and count only once.
// The temporary copy, growth calls and writes stay in their original order.
inline void UpdatePairs::merge_pairs() {
    auto& [value, field, data, incoming, stack, next, output, temp] = gp;
    enter_handler(0x318de0, 0x37f578);
    reserve(44);
    value = read(0x318df8, output + 4);
    push(0x318dfb, incoming);
    push(0x318dfc, next);
    push(0x318dfd, temp);
    push(0x318dfe, value);
    field = sp + 40;
    call(0x318e03);
    value = slot(0x318e08, 44);
    temp = read(0x318e0c, output + 4);
    next = flags.logic(0, 4);
    value = flags.logic(value & 0x7fffffff, 4);
    equal(value, temp);
    save(0x318e18, 64, next);
    if (less()) {
        choose_capacity(temp);
        push(0x318e26, 16);
        push(0x318e28, value);
        value = sp + 44;
        push(0x318e2d, value);
        call(0x318e2e);
        release(12);
    }
    value = read(0x318e36, output + 4);
    data = temp;
    field = flags.logic(0, 4);
    equal(value, next);
    save(0x318e3f, 40, data);
    if (positive()) {
        value = flags.logic(0, 4);
        do {
            data = read(0x318e47, output);
            temp = slot(0x318e49, 36);
            data = plus(data, value);
            incoming = read(0x318e4f, data);
            temp = plus(temp, value);
            store(0x318e53, temp, incoming);
            incoming = read(0x318e55, data + 4);
            store(0x318e58, temp + 4, incoming);
            incoming = read(0x318e5b, data + 8);
            store(0x318e5e, temp + 8, incoming);
            data = read(0x318e61, data + 12);
            store(0x318e64, temp + 12, data);
            data = read(0x318e67, output + 4);
            field = increment(field);
            value = plus(value, 16);
            equal(field, data);
        } while (less());
        data = slot(0x318e72, 40);
    }
    incoming = slot(0x318e76, 72);
    value = read(0x318e7a, output + 4);
    temp = read(0x318e7d, incoming + 4);
    temp = plus(temp, value);
    value = read(0x318e82, output + 8);
    value = flags.logic(value & 0x7fffffff, 4);
    equal(value, temp);
    if (less()) {
        choose_capacity(temp);
        push(0x318e96, 16);
        push(0x318e98, value);
        push(0x318e99, output);
        call(0x318e9a);
        data = slot(0x318e9f, 52);
        release(12);
    }
    field = flags.logic(0, 4);
    equal(data, next);
    store(0x318eaa, output + 4, temp);
    save(0x318ead, 20, next);
    save(0x318eb1, 12, field);
    save(0x318eb5, 32, next);
    if (positive()) {
        save(0x318ebf, 24, next);
        save(0x318ec3, 16, next);
        save(0x318ec7, 28, next);
        const auto earlier = [&] {
            incoming = read(0x318ef0, data + 4);
            equal(incoming, read(0x318ef3, temp + 4));
            if (flags.cf) return true;
            data = incoming;
            if (!equal(data, read(0x318efa, temp + 4))) return false;
            data = read(0x318eff, field + 4);
            temp = read(0x318f02, value + 4);
            data = read(0x318f05, data + 4);
            equal(data, read(0x318f08, temp + 4));
            set_byte(2, flags.cf);
            return test(Byte(data), 1);
        };
        const auto same = [&] {
            data = read(0x318f52, field);
            temp = read(0x318f54, value);
            data = read(0x318f56, data + 4);
            if (!equal(data, read(0x318f59, temp + 4))) return false;
            field = read(0x318f5e, field + 4);
            data = read(0x318f61, value + 4);
            field = read(0x318f64, field + 4);
            return equal(field, read(0x318f67, data + 4));
        };
        do {
            equal(next, read(0x318ed0, incoming + 4));
            if (!less()) break;
            value = read(0x318ed9, incoming);
            field = slot(0x318edb, 16);
            data = slot(0x318edf, 36);
            temp = read(0x318ee3, value + field);
            value = plus(value, field);
            field = slot(0x318ee8, 28);
            field = plus(field, data);
            data = read(0x318eee, field);
            if (earlier()) {
                data = read(0x318f12, output);
                temp = read(0x318f14, field);
                value = slot(0x318f16, 24);
                incoming = slot(0x318f1a, 20);
                data = plus(data, value);
                store(0x318f20, data, temp);
                temp = read(0x318f22, field + 4);
                store(0x318f25, data + 4, temp);
                temp = read(0x318f28, field + 8);
                store(0x318f2b, data + 8, temp);
                field = read(0x318f2e, field + 12);
                temp = slot(0x318f31, 28);
                store(0x318f35, data + 12, field);
                data = slot(0x318f38, 12);
                incoming = increment(incoming);
                temp = plus(temp, 16);
                data = increment(data);
                value = plus(value, 16);
                save(0x318f44, 20, incoming);
                save(0x318f48, 28, temp);
                save(0x318f4c, 24, value);
                save(0x318fcd, 12, data);
            } else if (same()) {
                value = read(0x318f6c, value + 8);
                data = read(0x318f6f, value);
                temp = read(0x318f71, value + 8);
                field = value;
                call(0x318f76, read(0x318f76, data + 20), 3);
                value = read(0x318f79, temp);
                field = temp;
                call(0x318f7d, read(0x318f7d, value + 16), 3);
                field = slot(0x318f80, 16);
                value = slot(0x318f84, 32);
                field = plus(field, 16);
                next = increment(next);
                value = increment(value);
                save(0x318f8d, 16, field);
                save(0x318f91, 32, value);
            } else {
                data = read(0x318f97, output);
                temp = read(0x318f99, value);
                field = slot(0x318f9b, 24);
                data = plus(data, field);
                store(0x318fa1, data, temp);
                temp = read(0x318fa3, value + 4);
                store(0x318fa6, data + 4, temp);
                temp = read(0x318fa9, value + 8);
                store(0x318fac, data + 8, temp);
                value = read(0x318faf, value + 12);
                temp = slot(0x318fb2, 16);
                store(0x318fb6, data + 12, value);
                data = slot(0x318fb9, 12);
                temp = plus(temp, 16);
                next = increment(next);
                data = increment(data);
                field = plus(field, 16);
                save(0x318fc5, 16, temp);
                save(0x318fc9, 24, field);
                save(0x318fcd, 12, data);
            }
            data = slot(0x318fd1, 40);
            equal(slot(0x318fd5, 20), data);
            field = slot(0x318fd9, 12);
            incoming = slot(0x318fdd, 72);
        } while (less());
    }
    value = read(0x318fe7, incoming + 4);
    temp = data;
    temp = flags.minus(temp, slot(0x318fec, 32), 4);
    temp = plus(temp, value);
    value = read(0x318ff2, output + 8);
    value = flags.logic(value & 0x7fffffff, 4);
    equal(value, temp);
    if (less()) {
        choose_capacity(temp);
        push(0x319006, 16);
        push(0x319008, value);
        push(0x319009, output);
        call(0x31900a);
        data = slot(0x31900f, 52);
        field = slot(0x319013, 24);
        release(12);
    }
    value = slot(0x31901a, 20);
    equal(value, data);
    store(0x319020, output + 4, temp);
    if (flags.zf) {
        equal(next, read(0x319025, incoming + 4));
        if (less()) {
            value = next;
            field = flags.shift(field, 4, 4);
            value = flags.shift(value, 4, 4);
            for (;;) {
                data = read(0x319038, incoming);
                temp = read(0x31903a, output);
                data = plus(data, value);
                incoming = read(0x31903e, data);
                temp = plus(temp, field);
                store(0x319042, temp, incoming);
                incoming = read(0x319044, data + 4);
                store(0x319047, temp + 4, incoming);
                incoming = read(0x31904a, data + 8);
                store(0x31904d, temp + 8, incoming);
                data = read(0x319050, data + 12);
                store(0x319053, temp + 12, data);
                data = slot(0x319056, 72);
                temp = read(0x31905a, data + 4);
                next = increment(next);
                value = plus(value, 16);
                field = plus(field, 16);
                equal(next, temp);
                if (!less()) break;
                incoming = slot(0x319034, 72);
            }
        }
    } else if (less()) {
        data = slot(0x31906c, 20);
        value = data;
        field = flags.shift(field, 4, 4);
        value = flags.shift(value, 4, 4);
        do {
            temp = slot(0x319078, 36);
            incoming = read(0x31907c, output);
            temp = plus(temp, value);
            next = read(0x319080, temp);
            incoming = plus(incoming, field);
            store(0x319084, incoming, next);
            next = read(0x319086, temp + 4);
            store(0x319089, incoming + 4, next);
            next = read(0x31908c, temp + 8);
            store(0x31908f, incoming + 8, next);
            temp = read(0x319092, temp + 12);
            store(0x319095, incoming + 12, temp);
            temp = slot(0x319098, 40);
            data = increment(data);
            value = plus(value, 16);
            field = plus(field, 16);
            equal(data, temp);
        } while (less());
    }
    field = sp + 36;
    save(0x3190ab, 64, none);
    call(0x3190b3);
    field = slot(0x3190b8, 56);
    temp = pop(0x3190bc);
    next = pop(0x3190bd);
    incoming = pop(0x3190be);
    store(0x3190bf, s.fs_base, field);
    release(56);
    finish(0x3190c9);
}

// 3190D0. Bring both islands to the active list before joining them.
// Append bodies, constraints, actions and pending pairs separately. Repair
// each backlink at its original publication point, then release the donor.
inline void UpdatePairs::merge_islands() {
    auto& [value, field, data, target, stack, start, size, source] = gp;
    push(0x3190d0, field);
    push(0x3190d1, target);
    target = slot(0x3190d2, 12);
    push(0x3190d6, size);
    push(0x3190d7, source);
    source = slot(0x3190d8, 24);
    equal(target, source);
    size = field;
    save(0x3190e0, 12, size);
    if (!flags.zf) {
        set_byte(0, byte(0x3190ea, target + 0x29));
        if (!test(Byte(value), 1)) {
            push(0x3190f1, target);
            call(0x3190f2);
        }
        set_byte(0, byte(0x3190f7, source + 0x29));
        if (!test(Byte(value), 1)) {
            push(0x3190fe, source);
            field = size;
            call(0x319101);
        }
        value = source + 0x68;
        push(0x319109, start);
        push(0x31910a, value);
        size = target + 0x68;
        call(0x31910e);
        start = read(0x319113, target + 0x40);
        size = read(0x319116, source + 0x40);
        value = read(0x319119, target + 0x44);
        field = target + 0x3c;
        size = plus(size, start);
        value = flags.logic(value & 0x7fffffff, 4);
        release(4);
        equal(value, size);
        if (less()) {
            choose_capacity(size);
            push(0x319135, 4);
            push(0x319137, value);
            push(0x319138, field);
            call(0x319139);
            release(12);
        }
        store(0x319141, target + 0x40, size);
        field = read(0x319144, source + 0x40);
        value = flags.logic(0, 4);
        test(field);
        if (positive()) {
            do {
                field = read(0x319150, source + 0x3c);
                field = read(0x319153, field + value * 4);
                data = read(0x319156, target + 0x3c);
                store(0x319159, data + start * 4, field);
                data = read(0x31915c, source + 0x3c);
                field = read(0x31915f, data + value * 4);
                store(0x319162, field + 0x44, target);
                data = read(0x319165, source + 0x3c);
                field = read(0x319168, data + value * 4);
                store(0x31916b, field + 0x58, start);
                field = read(0x31916e, source + 0x40);
                value = increment(value);
                start = increment(start);
                equal(value, field);
            } while (less());
        }
        const auto append = [&](Word offset, Word stride, Word pc) {
            size = read(pc, source + offset + 4);
            value = read(pc + 3, target + offset + 8);
            start = target + offset;
            size = plus(size, field);
            value = flags.logic(value & 0x7fffffff, 4);
            equal(value, size);
            save(pc + 18, 24, field);
            if (less()) {
                choose_capacity(size);
                push(pc + 32, stride);
                push(pc + 34, value);
                push(pc + 35, start);
                call(pc + 36);
                field = slot(pc + 41, 36);
                release(12);
            }
            store(pc + 48, start + 4, size);
            data = read(pc + 51, source + offset + 4);
            value = flags.logic(0, 4);
            test(data);
            return positive();
        };
        field = read(0x319177, target + 0x50);
        if (append(0x4c, 4, 0x31917a)) {
            field = flags.shift(field, 2, 4);
            do {
                data = read(0x3191c0, source + 0x4c);
                data = read(0x3191c3, data + value * 4);
                size = read(0x3191c6, start);
                store(0x3191c9, field + size, data);
                data = read(0x3191cc, source + 0x4c);
                data = read(0x3191cf, data + value * 4);
                store(0x3191d2, data + 16, target);
                data = read(0x3191d5, source + 0x50);
                value = increment(value);
                field = plus(field, 4);
                equal(value, data);
            } while (less());
        }
        field = read(0x3191e0, target + 0x5c);
        if (append(0x58, 4, 0x3191e3)) {
            data = field * 4;
            do {
                field = read(0x319226, source + 0x58);
                field = read(0x319229, field + value * 4);
                size = read(0x31922c, start);
                store(0x31922f, data + size, field);
                store(0x319232, field + 20, target);
                field = read(0x319235, source + 0x5c);
                value = increment(value);
                data = plus(data, 4);
                equal(value, field);
            } while (less());
        }
        value = read(0x319240, source + 8);
        field = read(0x319243, target + 8);
        equal(field, value);
        if (positive()) value = field;
        start = read(0x31924c, target + 12);
        size = read(0x31924f, target + 16);
        store(0x319252, target + 8, value);
        data = read(0x319255, source + 12);
        start = plus(start, data);
        data = read(0x31925a, target + 24);
        store(0x31925d, target + 12, start);
        value = read(0x319260, source + 16);
        size = plus(size, value);
        value = read(0x319265, target + 20);
        store(0x319268, target + 16, size);
        field = read(0x31926b, source + 24);
        data = plus(data, field);
        field = read(0x319270, target + 0x78);
        store(0x319273, target + 24, data);
        data = read(0x319276, source + 20);
        value = plus(value, data);
        store(0x31927b, target + 20, value);
        if (append(0x74, 8, 0x31927e)) {
            field = flags.shift(field, 3, 4);
            do {
                data = read(0x3192c0, source + 0x74);
                start = read(0x3192c3, data + value * 8);
                size = read(0x3192c6, target + 0x74);
                store(0x3192c9, field + size, start);
                data = read(0x3192cc, data + value * 8 + 4);
                store(0x3192d0, field + size + 4, data);
                data = read(0x3192d4, source + 0x78);
                value = increment(value);
                field = plus(field, 8);
                equal(value, data);
            } while (less());
        }
        value = slot(0x3192df, 16);
        field = read(0x3192e3, value + 8);
        data = read(0x3192e6, value + 12);
        data = read(0x3192e9, field + data * 4 - 4);
        size = read(0x3192ed, source + 0x24);
        store(0x3192f0, field + size * 4, data);
        field = read(0x3192f3, source + 0x24);
        data = read(0x3192f6, value + 8);
        data = read(0x3192f9, data + field * 4);
        store(0x3192fc, data + 0x24, field);
        store(0x3192ff, value + 12, decrement(read(0x3192ff, value + 12)));
        set_byte(0, byte(0x319302, target + 0x28));
        test(Byte(value), 1);
        start = pop(0x319307);
        if (flags.zf) {
            set_byte(0, byte(0x31930a, source + 0x28));
            test(Byte(value), 1);
        }
        set_byte(0, flags.zf ? flags.logic(0, 1) : 1);
        store(0x319317, target + 0x28, Byte(value), 1);
        set_byte(0, byte(0x31931a, source + 0xae));
        if (test(Byte(value), 1)) store(0x319324, target + 0xae, 1, 1);
        value = read(0x31932b, source);
        push(0x31932d, 1);
        field = source;
        call(0x319331, read(0x319331, value), 2);
    }
    source = pop(0x319333);
    size = pop(0x319334);
    value = target;
    target = pop(0x319337);
    field = pop(0x319338);
    finish(0x319339, 8);
}
} // namespace halo2::native_frame_callbacks
