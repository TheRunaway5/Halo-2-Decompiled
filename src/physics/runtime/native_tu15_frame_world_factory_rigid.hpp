#pragma once

#include "physics/runtime/native_tu15_packed_sse.hpp"
#include <cmath>

namespace halo2::native_frame_world_factory {

// 31BC40. Type 7 is fixed. The dynamic path selects its motion class
// separately and submits both velocities through the live motion vtable.
template<class State> void Factory<State>::rigid_body() {
    auto &[value, target, temp, saved, stack, info, body, point] = gp;
    push(0x31bc40, none);
    push(0x31bc42, 0x37f9a3);
    value = read(0x31bc47, s.fs_base);
    push(0x31bc4d, value);
    store(0x31bc4e, s.fs_base, stack);
    push(0x31bc55, target);
    push(0x31bc56, info);
    info = read(0x31bc57, stack + 24);
    push(0x31bc5b, body);
    body = target;
    push(0x31bc5e, info);
    store(0x31bc5f, stack + 12, body);
    call(0x31bc63, 0x31bc68);
    store(0x31bc68, body, 0x41e3c0);
    low(0, byte(0x31bc6e, info + 180));
    low(1, equal(Byte(value), 7, 1));
    test(Byte(target), 1);
    store(0x31bc7b, stack + 20, 0);
    if (!flags.zf) {
        store(0x31bc85, body + 64, 1, 1);
        target = read(0x31bc89, 0x48c938);
        value = read(0x31bc8f, target);
        push(0x31bc91, 0x29);
        push(0x31bc93, 0xd0);
        call(0x31bc98, 0x31bc9b, read(0x31bc98, value + 16));
        store(0x31bc9b, value + 4, 0xd0, 2);
        store(0x31bca1, stack + 28, value);
        target = info + 48;
        push(0x31bca8, target);
        temp = info + 32;
        push(0x31bcac, temp);
        target = value;
        store(0x31bcaf, stack + 28, 1, 1);
        call(0x31bcb4, 0x31bcb9);
        store(0x31bcb9, body + 60, value);
        value = flags.plus(value, 96, 4);
        store(0x31bcbf, body + 20, value);
    } else dynamic_body();
    target = read(0x31bd84, info + 172);
    store(0x31bd8a, body + 76, target);
    temp = read(0x31bd8d, info + 176);
    target = read(0x31bd93, stack + 12);
    store(0x31bd97, body + 80, temp);
    value = body;
    body = pop(0x31bd9c);
    info = pop(0x31bd9d);
    store(0x31bd9e, s.fs_base, target);
    stack = flags.plus(stack, 16, 4);
    finish(0x31bda8, 4);
}

template<class State> void Factory<State>::dynamic_body() {
    auto &[value, target, temp, saved, stack, info, body, point] = gp;
    push(0x31bcc7, point);
    target = info + 144;
    push(0x31bcce, target);
    target = read(0x31bccf, info + 160);
    temp = info + 96;
    push(0x31bcd8, temp);
    temp = Word(std::int32_t(std::bit_cast<std::int8_t>(Byte(value))));
    push(0x31bcdc, target);
    target = info + 48;
    point = info + 32;
    push(0x31bce3, temp);
    call(0x31bce4, 0x31bce9);
    store(0x31bce9, body + 60, value);
    stack = flags.plus(stack, 16, 4);
    value = stack + 32;
    push(0x31bcf3, value);
    target = body;
    call(0x31bcf6, 0x31bcfb);
    equal(byte(0x31bcfb, value), 0, 1);
    point = pop(0x31bcfe);
    if (flags.zf) {
        value = read(0x31bd01, body + 68);
        if (test(value)) {
            target = body;
            call(0x31bd0a, 0x31bd0f);
        }
    }
    target = read(0x31bd0f, body + 60);
    temp = read(0x31bd12, target);
    value = info + 64;
    push(0x31bd17, value);
    call(0x31bd18, 0x31bd1b, read(0x31bd18, temp + 80));
    target = stack + 28;
    push(0x31bd1f, target);
    target = body;
    call(0x31bd22, 0x31bd27);
    if (equal(byte(0x31bd27, value), 0, 1)) {
        value = read(0x31bd2c, body + 68);
        if (test(value)) {
            target = body;
            call(0x31bd35, 0x31bd3a);
        }
    }
    target = read(0x31bd3a, body + 60);
    temp = read(0x31bd3d, target);
    value = info + 80;
    push(0x31bd42, value);
    call(0x31bd43, 0x31bd46, read(0x31bd43, temp + 84));
    temp = read(0x31bd46, info + 164);
    target = read(0x31bd4c, body + 60);
    store(0x31bd4f, target + 20, temp);
    target = read(0x31bd52, info + 168);
    value = read(0x31bd58, body + 60);
    store(0x31bd5b, value + 24, target);
    temp = read(0x31bd5e, body + 60);
    temp = flags.plus(temp, 96, 4);
    store(0x31bd64, body + 20, temp);
    value = signed_byte(0x31bd67, info + 181);
    push(0x31bd6e, value);
    target = body;
    call(0x31bd71, 0x31bd76);
    value = read(0x31bd76, body + 12);
    if (test(value)) {
        target = body;
        call(0x31bd7f, 0x31bd84);
    }
}

// 31B9E0. The six authored motion codes use an image-resident branch
// table. Respect both its order and any observer-visible table changes.
// An out-of-range code follows the original fixed-motion default.
template<class State> void Factory<State>::choose_motion(Branch canonical_branch) {
    auto &[object, allocator, table, code, stack, inertia, rotation, point] = gp;
    push(0x31b9e0, none);
    push(0x31b9e2, 0x37f978);
    object = read(0x31b9e7, s.fs_base);
    push(0x31b9ed, object);
    store(0x31b9ee, s.fs_base, stack);
    stack = flags.minus(stack, 8, 4);
    push(0x31b9f8, code);
    code = read(0x31b9f9, stack + 28);
    push(0x31b9fd, inertia);
    inertia = read(0x31b9fe, stack + 40);
    object = code - 1;
    flags.minus(object, 5, 4);
    push(0x31ba08, rotation);
    rotation = allocator;

    // Each concrete constructor has its own allocator site, size and
    // unwinding state. The automatic motion case has already pushed
    // the allocation class while comparing the principal moments.
    const auto construct = [&](Word site, Word size, Word stage, bool automatic = false) {
        if (!automatic) allocator = read(site, 0x48c938);
        auto &methods = (stage & 1) ? table : object;
        methods = read(site + (automatic ? 8 : 6), allocator);
        if (!automatic) push(site + 8, 0x29);
        push(site + 10, size);
        call(site + 15, site + 18, read(site + 15, methods + 16));
        store(site + 18, object + 4, size, 2);
        store(site + 24, stack + 36, object);
        push(site + 28, rotation);
        push(site + 29, point);
        allocator = object;
        store(site + 32, stack + 36, stage);
        call(site + 40, site + 45);
    };
    if (!flags.cf && !flags.zf) construct(0x31bbb4, 0xd0, 7);
    else {
        switch (canonical_branch(read(0x31ba11, 0x31bc24 + object * 4), s.image)) {
        case 0x317ed8: construct(0x31ba18, 0x100, 0); break;
        case 0x317f0a: construct(0x31ba4a, 0x110, 1); break;
        case 0x317f3c: construct(0x31ba7c, 0x100, 2); break;
        case 0x317f6e: construct(0x31baae, 0x110, 3); break;
        case 0x317fa0:
            if (use_box()) construct(0x31bb56, 0x110, 5, true);
            else construct(0x31bb2c, 0x100, 4, true);
            break;
        case 0x318045: construct(0x31bb85, 0xd0, 6); break;
        default: throw std::runtime_error("Required original solver dispatch target unavailable");
        }
    }
    flags.minus(code, 6, 4);
    store(0x31bbe4, stack + 28, none);
    rotation = object;
    if (!flags.zf) {
        object = read(0x31bbf0, rotation);
        push(0x31bbf2, inertia);
        allocator = rotation;
        call(0x31bbf5, 0x31bbf8, read(0x31bbf5, object + 44));
        object = read(0x31bbf8, stack + 48);
        table = read(0x31bbfc, rotation);
        push(0x31bbfe, object);
        allocator = rotation;
        call(0x31bc01, 0x31bc04, read(0x31bc01, table + 60));
        object = read(0x31bc04, stack + 40);
        table = read(0x31bc08, rotation);
        push(0x31bc0a, object);
        allocator = rotation;
        call(0x31bc0d, 0x31bc10, read(0x31bc0d, table + 28));
    }
    allocator = read(0x31bc10, stack + 20);
    object = rotation;
    rotation = pop(0x31bc16);
    inertia = pop(0x31bc17);
    code = pop(0x31bc18);
    store(0x31bc19, s.fs_base, allocator);
    stack = flags.plus(stack, 20, 4);
    finish(0x31bc23);
}

// 31BAE0. The sum, |Y-Z| and |X-Z| spill to single precision.
// |X-Y| remains extended when comparing the total absolute difference
// against one tenth of the rounded trace of the inertia tensor.
template<class State> bool Factory<State>::use_box() {
    auto &[status, allocator, temp, code, stack, inertia, rotation, point] = gp;
    auto &fpu = s.fp;
    const auto value = [&](Word pc, Word address) { return fp::ext(fp::f(read(pc, address))); };
    const auto spill = [&](Word pc, Word offset) {
        store(pc, stack + offset, fp::u(fp::spill(fpu.st(0))));
        fpu.pop();
    };
    fpu.push(value(0x31bae0, inertia));
    allocator = read(0x31bae3, 0x48c938);
    fpu.push(value(0x31bae9, inertia + 20));
    push(0x31baec, 0x29);
    fpu.push(value(0x31baee, inertia + 40));
    this->at(0x31baf1);
    fpu.push(fpu.st(0));
    fpu.st(0) = fp::add(fpu.st(0), fpu.st(2));
    fpu.st(0) = fp::add(fpu.st(0), fpu.st(3));
    spill(0x31baf7, 20);
    fpu.push(fpu.st(1));
    fpu.st(0) = fp::sub(fpu.st(0), fpu.st(1));
    fpu.st(0) = std::fabs(fpu.st(0));
    spill(0x31bb01, 16);
    fpu.push(fpu.st(2));
    fpu.st(1) = fp::sub(fpu.st(0), fpu.st(1));
    fpu.pop();
    fpu.st(0) = std::fabs(fpu.st(0));
    spill(0x31bb0b, 40);
    std::swap(fpu.st(0), fpu.st(1));
    fpu.st(0) = fp::sub(fpu.st(0), fpu.st(1));
    fpu.st(0) = std::fabs(fpu.st(0));
    fpu.st(1) = fpu.st(0);
    fpu.pop();
    fpu.st(0) = fp::add(fpu.st(0), value(0x31bb17, stack + 40));
    fpu.st(0) = fp::add(fpu.st(0), value(0x31bb1b, stack + 16));
    fpu.push(value(0x31bb1f, stack + 20));
    fpu.st(0) = fp::mul(fpu.st(0), value(0x31bb23, 0x46a178));
    std::swap(fpu.st(0), fpu.st(1));
    fpu.comparison(fpu.st(1), 2);
    s.set(0, fpu.word(), 2, 0);
    flags.logic((status >> 8) & 5, 1);
    return flags.pf;
}

// 31B730. Class one uses a shared policy and class two owns an
// allocated policy. Both release the temporary through the deferred
// destruction service or the live destructor when the count reaches zero.
template<class State> void Factory<State>::select_policy() {
    auto &[value, target, methods, saved, stack, frame, policy, body] = gp;
    value = read(0x31b730, s.fs_base);
    push(0x31b736, none);
    push(0x31b738, 0x37f90b);
    push(0x31b73d, value);
    store(0x31b73e, s.fs_base, stack);
    push(0x31b745, policy);
    policy = read(0x31b746, stack + 20);
    push(0x31b74a, body);
    body = target;
    const auto finish_common = [&] {
        target = read(0x31b835, stack + 8);
        body = pop(0x31b839);
        store(0x31b83a, s.fs_base, target);
        policy = pop(0x31b841);
        stack = flags.plus(stack, 12, 4);
        finish(0x31b845, 4);
    };
    target = read(0x31b74d, body + 84);
    if (test(target)) {
        value = read(0x31b754, target);
        call(0x31b756, 0x31b759, read(0x31b756, value + 28));
        if (equal(value, policy)) return finish_common();
    }
    value = flags.increment(policy, 4, true);
    if (!flags.zf) {
        value = flags.increment(value, 4, true);
        if (!flags.zf) return finish_common();
        target = read(0x31b771, 0x48c938);
        methods = read(0x31b777, target);
        push(0x31b779, 0x26);
        push(0x31b77b, 0x60);
        call(0x31b77d, 0x31b780, read(0x31b77d, methods + 16));
        store(0x31b780, value + 4, 0x60, 2);
        store(0x31b786, stack + 24, value);
        push(0x31b78a, body);
        target = value;
        store(0x31b78d, stack + 20, 0);
        call(0x31b795, 0x31b79a, 0x31e820);
        policy = value;
        push(0x31b79c, policy);
        target = body;
        store(0x31b79f, stack + 20, none);
        call(0x31b7a7, 0x31b7ac, 0x1e10a0);
        store(0x31b7ac, policy + 6, flags.increment(half(0x31b7ac, policy + 6), 2, true), 2);
        if (!equal(half(0x31b7b0, policy + 6), 0, 2)) return finish_common();
        push(0x31b7b7, policy);
        call(0x31b7b8, 0x31b7bd);
        stack = flags.plus(stack, 4, 4);
        const bool deferred = test(Byte(value), 1);
        if (deferred) store(0x31b7c4, policy + 6, 1, 2);
        else {
            value = read(0x31b7dd, policy);
            push(0x31b7df, 1);
            target = policy;
            call(0x31b7e3, 0x31b7e5, read(0x31b7e3, value));
        }
        const Word tail = deferred ? 0x31b7ca : 0x31b7e5;
        target = read(tail, stack + 8);
        store(tail + 4, s.fs_base, target);
        body = pop(tail + 11);
        policy = pop(tail + 12);
        stack = flags.plus(stack, 12, 4);
        return finish(tail + 16, 4);
    }
    store(0x31b7f8, 0x48d3de, flags.increment(half(0x31b7f8, 0x48d3de), 2, false), 2);
    policy = read(0x31b7ff, body + 84);
    if (test(policy)) {
        store(0x31b806, policy + 6, flags.increment(half(0x31b806, policy + 6), 2, true), 2);
        if (equal(half(0x31b80a, policy + 6), 0, 2)) {
            push(0x31b811, policy);
            call(0x31b812, 0x31b817);
            stack = flags.plus(stack, 4, 4);
            if (test(Byte(value), 1)) store(0x31b81e, policy + 6, 1, 2);
            else {
                methods = read(0x31b826, policy);
                push(0x31b828, 1);
                target = policy;
                call(0x31b82c, 0x31b82e, read(0x31b82c, methods));
            }
        }
    }
    store(0x31b82e, body + 84, 0x48d3d8);
    finish_common();
}

// 31B850. Radius is the sum of half the diagonal length and the distance
// between the box center and the motion center. Keep the two original
// horizontal reductions, including the fourth SIMD lane at both spills.
template<class State> void Factory<State>::bounds() {
    namespace packed = native_packed_sse;
    auto &[value, target, temp, saved, stack, frame, motion, unused] = gp;
    auto &x = s.xmm;
    push(0x31b850, frame);
    frame = stack;
    stack = flags.logic(stack & ~15u, 4);
    stack = flags.minus(stack, 60, 4);
    push(0x31b859, motion);
    temp = stack + 32;
    push(0x31b85e, temp);
    motion = target;
    target = read(0x31b861, motion + 12);
    value = read(0x31b864, target);
    push(0x31b866, 0);
    push(0x31b868, 0x46e400);
    call(0x31b86d, 0x31b870, read(0x31b86d, value + 24));

    x[2] = vector(0x31b870, stack + 48);
    x[1] = vector(0x31b875, stack + 32);
    motion = read(0x31b87a, motion + 60);
    const auto sum = [](__m128 a, __m128 b) {
        return _mm_move_ss(a, sse::scalar(sse::add(sse::bits(a), sse::bits(b))));
    };
    const auto length_squared = [&](const unsigned y, const unsigned z) {
        x[0] = packed::multiply(x[0], x[0]);
        x[y] = sum(packed::broadcast<1>(x[0]), x[0]);
        x[z] = packed::broadcast<2>(x[0]);
        x[0] = sum(x[z], x[y]);
    };
    x[0] = packed::subtract(x[2], x[1]);
    length_squared(3, 4);
    x[3] = vector(0x31b89f, motion + 32);
    store_vector(0x31b8a3, stack + 16, x[0]);
    x[0] = _mm_move_ss(x[0], _mm_sqrt_ss(x[0]));
    store(0x31b8ac, stack + 16, sse::bits(x[0]));
    x[0] = vector(0x31b8b2, stack + 16);
    x[1] = packed::add(x[1], x[2]);
    value = stack + 12;
    store(0x31b8be, value, sse::bits(x[0]));
    s.fp.push(fp::ext(fp::f(read(0x31b8c2, stack + 12))));
    s.fp.st(0) = fp::mul(s.fp.st(0), fp::ext(fp::f(read(0x31b8c6, 0x46a0cc))));
    store(0x31b8cc, stack + 8, 0x3f000000);
    x[0] = scalar(0x31b8d4, stack + 8);
    x[2] = packed::broadcast<0>(x[0]);
    x[0] = packed::subtract(packed::multiply(x[2], x[1]), x[3]);
    length_squared(1, 2);
    store_vector(0x31b906, stack + 16, x[0]);
    x[0] = _mm_move_ss(x[0], _mm_sqrt_ss(x[0]));
    store(0x31b90f, stack + 16, sse::bits(x[0]));
    x[0] = vector(0x31b915, stack + 16);
    target = stack + 8;
    store(0x31b91e, target, sse::bits(x[0]));
    s.fp.st(0) = fp::add(s.fp.st(0), fp::ext(fp::f(read(0x31b922, stack + 8))));
    store(0x31b926, motion + 12, fp::u(fp::spill(s.fp.st(0))));
    s.fp.pop();
    motion = pop(0x31b929);
    stack = frame;
    frame = pop(0x31b92c);
    finish(0x31b92d);
}
} // namespace halo2::native_frame_world_factory
