#pragma once

#include "physics/runtime/native_tu15_frame_callbacks.hpp"

namespace halo2::native_frame_callbacks {

// The cluster masks contain old and new memberships. Walk their allocation
// and placement lists in TU order, including changes made by nested calls.
// Child-visible addresses are TU1.5 values, never host pointers.
struct UpdateGeometry : Boundary<fp::WorldState> {
    void object_membership();
    void stamp_components();
    void remove_cluster();
    void change_clusters() { child(s, at(0x180470), 0x243dc0); }
    template<auto Cos, auto Sin> void cluster_transitions();

private:
    bool next_object();
    void release_attachments();
    template<auto Cos, auto Sin> void place_effect();
};

// The current index survives ordinary callbacks in EBP, while the upper
// bound and allocation bitmap must be read again on each search.
inline bool UpdateGeometry::next_object() {
    auto& row = gp[0];
    row = gp[5] + 1;
    test(row);
    if (less()) return false;
    gp[6] = read(0xb8e37, gp[3] + 0x38);
    equal(row, gp[6]);
    if (!less()) return false;
    gp[2] = read(0xb8e3e, gp[3] + 0x48);
    do {
        gp[1] = flags.logic(row & 31, 4);
        gp[7] = flags.shift(1, gp[1], 4);
        gp[1] = flags.right(row, 5, 4, true);
        if (test(read(0xb8e52, gp[2] + gp[1] * 4) & gp[7])) return !equal(row, none);
        row = increment(row);
        equal(row, gp[6]);
    } while (less());
    return false;
}

inline void UpdateGeometry::object_membership() {
    push(0xb8e20, gp[3]);
    gp[3] = read(0xb8e21, objects);
    push(0xb8e27, gp[5]);
    push(0xb8e28, gp[6]);
    push(0xb8e29, gp[7]);
    gp[5] = flags.logic(none, 4);
    auto& datum = gp[7];
    auto& current = gp[6];
    while (next_object()) {
        current = read(0xb8e68, gp[3] + 0x24);
        datum = read(0xb8e6b, gp[3] + 0x44);
        current = plus(flags.product(current, gp[0]), datum);
        datum = signed_half(half(0xb8e73, current));
        datum = flags.logic(flags.shift(datum, 16, 4) | gp[0], 4);
        gp[5] = gp[0];
        if (!test(byte(0xb8e7d, current + 2) & 0x40, 1)) continue;
        gp[2] = slot(0xb8e83, 24);
        push(0xb8e87, gp[2]);
        gp[0] = datum;
        call(0xb8e8a);
        if (!test(byte(0xb8e8f, current + 2) & 1, 1)) {
            if (!test(Byte(gp[0]), 1)) continue;
            gp[0] = index(datum);
            gp[2] = gp[0] * 3;
            gp[0] = read(0xb8f18, objects);
            gp[1] = read(0xb8f1d, gp[0] + 0x44);
            current = read(0xb8f20, gp[1] + gp[2] * 4 + 8);
            call(0xb8f24);
            gp[0] = read(0xb8f29, current + 0xb4);
            call(0xb8f2f);
            continue;
        }
        if (test(Byte(gp[0]), 1)) continue;
        gp[1] = read(0xb8e99, objects);
        gp[2] = read(0xb8e9f, gp[1] + 0x44);
        gp[0] = index(datum) * 3;
        current = read(0xb8eac, gp[2] + gp[0] * 4 + 8);
        gp[0] = read(0xb8eb0, 0x4f3218);
        if (equal(byte(0xb8eb5, gp[0] + 12), 4, 1)) {
            set_byte(0, !equal(read(0xb8ebb, current + 0xd4), none));
            if (test(Byte(gp[0]), 1)) continue;
        }
        gp[0] = read(0xb8ecd, current + 4);
        gp[1] = flags.right(gp[0], 17, 4, false);
        if (test(gp[1] & 1, 1)) {
            push(0xb8eda, datum);
            call(0xb8edb);
            continue;
        }
        gp[0] = flags.right(gp[0], 1, 4, false);
        if (!test(gp[0] & 1, 1)) {
            gp[2] = datum;
            call(0xb8ef1);
            gp[0] = read(0xb8ef6, current + 0xb4);
            call(0xb8efc);
        }
    }
    gp[7] = pop(0xb8e5c);
    gp[6] = pop(0xb8e5d);
    gp[5] = pop(0xb8e5e);
    gp[3] = pop(0xb8e5f);
    finish(0xb8e60, 12);
}

// A component can share a body with another entry. Reset the previous
// stamp once per tick and keep the intervening byte store visible.
inline void UpdateGeometry::stamp_components() {
    if (!equal(gp[0], none)) {
        gp[0] = index(gp[0]);
        gp[1] = gp[0] * 5;
        gp[0] = read(0x1cdbed, components);
        gp[2] = read(0x1cdbf2, gp[0] + 0x44);
        gp[1] = flags.shift(gp[1], 5, 4);
        gp[0] = read(0x1cdbf8, gp[1] + gp[2] + 0x74);
        gp[1] = plus(gp[1], gp[2]);
        push(0x1cdbfe, gp[6]);
        gp[6] = flags.logic(0, 4);
        test(gp[0]);
        if (positive()) {
            push(0x1cdc05, gp[5]);
            push(0x1cdc06, gp[7]);
            gp[7] = read(0x1cdc07, 0x51df54);
            gp[2] = flags.logic(0, 4);
            do {
                gp[0] = read(0x1cdc10, gp[1] + 0x70);
                gp[0] = read(0x1cdc13, gp[0] + gp[2] + 0x40);
                gp[0] = read(0x1cdc17, gp[0] + 0x44);
                if (test(gp[0])) {
                    gp[5] = read(0x1cdc1e, gp[0] + 0xa8);
                    if (!equal(gp[5], read(0x1cdc24, gp[7] + 8)))
                        store(0x1cdc29, gp[0] + 0xac, 0, 2);
                    const Word mask = flags.logic(byte(0x1cdc32, gp[0] + 0xac) | 2, 1);
                    store(0x1cdc32, gp[0] + 0xac, mask, 1);
                    gp[5] = read(0x1cdc39, gp[7] + 8);
                    store(0x1cdc3c, gp[0] + 0xa8, gp[5]);
                }
                gp[0] = read(0x1cdc42, gp[1] + 0x74);
                gp[6] = increment(gp[6]);
                gp[2] = plus(gp[2], 0x60);
                equal(gp[6], gp[0]);
            } while (less());
            gp[7] = pop(0x1cdc4d);
            gp[5] = pop(0x1cdc4e);
        }
        gp[6] = pop(0x1cdc4f);
    }
    finish(0x1cdc50);
}

inline void UpdateGeometry::release_attachments() {
    set_byte(0, flags.logic(gp[0] & 0xfd, 1));
    store(0x180617, gp[1] + 2, Byte(gp[0]), 1);
    const auto decrease = [&](Word pc) {
        const Word count = read(pc, gp[6] + 0x3808);
        store(pc, gp[6] + 0x3808, flags.increment(count, 4, true));
    };
    decrease(0x18061a);
    gp[0] = read(0x180620, gp[1] + 0x3c);
    while (!equal(gp[0], none)) {
        gp[2] = read(0x180630, gp[7] + 0x44);
        gp[0] = plus(flags.shift(index(gp[0]), 6, 4), gp[2]);
        set_byte(2, byte(0x18063d, gp[0] + 2));
        if (test(gp[2] & 2, 1)) {
            set_byte(2, flags.logic(gp[2] & 0xfd, 1));
            store(0x180648, gp[0] + 2, Byte(gp[2]), 1);
            decrease(0x18064b);
        }
        gp[0] = read(0x180651, gp[0] + 0x3c);
    }
    gp[3] = read(0x180659, gp[1] + 4);
    gp[7] = read(0x18065c, 0x515f28);
    call(0x180662);
    gp[7] = read(0x180667, 0x4f7220);
    gp[6] = read(0x18066d, 0x4f721c);
    gp[3] = slot(0x180673, 16);
}

inline void UpdateGeometry::remove_cluster() {
    push(0x1805a0, gp[1]);
    push(0x1805a1, gp[7]);
    gp[7] = read(0x1805a2, 0x4f7220);
    set_byte(0, byte(0x1805a8, gp[7] + 0x29));
    if (test(Byte(gp[0]), 1)) {
        push(0x1805b3, gp[3]);
        push(0x1805b4, gp[5]);
        gp[3] = flags.logic(0, 4);
        push(0x1805b7, gp[6]);
        gp[6] = read(0x1805b8, 0x4f721c);
        save(0x1805be, 16, gp[3]);
        do {
            set_half(0, half(0x1805c2, sp + 24));
            bool scan = true;
            if (equal(Half(gp[0]), 0xffff, 2)) {
                scan = !test(Half(gp[3]), 2);
                if (scan) gp[2] = read(0x1805d6, gp[6] + 0x3800);
            } else {
                gp[1] = signed_half(gp[3]);
                gp[2] = signed_half(gp[0]);
                gp[1] = plus(flags.shift(gp[1], 9, 4), gp[2]);
                gp[2] = read(0x1805e9, gp[6] + gp[1] * 4);
            }
            while (scan && !equal(gp[2], none)) {
                gp[0] = read(0x1805f5, gp[7] + 0x44);
                gp[1] = flags.shift(index(gp[2]), 6, 4);
                gp[5] = read(0x180603, gp[1] + gp[0] + 0x34);
                gp[1] = plus(gp[1], gp[0]);
                set_byte(0, byte(0x180609, gp[1] + 2));
                if (test(gp[0] & 2, 1) && equal(read(0x180610, gp[1] + 0x38), gp[2]))
                    release_attachments();
                gp[2] = gp[5];
            }
            gp[3] = increment(gp[3]);
            equal(Half(gp[3]), 7, 2);
            save(0x180687, 16, gp[3]);
        } while (less());
        gp[6] = pop(0x180691);
        gp[5] = pop(0x180692);
        gp[3] = pop(0x180693);
    }
    gp[7] = pop(0x180694);
    gp[1] = pop(0x180695);
    finish(0x180696, 4);
}

// Angles in a placement are signed bytes. Use the same extended-precision
// order and status mask as TU1.5, spilling each coordinate independently
// before entering the real placement service. No normalization is applied.
template<auto Cos, auto Sin>
inline void UpdateGeometry::place_effect() {
    gp[2] = signed_half(half(0x243e70, gp[7] + 0x7c));
    gp[0] = read(0x243e74, gp[3] + 0xf8);
    gp[1] = read(0x243e7a, 0x4ecc20);
    gp[1] = read(0x243e80, gp[1] + 0x144);
    gp[2] = plus(flags.shift(plus(gp[2], gp[6]), 4, 4), gp[0]);
    gp[0] = byte(0x243e8d, gp[2] + 12);
    gp[0] = read(0x243e91, gp[1] + gp[0] * 8 + 4);
    gp[1] = signed_byte(byte(0x243e95, gp[2] + 14));
    save(0x243e99, 0x14, gp[1]);
    gp[1] = signed_byte(byte(0x243e9d, gp[2] + 15));
    auto& stack = s.fp;
    stack.push(static_cast<long double>(fp::si(slot(0x243ea1, 0x14))));
    save(0x243ea5, 0x14, gp[1]);
    push(0x243ea9, 0);
    stack.st(0) = fp::mul(stack.st(0), fp::ext(fp::f(read(0x243eab, 0x46a860))));
    push(0x243eb1, none);
    stack.push(static_cast<long double>(fp::si(slot(0x243eb3, 0x1c))));
    push(0x243eb7, 1);
    push(0x243eb9, 0x3f800000);
    gp[1] = sp + 0x28;
    stack.st(0) = fp::mul(stack.st(0), fp::ext(fp::f(read(0x243ec2, 0x46aa3c))));
    push(0x243ec8, gp[1]);
    push(0x243ec9, gp[0]);
    gp[1] = flags.logic(0, 4);
    const auto trig = [&](Word pc, auto operation) {
        at(pc);
        Half status;
        stack.st(0) = operation(stack.st(0), status);
        stack.status = (stack.status & ~0x600u) | (status & 0x600u);
    };
    const auto spill = [&](Word pc, Word offset) {
        at(pc);
        save(pc, offset, fp::u(fp::spill(stack.st(0))));
        stack.pop();
    };
    at(0x243ecc);
    stack.push(stack.st(0));
    trig(0x243ece, Cos);
    at(0x243ed0);
    stack.push(stack.st(2));
    trig(0x243ed2, Cos);
    at(0x243ed4);
    stack.st(0) = fp::mul(stack.st(0), stack.st(1));
    spill(0x243ed6, 0x30);
    at(0x243eda);
    std::swap(stack.st(0), stack.st(2));
    trig(0x243edc, Sin);
    at(0x243ede);
    stack.st(0) = fp::mul(stack.st(0), stack.st(2));
    spill(0x243ee0, 0x34);
    at(0x243ee4);
    stack.st(1) = stack.st(0);
    stack.pop();
    trig(0x243ee6, Sin);
    spill(0x243ee8, 0x38);
    call(0x243eec);
}

template<auto Cos, auto Sin>
inline void UpdateGeometry::cluster_transitions() {
    reserve(0x14);
    push(0x243dc3, gp[3]);
    gp[3] = read(0x243dc4, 0x4ecc18);
    gp[1] = read(0x243dca, gp[3] + 0xf4);
    gp[0] = flags.logic(0, 4);
    if (!equal(gp[1], gp[0])) {
        equal(slot(0x243dda, 0x24), gp[0]);
        save(0x243dde, 4, gp[0]);
        if (positive()) {
            push(0x243de8, gp[5]);
            push(0x243de9, gp[6]);
            push(0x243dea, gp[7]);
            for (;;) {
                gp[2] = read(0x243df0, gp[3] + 0xa0);
                gp[7] = plus(flags.product(gp[0], 0xb0), gp[2]);
                if (!equal(half(0x243e00, gp[7] + 0x7c), none, 2)) {
                    set_half(5, half(0x243e0b, gp[7] + 0x7e));
                    if (test(Half(gp[5]), 2)) {
                        gp[1] = flags.logic(gp[0] & 31, 4);
                        gp[2] = flags.shift(1, gp[1], 4);
                        gp[1] = slot(0x243e24, 0x28);
                        gp[0] = flags.shift(flags.right(gp[0], 5, 4, true), 2, 4);
                        gp[1] = flags.logic(read(0x243e2e, gp[0] + gp[1]) & gp[2], 4);
                        if (!flags.zf) {
                            gp[6] = slot(0x243e35, 0x2c);
                            if (!test(read(0x243e39, gp[0] + gp[6]) & gp[2])) {
                                gp[2] = slot(0x243e3e, 0x10);
                                push(0x243e42, gp[2]);
                                call(0x243e43);
                            } else {
                                test(gp[1]);
                            }
                        } else {
                            test(gp[1]);
                            gp[1] = slot(0x243e55, 0x2c);
                            if (test(read(0x243e59, gp[0] + gp[1]) & gp[2])) {
                                gp[6] = flags.logic(0, 4);
                                test(Half(gp[5]), 2);
                                do {
                                    place_effect<Cos, Sin>();
                                    gp[2] = half(0x243ef1, gp[7] + 0x7e);
                                    gp[6] = increment(gp[6]);
                                    equal(gp[6], gp[2]);
                                } while (less());
                            }
                        }
                    }
                }
                gp[0] = slot(0x243efe, 0x10);
                gp[1] = slot(0x243f02, 0x30);
                gp[0] = increment(gp[0]);
                save(0x243f07, 0x10, gp[0]);
                gp[0] = signed_half(gp[0]);
                equal(gp[0], gp[1]);
                if (!less()) break;
            }
            gp[7] = pop(0x243f16);
            gp[6] = pop(0x243f17);
            gp[5] = pop(0x243f18);
        }
    }
    gp[3] = pop(0x243f19);
    release(0x14);
    finish(0x243f1d, 12);
}

} // namespace halo2::native_frame_callbacks
