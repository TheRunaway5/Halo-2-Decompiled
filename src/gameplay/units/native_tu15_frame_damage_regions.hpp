#pragma once
#include "gameplay/units/native_tu15_frame_damage_boundary.hpp"

namespace halo2::native_frame_damage {

// DA830. The scratch array consists of byte region indices and float
// weights. Re-read its live size, base and fields at every source access.
// Service callbacks may change either the scratch or the model.
template<class State> void Delivery<State>::distribute_regions() {
    auto& [value, table, count, object, stack, model, damage, region] = gp;
    constexpr Word weights = 0x6c, indices = 0x38;
    constexpr Word region_size = 0x1c, section_size = 0x38;
    reserve(0x14c);
    table = slot(0xda836, 0x158);
    count = read(0xda83d, objects);
    count = read(0xda843, count + object_rows);
    value = index(table) * 3;
    value = read(0xda850, count + object_body + value * 4);
    push(0xda854, object);
    save(0xda855, 0x28, value);
    value = read(0xda859, value);
    push(0xda85b, model);
    push(0xda85c, damage);
    value = index(value);
    push(0xda862, region);
    region = read(0xda863, definitions);
    value = flags.shift(value, 4, 4);
    object = read(0xda86c, region + value + 8);
    call(0xda870);
    table = slot(0xda875, 0x160);
    count = tag(read(0xda87c, table));
    damage = read(0xda887, region + count + 8);
    model = value;
    count = flags.logic(0, 4);
    equal(model, count);
    value = damage + 0x10;
    save(0xda894, 0x1c, value);

    const auto eligible = [&]() {
        region = read(0xda8d0, table + 0x6c);
        object = slot(0xda8d3, 0x18);
        set_half(0, half(0xda8d7, region + object + 0xc));
        region = plus(region, object);
        test(Half(value), 2);
        if (less()) return true;
        count = read(0xda8e3, model + 0xbc);
        value = signed_short(value);
        equal(value, count);
        if (!less()) return true;
        count = read(0xda8f0, model + 0xc0);
        value = plus(flags.product(value, section_size), count);
        if (flags.zf) return true;
        x[0] = real(0xda8fd, value + 8);
        return greater(x[0], real(0xda902, 0x46a0e8));
    };
    const auto append_region = [&]() {
        value = read(0xda90f, region);
        table = slot(0xda911, 0x168);
        push(0xda918, 1);
        push(0xda91a, value);
        push(0xda91b, table);
        set_byte(1, flags.logic(0, 1));
        object = sp + 0xf8;
        call(0xda925);
        if (!equal(Half(value), 1, 2)) return;

        // Work in scalar single precision until the original extended dot product.
        value = slot(0xda934, 0x160);
        for (Word i = 0; i < 3; ++i) {
            const Word pc = 0xda93b + i * 0x14;
            x[0] = real(pc, value + 0x30 + 4 * i);
            x[0] = _mm_sub_ss(x[0], local(pc + 5, 0x14c + 4 * i));
            if (i == 2) value = sp + 0x28;
            spill(i == 2 ? 0xda975 : pc + 0xe, 0x28 + 4 * i, x[0]);
        }
        call(0xda97b);
        x[0] = _mm_sub_ss(x[0], real(0xda980, region + 4));
        x[1] = _mm_setzero_ps();
        greater(x[0], x[1]);
        spill(0xda98b, 0x14, x[0]);
        if (!above()) {
            spill(0xda993, 0x14, x[1]);
            x[0] = x[1];
        }
        x[1] = real(0xda99c, damage + 4);
        greater(x[1], x[0]);
        if (flags.cf) return;
        s.fp.push(extended(0xda9aa, sp + 0x130));
        s.fp.st(0) = fp::mul(s.fp.st(0), extended(0xda9b1, sp + 0x30));
        s.fp.push(extended(0xda9b5, sp + 0x12c));
        s.fp.st(0) = fp::mul(s.fp.st(0), extended(0xda9bc, sp + 0x2c));
        add_extended(0xda9c0);
        s.fp.push(extended(0xda9c2, sp + 0x128));
        s.fp.st(0) = fp::mul(s.fp.st(0), extended(0xda9c9, sp + 0x28));
        add_extended(0xda9cd);
        call(0xda9cf);
        s.fp.push(extended(0xda9d4, region + 8));
        at(0xda9d7);
        s.compare_and_pop(s.fp.st(1));
        at(0xda9d9);
        s.fp.pop();
        if (!above()) return;
        x[0] = real(0xda9dd, damage + 4);
        x[0] = _mm_sub_ss(x[0], real(0xda9e2, damage));
        x[3] = _mm_setzero_ps();
        if (greater(x[0], x[3])) {
            x[1] = local(0xda9ee, 0x14);
            x[1] = _mm_sub_ss(x[1], real(0xda9f4, damage));
            x[2] = real(0xda9f8, one);
            x[1] = _mm_div_ss(x[1], x[0]);
            x[0] = _mm_sub_ss(x[2], x[1]);
            if (greater(x[3], x[0])) x[0] = x[3];
            else if (greater(x[0], x[2])) x[0] = x[2];
        } else x[0] = real(0xdaa15, one);
        value = slot(0xdaa27, 0x20);
        set_byte(2, byte(0xdaa2b, sp + 0x10));
        store(0xdaa2f, sp + indices + value, Byte(count), 1);
        spill(0xdaa33, weights + 4 * value, x[0]);
        value = increase(value);
        save(0xdaa3a, 0x20, value);
    };
    const auto scale_material = [&]() {
        if (flags.zf) return;
        test(Half(value), 2);
        if (less()) return;
        table = read(0xdaaaa, globals);
        count = read(0xdaab0, table + 0x150);
        value = signed_short(value);
        equal(value, count);
        if (!less()) return;
        count = read(0xdaabd, table + 0x154);
        value = plus(flags.product(value, 0xb4), count);
        save(0xdaacb, 0x10, value);
        if (flags.zf) return;
        table = flags.logic(0, 4);
        set_half(1, half(0xdaad3, damage + 0x7c));
        push(0xdaad7, table);
        call(0xdaad8);
        count = read(0xdaadd, value + 0x14);
        value = flags.logic(0, 4);
        set_half(0, half(0xdaae2, damage + 0x7c));
        push(0xdaae6, count);
        push(0xdaae7, value);
        call(0xdaae8);
        table = read(0xdaaed, value + 0x10);
        value = slot(0xdaaf0, 0x20);
        count = read(0xdaaf4, value + 0x44);
        push(0xdaaf7, table);
        table = read(0xdaaf8, value + 0x40);
        call(0xdaafb);
        x[0] = product(x[0], local(0xdab00, 0x14));
        spill(0xdab06, 0x14, x[0]);
    };
    const auto distribute = [&]() {
        if (flags.zf) return;
        value = read(0xda89e, object + 0x38);
        if (equal(value, none)) return;
        value = tag(value);
        table = read(0xda8b2, value + region + 8);
        equal(read(0xda8b6, table + 0x68), count);
        save(0xda8b9, 0x24, table);
        save(0xda8bd, 0x20, count);
        save(0xda8c1, 0x10, count);
        if (flags.zf || less()) return;
        save(0xda8cb, 0x18, count);
        do {
            if (eligible()) {
                append_region();
                table = slot(0xdaa3e, 0x24);
            }
            value = slot(0xdaa42, 0x10);
            region = slot(0xdaa46, 0x18);
            count = read(0xdaa4a, table + 0x68);
            value = increase(value);
            region = plus(region, region_size);
            equal(value, count);
            save(0xdaa53, 0x10, value);
            save(0xdaa57, 0x18, region);
        } while (less());
        value = slot(0xdaa61, 0x20);
        if (!test(value) || less()) return;
        object = slot(0xdaa6d, 0x168);
        table = slot(0xdaa74, 0x1c);
        value = sp + 0x18;
        push(0xdaa7c, value);
        value = slot(0xdaa7d, 0x164);
        store(0xdaa84, sp + 0x1c, 0, 1);
        call(0xdaa89);
        damage = slot(0xdaa8e, 0x160);
        set_half(0, half(0xdaa95, damage + 0x7c));
        equal(Half(value), datum_index, 2);
        spill(0xdaa9d, 0x14, x[0]);
        scale_material();

        x[0] = _mm_setzero_ps();
        x[1] = local(0xdab0f, 0x14);
        if (!greater(x[1], x[0])) return;
        count = slot(0xdab1e, 0x18);
        push(0xdab22, count);
        value = object;
        spill(0xdab25, 0x14, x[0]);
        call(0xdab2b);
        x[2] = _mm_setzero_ps();
        if (greater(x[0], x[2])) {
            x[1] = real(0xdab38, one);
            x[1] = _mm_div_ss(x[1], x[0]);
            x[0] = x[1];
        } else x[0] = x[2];
        damage = slot(0xdab4c, 0x20);
        x[0] = product(x[0], local(0xdab50, 0x14));
        value = flags.logic(0, 4);
        equal(damage, 4);
        spill(0xdab5b, 0x1c, x[0]);
        // The four-wide accumulation spills only after the fourth addition.
        if (!less()) {
            table = damage - 3;
            do {
                x[0] = local(0xdab70, weights + value * 4);
                x[0] = sum(x[0], local(0xdab76, 0x10));
                x[0] = sum(x[0], local(0xdab7c, weights + 4 + value * 4));
                x[0] = sum(x[0], local(0xdab82, weights + 8 + value * 4));
                x[0] = sum(x[0], local(0xdab88, weights + 12 + value * 4));
                value = plus(value, 4);
                equal(value, table);
                spill(0xdab93, 0x10, x[0]);
            } while (less());
        }
        equal(value, damage);
        while (less()) {
            x[0] = local(0xdaba0, weights + value * 4);
            x[0] = sum(x[0], local(0xdaba6, 0x10));
            value = increase(value);
            equal(value, damage);
            spill(0xdabaf, 0x10, x[0]);
        }
        region = flags.logic(0, 4);
        if (!test(damage) || less()) return;
        object = slot(0xdabc1, 0x16c);
        do {
            value = byte(0xdabd0, sp + indices + region);
            table = slot(0xdabd5, 0x24);
            value = flags.product(value, region_size);
            count = read(0xdabdc, table + 0x6c);
            x[1] = local(0xdabdf, 0x10);
            value = plus(value, count);
            greater(x[1], real(0xdabe7, zero));
            x[0] = x[2];
            if (above()) {
                x[0] = local(0xdabf3, weights + region * 4);
                x[0] = _mm_div_ss(x[0], x[1]);
                x[0] = product(x[0], local(0xdabfd, 0x1c));
            }
            set_half(1, half(0xdac03, value + 0xc));
            test(Half(table), 2);
            if (!less()) {
                count = signed_short(table);
                equal(count, read(0xdac0f, model + 0xbc));
                if (less()) {
                    value = signed_short(half(0xdac17, value + 0xc));
                    count = read(0xdac1b, model + 0xc0);
                    table = flags.product(value, section_size);
                    x[0] = _mm_div_ss(x[0], real(0xdac26, table + count + 8));
                    push(0xdac2c, object);
                    push(0xdac2d, table);
                    table = slot(0xdac2e, 0x170);
                    spill(0xdac35, 0, x[0]);
                    push(0xdac3a, value);
                    value = slot(0xdac3b, 0x16c);
                    value = plus(value, 8);
                    push(0xdac45, value);
                    push(0xdac46, table);
                    push(0xdac47, model);
                    call(0xdac48);
                    x[2] = _mm_setzero_ps();
                }
            }
            region = increase(region);
            equal(region, damage);
        } while (less());
    };
    distribute();

    // Traverse the live child list after region callbacks. In particular,
    // the next sibling is loaded from the restored node after recursion.
    count = slot(0xdac59, 0x34);
    model = read(0xdac5d, count + 0x10);
    while (!equal(model, none)) {
        table = read(0xdac70, objects);
        count = read(0xdac76, table + object_rows);
        value = index(model) * 3;
        object = read(0xdac83, count + object_body + value * 4);
        value = read(0xdac87, object + 4);
        value = flags.right(value, 26, 4, false);
        if (test(value & 1, 1)) {
            set_byte(1, byte(0xdac91, object + 0x10a));
            set_byte(1, flags.right(Byte(table), 7, 1, false));
            if (!test(table & 1, 1)) {
                value = flags.logic(0, 4);
                count = sp + indices;
                push(0xdaca5, count);
                table = 13;
                region = sp + 0x3c;
                transfer(0xdacaf);
                value = slot(0xdacb1, 0x168);
                table = slot(0xdacb8, 0x164);
                push(0xdacbf, model);
                push(0xdacc0, value);
                push(0xdacc1, table);
                call(0xdacc2);
                damage = slot(0xdacc7, 0x160);
                push(0xdacce, model);
                value = sp + 0x70;
                region = sp + 0x3c;
                call(0xdacd7);
                count = read(0xdacdc, game_options);
                if (equal(byte(0xdace2, count + 0xc), 4, 1))
                    save(0xdace8, 0x70, flags.logic(slot(0xdace8, 0x70) & ~1u, 4));
                push(0xdaced, model);
                region = sp + 0x70;
                call(0xdacf2);
                if (test(byte(0xdacf7, sp + 0x68) & 4, 1)) {
                    value = read(0xdacfe, game_options);
                    if (!equal(byte(0xdad03, value + 0xc), 4, 1)) {
                        push(0xdad09, model);
                        call(0xdad0a);
                    }
                }
            }
        }
        model = read(0xdad0f, object + 0xc);
    }
    region = pop(0xdad1b);
    damage = pop(0xdad1c);
    model = pop(0xdad1d);
    object = pop(0xdad1e);
    release(0x14c);
    finish(0xdad25, 16);
}
} // namespace halo2::native_frame_damage
