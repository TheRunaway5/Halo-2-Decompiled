#pragma once

#include "physics/runtime/native_tu15_frame_world_contacts.hpp"

namespace halo2::native_frame_world_contacts {

// 320EF0 synchronizes two ordered streams. Copy old records with smaller
// handle identifiers before deciding whether the incoming pair is new.
template<class State> void Contacts<State>::add_pair() {
    auto &[old, first, second, right, stack, left, pair, island] = gp;
    stack = flags.minus(stack, 12, 4);
    push(0x320ef3, right);
    push(0x320ef4, pair);
    push(0x320ef5, island);
    island = first;
    old = read(0x320ef8, island + 128);
    flags.minus(old, read(0x320efe, island + 132), 4);
    if (!flags.cf) pair = read(0x320f84, stack + 28);
    else {
        do {
            old = read(0x320f10, island + 128);
            pair = read(0x320f16, stack + 28);
            first = read(0x320f1a, pair);
            second = read(0x320f1c, old);
            first = read(0x320f1e, first + 4);
            second = read(0x320f21, second + 4);
            flags.minus(second, first, 4);
            if (flags.zf) {
                first = read(0x320f2a, old + 4);
                second = read(0x320f2d, pair + 4);
                first = read(0x320f30, first + 4);
                flags.minus(first, read(0x320f33, second + 4), 4);
                low(1, flags.cf);
                if (!test(Byte(first), 1)) break;
            } else if (!flags.cf) break;
            first = read(0x320f3d, old);
            second = read(0x320f3f, island + 136);
            store(0x320f45, second, first);
            first = read(0x320f47, old + 4);
            store(0x320f4a, second + 4, first);
            first = read(0x320f4d, old + 8);
            store(0x320f50, second + 8, first);
            old = read(0x320f53, old + 12);
            store(0x320f56, second + 12, old);
            second = read(0x320f59, island + 136);
            first = read(0x320f5f, island + 128);
            old = 16;
            second = flags.plus(second, old, 4);
            first = flags.plus(first, old, 4);
            store(0x320f6e, island + 136, second);
            store(0x320f74, island + 128, first);
            flags.minus(first, read(0x320f7a, island + 132), 4);
        } while (flags.cf);
    }
    bool skip = false;
    old = read(0x320f88, island + 80);
    if (test(old)) {
        old = read(0x320f8f, island + 128);
        if (!equal(old, read(0x320f95, island + 132))) {
            second = read(0x320f9d, pair);
            first = read(0x320f9f, old);
            first = read(0x320fa1, first + 4);
            if (equal(first, read(0x320fa4, second + 4))) {
                second = read(0x320fa9, old + 4);
                old = read(0x320fac, pair + 4);
                first = read(0x320faf, second + 4);
                skip = equal(first, read(0x320fb2, old + 4));
            }
        }
    }
    if (!skip) {
        first = read(0x320fbb, island + 136);
        push(0x320fc1, left);
        if (!link_entities()) {
            left = pop(0x321053);
            island = pop(0x321054);
            pair = pop(0x321055);
            right = pop(0x321056);
            stack = flags.plus(stack, 12, 4);
            return finish(0x32105a, 4);
        }
        create_agent();
        store(0x321163, island + 136, flags.plus(read(0x321163, island + 136), 16, 4));
        left = pop(0x32116a);
    }
    island = pop(0x32116b);
    pair = pop(0x32116c);
    right = pop(0x32116d);
    stack = flags.plus(stack, 12, 4);
    finish(0x321171, 4);
}

// Retain the actual world island transition. An inactive island can queue
// the pair without constructing an agent or advancing the output record.
template<class State> bool Contacts<State>::link_entities() {
    auto &[value, record, other, right, stack, left, entity, island] = gp;
    left = read(0x320fc2, entity);
    test(left);
    store(0x320fc6, stack + 20, record);
    left = !flags.zf ? flags.plus(left, Word(-16), 4) : flags.logic(0, 4);
    right = read(0x320fd3, entity + 4);
    right = test(right) ? flags.plus(right, Word(-16), 4) : flags.logic(0, 4);
    value = test(left) ? left + 16 : flags.logic(0, 4);
    test(right);
    store(0x320fee, record, value);
    value = !flags.zf ? right + 16 : flags.logic(0, 4);
    store(0x320ff9, record + 4, value);
    other = read(0x320ffc, right + 32);
    entity = read(0x320fff, left + 32);
    value = read(0x321002, entity + 68);
    flags.minus(value, read(0x321005, other + 68), 4);
    store(0x321008, stack + 24, other);
    if (flags.zf) return true;
    record = island - 28;
    if (equal(value, record)) {
        record = read(0x321015, other + 68);
        store(0x321018, stack + 16, record);
    } else {
        store(0x32101e, stack + 16, value);
        record = value;
    }
    if (!equal(read(0x321024, record + 36), none)) {
        low(0, byte(0x32102a, record + 41));
        if (!test(Byte(value), 1)) {
            push(0x321031, record);
            record = read(0x321032, island + 4);
            call(0x321035, 0x32103a);
            record = read(0x32103a, stack + 16);
            other = read(0x32103e, stack + 24);
        }
    }
    low(0, byte(0x321042, record + 48));
    if (!test(Byte(value), 1)) {
        other = read(0x321049, stack + 32);
        push(0x32104d, other);
        call(0x32104e, 0x321053);
        return false;
    }
    low(0, byte(0x32105d, entity + 64));
    if (!test(Byte(value), 1)) {
        low(0, byte(0x321064, other + 64));
        if (!test(Byte(value), 1)) {
            record = read(0x32106b, island + 4);
            push(0x32106e, other);
            push(0x32106f, entity);
            call(0x321070, 0x321075);
            other = read(0x321075, stack + 24);
        }
    }
    return true;
}

// The dispatcher first chooses a contact manager for the entity types,
// then chooses an agent factory for the live shape types.
template<class State> void Contacts<State>::create_agent() {
    auto &[agent, manager, method, right, stack, left, owner, island] = gp;
    method = signed_byte(0x321079, method + 72);
    manager = signed_byte(0x32107d, owner + 72);
    agent = read(0x321081, island + 124);
    manager = method + manager * 8;
    method = read(0x321087, agent);
    manager = read(0x321089, method + manager * 4 + 12);
    method = read(0x32108d, manager);
    push(0x32108f, agent);
    push(0x321090, right);
    push(0x321091, left);
    call(0x321092, 0x321095, read(0x321092, method + 4));
    manager = read(0x321095, left);
    method = read(0x321098, manager);
    store(0x32109a, stack + 24, agent);
    agent = read(0x32109e, island + 124);
    store(0x3210a1, stack + 16, agent);
    agent = read(0x3210a5, agent);
    store(0x3210a7, stack + 32, agent);
    call(0x3210ab, 0x3210ae, read(0x3210ab, method + 20));
    manager = read(0x3210ae, right);
    owner = agent;
    agent = read(0x3210b2, manager);
    call(0x3210b4, 0x3210b7, read(0x3210b4, agent + 20));
    manager = read(0x3210b7, stack + 32);
    method = read(0x3210bb, stack + 16);
    owner = flags.shift(owner, 5, 4);
    owner = flags.plus(owner, agent, 4);
    agent = read(0x3210c4, manager + 396 + owner * 4);
    owner = read(0x3210cb, stack + 24);
    push(0x3210cf, owner);
    push(0x3210d0, method);
    push(0x3210d1, right);
    push(0x3210d2, left);
    call(0x3210d3, 0x3210d5, agent);
    manager = read(0x3210d5, stack + 36);
    stack = flags.plus(stack, 16, 4);
    test(agent);
    store(0x3210de, manager + 8, agent);
    bool valid = false;
    if (!flags.zf) {
        method = read(0x3210e3, agent + 8);
        valid = test(method);
    }
    if (!valid) {
        store(0x321155, manager + 8, 0);
        method = read(0x32115c, owner);
        manager = owner;
        call(0x321160, 0x321163, read(0x321160, method + 16));
        return;
    }
    owner = read(0x3210ea, left + 32);
    manager = read(0x3210ed, owner + 60);
    agent = read(0x3210f0, right + 32);
    method = read(0x3210f3, manager);
    store(0x3210f5, stack + 32, agent);
    call(0x3210f9, 0x3210fc, read(0x3210f9, method + 24));
    bool fixed = equal(agent, 6);
    if (!fixed) {
        low(0, byte(0x321101, owner + 64));
        fixed = test(Byte(agent), 1);
    }
    if (fixed) {
        owner = read(0x321108, stack + 32);
        manager = read(0x32110c, owner + 60);
        agent = read(0x32110f, manager);
        call(0x321111, 0x321114, read(0x321111, agent + 24));
        fixed = equal(agent, 6);
        if (!fixed) {
            low(0, byte(0x321119, owner + 64));
            fixed = test(Byte(agent), 1);
        }
    }
    if (fixed) {
        agent = read(0x321148, stack + 20);
        store(0x32114c, agent + 12, none);
        return;
    }
    manager = read(0x321120, island + 4);
    manager = read(0x321123, manager + 592);
    method = read(0x321129, manager);
    push(0x32112b, right);
    push(0x32112c, left);
    agent = stack + 40;
    push(0x321131, agent);
    call(0x321132, 0x321135, read(0x321132, method + 4));
    low(2, byte(0x321135, agent));
    manager = flags.logic(0, 4);
    test(Byte(method), 1);
    method = read(0x32113b, stack + 20);
    low(1, !flags.zf);
    manager = flags.increment(manager, 4, true);
    store(0x321143, method + 12, manager);
}

} // namespace halo2::native_frame_world_contacts
