#pragma once
#include "gameplay/units/native_tu15_frame_damage_boundary.hpp"
#include "halo2/native_tu15_damage_response.hpp"

namespace halo2::native_frame_damage {

// DC660. Apply one definition response, preserving the TU1.5 sequence of
// attachment enumeration, optional effect publication and section masks.
template<class State> void Delivery<State>::section_response() {
    auto& [value, item, data, response, stack, unit, offset, row] = gp;
    reserve(0x38);
    item = read(0xdc663, objects);
    data = read(0xdc669, item + object_rows);
    push(0xdc66c, response);
    item = slot(0xdc66d, 0x40);
    push(0xdc671, unit);
    unit = slot(0xdc672, 0x50);
    push(0xdc676, offset);
    offset = read(0xdc677, item + 0xc0);
    push(0xdc67d, row);
    row = value;
    value = slot(0xdc680, 0x50);
    value = flags.shift(index(value) * 3, 2, 4);
    save(0xdc68f, 0x14, value);
    value = read(0xdc693, data + object_body + value);
    data = read(0xdc697, game_options);
    save(0xdc69d, 0x10, value);
    value = flags.product(unit, 0x38);
    item = read(0xdc6a6, offset + value + 0x10);
    value = plus(value, offset);
    set_byte(0, byte(0xdc6ac, data + 0xc));
    response = flags.shift(row * 5, 4, 4);
    response = plus(response, item);
    if (!equal(Byte(value), 4, 1)) {
        offset = slot(0xdc6bb, 0x50);
        push(0xdc6bf, 0);
        push(0xdc6c1, row);
        push(0xdc6c2, unit);
        call(0xdc6c3);
        value = read(0xdc6c8, objects);
        item = read(0xdc6cd, value + object_rows);
        data = slot(0xdc6d0, 0x14);
        value = read(0xdc6d4, item + object_body + data);
        value = read(0xdc6d8, value + 0xd4);
        if (!equal(value, none)) {
            push(0xdc6e3, 0x100);
            push(0xdc6e8, value);
            call(0xdc6e9);
        }
        value = read(0xdc6ee, objects);
        item = read(0xdc6f3, value + object_rows);
        offset = slot(0xdc6f6, 0x14);
        value = read(0xdc6fa, item + object_body + offset);
        value = read(0xdc6fe, value + 0xd4);
        if (!equal(value, none)) {
            push(0xdc709, 0x200);
            push(0xdc70e, value);
            call(0xdc70f);
        }
    } else offset = slot(0xdc716, 0x14);
    data = slot(0xdc71a, 0x10);
    value = signed_short(half(0xdc71e, data + 0x122));
    item = 1;
    save(0xdc72a, 0x58, item);
    item = row;
    row = slot(0xdc730, 0x58);
    row = flags.shift(row, Byte(item), 4);
    value = plus(value, data);
    set_half_bits(0xdc738, value + unit * 8, row);
    value = flags.logic(none, 4);

    const auto update_regions = [&]() {
        if (equal(half(0xdc73f, response + 0x22), Half(value), 2) ||
            equal(half(0xdc749, response + 0x20), Half(value), 2)) return true;
        unit = slot(0xdc753, 0x50);
        push(0xdc757, unit);
        set_byte(2, flags.logic(0, 1));
        call(0xdc75a);
        data = signed_short(half(0xdc75f, response + 0x20));
        value = signed_short(half(0xdc763, response + 0x22));
        push(0xdc767, 0);
        push(0xdc769, data);
        push(0xdc76a, value);
        push(0xdc76b, unit);
        call(0xdc76c);
        value = slot(0xdc771, 0x10);
        set_byte(1, byte(0xdc775, value + 0xaa));
        data = flags.shift(1, Byte(item), 4);
        if (test(data & 3, 1)) {
            equal(half(0xdc78b, response + 0x20), 3, 2);
            if (!less()) {
                item = value;
                data = read(0xdc798, item);
                value = read(0xdc79a, definitions);
                data = tag(data);
                row = read(0xdc7a8, value + data + 8);
                item = sp + 0x18;
                data = unit;
                call(0xdc7b2);
                offset = item;
                call(0xdc7b9);
                while (test(value)) {
                    set_half(0, half(0xdc7c2, sp + 0x20));
                    if (!equal(Half(value), datum_index, 2)) {
                        unit = read(0xdc7cd, row + 0x1cc);
                        value = flags.product(signed_short(value), 0xb0);
                        item = read(0xdc7dc, value + unit);
                        value = plus(value, unit);
                        item = flags.right(item, 19, 4, false);
                        set_byte(1, flags.logic(item & 1, 1));
                        store(0xdc7e7, sp + 0x58, Byte(item), 1);
                        if (!flags.zf) {
                            data = signed_short(half(0xdc7ed, response + 0x22));
                            if (equal(read(0xdc7f1, value + 0xac), data)) {
                                value = slot(0xdc7f9, 0x1c);
                                push(0xdc7fd, 0);
                                call(0xdc7ff);
                            }
                        }
                    }
                    offset = sp + 0x18;
                    call(0xdc808);
                }
                offset = slot(0xdc811, 0x14);
                data = slot(0xdc815, 0x10);
                return true;
            }
        }
        data = slot(0xdc911, 0x10);
        // This return skips the handle reload at DC819.
        return false;
    };
    if (update_regions()) unit = slot(0xdc819, 0x50);
    item = read(0xdc81d, response + 0x10);
    if (!equal(item, none)) {
        data = slot(0xdc825, 0x54);
        value = read(0xdc829, response + 4);
        push(0xdc82c, data);
        value = flags.right(value, 20, 4, false);
        push(0xdc830, item);
        item = read(0xdc831, response + 0x24);
        set_byte(0, flags.logic(value & 1, 1));
        data = unit;
        call(0xdc838);
        data = slot(0xdc83d, 0x10);
    }
    value = read(0xdc841, game_options);
    if (!equal(byte(0xdc846, value + 0xc), 4, 1)) {
        value = read(0xdc84c, response + 0x18);
        if (!equal(value, none)) {
            item = slot(0xdc854, 0x4c);
            set_byte(2, byte(0xdc858, item + 0x11));
            offset = slot(0xdc85b, 0x54);
            row = slot(0xdc85f, 0x50);
            set_byte(2, flags.logic(data & 0x3f, 1));
            store(0xdc866, sp + 0x58, Byte(data), 1);
            item = slot(0xdc86a, 0x58);
            data = read(0xdc86e, response + 0x28);
            push(0xdc871, item);
            push(0xdc872, data);
            push(0xdc873, value);
            call(0xdc874);
            offset = slot(0xdc879, 0x14);
            data = slot(0xdc87d, 0x10);
            unit = row;
        }
    }
    for (Word i = 0; i < 4; ++i) {
        const auto site = 0xdc883 + i * 10;
        if (test(byte(site, response + 4) & (2u << i), 1))
            set_byte_bits(site + 6, data + 0x19, 1u << i);
    }
    if (test(read(0xdc8ab, response + 4) & 0x400000)) {
        value = slot(0xdc8b4, 0x5c);
        set_bits(0xdc8b8, value + 0x30, 0x400);
    }

    // The two object-class switches differ in their source shift and
    // service. Both select the held datum afresh after the prior callback.
    const auto object_service = [&](bool high) {
        const Word pc = high ? 0xdc930 : 0xdc8cc;
        item = read(pc, row + object_rows);
        set_byte(1, byte(pc + 3, item + 3 + offset));
        value = flags.right(value, high ? 8 : 5, 4, false);
        data = flags.shift(1, Byte(item), 4);
        value = flags.logic(~value & 1, 4);
        if (test(data & 3, 1)) {
            data = read(pc + 0x1b, row + object_rows);
            item = read(pc + 0x1e, data + object_body + offset);
            set_half(2, signed_byte(byte(pc + 0x22, item + 0x212)));
            if (equal(Half(data), none, 2)) return;
            data = signed_short(data);
            data = read(pc + 0x33, item + 0x218 + data * 4);
            if (equal(data, none)) return;
            item = value;
            value = data;
        } else if (test(data & 4, 1)) {
            item = value;
            value = unit;
        } else return;
        call(high ? 0xdc97e : 0xdc923);
    };
    value = read(0xdc8bf, response + 4);
    test(value & 0x60, 1);
    row = read(0xdc8c4, objects);
    if (!flags.zf) object_service(false);
    value = read(0xdc928, response + 4);
    if (test((value >> 8) & 3, 1)) object_service(true);
    if (test(read(0xdc983, response + 4) & 0x20000)) {
        item = read(0xdc98c, row + object_rows);
        set_byte(1, byte(0xdc98f, item + offset + 3));
        value = flags.shift(1, Byte(item), 4);
        if (test(value & 0x1c, 1)) {
            data = unit;
            call(0xdc9a0);
        } else if (test(value & 0x20, 1)) {
            push(0xdc9ab, 0);
            push(0xdc9ad, 0);
            push(0xdc9af, unit);
            call(0xdc9b0);
        }
    }
    data = read(0xdc9b5, objects);
    value = read(0xdc9bb, data + object_rows);
    set_byte(1, byte(0xdc9be, value + offset + 3));
    row = value + offset;
    offset = 1;
    data = flags.shift(offset, Byte(item), 4);
    if (test(data & 2, 1)) {
        item = read(0xdc9d3, response + 4);
        test((item >> 8) & 4, 1);
        value = read(0xdc9d9, row + object_body);
        if (!flags.zf) set_half_bits(0xdc9de, value + 0x352, offset);
        for (Word i = 0; i < 4; ++i) {
            const Word pc = 0xdc9e5 + 15 * i;
            item = read(pc, response + 4);
            if (test((item >> 8) & (8u << i), 1)) set_byte_bits(pc + 8, value + 0x352, 2u << i);
        }
        item = read(0xdca21, response + 4);
        test(Byte(item >> 8), 1);
        if (flags.sf) set_byte_bits(0xdca28, value + 0x352, 0x20);
    }
    const auto destroy = [&]() {
        value = read(0xdca2f, response + 4);
        bool query = true;
        if (test(value & 1, 1)) {
            push(0xdca36, 0);
            push(0xdca38, 0);
        } else {
            if (!test(value & 0x10000)) return;
            data = read(0xdca43, game_options);
            query = equal(read(0xdca49, data + 8), offset);
            if (query) {
                push(0xdca4e, 0);
                push(0xdca50, 1);
            }
        }
        if (query) {
            push(0xdca52, unit);
            call(0xdca53);
            if (test(Byte(value), 1)) return;
        }
        item = slot(0xdca5c, 0x54);
        value = slot(0xdca60, 0x10);
        x[0] = _mm_setzero_ps();
        push(0xdca67, 0);
        push(0xdca69, 1);
        push(0xdca6b, item);
        push(0xdca6c, unit);
        write(0xdca6d, value + 0xec, x[0]);
        call(0xdca75);
        value = slot(0xdca7a, 0x5c);
        set_bits(0xdca7e, value + 0x30, 1);
    };
    destroy();
    set_byte(0, byte(0xdca82, response + 4));
    test(Byte(value), 1);
    if (flags.sf) {
        data = read(0xdca89, game_options);
        if (equal(byte(0xdca8f, data + 0xc), 4, 1)) {
            value = read(0xdca95, objects);
            item = read(0xdca9a, value + object_rows);
            data = slot(0xdca9d, 0x14);
            offset = read(0xdcaa1, item + object_body + data);
            set_byte(0, byte(0xdcaa5, offset + 4));
            set_byte(0, flags.logic(value & 1, 1));
            store(0xdcaaa, sp + 0x58, Byte(value), 1);
            if (flags.zf) {
                row = slot(0xdcab0, 0x50);
                value = row;
                call(0xdcab6);
                if (test(Byte(value), 1)) {
                    push(0xdcabf, 0);
                    push(0xdcac1, 0);
                    push(0xdcac3, 0);
                    push(0xdcac5, 1);
                    push(0xdcac7, row);
                    call(0xdcac8);
                }
                set_bits(0xdcacd, offset + 4, 1);
                offset = slot(0xdcad1, 0x50);
                call(0xdcad5);
            }
        } else {
            value = slot(0xdcadc, 0x5c);
            set_bits(0xdcae0, value + 0x30, 4);
        }
    }
    test(read(0xdcae4, response + 4) & 0x80000);
    unit = slot(0xdcaeb, 0x10);
    if (!flags.zf) {
        item = read(0xdcaf1, unit + 0x10);
        if (!equal(item, none)) {
            row = slot(0xdcaf9, 0x54);
            do {
                value = index(item);
                data = value * 3;
                value = read(0xdcb0a, objects);
                value = read(0xdcb0f, value + object_rows);
                offset = read(0xdcb12, value + object_body + data * 4);
                data = read(0xdcb16, offset + 4);
                data = flags.right(data, 26, 4, false);
                set_byte(2, flags.logic(data & 1, 1));
                store(0xdcb1f, sp + 0x54, Byte(data), 1);
                if (!flags.zf) {
                    push(0xdcb25, 0);
                    push(0xdcb27, 1);
                    push(0xdcb29, row);
                    push(0xdcb2a, item);
                    call(0xdcb2b);
                }
                item = read(0xdcb30, offset + 0xc);
            } while (!equal(item, none));
        }
    }

    const auto response_masks = [&]() {
        row = read(0xdcb38, response + 0x3c);
        if (!test(row) || equal(row, none)) return;
        value = slot(0xdcb4c, 0x4c);
        offset = read(0xdcb50, value + 0xe0);
        item = flags.logic(0, 4);
        if (test(offset) && !less()) {
            data = read(0xdcb5c, value + 0xe4);
            data = plus(data, 4);
            do {
                if (equal(read(0xdcb65, data), row)) {
                    if (!equal(item, none)) {
                        value = half(0xdcb81, response + 2);
                        if (!test(value)) return;
                        data = flags.shift(1, Byte(item), 4);
                        equal(value, 2);
                        value = slot(0xdcb93, 0x5c);
                        if (flags.zf || less()) set_half_bits(0xdcb9f, value + 0x2c, data);
                        else set_half_bits(0xdcb99, value + 0x2e, data);
                        return;
                    }
                    break;
                }
                item = increase(item);
                data = plus(data, 0x14);
                equal(item, offset);
            } while (less());
        }
        item = half(0xdcb71, response + 2);
        at(0xdcb75);
        switch (native_tu15_damage_response_route(Half(item))) {
        case NativeTu15DamageResponseRoute::Type2:
            offset = slot(0xdcba5, 0x5c);
            set_half(7, half(0xdcba9, unit + 0xe0));
            offset = plus(offset, 0x2c);
            push(0xdcbb3, response);
            call(0xdcbb4);
            return;
        case NativeTu15DamageResponseRoute::Type4:
            offset = slot(0xdcbbb, 0x5c);
            set_half(7, half(0xdcbbf, unit + 0xe2));
            offset = plus(offset, 0x2e);
            push(0xdcbc9, response);
            call(0xdcbca);
            return;
        case NativeTu15DamageResponseRoute::Type1:
            data = slot(0xdcbd1, 0x5c);
            data = plus(data, 0x2c);
            item = flags.logic(0, 4);
            set_half(1, half(0xdcbda, unit + 0xe0));
            push(0xdcbe1, data);
            break;
        case NativeTu15DamageResponseRoute::Stop:
            data = slot(0xdcd81, 0x5c);
            data = plus(data, 0x2e);
            item = flags.logic(0, 4);
            set_half(1, half(0xdcd8a, unit + 0xe2));
            push(0xdcd91, data);
            break;
        case NativeTu15DamageResponseRoute::Type0: return;
        }
        push(0xdcbe2, item);
        push(0xdcbe3, response);
        push(0xdcbe4, value);
        call(0xdcbe5);
    };
    response_masks();
    const auto notify_attached = [&]() {
        offset = slot(0xdcc9f, 0x1c);
        row = read(0xdcca3, 0x473da0);
        value = flags.logic(0, 4);
        for (Word i = 0; i < 8; ++i) save(0xdccab + i * 4, 0x28 + i * 4, value);
        value = offset;
        save(0xdcccd, 0x28, 0x1e);
        call(0xdccd5);
        item = sp + 0x28;
        push(0xdccde, item);
        push(0xdccdf, offset);
        call(0xdcce0, read(0xdcce0, row), 2);
        equal(offset, none);
        store(0xdcce5, sp + 0x5c, Byte(value), 1);
        if (flags.zf) return;
        value = read(0xdcceb, objects);
        item = read(0xdccf0, value + object_rows);
        offset = index(offset);
        data = offset * 3;
        value = read(0xdccfc, item + object_body + data * 4);
        value = read(0xdcd00, value + 0x13c);
        if (equal(value, none)) return;
        data = read(0xdcd0b, 0x4f54f4);
        offset = read(0xdcd11, data + object_rows);
        value = flags.product(index(value), 0x21c);
        value = plus(value, offset);
        set_half(0, half(0xdcd21, value + 0x28));
        if (equal(Half(value), datum_index, 2)) return;
        item = slot(0xdcd2b, 0x5c);
        data = slot(0xdcd2f, 0x28);
        value = flags.product(signed_short(value), 0x1b0);
        push(0xdcd3c, item);
        item = read(0xdcd3d, 0x52be64);
        push(0xdcd43, data);
        value += item + 0x150;
        call(0xdcd4b);
    };
    const auto attachments = [&]() {
        offset = read(0xdcbea, response + 0x40);
        if (!test(offset) || equal(offset, none)) return;
        set_byte(1, byte(0xdcbfe, unit + 0xaa));
        data = flags.shift(1, Byte(item), 4);
        if (!test(data & 3, 1)) return;
        value = read(0xdcc14, unit);
        item = read(0xdcc17, definitions);
        value = tag(value);
        value = read(0xdcc25, value + item + 8);
        item = read(0xdcc29, value + 0x1c8);
        unit = flags.logic(0, 4);
        if (test(item) && !less()) {
            value = read(0xdcc35, value + 0x1cc);
            value = plus(value, 4);
            do {
                if (equal(read(0xdcc40, value), offset)) break;
                unit = increase(unit);
                value = plus(value, 0xb0);
                equal(unit, item);
            } while (less());
        }
        if (equal(unit, item)) return;
        data = slot(0xdcc56, 0x50);
        value = flags.logic(none, 4);
        save(0xdcc5d, 0x1c, value);
        store(0xdcc61, sp + 0x20, Half(value), 2);
        value = read(0xdcc66, objects);
        item = read(0xdcc6b, value + object_rows);
        save(0xdcc6e, 0x18, data);
        data = slot(0xdcc72, 0x14);
        value = read(0xdcc76, item + object_body + data);
        item = read(0xdcc7a, value + 0x10);
        offset = sp + 0x18;
        save(0xdcc81, 0x24, item);
        call(0xdcc85);
        while (test(value)) {
            data = signed_short(half(0xdcc92, sp + 0x20));
            if (equal(data, unit)) notify_attached();
            offset = sp + 0x18;
            call(0xdcd54);
        }
    };
    attachments();
    response = read(0xdcd61, response + 0x48);
    if (!equal(response, none) && test(response)) {
        value = slot(0xdcd6d, 0x50);
        push(0xdcd71, response);
        call(0xdcd72);
    }
    row = pop(0xdcd77);
    offset = pop(0xdcd78);
    unit = pop(0xdcd79);
    response = pop(0xdcd7a);
    release(0x38);
    finish(0xdcd7e, 20);
}
} // namespace halo2::native_frame_damage
