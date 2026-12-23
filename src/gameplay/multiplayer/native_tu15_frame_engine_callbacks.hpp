#pragma once

#include "physics/runtime/native_tu15_frame_callbacks.hpp"

namespace halo2::native_frame_callbacks {
struct Engine : Boundary<fp::WorldState> {
    void collect_equipment();
    void commit_equipment();
    void queue_equipment();
    void equipment_message();
    void stamp_player_slot();
    void notify_pickup();
    void allow_pickup();
    void spawn_delay();
    void sound_request();
    template<auto Spill> void announcement();
    void notify_owner();
};

// 161320. Only weapons reach this notification. Weapons with no pickup
// handler store the current game tick directly. Otherwise the engine
// receives the player and weapon through its actual virtual method.
inline void Engine::notify_pickup() {
    auto &value = gp[0];
    auto &item = gp[1];
    auto &data = gp[2];
    auto &engine = gp[6];
    value = read(0x161320, 0x4f63b8);
    item = read(0x161325, value + 0xc14);
    push(0x16132b, engine);
    engine = read(0x16132c, 0x56dfa0 + item * 4);
    if (test(engine)) {
        value = index(gp[7]);
        data = value * 3;
        value = read(0x161341, objects);
        item = read(0x161346, value + 0x44);
        value = read(0x161349, item + data * 4 + 8);
        set_byte(1, byte(0x16134d, value + 0xaa));
        data = flags.shift(1, Byte(item), 4);
        if (test(data & 4, 1)) {
            item = read(0x16135f, value);
            data = read(0x161361, definitions);
            item = tag(item);
            item = read(0x161370, data + item + 8);
            if (!equal(half(0x161374, item + 0x290), 0, 2)) {
                value = slot(0x16137e, 8);
                data = read(0x161382, engine);
                push(0x161384, gp[7]);
                push(0x161385, value);
                item = engine;
                call(0x161388, read(0x161388, data + 0x44), 3);
                engine = pop(0x16138b);
                finish(0x16138c, 4);
                return;
            }
            item = read(0x16138f, 0x51df54);
            data = read(0x161395, item + 8);
            store(0x161398, value + 0x150, data);
        }
    }
    engine = pop(0x16139e);
    finish(0x16139f, 4);
}

// 153850. Keep the original inventory, option and unit checks in order.
// A service can change the player's unit, so fetch it again at 15388E.
inline void Engine::allow_pickup() {
    auto &value = gp[0];
    auto &data = gp[2];
    auto &player = gp[6];
    gp[1] = read(0x153850, 0x4f54f4);
    data = read(0x153856, gp[1] + 0x44);
    value = flags.product(index(value), 0x21c);
    push(0x153864, player);
    push(0x153865, 0);
    value = plus(value, data);
    push(0x153869, none);
    player = value;
    value = read(0x15386d, player + 0x2c);
    push(0x153870, none);
    push(0x153872, value);
    call(0x153873, 0xd0390);
    bool allow = equal(Half(value), 0xffff, 2);
    if (!allow) {
        data = read(0x153882, 0x4f3218);
        if (!equal(read(0x153888, data + 8), 2)) {
            player = read(0x15388e, player + 0x2c);
            value = player;
            call(0x153893, 0xce340);
            if (equal(value, none)) {
                value = player;
                call(0x15389f, 0xcfb40);
                allow = !test(Byte(value), 1);
            }
        }
    }
    if (allow) {
        set_byte(0, 1);
        player = pop(0x153880);
        finish(0x153881);
    } else {
        set_byte(0, flags.logic(0, 1));
        player = pop(0x1538aa);
        finish(0x1538ab);
    }
}

// 15D670. Explicit nonzero delays override the collection default.
// Convert the selected binary32 using the original x87 control and C1.
inline void Engine::spawn_delay() {
    auto& value = gp[0];
    auto& field = gp[1];
    auto& data = gp[2];
    reserve(8);
    field = read(0x15d673, 0x4ecc20);
    data = read(0x15d679, field + 0x124);
    x[0] = sse::scalar(read(0x15d67f, 0x46a20c));
    value = flags.shift(value * 9, 4, 4);
    set_half(1, half(0x15d68d, value + data + 14));
    value = plus(value, data);
    test(Half(field), 2);
    save(0x15d697, 0, sse::bits(x[0]));
    const auto override_delay = [&] {
        if (!flags.zf) {
            data = signed_half(field);
            return true;
        }
        field = read(0x15d6a3, value + 0x58);
        if (!equal(field, 0x69746d63) && !equal(field, 0x76656863)) return false;
        value = read(0x15d6b6, value + 0x5c);
        if (equal(value, none)) return false;
        field = read(0x15d6be, definitions);
        value = tag(value);
        value = read(0x15d6cc, value + field + 8);
        set_half(0, half(0x15d6d0, value + 8));
        if (!test(Half(value), 2)) return false;
        data = signed_half(value);
        return true;
    };
    if (override_delay()) {
        x[0] = _mm_cvtsi32_ss(x[0], fp::si(data));
        save(0x15d6e0, 0, sse::bits(x[0]));
    }
    s.fp.push(fp::ext(fp::f(slot(0x15d6e5, 0))));
    s.fp.status &= ~0x200u;
    at(0x15d6e8);
    save(0x15d6e8, 4, fp::integer_spill(s.fp.st(0), s.fp.status));
    s.fp.pop();
    value = slot(0x15d6ec, 4);
    release(8);
    finish(0x15d6f3);
}

// 18C500. Leave all unspecified bytes of the 88-byte request untouched.
inline void Engine::sound_request() {
    auto& value = gp[0];
    auto& field = gp[1];
    reserve(0x58);
    value = flags.logic(0, 4);
    store(0x18c505, sp + 2, Byte(value), 1);
    store(0x18c509, sp, Half(value), 2);
    store(0x18c50d, sp + 3, Byte(value), 1);
    save(0x18c511, 8, value);
    save(0x18c515, 0x50, value);
    save(0x18c519, 0x54, value);
    value = slot(0x18c51d, 0x5c);
    field = flags.logic(none, 4);
    push(0x18c524, value);
    value = sp + 4;
    save(0x18c529, 8, sse::bits(x[0]));
    save(0x18c52f, 0x4c, field);
    save(0x18c533, 0x48, field);
    save(0x18c537, 0x50, 0x44ec74);
    call(0x18c53f);
    release(0x58);
    finish(0x18c547, 4);
}

// 208A73. Each local player owns nine four-byte notification records.
// Start with the first competing timer in list order. A repeated request
// extends the active entry before its optional predecessor is cleared.
template<auto Spill> inline void Engine::announcement() {
    auto& [value, field, data, player, stack, base, kind, record] = gp;
    push(0x208a73, base);
    base = sp;
    push(0x208a76, field);
    s.fp.push(fp::ext(fp::f(read(0x208a77, 0x46a0cc))));
    s.fp.status &= ~0x200u;
    push(0x208a7d, player);
    push(0x208a7e, kind);
    push(0x208a7f, record);
    push(0x208a80, field);
    at(0x208a81);
    save(0x208a81, 0, Spill(s.fp.st(0), s.fp.status));
    s.fp.pop();
    kind = value;
    call(0x208a86);
    data = flags.product(data, 0x6c);
    data = plus(data, read(0x208a8e, 0x51df4c));
    store(0x208a94, base - 4, value);
    player = data;
    record = player + kind * 4 + 0x2c;
    field = flags.logic(0, 4);
    value = player + 0x2c;
    do {
        if (!equal(field, kind) && !equal(byte(0x208aa6, value), 0, 1)) {
            value = signed_byte(byte(0x208ab6, value));
            field = read(0x208ab9, 0x51df54);
            x[1] = sse::scalar(read(0x208abf, 0x46a130));
            x[0] = _mm_cvtsi32_ss(x[0], fp::si(value));
            x[0] = _mm_mul_ss(x[0], sse::scalar(read(0x208acb, field + 4)));
            flags.scalar_compare(x[1], x[0], false);
            if (!flags.cf && !flags.zf)
                store(0x208ad5, base - 4, plus(read(0x208ad5, base - 4), value));
            else store(0x208ada, base - 4, value);
            break;
        }
        field = increment(field);
        value = plus(value, 4);
        equal(field, 9);
    } while (less());
    if (!equal(byte(0x208add, record), 0, 1)) {
        value = signed_byte(byte(0x208ae2, record + 2));
        equal(read(0x208ae6, base + 8), value);
        const auto current = read(0x208ae9, base + 8);
        if (positive()) value = current;
        store(0x208aed, record + 2, Byte(value), 1);
    } else {
        const auto has_sound = [&] {
            test(kind);
            if (less()) return false;
            value = read(0x208af6, 0x51df94);
            equal(kind, read(0x208afb, value + 0x400));
            if (!less()) return false;
            kind = flags.product(kind, 0x1c);
            kind = plus(kind, read(0x208b06, value + 0x404));
            kind = read(0x208b0c, kind + 0x18);
            return !equal(kind, none) && equal(byte(0x208b14, record + 1), 0, 1);
        };
        if (has_sound()) {
            x[0] = sse::scalar(read(0x208b1a, 0x46a0d0));
            push(0x208b22, kind);
            call(0x208b23);
        }
        set_byte(0, byte(0x208b28, base + 8));
        store(0x208b2b, record + 2, Byte(value), 1);
        set_byte(0, byte(0x208b2e, base - 4));
        store(0x208b31, record, Byte(value), 1);
    }
    value = read(0x208b33, base + 12);
    if (!equal(value, none)) {
        value = player + value * 4 + 0x2c;
        store(0x208b3f, value + 1, 0, 1);
        store(0x208b43, value + 2, 0, 1);
        store(0x208b47, value, 0, 1);
    }
    record = pop(0x208b4a);
    kind = pop(0x208b4b);
    player = pop(0x208b4c);
    sp = base;
    base = pop(0x208b4d);
    finish(0x208b4e, 8);
}

// B1C60. The object can lose its associated owner before publication.
inline void Engine::notify_owner() {
    auto& value = gp[0];
    auto& field = gp[1];
    auto& data = gp[2];
    field = read(0xb1c60, objects);
    data = read(0xb1c66, field + 0x44);
    value = index(value) * 3;
    value = read(0xb1c71, data + value * 4 + 8);
    value = read(0xb1c75, value + 0xd4);
    if (!equal(value, none)) {
        data = slot(0xb1c80, 4);
        push(0xb1c84, value);
        call(0xb1c85);
    }
    finish(0xb1c8a, 4);
}

// CF080. The carried count is a signed byte, compared with a signed
// scenario limit. The player notification can change both the mode and
// the selected slot, so read both of them again before committing.
inline void Engine::collect_equipment() {
    auto& value = gp[0];
    auto& table = gp[1];
    auto& data = gp[2];
    auto& definition = gp[3];
    auto& actor = gp[5];
    auto& item = gp[7];
    value = read(0xcf080, objects);
    table = read(0xcf085, value + 0x44);
    value = index(slot(0xcf088, 4));
    data = value * 3;
    push(0xcf094, definition);
    push(0xcf095, actor);
    push(0xcf096, item);
    item = read(0xcf097, table + data * 4 + 8);
    value = read(0xcf09b, item);
    data = read(0xcf09d, definitions);
    value = tag(value);
    definition = read(0xcf0ab, data + value + 8);
    value = index(gp[6]) * 3;
    actor = read(0xcf0b9, table + value * 4 + 8);
    table = read(0xcf0bd, 0x4ecc1c);
    data = read(0xcf0c3, table + 0x100);
    set_byte(0, flags.logic(0, 1));
    if (test(data)) {
        data = signed_half(half(0xcf0d3, definition + 0x12e));
        value = flags.product(data, 44);
        value = plus(value, read(0xcf0df, table + 0x104));
        if (!flags.zf) {
            set_half(1, signed_byte(byte(0xcf0eb, actor + data + 0x23e)));
            equal(Half(table), half(0xcf0f4, value), 2);
            if (less()) {
                value = read(0xcf0fd, actor + 0x13c);
                if (!equal(value, none)) call(0xcf108);
                data = read(0xcf10d, 0x4f3218);
                if (!equal(byte(0xcf113, data + 12), 4, 1)) {
                    commit_equipment();
                    item = pop(0xcf199);
                    actor = pop(0xcf19a);
                    set_byte(0, 1);
                    definition = pop(0xcf19d);
                    finish(0xcf19e, 4);
                    return;
                }
            }
        }
        set_byte(0, flags.logic(0, 1));
    }
    item = pop(0xcf1a3);
    actor = pop(0xcf1a4);
    definition = pop(0xcf1a5);
    finish(0xcf1a6, 4);
}

inline void Engine::commit_equipment() {
    gp[0] = signed_half(half(0xcf11d, gp[3] + 0x12e));
    set_byte(1, byte(0xcf124, gp[5] + gp[0] + 0x23e));
    gp[0] += gp[5] + 0x23e;
    set_byte(1, flags.increment(Byte(gp[1]), 1, false));
    store(0xcf134, gp[0], Byte(gp[1]), 1);
    push(0xcf136, 0x400000);
    gp[0] = gp[6];
    call(0xcf13d);
    gp[2] = read(0xcf142, gp[7]);
    gp[1] = gp[6];
    call(0xcf146);
    push(0xcf14b, 3);
    gp[0] = gp[6];
    call(0xcf14f);
    if (test(gp[0]) && !equal(read(0xcf158, gp[0] + 0x13c), none)) {
        gp[0] = gp[6];
        call(0xcf163);
        gp[1] = read(0xcf168, 0x4f54f4);
        gp[2] = read(0xcf16e, gp[1] + 0x44);
        gp[0] = flags.product(index(gp[0]), 0x21c);
        gp[0] = signed_half(half(0xcf17c, gp[0] + gp[2] + 0x28));
        if (!equal(gp[0], none)) {
            gp[0] = slot(0xcf186, 16);
            call(0xcf18a);
        }
    }
    gp[0] = slot(0xcf18f, 16);
    push(0xcf193, gp[0]);
    call(0xcf194);
}

// B2B80. The two writes to the item field are independently observable.
// The event service owns the six arguments and sees the original stack.
inline void Engine::queue_equipment() {
    reserve(16);
    if (!equal(gp[1], none) && !equal(gp[2], none)) {
        push(0xb2b8d, gp[6]);
        gp[6] = read(0xb2b8e, objects);
        gp[6] = read(0xb2b94, gp[6] + 0x44);
        gp[0] = index(gp[1]) * 3;
        gp[0] = read(0xb2ba1, gp[6] + gp[0] * 4 + 8);
        gp[0] = read(0xb2ba5, gp[0] + 0x13c);
        equal(gp[0], none);
        gp[6] = pop(0xb2bae);
        if (!flags.zf) {
            save(0xb2bb1, 0, gp[1]);
            gp[1] = flags.logic(0, 4);
            save(0xb2bb6, 8, gp[1]);
            save(0xb2bba, 8, gp[2]);
            gp[2] = read(0xb2bbe, 0x4db6b0);
            push(0xb2bc4, gp[2]);
            save(0xb2bc5, 16, gp[1]);
            gp[1] = sp + 8;
            push(0xb2bcd, gp[1]);
            push(0xb2bce, 12);
            gp[2] = sp + 12;
            push(0xb2bd4, gp[2]);
            push(0xb2bd5, 1);
            push(0xb2bd7, 9);
            store(0xb2bd9, sp + 28, 2, 2);
            call(0xb2be0);
        }
    }
    release(16);
    finish(0xb2be8);
}

// 197E11. Both local UTF-16 buffers are initialized with a read and a
// store, even though their initial value is always the empty string.
inline void Engine::equipment_message() {
    push(0x197e11, gp[5]);
    gp[5] = sp;
    reserve(0x400);
    if (!equal(read(0x197e1a, gp[5] + 8), none)) {
        gp[1] = read(0x197e20, 0x4f3218);
        bool show = !equal(read(0x197e26, gp[1] + 8), 2);
        if (!show) {
            gp[1] = read(0x197e2c, 0x4f54f0);
            equal(half(0x197e32, gp[1] + 8), 2, 2);
            show = less();
        }
        if (show) {
            gp[1] = read(0x197e39, definitions);
            const auto clear = [&](Word pc, Word address) {
                (void)half(pc, address);
                store(pc, address, flags.logic(0, 2), 2);
            };
            clear(0x197e3f, gp[5] - 0x400);
            clear(0x197e47, gp[5] - 0x200);
            gp[0] = index(gp[0]);
            push(0x197e54, gp[6]);
            gp[0] = flags.shift(gp[0], 4, 4);
            gp[6] = read(0x197e58, gp[0] + gp[1] + 8);
            push(0x197e5c, gp[7]);
            gp[7] = read(0x197e5d, gp[6] + 0xe4);
            gp[1] = gp[5] - 0x400;
            call(0x197e69);
            gp[7] = read(0x197e6e, gp[6] + 0xe8);
            gp[1] = gp[5] - 0x200;
            call(0x197e7a);
            push(0x197e7f, 1);
            gp[0] = gp[5] - 0x200;
            push(0x197e87, gp[0]);
            gp[0] = gp[5] - 0x400;
            push(0x197e8e, gp[0]);
            gp[0] = read(0x197e8f, gp[5] + 8);
            call(0x197e92);
            gp[7] = pop(0x197e97);
            gp[6] = pop(0x197e98);
        }
    }
    sp = gp[5];
    gp[5] = pop(0x197e99);
    finish(0x197e9a, 4);
}

inline void Engine::stamp_player_slot() {
    gp[1] = read(0x1f1320, 0x4f54f4);
    gp[2] = read(0x1f1326, gp[1] + 0x44);
    gp[0] = flags.product(index(gp[0]), 0x21c);
    gp[0] = signed_half(half(0x1f1334, gp[0] + gp[2] + 0x28));
    if (!equal(gp[0], none)) {
        gp[1] = read(0x1f133e, 0x51df54);
        gp[0] = flags.product(gp[0], 0x1b0);
        set_byte(2, byte(0x1f134a, gp[1] + 2));
        gp[1] = read(0x1f134d, 0x52be64);
        store(0x1f1353, gp[0] + gp[1] + 0x19b, Byte(gp[2]), 1);
    }
    finish(0x1f135a);
}

} // namespace halo2::native_frame_callbacks
