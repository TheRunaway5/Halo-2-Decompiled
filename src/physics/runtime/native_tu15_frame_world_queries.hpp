#pragma once

#include "physics/runtime/native_tu15_frame_world_queries_contacts.hpp"

namespace halo2::native_frame_world_queries {

struct ArrayBounds { Word count, capacity; };
struct ArrayView { Word address, count; };
static_assert(sizeof(ArrayBounds) == 8 && sizeof(ArrayView) == 8);

template<class State> void Queries<State>::subtract_size() {
    auto &[input, owner, size, b, stack, frame, saved, dest] = gp;
    input = read(0x320100, stack + 8);
    size = read(0x320104, input + 4);
    push(0x320107, saved);
    store(0x320108, owner + 12, flags.minus(read(0x320108, owner + 12), size, 4));
    size = read(0x32010b, input + 8);
    saved = read(0x32010e, owner + 16);
    saved = flags.minus(saved, size, 4);
    size = read(0x320113, owner + 24);
    store(0x320116, owner + 16, saved);
    input = read(0x320119, input + 12);
    size = flags.minus(size, input, 4);
    store(0x32011e, owner + 24, size);
    saved = pop(0x320121);
    finish(0x320122, 8);
}

// 325E90. Initial stores precede the count read even if the output aliases
// the constraint itself. The extra row uses the original signed cutoff.
template<class State> void Queries<State>::storage() {
    auto &[result, count, rows, b, stack, frame, bytes, keys] = gp;
    result = read(0x325e90, stack + 4);
    rows = flags.logic(0, 4);
    store(0x325e96, result, 0);
    store(0x325e98, result + 4, 0);
    store(0x325e9b, result + 12, 0);
    store(0x325e9e, result + 8, 24);
    count = read(0x325ea5, count + 0x94);
    rows = flags.shift(count * 3u, 4, 4);
    rows = flags.plus(rows, 0x80, 4);
    push(0x325eb7, bytes);
    store(0x325eb8, result, rows);
    rows = count + 2u;
    bytes = rows * 3u;
    push(0x325ec0, keys);
    bytes = flags.shift(bytes, 4, 4);
    flags.minus(count, 2, 4);
    keys = 44 + count * 4u;
    store(0x325ece, result + 4, bytes);
    store(0x325ed1, result + 8, keys);
    store(0x325ed4, result + 12, rows);
    if (flags.sf == flags.of) {
        bytes = flags.plus(bytes, 32, 4);
        keys = flags.plus(keys, 4, 4);
        rows = flags.increment(rows, 4, false);
        store(0x325ee0, result + 4, bytes);
        store(0x325ee3, result + 8, keys);
        store(0x325ee6, result + 12, rows);
    }
    keys = pop(0x325ee9);
    bytes = pop(0x325eea);
    finish(0x325eeb, 4);
}

// 320E40. Reserve, append and notify both participants. Either notification
// can alter the refcount, so read it only after the second dispatch.
template<class State> void Queries<State>::attach() {
    auto &[size, index, items, owner, stack, frame, entry, list] = gp;
    stack = flags.minus(stack, 16, 4);
    push(0x320e43, owner);
    push(0x320e44, entry);
    owner = index;
    if (const auto bounds = ordinary<ArrayBounds>(s.memory, owner + 0x5c)) {
        size = bounds->capacity;
        index = bounds->count;
    } else {
        size = read(0x320e47, owner + 0x60);
        index = read(0x320e4a, owner + 0x5c);
    }
    push(0x320e4d, list);
    list = owner + 0x58;
    size = flags.logic(size & 0x7fffffffu, 4);
    if (equal(index, size)) {
        push(0x320e5a, 4);
        push(0x320e5c, list);
        call(0x320e5d, 0x320e62);
        stack = flags.plus(stack, 8, 4);
    }
    index = read(0x320e65, list + 4);
    entry = read(0x320e68, stack + 32);
    items = read(0x320e6c, list);
    store(0x320e6e, items + index * 4u, entry);
    size = flags.increment(read(0x320e71, list + 4), 4, false);
    index = stack + 12;
    store(0x320e79, list + 4, size);
    size = read(0x320e7c, entry);
    push(0x320e7e, index);
    index = entry;
    call(0x320e81, 0x320e84, read(0x320e81, size + 0x28));
    items = read(0x320e84, owner);
    size = stack + 12;
    push(0x320e8a, size);
    push(0x320e8b, entry);
    index = owner;
    call(0x320e8e, 0x320e91, read(0x320e8e, items + 8));
    store(0x320e91, entry + 6, flags.increment(read<Half>(0x320e91, entry + 6), 2, false), 2);
    list = pop(0x320e95);
    store(0x320e96, entry + 20, owner);
    entry = pop(0x320e99);
    owner = pop(0x320e9a);
    stack = flags.plus(stack, 16, 4);
    finish(0x320e9e, 4);
}

// 3201B0. Keep even the missing-entry case. TU1.5 starts closing the
// gap at index -1 there. Every shifted element is an observable store.
template<class State> void Queries<State>::detach() {
    auto &[index, count, items, size, stack, frame, owner, entry] = gp;
    stack = flags.minus(stack, 16, 4);
    push(0x3201b3, size);
    push(0x3201b4, owner);
    owner = count;
    count = read(0x3201b7, owner + 0x5c);
    index = flags.logic(0, 4);
    flags.logic(count, 4);
    push(0x3201be, entry);
    entry = read(0x3201bf, stack + 32);
    bool found = false;
    if (!flags.zf && flags.sf == flags.of) {
        items = read(0x3201c5, owner + 0x58);
        do {
            if (equal(read(0x3201c8, items), entry)) {
                found = true;
                break;
            }
            index = flags.increment(index, 4, false);
            items = flags.plus(items, 4, 4);
            flags.minus(index, count, 4);
        } while (flags.sf != flags.of);
    }
    if (!found) index = flags.logic(none, 4);
    count = size = flags.increment(read(0x3201d7, owner + 0x5c), 4, true);
    flags.minus(index, count, 4);
    store(0x3201df, owner + 0x5c, size);
    while (flags.sf != flags.of) {
        count = read(0x3201e4, owner + 0x58);
        items = read(0x3201e7, count + index * 4u + 4);
        count += index * 4u;
        store(0x3201ee, count, items);
        count = read(0x3201f0, owner + 0x5c);
        index = flags.increment(index, 4, false);
        flags.minus(index, count, 4);
    }
    index = read(0x3201f8, entry);
    count = stack + 12;
    push(0x3201fe, count);
    count = entry;
    call(0x320201, 0x320204, read(0x320201, index + 0x28));
    items = read(0x320204, owner);
    index = stack + 12;
    push(0x32020a, index);
    push(0x32020b, entry);
    count = owner;
    call(0x32020e, 0x320211, read(0x32020e, items + 12));
    store(0x320211, owner + 0x28, 1, 1);
    store(0x320215, entry + 6, flags.increment(read<Half>(0x320215, entry + 6), 2, true), 2);
    const bool release = equal(read<Half>(0x320219, entry + 6), 0, 2);
    store(0x32021e, entry + 20, 0);
    bool retained = false;
    if (release) {
        push(0x320227, entry);
        call(0x320228, 0x32022d);
        stack = flags.plus(stack, 4, 4);
        retained = test(Byte(index), 1);
        if (retained) store(0x320234, entry + 6, 1, 2);
        else {
            items = read(0x320243, entry);
            push(0x320245, 1);
            count = entry;
            call(0x320249, 0x32024b, read(0x320249, items));
        }
    }
    entry = pop(retained ? 0x32023a : 0x32024b);
    owner = pop(retained ? 0x32023b : 0x32024c);
    size = pop(retained ? 0x32023c : 0x32024d);
    stack = flags.plus(stack, 16, 4);
    finish(retained ? 0x320240 : 0x320251, 4);
}

// 317350. Select the receiving island and activate it if needed. The
// second branch can merge the islands before doing the attachment.
template<class State> void Queries<State>::new_contact() {
    auto &[fixed, first, second, right, stack, contact, left, world] = gp;
    push(0x317350, right);
    push(0x317351, contact);
    contact = read(0x317352, stack + 12);
    second = read(0x317356, contact + 16);
    right = read(0x317359, second + 0x44);
    push(0x31735c, left);
    push(0x31735d, world);
    world = first;
    first = read(0x317360, contact + 12);
    left = read(0x317363, first + 0x44);
    fixed = read(0x317366, world + 0x2c);
    if (equal(left, fixed)) {
        push(0x31736d, contact);
        first = right;
        call(0x317370, 0x317375);
        s.set(0, read<Byte>(0x317375, right + 0x29), 1, 0);
        if (!test(Byte(fixed), 1)) push(0x31737c, right);
    } else {
        if (!equal(right, fixed) && !equal(left, right)) {
            push(0x317387, second);
            push(0x317388, first);
            first = world;
            call(0x31738b, 0x317390);
        }
        push(0x317390, contact);
        first = left;
        call(0x317393, 0x317398);
        s.set(0, read<Byte>(0x317398, left + 0x29), 1, 0);
        if (!test(Byte(fixed), 1)) push(0x31739f, left);
    }
    if (flags.zf) {
        first = world;
        call(0x3173a2, 0x3173a7);
    }
    push(0x3173a7, contact);
    push(0x3173a8, world);
    call(0x3173a9, 0x3173ae);
    stack = flags.plus(stack, 8, 4);
    world = pop(0x3173b1);
    left = pop(0x3173b2);
    fixed = contact;
    contact = pop(0x3173b5);
    right = pop(0x3173b6);
    finish(0x3173b7, 4);
}

// 316AA0. A locked world queues the contact. An unlocked one delivers
// listener callbacks first and then dispatches to the chosen island.
template<class State> void Queries<State>::queue() {
    auto &[value, owner, items, b, stack, frame, list, contact] = gp;
    equal(read<Byte>(0x316aa0, owner + 0x12c), 1, 1);
    push(0x316aa7, list);
    if (flags.zf) {
        value = read(0x316aaa, owner + 0x104);
        list = owner + 0xfc;
        owner = read(0x316ab6, list + 4);
        value = flags.logic(value & 0x7fffffffu, 4);
        if (equal(owner, value)) {
            push(0x316ac2, 4);
            push(0x316ac4, list);
            call(0x316ac5, 0x316aca);
            stack = flags.plus(stack, 8, 4);
        }
        if (const auto array = ordinary<ArrayView>(s.memory, list)) {
            owner = array->count;
            items = array->address;
        } else {
            owner = read(0x316acd, list + 4);
            items = read(0x316ad0, list);
        }
        value = read(0x316ad2, stack + 12);
        store(0x316ad6, items + owner * 4u, value);
        store(0x316ad9, list + 4, flags.increment(read(0x316ad9, list + 4), 4, false));
        store(0x316adc, value + 6, flags.increment(read<Half>(0x316adc, value + 6), 2, false), 2);
        value = read(0x316ae0, stack + 8);
        store(0x316ae4, value, 0, 1);
        list = pop(0x316ae7);
        return finish(0x316ae8, 8);
    }
    push(0x316aeb, contact);
    contact = read(0x316aec, stack + 16);
    value = read(0x316af0, contact + 12);
    list = read(0x316af3, value + 0x44);
    if (equal(read(0x316af6, list + 36), none)) {
        items = read(0x316afc, contact + 16);
        list = read(0x316aff, items + 0x44);
    }
    push(0x316b02, contact);
    push(0x316b03, owner);
    call(0x316b04, 0x316b09);
    value = read(0x316b09, list);
    stack = flags.plus(stack, 8, 4);
    push(0x316b0e, contact);
    owner = list;
    call(0x316b11, 0x316b14, read(0x316b11, value + 4));
    value = read(0x316b14, stack + 12);
    contact = pop(0x316b18);
    store(0x316b19, value, 1, 1);
    list = pop(0x316b1c);
    finish(0x316b1d, 8);
}

// 3223D0. Callbacks can invalidate entries or replace the list. Reload the
// count for the second pass and retain the ordered compaction writes.
template<class State> void Queries<State>::notify() {
    auto &[array, listener, method, event, stack, frame, owner, index] = gp;
    push(0x3223d0, event);
    push(0x3223d1, owner);
    owner = read(0x3223d2, stack + 12);
    push(0x3223d6, index);
    index = flags.increment(read(0x3223d7, owner + 0x64), 4, true);
    if (!flags.sf) {
        event = read(0x3223dd, stack + 20);
        do {
            array = read(0x3223e1, owner + 0x60);
            listener = read(0x3223e4, array + index * 4u);
            if (test(listener)) {
                method = read(0x3223eb, listener);
                push(0x3223ed, event);
                call(0x3223ee, 0x3223f1, read(0x3223ee, method + 12));
            }
            index = flags.increment(index, 4, true);
        } while (!flags.sf);
    }
    method = flags.increment(read(0x3223f4, owner + 0x64), 4, true);
    while (!flags.sf) {
        array = read(0x322400, owner + 0x60);
        if (equal(read(0x322403, array + method * 4u), 0)) {
            listener = event = flags.increment(read(0x322409, owner + 0x64), 4, true);
            flags.minus(method, listener, 4);
            store(0x322411, owner + 0x64, event);
            array = method;
            while (flags.sf != flags.of) {
                listener = read(0x322420, owner + 0x60);
                index = read(0x322423, listener + array * 4u + 4);
                listener += array * 4u;
                store(0x32242a, listener, index);
                listener = read(0x32242c, owner + 0x64);
                array = flags.increment(array, 4, false);
                flags.minus(array, listener, 4);
            }
        }
        method = flags.increment(method, 4, true);
    }
    index = pop(0x322437);
    owner = pop(0x322438);
    event = pop(0x322439);
    finish(0x32243a);
}

template<class State> void Queries<State>::dispose() {
    auto &[method, receiver, records, b, stack, frame, collection, dest] = gp;
    push(0x2f82d0, collection);
    collection = receiver;
    method = read(0x2f82d3, collection + 8);
    push(0x2f82d6, method);
    receiver = collection + 24;
    push(0x2f82da, receiver);
    records = collection + 48;
    push(0x2f82de, records);
    call(0x2f82df, 0x2f82e4);
    method = read(0x2f82e4, collection);
    stack = flags.plus(stack, 12, 4);
    push(0x2f82e9, 1);
    receiver = collection;
    call(0x2f82ed, 0x2f82ef, read(0x2f82ed, method));
    collection = pop(0x2f82ef);
    finish(0x2f82f0);
}

template<class State> void Queries<State>::drain() {
    auto &[offset, key, methods, records, stack, frame, count, receiver] = gp;
    push(0x30ca60, count);
    count = read(0x30ca61, stack + 12);
    if (!equal(read(0x30ca65, count), 0)) {
        push(0x30ca6a, records);
        records = read(0x30ca6b, stack + 12);
        push(0x30ca6f, receiver);
        receiver = read(0x30ca70, stack + 24);
        do {
            methods = flags.increment(read(0x30ca74, count), 4, true);
            offset = methods * 3u;
            key = flags.logic(0, 4);
            store(0x30ca7e, count, methods);
            methods = read(0x30ca80, receiver);
            offset = flags.shift(offset, 4, 4);
            key = read<Half>(0x30ca85, records + offset + 28);
            push(0x30ca8a, key);
            key = receiver;
            call(0x30ca8d, 0x30ca90, read(0x30ca8d, methods + 8));
        } while (!equal(read(0x30ca90, count), 0));
        receiver = pop(0x30ca95);
        records = pop(0x30ca96);
    }
    count = pop(0x30ca97);
    finish(0x30ca98);
}

template<class State> void Queries<State>::deallocate() {
    auto &[method, allocator, size, b, stack, frame, object, dest] = gp;
    push(0x2fc540, object);
    object = allocator;
    call(0x2fc543, 0x2fc548);
    if (test(read<Byte>(0x2fc548, stack + 8) & 1u, 1)) {
        size = read<Half>(0x2fc54f, object + 4);
        allocator = read(0x2fc553, 0x48c938);
        method = read(0x2fc559, allocator);
        push(0x2fc55b, 0x1a);
        push(0x2fc55d, size);
        push(0x2fc55e, object);
        call(0x2fc55f, 0x2fc562, read(0x2fc55f, method + 20));
    }
    method = object;
    object = pop(0x2fc564);
    finish(0x2fc565, 4);
}

template<class State> void Queries<State>::base_vtable() {
    store(0x2f7a10, gp[1], 0x45edf0);
    finish(0x2f7a16);
}

} // namespace halo2::native_frame_world_queries
