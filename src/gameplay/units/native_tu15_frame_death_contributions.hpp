#pragma once

#include "physics/runtime/native_tu15_frame_callbacks.hpp"

namespace halo2::native_frame_callbacks {
// CCBE0 tracks up to four contributors. Existing matches are accumulated
// independently. A full list preserves the largest contribution and
// evicts the oldest remaining entry, comparing ticks as unsigned words.
struct DeathContributions : Boundary<fp::WorldState> {
    void record();
    void choose_slot();
    bool resolve_source();
    void count_hit();
};

inline void DeathContributions::choose_slot() {
    auto& [slot_id, unit, best, player, stack, age, tick, candidate] = gp;
    slot_id = flags.logic(0, 4);
    best = unit + 0x2f0;
    do {
        if (equal(read(0xccc67, best), none)) {
            if (!equal(Half(slot_id), 0xffff, 2)) return;
            break;
        }
        slot_id = increment(slot_id);
        best = plus(best, 16);
        equal(slot_id, 4);
    } while (less());
    x[1] = sse::scalar(read(0xccc81, unit + 0x304));
    best = flags.logic(0, 4);
    flags.scalar_compare(x[1], sse::scalar(read(0xccc8b, age)), false);
    if (!flags.cf && !flags.zf) best = 1;
    for (Word i = 0; i != 2; ++i) {
        x[1] = sse::scalar(read(0xccc96 + 0x1d * i, unit + 0x314 + i * 16));
        slot_id = flags.shift(signed_half(best), 4, 4);
        const Word current = read(0xccca4 + 0x1d * i, unit + 0x2f4 + slot_id);
        flags.scalar_compare(x[1], sse::scalar(current), false);
        if (!flags.cf && !flags.zf) best = i + 2;
    }
    best = signed_half(best);
    slot_id = flags.logic(none, 4);
    if (test(best)) slot_id = flags.logic(0, 4);
    for (Word i = 1; i <= 3; ++i) {
        if (equal(best, i)) continue;
        if (equal(Half(slot_id), 0xffff, 2)) {
            slot_id = i;
            continue;
        }
        // The final comparison reuses the register holding the maximum.
        auto& timestamp = i == 3 ? candidate : age;
        auto& offset = i == 3 ? best : candidate;
        const Word pc = 0xccce7 + 0x24 * (i - 1);
        timestamp = read(pc, unit + 0x2f0 + i * 16);
        offset = signed_half(slot_id);
        offset = plus(offset, 0x2f);
        offset = flags.shift(offset, 4, 4);
        equal(timestamp, read(pc + 15, unit + offset));
        if (flags.cf) slot_id = i;
    }
}

// Prefer the salted player record, then validate the independently
// supplied object handle. These paths intentionally have different
// checks and leave different registers on a failed lookup.
inline bool DeathContributions::resolve_source() {
    auto& [source, field, id, player, stack, entry, handle, pool] = gp;
    equal(player, entry);
    pool = read(0xccdb0, objects);
    if (!flags.zf) {
        id = read(0xccdb8, 0x4f54f4);
        source = read(0xccdbe, id + 0x38);
        field = index(player);
        equal(field, source);
        if (less()) {
            source = read(0xccdcd, id + 0x24);
            handle = read(0xccdd0, id + 0x44);
            source = flags.product(source, field);
            set_half(1, half(0xccdd6, source + handle));
            source = plus(source, handle);
            if (test(Half(field), 2)) {
                field = signed_half(field);
                player = flags.right(player, 16, 4, true);
                if (equal(field, player)) {
                    field = read(0xccdeb, source + 0x2c);
                    if (!equal(field, entry)) {
                        id = field;
                        field = read(0xccdf4, pool + 0x44);
                        source = index(id) * 3;
                        source = read(0xcce01, field + source * 4 + 8);
                        if (test(source)) return true;
                    }
                }
            }
        }
    }
    handle = slot(0xcce09, 36);
    entry = flags.logic(0, 4);
    equal(handle, none);
    id = handle;
    if (!flags.zf) {
        source = read(0xcce16, pool + 0x38);
        field = index(handle);
        equal(field, source);
        if (less()) {
            source = read(0xcce25, pool + 0x24);
            source = flags.product(source, field);
            source = plus(source, read(0xcce2b, pool + 0x44));
            set_half(1, half(0xcce2e, source));
            if (test(Half(field), 2)) {
                field = signed_half(field);
                handle = flags.right(handle, 16, 4, true);
                if (equal(field, handle)) entry = source;
            }
        }
    }
    handle = flags.logic(0, 4);
    if (test(entry)) {
        set_byte(1, byte(0xcce48, entry + 3));
        source = flags.shift(1, Byte(field), 4);
        if (test(source & 3, 1)) handle = read(0xcce56, entry + 8);
    }
    test(handle);
    source = handle;
    if (flags.zf) return false;
    entry = flags.logic(none, 4);
    return true;
}

inline void DeathContributions::count_hit() {
    auto& [unit, count, handle, elapsed, stack, clock, tick, pool] = gp;
    const bool alternate = equal(half(0xcce66, sp + 20), 9, 2);
    count = alternate ? read(0xcce6e, unit + 0x248) : read(0xcce7c, unit + 0x24c);
    if (!equal(count, clock)) {
        handle = count;
        unit = index(handle);
        count = unit * 3;
        unit = read(0xcce92, pool + 0x44);
        unit = read(0xcce95, unit + count * 4 + 8);
    }
    set_byte(1, byte(0xcce99, unit + 0x10a));
    set_byte(1, flags.right(Byte(count), 2, 1, false));
    if (test(count & 1, 1)) return;
    count = read(0xcceab, unit + 0x2ec);
    equal(count, none);
    clock = read(0xcceb4, 0x51df54);
    tick = read(0xcceba, clock + 8);
    bool reset = flags.zf;
    if (!reset) {
        elapsed = flags.minus(tick, count, 4);
        x[0] = _mm_cvtsi32_ss(x[0], std::bit_cast<std::int32_t>(elapsed));
        const Word seconds = read(0xccec7, clock + 4);
        x[0] = _mm_move_ss(x[0], sse::scalar(sse::multiply(sse::bits(x[0]), seconds)));
        flags.scalar_compare(x[0], sse::scalar(read(0xccecc, 0x46a120)), false);
        reset = !flags.cf && !flags.zf;
    }
    if (reset) store(0xcced5, unit + 0x2ea, 0, 2);
    const Word previous = half(0xccede, unit + 0x2ea);
    store(0xccede, unit + 0x2ea, flags.increment(previous, 2, false), 2);
    set_half(1, half(0xccee5, unit + 0x2ea));
    store(0xcceec, unit + 0x2ec, tick);
    tick = read(0xccef2, 0x5020a8);
    set_byte(3, byte(0xccef8, tick + 1));
    if (!test(Byte(elapsed), 1)) return;
    tick = read(0xcceff, pool + 0x44);
    handle = index(handle) * 3;
    handle = read(0xccf0b, tick + handle * 4 + 8);
    tick = read(0xccf0f, handle + 0x13c);
    elapsed = flags.logic(0, 4);
    set_byte(3, !equal(tick, none));
    elapsed = 3 + elapsed * 2;
    equal(Half(count), Half(elapsed), 2);
    if (!less()) store(0xccf26, unit + 0x2ea, 0, 2);
}

inline void DeathContributions::record() {
    auto& [record, unit, found, player, stack, base, tick, i] = gp;
    unit = read(0xccbe0, objects);
    found = read(0xccbe6, unit + 0x44);
    record = index(record);
    push(0xccbee, player);
    player = slot(0xccbef, 16);
    record *= 3;
    unit = read(0xccbf6, found + record * 4 + 8);
    record = read(0xccbfa, 0x51df54);
    push(0xccbff, base);
    push(0xccc00, tick);
    tick = read(0xccc01, record + 8);
    base = unit + 0x2f4;
    push(0xccc0a, i);
    set_byte(2, flags.logic(0, 1));
    i = flags.logic(0, 4);
    record = base;
    do {
        bool matches = !equal(player, none) && equal(read(0xccc16, record + 8), player);
        if (!matches) {
            player = slot(0xccc1b, 36);
            matches = !equal(player, none) && equal(read(0xccc24, record + 4), player);
            player = slot(matches ? 0xccc29 : 0xccc4a, 28);
        }
        if (matches) {
            set_byte(2, byte(0xccc2d, sp + 40));
            x[1] = x[0];
            const Word previous = read(0xccc34, record);
            x[1] = _mm_move_ss(x[1], sse::scalar(sse::add(sse::bits(x[1]), previous)));
            store(0xccc38, record, sse::bits(x[1]));
            store(0xccc3c, record - 4, tick);
            store(0xccc3f, unit + 0x330 + i, Byte(found), 1);
            set_byte(2, 1);
        }
        i = increment(i);
        record = plus(record, 16);
        equal(i, 4);
    } while (less());
    if (!test(Byte(found), 1)) {
        choose_slot();
        i = slot(0xccd48, 36);
        record = signed_half(record);
        found = flags.shift(record, 4, 4);
        found = plus(found, unit);
        store(0xccd56, found + 0x2f8, i);
        store(0xccd5c, found + 0x2fc, player);
        store(0xccd62, found + 0x2f4, sse::bits(x[0]));
        found = flags.shift(0x2f + record, 4, 4);
        store(0xccd70, found + unit, tick);
        set_byte(2, byte(0xccd73, sp + 40));
        store(0xccd77, unit + 0x330 + record, Byte(found), 1);
    }
    set_byte(0, byte(0xccd7e, sp + 24));
    if (test(Byte(record), 1)) {
        tick = slot(0xccd8a, 32);
        base = flags.logic(none, 4);
        if (!equal(Half(tick), Half(base), 2)) {
            set_half(1, half(0xccd9a, unit + 0x138));
            call(0xccda1);
            if (test(Byte(record), 1) && resolve_source()) count_hit();
        }
    }
    i = pop(0xccf2f);
    tick = pop(0xccf30);
    base = pop(0xccf31);
    player = pop(0xccf32);
    finish(0xccf33, 24);
}
} // namespace halo2::native_frame_callbacks
