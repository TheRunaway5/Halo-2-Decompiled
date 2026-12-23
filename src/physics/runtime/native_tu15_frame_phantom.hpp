#pragma once

#include "physics/runtime/native_tu15_frame_callbacks.hpp"
#include "physics/runtime/physics_instruction_remap_tu15.hpp"
#include "physics/vehicles/physics_vehicle_motion_math_internal.hpp"

namespace halo2::native_frame_callbacks {
struct Phantom : Boundary<physics_vehicle_motion_math_detail::MathState> {
    void constraint_block();
    void restore_constraints();
    void activate_component();
    void activate_pairs();
};

// 1F3460. The shared model constraint lookup returns a tag block and
// writes its element stride. Follow the live jump table, including its
// signed index and the original error for an invalid target.
inline void Phantom::constraint_block() {
    auto& model = gp[0];
    auto& kind = gp[2];
    kind = signed_half(half(0x1f3460, kind));
    const auto target = read(0x1f3463, 0x1f34b4 + kind * 4);
    const auto block = [&](Word offset, Word stride) {
        model = plus(model, offset);
        store(target + 5, gp[1], stride);
        finish(target + 11);
    };
    switch (target) {
    case 0x1f346a: block(0xb0, 0x78); break;
    case 0x1f3476: block(0xe8, 0x84); break;
    case 0x1f3482: block(0xb8, 0x94); break;
    case 0x1f348e: block(0xf8, 0x7c); break;
    case 0x1f349a: block(0xf0, 0x78); break;
    case 0x1f34a6: block(0x100, 0x84); break;
    default: throw std::runtime_error("Required TU1.5 phantom world dispatch target unavailable");
    }
}

// 2816A0. A missing property selects datum zero, unlike a present property
// containing the invalid datum. Notify the object before restoring constraints.
inline void Phantom::activate_component() {
    auto& [value, field, count, saved, stack, base, component, temp] = gp;
    field = slot(0x2816a0, 4);
    count = read(0x2816a4, field + 0x34);
    push(0x2816a7, component);
    value = flags.logic(0, 4);
    bool activate = true;
    test(count);
    if (positive()) {
        component = read(0x2816ae, field + 0x30);
        field = component;
        do {
            if (equal(read(0x2816b3, field), 0x2001)) {
                component = read(0x2816c7, component + value * 8 + 4);
                activate = !equal(component, none);
                break;
            }
            value = increment(value);
            field = plus(field, 8);
            equal(value, count);
            if (!less()) {
                component = flags.logic(0, 4);
                break;
            }
        } while (true);
    } else component = flags.logic(0, 4);
    if (activate) {
        field = read(0x2816d0, components);
        count = read(0x2816d6, field + 0x44);
        value = flags.shift(index(component) * 5, 5, 4);
        field = read(0x2816e6, value + count + 4);
        value = plus(value, count);
        field = flags.logic(field & ~8u, 4);
        store(0x2816ef, value + 4, field);
        value = read(0x2816f2, value + 8);
        call(0x2816f5);
        push(0x2816fa, component);
        call(0x2816fb);
    }
    component = pop(0x281700);
    finish(0x281701, 4);
}

// 22D460. Reactivating a component restores missing constraints in row
// order. Re-read the live list and count after every owner invocation.
inline void Phantom::restore_constraints() {
    auto& [value, field, data, index_in_block, stack, model, constraint, component] = gp;
    value = read(0x22d460, components);
    reserve(0x94);
    push(0x22d46b, constraint);
    constraint = read(0x22d46c, value + 0x44);
    push(0x22d46f, component);
    component = index(slot(0x22d470, 0xa0));
    component = flags.shift(component * 5, 5, 4);
    field = read(0x22d483, component + constraint + 4);
    component = plus(component, constraint);
    field = flags.right(field, 11, 4, false);
    const auto check_active = [&] {
        if (!test(field & 1, 1)) return false;
        constraint = component;
        call(0x22d497);
        return test(Byte(value), 1);
    };
    const auto select = [&] {
        set_half(1, half(0x22d529, value));
        set_half(3, half(0x22d52c, value + 2));
        store(0x22d530, sp + 0x14, Half(field), 2);
        store(0x22d535, sp + 0x16, Half(index_in_block), 2);
        data = slot(0x22d53a, 0x14);
        save(0x22d53e, 0x1c, data);
        field = sp + 0x28;
        data = sp + 0x1c;
        value = model;
        constraint = flags.logic(0, 4);
        call(0x22d54e);
        data = read(0x22d553, value);
        field = signed_half(index_in_block);
        equal(field, data);
        if (less()) {
            field = flags.product(field, slot(0x22d55c, 0x28));
            field = plus(field, read(0x22d561, value + 4));
            constraint = field;
        }
        set_half(6, half(0x22d566, constraint + 0x70));
        if (equal(Half(constraint), none, 2)) return false;
        field = read(0x22d574, model + 0x34);
        value = signed_half(constraint) * 3;
        data = read(0x22d57d, field + value * 8 + 8);
        model = field + value * 8;
        field = flags.logic(0, 4);
        test(data);
        if (!positive()) return true;
        value = read(0x22d58a, model + 12);
        do {
            set_half(6, half(0x22d590, sp + 0x14));
            if (equal(half(0x22d595, value), Half(constraint), 2) &&
                equal(half(0x22d59a, value + 2), Half(index_in_block), 2))
                return !test(byte(0x22d5aa, value + 4) & 2, 1);
            field = increment(field);
            value = plus(value, 12);
            equal(field, data);
        } while (less());
        return true;
    };
    const auto attach = [&] {
        value = flags.logic(none, 4);
        data = sp + 0x2c;
        store(0x22d5bb, sp + 0x3c, Half(value), 2);
        store(0x22d5c0, sp + 0x48, Half(value), 2);
        value = slot(0x22d5c5, 0x18);
        push(0x22d5c9, data);
        index_in_block = sp + 0x28;
        field = component;
        call(0x22d5d0);
        index_in_block = slot(0x22d5d5, 0x2c);
        constraint = sp + 0x70;
        value = index_in_block;
        field = component;
        call(0x22d5e1);
        field = slot(0x22d5e6, 0x24);
        value = !equal(field, none) ? slot(0x22d5ef, 0xa8) : flags.logic(none, 4);
        data = sp + 0x1c;
        push(0x22d5ff, data);
        push(0x22d600, none);
        data = sp + 0xa0;
        push(0x22d609, data);
        data = flags.logic(0, 4);
        set_half(2, half(0x22d60c, model + 2));
        push(0x22d610, data);
        push(0x22d611, field);
        field = slot(0x22d612, 0xbc);
        push(0x22d619, value);
        value = flags.logic(0, 4);
        set_half(0, half(0x22d61c, model));
        set_byte(2, flags.logic(0, 1));
        push(0x22d622, value);
        push(0x22d623, index_in_block);
        push(0x22d624, field);
        field = sp + 0x98;
        value = sp + 0x54;
        call(0x22d630);
        push(0x22d635, 0);
        field = sp + 0x34;
        value = component;
        call(0x22d63d);
        constraint = value;
        if (equal(constraint, none)) {
            push(0x22d649, 1);
            index_in_block = sp + 0x50;
            call(0x22d64f);
            // The first operand retains its payload for two different NaNs.
            const Word scale = read(0x22d654, 0x46a190);
            x[0] = _mm_move_ss(x[0], sse::scalar(sse::multiply(sse::bits(x[0]), scale)));
            push(0x22d65c, component);
            field = flags.logic(field | constraint, 4);
            call(0x22d65f);
            if (!test(Byte(value), 1)) return;
            push(0x22d668, 1);
            data = sp + 0x34;
            push(0x22d66e, data);
            call(0x22d66f);
            constraint = value;
            push(0x22d676, constraint);
            value = component;
            call(0x22d679);
            if (equal(constraint, none)) return;
        }
        field = read(0x22d683, 0x52d68c);
        data = read(0x22d689, field + 0x44);
        field = slot(0x22d68c, 0x10);
        value = flags.shift(index(constraint) * 5, 5, 4);
        value = plus(value, data);
        data = read(0x22d69f, component + 0x7c);
        store(0x22d6a2, data + field + 4, constraint);
        store(0x22d6a6, value + 8, flags.increment(half(0x22d6a6, value + 8), 2, false), 2);
    };
    if (check_active()) {
        value = index(read(0x22d4a4, component + 8));
        data = value * 3;
        value = read(0x22d4af, objects);
        field = read(0x22d4b4, value + 0x44);
        data = read(0x22d4b7, field + data * 4 + 8);
        field = read(0x22d4bb, data);
        value = read(0x22d4bd, definitions);
        field = tag(field);
        data = read(0x22d4cb, field + value + 8);
        field = tag(read(0x22d4cf, data + 0x38));
        data = read(0x22d4db, field + value + 8);
        field = tag(read(0x22d4df, data + 0x24));
        push(0x22d4eb, model);
        model = read(0x22d4ec, field + value + 8);
        field = read(0x22d4f0, component + 0x80);
        value = flags.logic(0, 4);
        equal(field, value);
        save(0x22d4fa, 0x1c, model);
        save(0x22d4fe, 0x14, value);
        if (positive()) {
            push(0x22d508, index_in_block);
            save(0x22d509, 0x10, value);
            for (;;) {
                data = read(0x22d513, component + 0x7c);
                value = slot(0x22d516, 0x10);
                field = read(0x22d51a, value + data + 4);
                value = plus(value, data);
                if (equal(field, none) && select()) attach();
                value = slot(0x22d6aa, 0x18);
                data = slot(0x22d6ae, 0x10);
                field = read(0x22d6b2, component + 0x80);
                value = increment(value);
                data = plus(data, 12);
                equal(value, field);
                save(0x22d6be, 0x18, value);
                save(0x22d6c2, 0x10, data);
                if (!less()) break;
                model = slot(0x22d50f, 0x20);
            }
            index_in_block = pop(0x22d6cc);
        }
        model = pop(0x22d6cd);
    }
    component = pop(0x22d6ce);
    constraint = pop(0x22d6cf);
    release(0x94);
    finish(0x22d6d6, 4);
}

// 282870. Dispatch each missing pair using the live shape and agent
// vtables. A factory returns with its four arguments still on the stack,
// so both the result and the row must be retrieved before releasing them.
inline void Phantom::activate_pairs() {
    auto& [value, field, data, right, stack, left, offset, island] = gp;
    reserve(0x18);
    push(0x282873, offset);
    push(0x282874, island);
    island = slot(0x282875, 0x24);
    field = read(0x282879, island + 0x6c);
    value = flags.logic(0, 4);
    equal(field, value);
    save(0x282880, 0x18, value);
    const auto allowed = [&] {
        left = read(0x2828a0, value);
        right = read(0x2828a2, value + 4);
        field = read(0x2828a5, left + 8);
        left = flags.minus(left, 16, 4);
        value = 1;
        right = flags.minus(right, 16, 4);
        if (equal(field, value)) {
            data = read(0x2828b7, left + 0x20);
            save(0x2828ba, 0x1c, data);
        } else save(0x2828c0, 0x1c, 0);
        offset = equal(read(0x2828c8, right + 0x18), value) ?
            read(0x2828cd, right + 0x20) : flags.logic(0, 4);
        value = read(0x2828d4, island + 0x20);
        field = read(0x2828d7, value + 0xd0);
        if (!test(field)) return true;
        value = field;
        push(0x2828e3, right);
        field = value + 8;
        value = read(0x2828e7, field);
        push(0x2828e9, left);
        data = sp + 0x34;
        push(0x2828ee, data);
        call(0x2828ef, read(0x2828ef, value), 2);
        if (!equal(byte(0x2828f1, value), 0, 1)) return true;
        value = read(0x2828f6, island + 0x68);
        field = slot(0x2828f9, 0x14);
        store(0x2828fd, field + value + 8, 0);
        return false;
    };
    const auto create = [&] {
        data = read(0x28290a, island + 0x20);
        value = read(0x28290d, data + 0xcc);
        field = slot(0x282913, 0x1c);
        data = signed_byte(byte(0x282917, field + 0x48));
        field = signed_byte(byte(0x28291b, offset + 0x48));
        data = field + data * 8;
        field = read(0x282922, value);
        field = read(0x282924, field + data * 4 + 12);
        data = read(0x282928, field);
        push(0x28292a, value);
        push(0x28292b, right);
        push(0x28292c, left);
        call(0x28292d, read(0x28292d, data + 4), 3);
        save(0x282930, 0x1c, value);
        value = read(0x282934, island + 0x20);
        value = read(0x282937, value + 0xcc);
        field = read(0x28293d, value);
        save(0x28293f, 0x18, field);
        field = read(0x282943, left);
        data = read(0x282946, field);
        save(0x282948, 0x24, value);
        call(0x28294c, read(0x28294c, data + 0x14), 3);
        field = read(0x28294f, right);
        offset = value;
        value = read(0x282953, field);
        call(0x282955, read(0x282955, value + 0x14), 3);
        field = slot(0x282958, 0x18);
        data = slot(0x28295c, 0x14);
        offset = flags.shift(offset, 5, 4);
        offset = plus(offset, value);
        value = read(0x282965, field + offset * 4 + 0x18c);
        offset = read(0x28296c, island + 0x68);
        field = slot(0x28296f, 0x24);
        offset = plus(offset, data);
        data = slot(0x282975, 0x1c);
        push(0x282979, data);
        push(0x28297a, field);
        push(0x28297b, right);
        push(0x28297c, left);
        call(0x28297d, value, 2);
        store(0x28297f, offset + 8, value);
        data = read(0x282982, island + 0x68);
        offset = slot(0x282985, 0x24);
        field = read(0x282989, offset + data + 8);
        value = offset + data + 8;
        data = flags.logic(0, 4);
        release(16);
        if (!equal(field, data) && !equal(read(0x28299e, field + 8), data)) return true;
        field = slot(0x282a46, 0x1c);
        store(0x282a4a, value, data);
        data = read(0x282a4c, field);
        call(0x282a4e, read(0x282a4e, data + 0x10), 3);
        return false;
    };
    const auto check_motion = [&] {
        field = read(0x2829a7, left + 0x18);
        value = 1;
        if (equal(field, value)) {
            field = read(0x2829b3, left + 0x20);
            save(0x2829b6, 0x18, field);
        } else save(0x2829bc, 0x18, data);
        if (equal(read(0x2829c0, right + 0x18), value)) data = read(0x2829c5, right + 0x20);
        value = slot(0x2829c8, 0x18);
        field = read(0x2829cc, value + 0x3c);
        save(0x2829cf, 0x1c, data);
        data = read(0x2829d3, field);
        call(0x2829d5, read(0x2829d5, data + 0x18), 3);
        if (!equal(value, 6)) {
            value = slot(0x2829dd, 0x18);
            set_byte(1, byte(0x2829e1, value + 0x40));
            if (!test(Byte(field), 1)) return true;
        }
        field = slot(0x2829e8, 0x1c);
        field = read(0x2829ec, field + 0x3c);
        data = read(0x2829ef, field);
        call(0x2829f1, read(0x2829f1, data + 0x18), 3);
        if (equal(value, 6)) return false;
        value = slot(0x2829f9, 0x1c);
        set_byte(1, byte(0x2829fd, value + 0x40));
        return !test(Byte(field), 1);
    };
    const auto set_motion = [&] {
        if (!check_motion()) {
            field = read(0x282a39, island + 0x68);
            store(0x282a3c, offset + field + 12, none);
            return;
        }
        field = read(0x282a04, island + 0x20);
        call(0x282a07);
        data = read(0x282a0c, value);
        push(0x282a0e, right);
        push(0x282a0f, left);
        field = sp + 0x1b;
        push(0x282a14, field);
        field = value;
        call(0x282a17, read(0x282a17, data + 4), 3);
        if (!equal(byte(0x282a1a, value), 0, 1)) {
            data = read(0x282a1f, island + 0x68);
            store(0x282a22, offset + data + 12, 0);
        } else {
            value = read(0x282a2c, island + 0x68);
            store(0x282a2f, offset + value + 12, none);
        }
    };
    if (positive()) {
        push(0x28288a, right);
        save(0x28288b, 0x10, value);
        push(0x28288f, left);
        do {
            field = read(0x282890, island + 0x68);
            value = plus(value, field);
            field = read(0x282895, value + 8);
            if (!test(field) && allowed() && create()) set_motion();
            field = slot(0x282a51, 0x20);
            value = slot(0x282a55, 0x14);
            data = read(0x282a59, island + 0x6c);
            field = increment(field);
            value = plus(value, 16);
            equal(field, data);
            save(0x282a62, 0x20, field);
            save(0x282a66, 0x14, value);
        } while (less());
        left = pop(0x282a70);
        right = pop(0x282a71);
    }
    value = read(0x282a72, island + 0x40);
    offset = flags.logic(0, 4);
    test(value);
    if (positive()) do {
        value = read(0x282a80, island + 0x3c);
        field = read(0x282a83, value + offset * 4);
        field = read(0x282a86, field + 0x54);
        data = read(0x282a89, field);
        call(0x282a8b, read(0x282a8b, data + 0x1c), 3);
        if (equal(value, 1)) {
            value = read(0x282a93, island + 0x3c);
            field = read(0x282a96, value + offset * 4);
            push(0x282a99, 2);
            call(0x282a9b);
        }
        value = read(0x282aa0, island + 0x40);
        offset = increment(offset);
        equal(offset, value);
    } while (less());
    island = pop(0x282aa8);
    offset = pop(0x282aa9);
    release(0x18);
    finish(0x282aad, 4);
}

// 1903A0 is reached directly and through the Phantom vehicle adapter.
// Only this method has a verified identity table. Prove the real source
// cursor and all interior sites before the first write and after each
// child, whose callbacks can change the upstream tracing contract.
template<Word... Sites>
struct VehicleReference : Boundary<physics_vehicle_motion_math_detail::MathState> {
    bool admitted() {
        const auto* map = s.services.instruction.target<PhysicsInstructionRemapTu15>();
        if (!map) return Boundary::admitted();
        cursor = nullptr;
        if (!sse::available || s.image != SourcePhysicsContactImage::TitleUpdate15 || s.active_mmx)
            return false;
        const auto* policy = map->live_cursor();
        if (!policy || (policy->first_trace && *policy->first_trace) ||
            (policy->second_trace && *policy->second_trace) ||
            (!policy->observation_only_stores && !source_physics_store_observer_is_read_only_tu15(s.observe)))
            return false;
        for (const Word pc : policy->service_sites)
            if (pc >= first && pc <= last) return false;
        static constexpr Word sites[]{Sites...};
        if (!map->covers(sites, 0)) return false;
        cursor = policy->position;
        return true;
    }
    void lookup(Word pc) {
        push(pc, pc + 5);
        child(s, pc, 0);
        if (!admitted()) throw native_frame_world_queries::Resume{pc + 5};
    }
    void resolve_reference();
};

// Preserve the special name and the two independent lookup owners.
// Their namespace flags occupy the upper two bits.
template<Word... Sites>
inline void VehicleReference<Sites...>::resolve_reference() {
    auto& value = gp[0];
    auto& field = gp[1];
    auto& result = gp[6];
    auto& name = gp[7];
    push(0x1903a0, result);
    push(0x1903a1, name);
    name = value;
    result = flags.logic(none, 4);
    if (test(name) && !equal(name, none)) {
        if (equal(name, 0x300012a)) {
            name = pop(0x1903b8);
            value = 0xc0000000;
            result = pop(0x1903be);
            finish(0x1903bf);
            return;
        }
        value = read(0x1903c0, 0x4ecc20);
        field = read(0x1903c5, value + 0x324);
        lookup(0x1903cb);
        if (!equal(value, none)) {
            value = flags.logic(value & 0x3fffffff, 4);
            value = flags.logic(value | 0x80000000, 4);
            result = value;
            equal(result, none);
        }
        if (flags.zf) {
            value = read(0x1903e6, 0x4ecc1c);
            field = read(0x1903eb, value + 0xc0);
            if (test(field)) {
                value = read(0x1903f5, value + 0xc4);
                if (test(value)) {
                    field = read(0x1903ff, value + 12);
                    lookup(0x190402);
                    if (!equal(value, none)) {
                        value = flags.logic(value & 0x3fffffff, 4);
                        name = pop(0x190411);
                        value = flags.logic(value | 0x40000000, 4);
                        result = pop(0x190417);
                        finish(0x190418);
                        return;
                    }
                }
            }
        }
    }
    name = pop(0x190419);
    value = result;
    result = pop(0x19041c);
    finish(0x19041d);
}
} // namespace halo2::native_frame_callbacks
