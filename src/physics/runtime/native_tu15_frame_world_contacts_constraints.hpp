#pragma once

#include "physics/runtime/native_tu15_frame_world_contacts.hpp"

namespace halo2::native_frame_world_contacts {

// 315D10. A miss writes through index -1. A live world reference transfers
// the caller's stack directly to the release queue without another return.
template<class State> void Contacts<State>::unsubscribe() {
    auto &[index, listener, cursor, saved, stack, frame, count, item] = gp;
    push(0x315d10, count);
    count = read(0x315d11, listener + 140);
    index = flags.logic(0, 4);
    test(count);
    push(0x315d1b, item);
    bool found = false;
    if (!flags.zf && !less()) {
        cursor = read(0x315d1e, listener + 136);
        item = read(0x315d24, stack + 12);
        do {
            if (equal(read(0x315d28, cursor), item)) {
                found = true;
                break;
            }
            index = flags.increment(index, 4, false);
            cursor = flags.plus(cursor, 4, 4);
            flags.minus(index, count, 4);
        } while (less());
    }
    if (!found) index = flags.logic(none, 4);
    cursor = read(0x315d37, listener + 136);
    item = pop(0x315d3d);
    store(0x315d3e, cursor + index * 4, 0);
    index = read(0x315d45, listener + 8);
    test(index);
    count = pop(0x315d4a);
    if (flags.zf) return finish(0x315d58, 4);
    store(0x315d4d, stack + 4, listener);
    listener = index;
    this->at(0x315d53);
    this->child(s, 0x312263, 0);
}

template<class State> void Contacts<State>::queue_release() {
    auto &[size, world, rows, saved, stack, frame, queue, item] = gp;
    push(0x316dc0, queue);
    push(0x316dc1, item);
    item = read(0x316dc2, stack + 12);
    store(0x316dc6, item + 6, flags.increment(half(0x316dc6, item + 6), 2, false), 2);
    size = read(0x316dca, world + 0x11c);
    queue = world + 0x114;
    world = read(0x316dd6, queue + 4);
    size = flags.logic(size & 0x7fffffffu, 4);
    if (equal(world, size)) {
        push(0x316de2, 4);
        push(0x316de4, queue);
        call(0x316de5, 0x316dea);
        stack = flags.plus(stack, 8, 4);
    }
    world = read(0x316ded, queue + 4);
    rows = read(0x316df0, queue);
    store(0x316df2, rows + 4 * world, item);
    size = read(0x316df5, queue + 4);
    size = flags.increment(size, 4, false);
    item = pop(0x316df9);
    store(0x316dfa, queue + 4, size);
    queue = pop(0x316dfd);
    finish(0x316dfe, 4);
}

// 3232E0 and 323230 use linked exception records. The allocator and both
// binding calls see the records and construction state in original order.
template<class State> void Contacts<State>::allocate_contact() {
    auto &[object, manager, allocator, second, stack, frame, owner, first] = gp;
    object = read(0x3232e0, s.fs_base);
    push(0x3232e6, none);
    push(0x3232e8, 0x37feab);
    push(0x3232ed, object);
    object = read(0x3232ee, stack + 16);
    store(0x3232f2, s.fs_base, stack);
    push(0x3232f9, second);
    push(0x3232fa, owner);
    owner = manager;
    manager = read(0x3232fd, stack + 28);
    second = read(0x323301, manager + 32);
    manager = read(0x323304, 0x48c938);
    allocator = read(0x32330a, manager);
    push(0x32330c, first);
    first = read(0x32330d, object + 32);
    push(0x323310, 0x1d);
    push(0x323312, 0x120);
    call(0x323317, 0x32331a, read(0x323317, allocator + 16));
    store(0x32331a, object + 4, 0x120, 2);
    store(0x323320, stack + 28, object);
    manager = read(0x323324, owner + 8);
    push(0x323327, second);
    push(0x323328, first);
    push(0x323329, manager);
    manager = object;
    store(0x32332c, stack + 32, 0);
    call(0x323334, 0x323339);
    manager = read(0x323339, stack + 12);
    first = pop(0x32333d);
    owner = pop(0x32333e);
    store(0x32333f, s.fs_base, manager);
    second = pop(0x323346);
    stack = flags.plus(stack, 12, 4);
    finish(0x32334a, 12);
}

template<class State> void Contacts<State>::bind_contact() {
    auto &[link, item, second, b, stack, frame, object, constraint] = gp;
    push(0x323230, none);
    push(0x323232, 0x37fe93);
    link = read(0x323237, s.fs_base);
    push(0x32323d, link);
    store(0x32323e, s.fs_base, stack);
    push(0x323245, item);
    push(0x323246, object);
    object = item;
    push(0x323249, constraint);
    store(0x32324a, stack + 8, object);
    constraint = object + 16;
    item = constraint;
    store(0x323253, stack + 20, 0);
    store(0x32325b, object, 0x41f124);
    call(0x323261, 0x323266);
    item = read(0x323266, stack + 32);
    link = read(0x32326a, stack + 28);
    push(0x32326e, item);
    item = constraint;
    store(0x323271, stack + 24, 1, 1);
    store(0x323276, object + 8, link);
    call(0x323279, 0x32327e);
    second = read(0x32327e, stack + 36);
    push(0x323282, second);
    item = constraint;
    call(0x323285, 0x32328a);
    item = read(0x32328a, stack + 12);
    store(0x32328e, object + 12, 1);
    constraint = pop(0x323295);
    link = object;
    object = pop(0x323298);
    store(0x323299, s.fs_base, item);
    stack = flags.plus(stack, 16, 4);
    finish(0x3232a3, 12);
}

// 326100. The inline arrays and contact coefficients leave padding intact.
template<class State> void Contacts<State>::initialize_constraint() {
    auto &object = gp[0];
    auto &buffer = gp[1];
    auto &zero = gp[2];
    object = buffer;
    store(0x326102, object + 6, 1, 2);
    store(0x326108, object + 8, 0x41f3f0);
    store(0x32610f, object, 0x41f478);
    store(0x326115, object + 8, 0x41f468);
    zero = flags.logic(0, 4);
    store(0x32611e, object + 20, zero);
    store(0x326121, object + 16, zero);
    store(0x326124, object + 12, zero);
    store(0x326127, object + 24, zero);
    store(0x32612a, object + 36, zero);
    store(0x32612d, object + 40, 0x80000008);
    buffer = object + 44;
    store(0x326137, object + 32, buffer);
    store(0x32613a, object + 52, zero);
    store(0x32613d, object + 56, zero);
    store(0x326140, object + 60, 0x80000000);
    for (Word i = 0; i < 8; ++i) store(0x326147 + i * 3, object + 80 + i * 4, zero);
    store(0x32615f, object + 112, 0x3e88d677);
    store(0x326166, object + 116, 0x3f08d677);
    buffer = 0x3f4d41b3;
    store(0x326172, object + 120, buffer);
    store(0x326175, object + 124, buffer);
    store(0x326178, object + 148, zero);
    store(0x32617e, object + 152, 0x80000004);
    buffer = object + 156;
    store(0x32618e, object + 144, buffer);
    store(0x326194, buffer, zero);
    store(0x326196, buffer + 4, zero);
    for (Word i = 0; i < 3; ++i) {
        buffer = flags.plus(buffer, 28, 4);
        store(0x32619c + i * 8, buffer, zero);
        store(0x32619e + i * 8, buffer + 4, zero);
    }
    finish(0x3261b1);
}

} // namespace halo2::native_frame_world_contacts
