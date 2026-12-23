#pragma once

namespace halo2::native_frame_world_setup {

template<class State> void Setup<State>::zero_aabb() {
    push(0x31c3b0, gp[6]);
    gp[6] = gp[1];
    call(0x31c3b3, 0x31c3b8);
    s.xmm[0] = _mm_setzero_ps();
    store_vector(0x31c3bb, gp[6] + 32, s.xmm[0]);
    store_vector(0x31c3bf, gp[6] + 48, s.xmm[0]);
    gp[0] = gp[6];
    gp[6] = pop(0x31c3c5);
    finish(0x31c3c6);
}

template<class State> void Setup<State>::copy_aabb() {
    s.xmm[0] = vector(0x315170, gp[1] + 96);
    gp[0] = read(0x315174, gp[4] + 4);
    store_vector(0x315178, gp[0], s.xmm[0]);
    s.xmm[0] = vector(0x31517b, gp[1] + 112);
    store_vector(0x31517f, gp[0] + 16, s.xmm[0]);
    finish(0x315183, 4);
}

template<class State> void Setup<State>::phantom() {
    auto &[object, info, empty, saved, stack, frame, lhs, rhs] = gp;
    object = info;
    store(0x3154e2, object + 6, 1, 2);
    info = flags.logic(0, 4);
    store(0x3154ea, object + 8, info);
    store(0x3154ed, object + 12, info);
    store(0x3154f0, object + 20, info);
    store(0x3154f3, object + 24, info);
    store(0x3154f6, object + 16, none);
    store(0x3154fd, object + 28, info);
    store(0x315500, object + 32, info);
    store(0x315503, object + 40, info);
    store(0x315506, object + 36, 2);
    store(0x31550d, object + 44, info);
    store(0x315510, object + 48, info);
    store(0x315513, object + 52, info);
    empty = 0x80000000;
    store(0x31551b, object + 56, empty);
    store(0x31551e, object + 60, info);
    store(0x315521, object + 64, info);
    store(0x315524, object + 68, empty);
    store(0x315527, object + 72, info);
    store(0x31552a, object + 76, info);
    store(0x31552d, object + 80, empty);
    store(0x315530, object + 44, object);
    store(0x315533, object, 0x41d87c);
    store(0x315539, object + 128, info);
    store(0x31553f, object + 132, info);
    info = read(0x315545, stack + 4);
    store(0x315549, object + 136, empty);
    s.xmm[0] = vector(0x31554f, info + 32);
    store_vector(0x315553, object + 96, s.xmm[0]);
    s.xmm[0] = vector(0x315557, info + 48);
    store_vector(0x31555b, object + 112, s.xmm[0]);
    info = read(0x31555f, info);
    store(0x315561, object + 40, info);
    finish(0x315564, 4);
}

// 2E6030. Preserve the original repeated loads of the radius, the
// reference increment and the exact placement of both x87 spills.
template<class State> void Setup<State>::radius_shape() {
    auto &[object, child, data, saved, stack, frame, lhs, rhs] = gp;
    auto &fpu = s.fp;
    const auto load = [&](Word pc, Word addr) { return fp::ext(fp::f(read(pc, addr))); };
    const auto spill = [&](Word pc, Word addr) {
        store(pc, addr, fp::u(fp::spill(fpu.st(0))));
        fpu.pop();
    };
    push(0x2e6030, frame);
    frame = stack;
    fpu.push(load(0x2e6033, 0x46e44c));
    data = read(0x2e6039, frame + 12);
    object = child;
    child = read(0x2e603e, frame + 8);
    spill(0x2e6041, object + 12);
    fpu.push(load(0x2e6044, frame + 16));
    store(0x2e6047, object + 6, 1, 2);
    fpu.st(0) = fp::mul(fpu.st(0), load(0x2e604d, frame + 16));
    store(0x2e6050, object + 8, 0);
    store(0x2e6057, object, 0x41c3d0);
    store(0x2e605d, object + 48, child);
    s.xmm[0] = _mm_setzero_ps();
    store_vector(0x2e6063, object + 16, s.xmm[0]);
    stack = flags.logic(stack & ~15u, 4);
    store(0x2e606a, child + 6, flags.increment(half(0x2e606a, child + 6), 2, false), 2);
    spill(0x2e606e, object + 32);
    fpu.push(load(0x2e6071, frame + 16));
    store(0x2e6074, object + 52, data);
    fpu.st(0) = fp::sub(fpu.st(0), load(0x2e6077, 0x46a100));
    data = read(0x2e607d, frame + 16);
    store(0x2e6080, object + 36, data);
    store(0x2e6083, object + 40, 0x40a00000);
    at(0x2e608a);
    fpu.push(fpu.st(0));
    fpu.st(0) = fp::mul(fpu.st(0), fpu.st(1));
    spill(0x2e608e, object + 44);
    child = read(0x2e6091, child + 12);
    store(0x2e6094, object + 12, child);
    fpu.pop();
    stack = frame;
    frame = pop(0x2e609b);
    finish(0x2e609c, 12);
}

template<class State> void Setup<State>::new_agent() {
    auto &[value, target, unused, saved, stack, frame, agent, rhs] = gp;
    push(0x303c10, none);
    push(0x303c12, 0x37ed4b);
    value = read(0x303c17, s.fs_base);
    push(0x303c1d, value);
    store(0x303c1e, s.fs_base, stack);
    push(0x303c25, target);
    target = read(0x303c26, 0x48c938);
    value = read(0x303c2c, target);
    push(0x303c2e, agent);
    push(0x303c2f, 0x1a);
    push(0x303c31, 64);
    call(0x303c33, 0x303c36, read(0x303c33, value + 16));
    agent = value;
    store(0x303c38, agent + 4, 64, 2);
    store(0x303c3e, stack + 4, agent);
    target = read(0x303c42, stack + 36);
    push(0x303c46, target);
    target = agent;
    store(0x303c49, stack + 20, 0);
    call(0x303c51, 0x303c56);
    target = read(0x303c56, stack + 8);
    store(0x303c5a, agent, 0x41d01c);
    value = agent;
    agent = pop(0x303c62);
    store(0x303c63, s.fs_base, target);
    stack = flags.plus(stack, 16, 4);
    finish(0x303c6d);
}

template<class State> void Setup<State>::agent() {
    auto &[object, input, unused, saved, stack, frame, lhs, rhs] = gp;
    push(0x2f3620, frame);
    frame = stack;
    stack = flags.logic(stack & ~15u, 4);
    stack = flags.minus(stack, 16, 4);
    object = input;
    input = read(0x2f362b, frame + 8);
    store(0x2f362e, object + 8, input);
    store(0x2f3631, object, 0x41cb58);
    input = flags.logic(0, 4);
    store(0x2f3639, stack + 12, 0x7f7fffff);
    s.xmm[0] = scalar(0x2f3641, stack + 12);
    store(0x2f3647, object + 12, input);
    store(0x2f364a, object + 16, input);
    store(0x2f364d, object + 20, 0x80000000);
    s.xmm[0] = _mm_shuffle_ps(s.xmm[0], s.xmm[0], 0);
    store_vector(0x2f3658, object + 48, s.xmm[0]);
    store_vector(0x2f365c, object + 32, s.xmm[0]);
    stack = frame;
    frame = pop(0x2f3662);
    finish(0x2f3663, 4);
}
} // namespace halo2::native_frame_world_setup
