#pragma once

namespace halo2::native_frame_world_factory {

// 318020. Build the shape's AABB using half the live collision tolerance,
// keeping the x87 value extended up to the original argument store.
// The temporary pair bank is released even on the no-overlap path.
template<class State> void Factory<State>::broadphase_entity() {
    auto &[count, target, temp, body, stack, frame, world, collidable] = gp;
    push(0x318020, frame);
    frame = stack;
    stack = flags.logic(stack & ~15u, 4);
    push(0x318026, none);
    push(0x318028, 0x37f480);
    count = read(0x31802d, s.fs_base);
    push(0x318033, count);
    store(0x318034, s.fs_base, stack);
    stack = flags.minus(stack, 104, 4);
    push(0x31803e, body);
    body = read(0x31803f, frame + 8);
    count = read(0x318042, body + 12);
    test(count);
    push(0x318047, world);
    push(0x318048, collidable);
    collidable = body + 12;
    world = target;
    if (!flags.zf) {
        count = read(0x318054, world + 0x234);
        push(0x31805a, count);
        target = stack + 16;
        call(0x31805f, 0x318064);
        temp = read(0x318064, world + 0xcc);
        s.fp.push(fp::ext(fp::f(read(0x31806a, temp + 8))));
        target = read(0x31806d, collidable);
        s.fp.st(0) = fp::mul(s.fp.st(0), fp::ext(fp::f(read(0x31806f, 0x46a0cc))));
        count = read(0x318075, target);
        temp = stack + 32;
        push(0x31807b, temp);
        temp = read(0x31807c, collidable + 8);
        push(0x31807f, target);
        temp = flags.plus(temp, 32, 4);
        store(0x318083, stack, fp::u(fp::spill(s.fp.st(0))));
        s.fp.pop();
        push(0x318086, temp);
        store(0x318087, stack + 136, 0);
        call(0x318092, 0x318095, read(0x318092, count + 24));
        target = read(0x318095, world + 0xc4);
        count = read(0x31809b, target);
        temp = stack + 12;
        push(0x3180a1, temp);
        temp = stack + 36;
        push(0x3180a6, temp);
        temp = collidable + 16;
        push(0x3180aa, temp);
        call(0x3180ab, 0x3180ae, read(0x3180ab, count + 4));
        count = read(0x3180ae, stack + 16);
        test(count);
        if (greater()) {
            low(1, byte(0x3180ba, body + 64));
            if (test(Byte(target), 1)) fixed_pairs();
            else {
                body = read(0x3181a1, body + 68);
                temp = read(0x3181a4, stack + 12);
                push(0x3181a8, 0);
                push(0x3181aa, 0);
                push(0x3181ac, count);
                push(0x3181ad, temp);
                target = body;
                call(0x3181b0, 0x3181b5);
            }
        }
        target = stack + 12;
        store(0x3181b9, stack + 124, none);
        call(0x3181c1, 0x3181c6);
    }
    target = read(0x3181c6, stack + 116);
    collidable = pop(0x3181ca);
    world = pop(0x3181cb);
    store(0x3181cc, s.fs_base, target);
    body = pop(0x3181d3);
    stack = frame;
    frame = pop(0x3181d6);
    finish(0x3181d7, 4);
}

// 3180C5. Route fixed-body pairs into a temporary listener, restore
// the world listener, then reconcile each affected island in order.
template<class State> void Factory<State>::fixed_pairs() {
    auto &[size, target, temp, zero, stack, frame, world, index] = gp;
    size = stack + 96;
    store(0x3180c9, stack + 76, 0x41d9a0);
    store(0x3180d1, stack + 84, size);
    store(0x3180d5, stack + 88, 0);
    store(0x3180dd, stack + 92, 0x80000004);
    store(0x3180e5, stack + 80, index);
    size = read(0x3180e9, world + 0x138);
    target = stack + 76;
    store(0x3180f3, size + 36, target);
    size = read(0x3180f6, world + 0xd0);
    test(size);
    store(0x3180fe, stack + 124, 1, 1);
    size = !flags.zf ? flags.plus(size, 8, 4) : flags.logic(0, 4);
    temp = read(0x31810c, stack + 16);
    target = read(0x318110, world + 0x138);
    push(0x318116, size);
    size = read(0x318117, stack + 16);
    push(0x31811b, 0);
    push(0x31811d, 0);
    push(0x31811f, temp);
    push(0x318120, size);
    call(0x318121, 0x318126);
    world = read(0x318126, world + 0x138);
    size = world + 0x100;
    store(0x318132, world + 36, size);
    size = read(0x318135, stack + 88);
    zero = flags.logic(0, 4);
    index = flags.logic(0, 4);
    flags.minus(size, zero, 4);
    if (greater()) {
        do {
            target = read(0x318141, stack + 84);
            target = read(0x318145, target + index * 4);
            size = read(0x318148, target + 0x84);
            temp = read(0x31814e, target + 0x80);
            push(0x318154, zero);
            push(0x318155, zero);
            world = target + 0x80;
            push(0x31815c, size);
            push(0x31815d, temp);
            call(0x31815e, 0x318163);
            size = read(0x318163, world + 8);
            size = flags.logic(size & 0x7fffffff, 4);
            // AND EAX,7FFFFFFFh clears both SF and OF. The following
            // JGE at 31816B always skips the allocator.
            store(0x318185, world + 4, zero);
            size = read(0x318188, stack + 88);
            index = flags.increment(index, 4, false);
            flags.minus(index, size, 4);
        } while (less());
    }
    target = stack + 76;
    store(0x318195, stack + 124, 0, 1);
    call(0x31819a, 0x31819f, 0x317d20);
}

// 318550. Phantoms have a dedicated bounds getter and a sorted pair
// submission. Their listener sees the incremented reference and size.
template<class State> void Factory<State>::broadphase_phantom() {
    auto &[count, target, temp, array, stack, frame, world, phantom] = gp;
    push(0x318550, frame);
    frame = stack;
    stack = flags.logic(stack & ~15u, 4);
    push(0x318556, none);
    push(0x318558, 0x37f4d8);
    count = read(0x31855d, s.fs_base);
    push(0x318563, count);
    store(0x318564, s.fs_base, stack);
    stack = flags.minus(stack, 56, 4);
    push(0x31856e, array);
    push(0x31856f, world);
    push(0x318570, phantom);
    phantom = read(0x318571, frame + 8);
    world = target;
    store(0x318576, phantom + 8, world);
    count = read(0x318579, world + 0x234);
    push(0x31857f, count);
    target = stack + 16;
    call(0x318584, 0x318589);
    temp = read(0x318589, phantom);
    count = stack + 32;
    push(0x31858f, count);
    target = phantom;
    store(0x318592, stack + 80, 0);
    call(0x31859a, 0x31859d, read(0x31859a, temp + 24));
    count = phantom + 12;
    count = test(count) ? flags.plus(count, 16, 4) : flags.logic(0, 4);
    target = read(0x3185ab, world + 0xc4);
    temp = read(0x3185b1, target);
    array = stack + 12;
    push(0x3185b7, array);
    array = stack + 36;
    push(0x3185bc, array);
    push(0x3185bd, count);
    call(0x3185be, 0x3185c1, read(0x3185be, temp + 4));
    count = read(0x3185c1, world + 0x130);
    target = count + 1;
    store(0x3185ca, world + 0x130, target);
    store(0x3185d0, phantom + 32, count);
    count = read(0x3185d3, stack + 16);
    if (test(count)) {
        temp = read(0x3185db, stack + 12);
        push(0x3185df, count);
        push(0x3185e0, temp);
        call(0x3185e1, 0x3185e6);
        count = read(0x3185e6, world + 0xd0);
        stack = flags.plus(stack, 8, 4);
        count = test(count) ? flags.plus(count, 8, 4) : flags.logic(0, 4);
        target = read(0x3185fa, stack + 12);
        push(0x3185fe, count);
        count = read(0x3185ff, stack + 20);
        push(0x318603, 0);
        push(0x318605, 0);
        push(0x318607, count);
        push(0x318608, target);
        target = read(0x318609, world + 0x138);
        call(0x31860f, 0x318614);
    }
    store(0x318614, phantom + 6, flags.increment(half(0x318614, phantom + 6), 2, false), 2);
    temp = read(0x318618, world + 0x128);
    count = read(0x31861e, world + 0x124);
    array = world + 0x120;
    temp = flags.logic(temp & 0x7fffffff, 4);
    if (equal(count, temp)) {
        push(0x318634, 4);
        push(0x318636, array);
        call(0x318637, 0x31863c);
        stack = flags.plus(stack, 8, 4);
    }
    count = read(0x31863f, array + 4);
    target = read(0x318642, array);
    store(0x318644, target + count * 4, phantom);
    count = read(0x318647, array + 4);
    count = flags.increment(count, 4, false);
    push(0x31864b, phantom);
    push(0x31864c, world);
    store(0x31864d, array + 4, count);
    call(0x318650, 0x318655);
    stack = flags.plus(stack, 8, 4);
    target = stack + 12;
    store(0x31865c, stack + 76, none);
    call(0x318664, 0x318669);
    target = read(0x318669, stack + 68);
    count = phantom;
    phantom = pop(0x31866f);
    world = pop(0x318670);
    store(0x318671, s.fs_base, target);
    array = pop(0x318678);
    stack = frame;
    frame = pop(0x31867b);
    finish(0x31867c, 4);
}

} // namespace halo2::native_frame_world_factory
