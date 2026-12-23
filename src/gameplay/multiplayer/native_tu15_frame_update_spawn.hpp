#pragma once

#include "physics/runtime/native_tu15_frame_callbacks.hpp"
#include <initializer_list>

namespace halo2::native_frame_callbacks {
struct UpdateSpawn : Boundary<fp::WorldState> {
    static constexpr Word scenario = 0x4ecc20;
    static constexpr Word globals = 0x4ecc1c;
    static constexpr Word game = 0x4f3218;

    template<auto Branch> void select_type();
    void permitted();
    template<auto Branch> void substitute();
    void instantiate();
    void find_kind();
    void weight_sum();
    void pick();

    // Every listed jump target is an identity mapping in the pinned TU1.5
    // image. Keep the unit's original error for unknown or unmapped entries.
    template<auto Branch>
    Word lookup(Word pc, Word address, std::initializer_list<Word> targets) const {
        const Word destination = read(pc, address);
        for (Word target : targets) if (target == destination) return destination;
        const Word translated = Branch(destination, s.image);
        for (Word target : targets) if (target == translated) return translated;
        throw std::runtime_error("Required original solver dispatch target unavailable");
    }
};

// 1A8D40. Consecutive sixteen-byte collection records are summed in groups
// of four followed by the remainder. Preserve which operand owns the NaN.
inline void UpdateSpawn::weight_sum() {
    auto& [value, groups, count, saved, stack, frame, processed, items] = gp;
    const auto weight = [&](Word pc, Word at) { return sse::scalar(read(pc, at)); };
    const auto add = [&](auto amount) {
        x[1] = sse::scalar(sse::add(sse::bits(x[1]), sse::bits(amount)));
    };
    count = read(0x1a8d40, value);
    x[0] = _mm_setzero_ps();
    push(0x1a8d45, processed);
    processed = flags.logic(0, 4);
    equal(count, 4);
    push(0x1a8d4b, items);
    items = read(0x1a8d4c, value + 4);
    if (!less()) {
        groups = flags.right(count - 4, 2, 4, false);
        groups = increment(groups);
        value = items + 32;
        processed = groups * 4;
        do {
            x[1] = weight(0x1a8d62, value - 32);
            add(x[0]);
            add(weight(0x1a8d6b, value - 16));
            add(weight(0x1a8d70, value));
            add(weight(0x1a8d74, value + 16));
            value = plus(value, 64);
            groups = flags.increment(groups, 4, true);
            x[0] = x[1];
        } while (!flags.zf);
    }
    equal(processed, count);
    if (less()) {
        value = flags.shift(processed, 4, 4);
        value = plus(value, items);
        count = flags.minus(count, processed, 4);
        do {
            x[1] = weight(0x1a8d90, value);
            value = plus(value, 16);
            count = flags.increment(count, 4, true);
            add(x[0]);
            x[0] = x[1];
        } while (!flags.zf);
    }
    items = pop(0x1a8da1);
    processed = pop(0x1a8da2);
    finish(0x1a8da3);
}

// 1A8DB0. A singleton consumes no RNG. For larger collections the updated
// RNG word is visible before converting the weight to a signed 16-bit range.
inline void UpdateSpawn::pick() {
    auto& [value, field, data, output, stack, invalid, count, items] = gp;
    field = read(0x1a8db0, definitions);
    push(0x1a8db6, invalid);
    value = index(value);
    push(0x1a8dbc, count);
    value = flags.shift(value, 4, 4);
    value = read(0x1a8dc0, value + field + 8);
    count = read(0x1a8dc4, value);
    push(0x1a8dc6, items);
    items = read(0x1a8dc7, value + 4);
    invalid = flags.logic(none, 4);
    call(0x1a8dcd);
    equal(count, 1);
    if (positive()) {
        field = read(0x1a8dd7, 0x4f3cd8);
        value = read(0x1a8ddd, field);
        value = flags.product(value, 0x19660d);
        value = plus(value, 0x3c6ef35f);
        store(0x1a8dea, field, value);
        data = Word(_mm_cvttss_si32(x[0]));
        value = flags.right(value, 16, 4, false);
        field = signed_half(data);
        value = flags.product(value, field);
        value = flags.right(value, 16, 4, false);
        data = signed_half(value);
        value = flags.logic(0, 4);
        test(count);
        x[0] = _mm_cvtsi32_ss(x[0], fp::si(data));
        if (positive()) {
            x[1] = _mm_setzero_ps();
            field = items;
            do {
                x[0] = _mm_sub_ss(x[0], sse::scalar(read(0x1a8e10, field)));
                flags.scalar_compare(x[1], x[0], false);
                if (!flags.cf) {
                    test(output);
                    value = read(0x1a8e29, field + 8);
                    if (!flags.zf) {
                        field = read(0x1a8e2e, field + 12);
                        items = pop(0x1a8e31);
                        count = pop(0x1a8e32);
                        store(0x1a8e33, output, field);
                        invalid = pop(0x1a8e35);
                        finish(0x1a8e36);
                        return;
                    }
                    break;
                }
                value = increment(value);
                field = plus(field, 16);
                equal(value, count);
                if (!less()) value = invalid;
            } while (less());
        } else value = invalid;
    } else {
        test(count);
        if (positive()) {
            test(output);
            value = read(0x1a8e3d, items + 8);
            if (!flags.zf) {
                data = read(0x1a8e42, items + 12);
                items = pop(0x1a8e45);
                count = pop(0x1a8e46);
                store(0x1a8e47, output, data);
                invalid = pop(0x1a8e49);
                finish(0x1a8e4a);
                return;
            }
        } else value = invalid;
    }
    items = pop(0x1a8e23);
    count = pop(0x1a8e24);
    invalid = pop(0x1a8e25);
    finish(0x1a8e26);
}

// 1615C0. First matching collection record in the active globals.
inline void UpdateSpawn::find_kind() {
    auto& value = gp[0];
    auto& field = gp[1];
    auto& count = gp[2];
    auto& row = gp[6];
    value = read(0x1615c0, globals);
    field = read(0x1615c5, value + 0x16c);
    count = read(0x1615cb, definitions);
    field = tag(field);
    value = read(0x1615da, field + count + 8);
    field = read(0x1615de, value + 12);
    count = read(0x1615e1, field + 0x68);
    value = flags.logic(none, 4);
    test(count);
    if (positive()) {
        push(0x1615eb, row);
        row = flags.logic(0, 4);
        test(count);
        field = read(0x1615f2, field + 0x6c);
        field = plus(field, 4);
        do {
            if (equal(gp[7], read(0x1615f8, field))) {
                value = row;
                row = pop(0x161608);
                finish(0x161609);
                return;
            }
            row = increment(row);
            field = plus(field, 8);
            equal(row, count);
        } while (less());
        row = pop(0x161604);
        finish(0x161605);
        return;
    }
    finish(0x161609);
}

// 15CEF0. The live jump table chooses the option byte and its child.
// Distinct types can share the same child with distinct return addresses.
template<auto Branch> inline void UpdateSpawn::select_type() {
    auto& value = gp[0];
    auto& kind = gp[6];
    push(0x15cef0, kind);
    kind = signed_byte(byte(0x15cef1, sp + 8));
    kind = flags.increment(kind, 4, true);
    const auto block = lookup<Branch>(0x15cef7, 0x15cfa8 + kind * 4, {
        0x15cefe, 0x15cf16, 0x15cf2e, 0x15cf46, 0x15cf5e, 0x15cf76, 0x15cf8e});
    const auto option = 0x209 + (block - 0x15cefe) / 24;
    push(block, value);
    value = read(block + 1, game);
    value = signed_byte(byte(block + 6, value + option));
    push(block + 13, value);
    push(block + 14, gp[2]);
    call(block + 15);
    kind = pop(block + 20);
    finish(block + 21, 4);
}

// 15CFD0. Honor the independent variant restrictions on the first two
// records of each table. Later options are read only when required.
inline void UpdateSpawn::permitted() {
    auto& [value, items, choices, saved, stack, base, current, options] = gp;
    value = read(0x15cfd0, globals);
    items = read(0x15cfd5, value + 0x16c);
    choices = read(0x15cfdb, definitions);
    items = tag(items);
    value = read(0x15cfea, items + choices + 8);
    choices = read(0x15cfee, value + 12);
    items = read(0x15cff1, choices + 0x7c);
    equal(current, read(0x15cff4, items + 4));
    push(0x15cff7, options);
    options = read(0x15cff8, game);
    const auto allowed = [&](Word& dest, Word pc, Word shift) {
        dest = read(pc, options + 0x184);
        dest = flags.right(dest, shift, 4, false);
        return test(dest & 1, 1);
    };
    const auto accepts = [&] {
        if (flags.zf && !allowed(value, 0x15d000, 10)) return false;
        if (equal(current, read(0x15d00d, items + 12)) && !allowed(items, 0x15d012, 10)) return false;
        choices = read(0x15d020, choices + 0x84);
        if (equal(current, read(0x15d026, choices + 4)) && !allowed(value, 0x15d02b, 9)) return false;
        if (!equal(current, read(0x15d038, choices + 12))) return true;
        return allowed(items, 0x15d03d, 8) && !equal(read(0x15d04b, options + 0x1c4), 1);
    };
    if (accepts()) {
        value = current;
        options = pop(0x15d05b);
        finish(0x15d05c);
    } else {
        value = flags.logic(none, 4);
        options = pop(0x15d057);
        finish(0x15d058);
    }
}

// 15D060. Map an existing collection entry through the selected variant.
// The second-level jump tables and their byte indirections are live data.
template<auto Branch> inline void UpdateSpawn::substitute() {
    auto& [value, kind, option, saved, stack, frame, divisor, original] = gp;
    push(0x15d060, original);
    original = value;
    call(0x15d063);
    kind = value;
    if (equal(kind, none)) {
        value = original;
        original = pop(0x15d260);
        finish(0x15d261);
        return;
    }
    value = read(0x15d073, game);
    option = signed_byte(byte(0x15d078, value + 0x210));
    if (equal(option, 19)) {
        option = read(0x15d084, value + 16);
        value = read(0x15d087, value + 20);
        value = flags.logic(value ^ option, 4);
        value = flags.product(value, 0x19660d);
        value = plus(value, 0x3c6ef35f);
        value = flags.right(value, 16, 4, false);
        push(0x15d09a, divisor);
        option = 0;
        divisor = 17;
        s.quotient(divisor, true);
        divisor = pop(0x15d0a3);
        option = plus(option, 2);
    }
    const auto in_range = [&](Word index, Word maximum) {
        equal(index, maximum);
        return flags.cf || flags.zf;
    };
    // A table can refer to an action shared with another variant. Validate
    // each target against the originating table before applying that action.
    const auto choose = [&]() -> Word {
        constexpr Word unchanged = 0x15d22c;
        value = option - 1;
        if (!in_range(value, 17)) return unchanged;
        const auto variant = lookup<Branch>(0x15d0b3, 0x15d264 + value * 4, {
            0x15d0ba, 0x15d0c2, 0x15d0d5, 0x15d0e5, 0x15d0ef, 0x15d106,
            0x15d11a, 0x15d137, 0x15d147, 0x15d168, 0x15d189, 0x15d1a1,
            0x15d1b8, 0x15d1d2, 0x15d1e5, 0x15d1ec, 0x15d214, 0x15d21b});
        switch (variant) {
        case 0x15d0c2:
            value = kind - 1;
            if (!in_range(value, 16)) return unchanged;
            return lookup<Branch>(0x15d0ce, 0x15d2ac + value * 4,
                {0x15d106, 0x15d15e, 0x15d17f, 0x15d1c4, 0x15d1e1, 0x15d1e5, unchanged});
        case 0x15d0d5:
            if (!in_range(kind, 9)) return unchanged;
            return lookup<Branch>(0x15d0de, 0x15d2f0 + kind * 4,
                {0x15d0e5, 0x15d12d, 0x15d197, 0x15d20d, 0x15d214, unchanged});
        case 0x15d0ef:
            if (!in_range(kind, 16)) return unchanged;
            value = byte(0x15d0f8, 0x15d328 + kind);
            return lookup<Branch>(0x15d0ff, 0x15d318 + value * 4, {0x15d106, 0x15d110, 0x15d214, unchanged});
        case 0x15d11a:
            value = kind - 2;
            if (!in_range(value, 15)) return unchanged;
            return lookup<Branch>(0x15d126, 0x15d33c + value * 4,
                {0x15d12d, 0x15d1c4, 0x15d1cb, 0x15d1e1, 0x15d1ff, 0x15d206, unchanged});
        case 0x15d137:
            if (!in_range(kind, 9)) return unchanged;
            return lookup<Branch>(0x15d140, 0x15d37c + kind * 4, {0x15d15e, 0x15d197, 0x15d1e5, unchanged});
        case 0x15d147:
            if (!in_range(kind, 15)) return unchanged;
            option = byte(0x15d150, 0x15d3b0 + kind);
            return lookup<Branch>(0x15d157, 0x15d3a4 + option * 4, {0x15d15e, 0x15d197, unchanged});
        case 0x15d168:
            if (!in_range(kind, 17)) return unchanged;
            value = byte(0x15d171, 0x15d3c8 + kind);
            return lookup<Branch>(0x15d178, 0x15d3c0 + value * 4, {0x15d17f, 0x15d20d});
        case 0x15d189:
            if (equal(kind, 4)) return 0x15d15e;
            return equal(kind, 13) ? 0x15d197 : unchanged;
        case 0x15d1a1:
            if (!in_range(kind, 17)) return unchanged;
            option = byte(0x15d1aa, 0x15d3e4 + kind);
            return lookup<Branch>(0x15d1b1, 0x15d3dc + option * 4, {0x15d1e1, 0x15d1ff});
        case 0x15d1b8:
            if (!in_range(kind, 17)) return unchanged;
            return lookup<Branch>(0x15d1bd, 0x15d3f8 + kind * 4,
                {0x15d1c4, 0x15d1cb, 0x15d1ff, unchanged});
        case 0x15d1d2:
            value = kind - 6;
            if (!in_range(value, 11)) return unchanged;
            return lookup<Branch>(0x15d1da, 0x15d440 + value * 4,
                {0x15d106, 0x15d12d, 0x15d15e, 0x15d17f, 0x15d1e1, 0x15d1e5});
        case 0x15d1ec:
            if (!in_range(kind, 17)) return unchanged;
            value = byte(0x15d1f1, 0x15d490 + kind);
            return lookup<Branch>(0x15d1f8, 0x15d470 + value * 4,
                {0x15d197, 0x15d1c4, 0x15d1cb, 0x15d1ff, 0x15d206, 0x15d20d, 0x15d214, unchanged});
        case 0x15d21b:
            if (!in_range(kind, 15)) return unchanged;
            return lookup<Branch>(0x15d220, 0x15d4a4 + kind * 4, {0x15d227});
        default: return variant;
        }
    };
    switch (choose()) {
    case 0x15d0ba: kind = flags.logic(none, 4); break;
    case 0x15d0e5: kind = 14; break;
    case 0x15d106: kind = 5; break;
    case 0x15d110: kind = 15; break;
    case 0x15d12d: kind = 1; break;
    case 0x15d15e: kind = 3; break;
    case 0x15d17f: kind = 4; break;
    case 0x15d197: kind = 10; break;
    case 0x15d1c4: kind = 7; break;
    case 0x15d1cb: kind = 8; break;
    case 0x15d1e1: kind = flags.logic(0, 4); break;
    case 0x15d1e5: kind = 2; break;
    case 0x15d1ff: kind = 6; break;
    case 0x15d206: kind = 9; break;
    case 0x15d20d: kind = 13; break;
    case 0x15d214: kind = 12; break;
    case 0x15d227: kind = 16; break;
    case 0x15d22c: break;
    }
    value = flags.logic(none, 4);
    if (equal(kind, none)) {
        original = pop(0x15d260);
        finish(0x15d261);
        return;
    }
    option = read(0x15d234, globals);
    value = read(0x15d23a, option + 0x16c);
    option = read(0x15d240, definitions);
    value = tag(value);
    value = read(0x15d24e, value + option + 8);
    option = read(0x15d252, value + 12);
    value = read(0x15d255, option + 0x6c);
    value = read(0x15d258, value + kind * 8 + 4);
    original = pop(0x15d25c);
    finish(0x15d25d);
}

// 15D4F0. Resolve the collection, construct a placement and publish the
// handle. Each service receives the original frame, including uninitialized
// padding. A previous handle is retired before creating its replacement.
inline void UpdateSpawn::instantiate() {
    auto& [value, field, data, ordinal, stack, slots, temp, record] = gp;
    reserve(0xd0);
    value = read(0x15d4f6, scenario);
    data = read(0x15d4fb, value + 0x124);
    push(0x15d501, ordinal);
    ordinal = slot(0x15d502, 0xdc);
    push(0x15d509, slots);
    slots = slot(0x15d50a, 0xdc);
    push(0x15d511, temp);
    push(0x15d512, record);
    record = flags.shift(ordinal * 9, 4, 4);
    record = plus(record, data);
    save(0x15d51b, 24, 0);
    value = read(0x15d523, record + 0x5c);
    data = flags.logic(none, 4);
    equal(value, none);
    save(0x15d52c, 20, data);
    if (!flags.zf) {
        field = read(0x15d532, record + 0x58);
        const bool item = equal(field, 0x69746d63);
        if (item || equal(field, 0x76656863)) {
            ordinal = sp + 24;
            call(item ? 0x15d554 : 0x15d549);
            ordinal = slot(0x15d559, 0xe8);
            save(0x15d560, 20, value);
            data = value;
        }
    }
    value = flags.logic(0, 4);
    set_byte(0, byte(0x15d568, record + 0x14));
    equal(Byte(value), 1, 1);
    bool by_type = !less();
    if (by_type) {
        equal(Byte(value), 7, 1);
        by_type = !positive();
    }
    if (by_type) {
        push(0x15d573, value);
        value = sp + 28;
        field = slots;
        call(0x15d57a);
        save(0x15d5a3, 16, value);
    } else if (equal(Byte(value), 8, 1) || equal(Byte(value), 9, 1)) {
        temp = data;
        call(0x15d59e);
        save(0x15d5a3, 16, value);
    } else if (!test(Byte(value), 1)) {
        value = data;
        call(0x15d58f);
        save(0x15d5a3, 16, value);
    } else save(0x15d596, 16, data);
    value = slot(0x15d5a7, 16);
    if (!equal(value, none)) {
        push(0x15d5b4, 0);
        push(0x15d5b6, none);
        push(0x15d5b8, value);
        temp = sp + 40;
        call(0x15d5bd);
        field = slot(0x15d5c2, 24);
        data = record + 0x40;
        value = read(0x15d5c9, data);
        save(0x15d5cb, 40, field);
        field = read(0x15d5cf, data + 4);
        data = read(0x15d5d2, data + 8);
        save(0x15d5d5, 56, value);
        save(0x15d5d9, 60, field);
        save(0x15d5dd, 64, data);
        value = record + 0x4c;
        field = sp + 80;
        data = sp + 68;
        call(0x15d5ec);
        const auto entry = [&] { return slots + ordinal * 8; };
        value = read(0x15d5f1, entry());
        if (!equal(value, none)) {
            push(0x15d5fa, ordinal);
            push(0x15d5fb, slots);
            call(0x15d5fc);
        }
        value = sp + 28;
        push(0x15d605, value);
        call(0x15d606);
        field = flags.logic(0, 4);
        equal(value, none);
        store(0x15d610, entry(), value);
        store(0x15d614, entry() + 4, Half(field), 2);
        store(0x15d619, entry() + 6, Half(field), 2);
        if (!flags.zf) {
            data = read(0x15d620, objects);
            value = index(value);
            field = value * 3;
            value = read(0x15d62e, data + 0x44);
            field = read(0x15d631, value + field * 4 + 8);
            store(0x15d635, field + 0xaf, Byte(ordinal), 1);
            if (test(byte(0x15d63b, record) & 1, 1)) {
                data = slot(0x15d640, 20);
                if (equal(slot(0x15d644, 16), data)) {
                    value = read(0x15d64a, entry());
                    push(0x15d64e, value);
                    set_byte(2, 1);
                    call(0x15d651);
                }
            }
            field = read(0x15d656, entry());
            push(0x15d65a, field);
            call(0x15d65b);
        }
    }
    record = pop(0x15d660);
    temp = pop(0x15d661);
    slots = pop(0x15d662);
    ordinal = pop(0x15d663);
    release(0xd0);
    finish(0x15d66a, 8);
}
} // namespace halo2::native_frame_callbacks
