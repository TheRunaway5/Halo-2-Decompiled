#pragma once

#include "physics/runtime/native_tu15_frame_callbacks.hpp"
#include "halo2/detail/native_tu15_cache_reference_range.hpp"

namespace halo2::native_frame_callbacks {
struct Scene : Boundary<fp::WorldState> {
    void static_reference();
    void transform();
    void effect();
    void activate();
    void notify();
    template<auto Spill> void step();
};

// 283450. Preserve the prepared cache owner's optional relocated base.
// The original range check compares signed words and has three exits.
inline void Scene::static_reference() {
    namespace cache = native_tu15_cache_reference_range;
    auto& value = gp[0];
    auto& extent = gp[1];
    auto& upper = gp[2];
    auto& identity = gp[6];
    const auto result = [&](Word pc) {
        extent = flags.logic(0, 4);
        set_byte(1, equal(value, identity));
        set_byte(0, Byte(extent));
        identity = pop(pc);
        finish(pc + 1);
    };
    push(0x283450, identity);
    identity = slot(0x283451, 8);
    equal(identity, cache::original_base);
    if (less()) {
        value = cache::original_base;
        result(0x28346b);
        return;
    }
    set_byte(0, byte(0x28346d, 0x556588));
    extent = read(0x283472, 0x5565ac);
    const auto first = cache::base(s.memory, Byte(value) != 0, extent);
    set_byte(2, Byte(value));
    set_byte(2, flags.minus(0, Byte(upper), 1));
    upper = flags.borrow(upper, upper, 4);
    upper = flags.logic(upper & extent, 4);
    upper = plus(upper, first);
    equal(identity, upper);
    if (!positive() && cache::at_or_after_prepared_base(identity, first)) {
        value = identity;
        result(0x2834ab);
    } else {
        set_byte(0, flags.minus(0, Byte(value), 1));
        value = flags.borrow(value, value, 4);
        value = flags.logic(value & extent, 4);
        value = plus(value, first);
        result(0x28349e);
    }
}

// 2E4650. Save the left transform in the aligned caller frame. This
// scene owner accepts unaligned source addresses. Preserve vector faults
// and both 64-bit observed stores per row.
inline void Scene::transform() {
    const auto load = [&](Word pc, Word ptr) {
        at(pc);
        x[0] = fp::v(s.memory, ptr);
    };
    const auto write = [&](Word pc, Word ptr) {
        fp::vw(s.memory, s.observe, at(pc), ptr, x[0]);
    };
    push(0x2e4650, gp[5]);
    gp[5] = sp;
    sp = flags.logic(sp & ~15u, 4);
    reserve(0x40);
    load(0x2e4659, gp[1]);
    gp[0] = read(0x2e465c, gp[5] + 8);
    write(0x2e465f, sp);
    load(0x2e4663, gp[1] + 16);
    write(0x2e4667, sp + 16);
    load(0x2e466c, gp[1] + 32);
    push(0x2e4670, gp[0]);
    gp[2] = sp + 4;
    write(0x2e4675, sp + 0x24);
    load(0x2e467a, gp[1] + 48);
    push(0x2e467e, gp[2]);
    write(0x2e467f, sp + 0x38);
    call(0x2e4684);
    sp = gp[5];
    gp[5] = pop(0x2e468b);
    finish(0x2e468c, 4);
}

// 10CA30. The device can carry an effect or a sound. The corresponding
// services receive different argument counts and different register data.
inline void Scene::effect() {
    auto& [value, field, owner, tag_id, stack, frame, table, temp] = gp;
    reserve(12);
    push(0x10ca33, tag_id);
    tag_id = value;
    if (!equal(tag_id, none)) {
        field = read(0x10ca3f, objects);
        field = read(0x10ca45, field + 0x44);
        value = index(owner) * 3;
        value = read(0x10ca52, field + value * 4 + 8);
        field = read(0x10ca56, value + 0xc8);
        save(0x10ca5c, 8, field);
        field = read(0x10ca60, value + 0xc4);
        save(0x10ca66, 4, field);
        set_half(1, half(0x10ca6a, value + 0xc2));
        store(0x10ca71, sp + 12, Half(field), 2);
        field = signed_half(tag_id);
        push(0x10ca79, table);
        table = read(0x10ca7a, definitions);
        field = flags.shift(field, 4, 4);
        field = read(0x10ca83, field + table);
        equal(field, 0x65666665);
        table = pop(0x10ca8c);
        if (flags.zf) {
            field = read(0x10cab4, value + 0x134);
            x[0] = sse::scalar(read(0x10caba, value + 0x140));
            push(0x10cac2, 0);
            push(0x10cac4, 0);
            push(0x10cac6, field);
            push(0x10cac7, tag_id);
            tag_id = sp + 0x14;
            call(0x10cacc);
        } else if (equal(field, 0x736e6421)) {
            value = read(0x10ca97, 0x474d08);
            field = read(0x10ca9c, 0x474ce8);
            push(0x10caa2, 0x3f800000);
            push(0x10caa7, none);
            push(0x10caa9, owner);
            call(0x10caaa);
            tag_id = pop(0x10caaf);
            release(12);
            finish(0x10cab3);
            return;
        }
    }
    tag_id = pop(0x10cad1);
    release(12);
    finish(0x10cad5);
}

// 316D40. Swap-remove the island from the inactive array, patch the
// moved island's slot, then publish activation before calling listeners.
inline void Scene::activate() {
    auto& [value, field, data, array, stack, base, island, world] = gp;
    push(0x316d40, array);
    push(0x316d41, island);
    push(0x316d42, world);
    world = field;
    value = read(0x316d45, world + 16);
    field = read(0x316d48, world + 12);
    array = world + 8;
    value = flags.logic(value & 0x7fffffff, 4);
    if (equal(field, value)) {
        push(0x316d57, 4);
        push(0x316d59, array);
        call(0x316d5a);
        release(8);
    }
    field = read(0x316d62, array + 4);
    data = read(0x316d65, array);
    island = slot(0x316d67, 16);
    store(0x316d6b, data + field * 4, island);
    store(0x316d6e, array + 4, increment(read(0x316d6e, array + 4)));
    value = read(0x316d71, world + 0x14);
    field = read(0x316d74, world + 0x18);
    field = read(0x316d77, value + field * 4 - 4);
    data = read(0x316d7b, island + 0x24);
    store(0x316d7e, value + data * 4, field);
    data = read(0x316d81, world + 0x14);
    value = read(0x316d84, island + 0x24);
    field = read(0x316d87, data + value * 4);
    store(0x316d8a, field + 0x24, value);
    store(0x316d8d, world + 0x18, flags.increment(read(0x316d8d, world + 0x18), 4, true));
    data = read(0x316d90, world + 12);
    data = flags.increment(data, 4, true);
    store(0x316d94, island + 0x24, data);
    store(0x316d97, island + 0x29, 1, 1);
    array = flags.logic(0, 4);
    push(0x316d9d, island);
    push(0x316d9e, world);
    store(0x316d9f, island + 0x34, array);
    store(0x316da2, island + 0x38, array);
    call(0x316da5);
    release(8);
    world = pop(0x316dad);
    store(0x316dae, island + 0x30, Byte(array), 1);
    island = pop(0x316db1);
    array = pop(0x316db2);
    finish(0x316db3, 4);
}

// 322660. Dispatch in reverse registration order. Each callback may
// invalidate itself or change another listener's slot. Only compact the
// list after the walk, then perform the corresponding walk per member.
inline void Scene::notify() {
    auto& [value, field, index, member, stack, island, owner, listener] = gp;
    const auto previous = [&](Word n) { return flags.increment(n, 4, true); };
    push(0x322660, member);
    push(0x322661, island);
    island = slot(0x322662, 16);
    push(0x322666, owner);
    owner = slot(0x322667, 16);
    push(0x32266b, listener);
    listener = previous(read(0x32266c, owner + 0x7c));
    while (!flags.sf) {
        value = read(0x322672, owner + 0x78);
        field = read(0x322675, value + listener * 4);
        if (test(field)) {
            index = read(0x32267c, field);
            push(0x32267e, island);
            call(0x32267f, read(0x32267f, index + 4), 3);
        }
        listener = previous(listener);
    }
    index = previous(read(0x322685, owner + 0x7c));
    while (!flags.sf) {
        value = read(0x322690, owner + 0x78);
        if (equal(read(0x322693, value + index * 4), 0)) {
            member = previous(read(0x322699, owner + 0x7c));
            field = member;
            equal(index, field);
            store(0x3226a1, owner + 0x7c, member);
            value = index;
            while (less()) {
                field = read(0x3226b0, owner + 0x78);
                listener = read(0x3226b3, field + value * 4 + 4);
                field += value * 4;
                store(0x3226ba, field, listener);
                field = read(0x3226bc, owner + 0x7c);
                value = increment(value);
                equal(value, field);
            }
        }
        index = previous(index);
    }
    value = read(0x3226c7, island + 0x40);
    member = flags.logic(0, 4);
    test(value);
    if (positive()) do {
        index = read(0x3226d0, island + 0x3c);
        owner = read(0x3226d3, index + member * 4);
        listener = read(0x3226d6, owner + 0x74);
        owner = plus(owner, 0x70);
        listener = previous(listener);
        while (!flags.sf) {
            value = read(0x3226e0, owner);
            field = read(0x3226e2, value + listener * 4);
            if (test(field)) {
                value = read(0x3226e9, island + 0x3c);
                value = read(0x3226ec, value + member * 4);
                index = read(0x3226ef, field);
                push(0x3226f1, value);
                call(0x3226f2, read(0x3226f2, index + 8), 3);
            }
            listener = previous(listener);
        }
        index = previous(read(0x3226f8, owner + 4));
        while (!flags.sf) {
            field = read(0x322700, owner);
            if (equal(read(0x322702, field + index * 4), 0)) {
                value = previous(read(0x322708, owner + 4));
                field = value;
                equal(index, field);
                store(0x322710, owner + 4, value);
                value = index;
                while (less()) {
                    field = read(0x322717, owner);
                    listener = read(0x322719, field + value * 4 + 4);
                    field += value * 4;
                    store(0x322720, field, listener);
                    field = read(0x322722, owner + 4);
                    value = increment(value);
                    equal(value, field);
                }
            }
            index = previous(index);
        }
        value = read(0x32272d, island + 0x40);
        member = increment(member);
        equal(member, value);
    } while (less());
    listener = pop(0x322735);
    owner = pop(0x322736);
    island = pop(0x322737);
    member = pop(0x322738);
    finish(0x322739);
}


// 121890. Advance the device channel. The state owns the x87 C1 rounding
// flag and stack status throughout, even when the last store faults.
// Spill is the same TU1.5 FSTP32 helper used by this translation unit.
template<auto Spill> inline void Scene::step() {
    // Both inputs may be NaNs with distinct payloads. Use the Xbox
    // destination even if a compiler would commute a scalar intrinsic.
    const auto multiply = [](__m128 a, __m128 b) {
        return _mm_move_ss(a, sse::scalar(sse::multiply(sse::bits(a), sse::bits(b))));
    };
    const auto sum = [](__m128 a, __m128 b) {
        return _mm_move_ss(a, sse::scalar(sse::add(sse::bits(a), sse::bits(b))));
    };
    const auto local = [&](Word pc, Word off) { return sse::scalar(slot(pc, off)); };
    const auto record = [&](Word pc, Word off, __m128 lane) { save(pc, off, sse::bits(lane)); };
    const auto greater = [&](auto a, auto b) {
        flags.scalar_compare(a, b, false);
        return !flags.cf && !flags.zf;
    };
    auto& ext = s.fp;
    auto& speed = gp[6];
    auto& position = gp[7];
    const auto clear_round = [&] { ext.status &= ~0x200u; };
    const auto push_float = [&](Word pc, Word off) {
        ext.push(fp::ext(fp::f(slot(pc, off))));
        clear_round();
    };
    const auto drop = [&](Word pc) {
        at(pc);
        ext.st(0);
        clear_round();
        ext.pop();
    };
    const auto extended = [&](Word pc, Word off) { return fp::ext(fp::f(slot(pc, off))); };
    const auto result = [&](Word pc, Word end) {
        store(pc, speed, sse::bits(x[1]));
        store(pc + 4, position, sse::bits(x[0]));
        set_byte(0, Byte(gp[1]));
        release(12);
        finish(end, 20);
    };
    reserve(12);
    x[0] = sse::scalar(read(0x121893, speed));
    x[6] = sse::scalar(read(0x121897, position));
    x[7] = _mm_setzero_ps();
    record(0x12189e, 0, x[0]);
    x[0] = x[5];
    x[0] = multiply(x[0], x[5]);
    record(0x1218aa, 8, x[0]);
    x[0] = local(0x1218b0, 16);
    x[2] = x[0];
    set_byte(1, flags.logic(0, 1));
    test(Byte(gp[2]), 1);
    x[2] = _mm_sub_ss(x[2], x[6]);
    record(0x1218c1, 16, x[2]);
    if (!flags.zf) {
        x[1] = local(0x1218c9, 0x20);
        x[1] = _mm_sub_ss(x[1], local(0x1218cf, 0x1c));
        x[1] = multiply(x[1], sse::scalar(read(0x1218d5, 0x46a0cc)));
        if (greater(x[2], x[1])) {
            x[1] = multiply(x[1], sse::scalar(read(0x1218e2, 0x46a11c)));
            x[2] = _mm_sub_ss(x[2], x[1]);
            record(0x12190b, 16, x[2]);
        } else {
            x[3] = x[7];
            x[3] = _mm_sub_ss(x[3], x[1]);
            if (greater(x[3], x[2])) {
                x[1] = multiply(x[1], sse::scalar(read(0x1218fc, 0x46a11c)));
                x[1] = sum(x[1], x[2]);
                x[2] = x[1];
                record(0x12190b, 16, x[2]);
            }
        }
    }
    x[3] = local(0x121911, 0x14);
    x[1] = x[3];
    x[1] = multiply(x[1], x[3]);
    x[1] = multiply(x[1], local(0x12191e, 0x18));
    x[4] = x[3];
    x[4] = multiply(x[4], x[5]);
    const bool longer = greater(x[1], x[4]);
    record(0x12192e, 4, x[4]);
    if (!longer) record(0x121936, 4, x[1]);
    push_float(0x12193c, 0);
    ext.st(0) = fp::mul(ext.st(0), extended(0x12193f, 0x14));
    ext.st(0) = fp::sub(extended(0x121943, 16), ext.st(0));
    ext.st(0) = std::fabs(ext.st(0));
    clear_round();
    push_float(0x121949, 4);
    at(0x12194d);
    s.compare_and_pop(ext.st(1));
    drop(0x12194f);
    if (!flags.cf) {
        x[2] = local(0x121953, 0x1c);
        greater(x[2], x[0]);
        x[1] = x[7];
        if (!flags.cf && !flags.zf) x[0] = x[2];
        else {
            x[2] = local(0x121961, 0x20);
            if (greater(x[0], x[2])) x[0] = x[2];
        }
        set_byte(1, 1);
        result(0x121971, 0x12197e);
        return;
    }
    push_float(0x121981, 16);
    ext.st(0) = std::fabs(ext.st(0));
    clear_round();
    ext.st(0) = fp::mul(ext.st(0), extended(0x121987, 0x18));
    ext.st(0) = fp::add(ext.st(0), ext.st(0));
    push_float(0x12198d, 8);
    at(0x121991);
    ext.push(ext.st(1));
    clear_round();
    at(0x121993);
    s.compare_and_pop(ext.st(1));
    drop(0x121995);
    if (flags.cf) {
        at(0x1219a3);
        ext.st(0) = fp::root(ext.st(0));
        at(0x1219a5);
        save(0x1219a5, 16, Spill(ext.st(0), ext.status));
        ext.pop();
    } else {
        drop(0x121999);
        record(0x12199b, 16, x[5]);
    }
    if (greater(x[7], x[2])) {
        x[0] = x[7];
        x[0] = _mm_sub_ss(x[0], local(0x1219b1, 16));
        record(0x1219b7, 16, x[0]);
    }
    push_float(0x1219bd, 16);
    ext.st(0) = fp::sub(ext.st(0), extended(0x1219c1, 0));
    ext.st(0) = fp::divide(ext.st(0), extended(0x1219c4, 0x14));
    at(0x1219c8);
    save(0x1219c8, 0x14, Spill(ext.st(0), ext.status));
    ext.st(0) = std::fabs(ext.st(0));
    clear_round();
    x[0] = local(0x1219ce, 0x14);
    push_float(0x1219d4, 0x18);
    std::swap(ext.st(0), ext.st(1));
    clear_round();
    at(0x1219da);
    s.compare_and_pop(ext.st(1));
    drop(0x1219dc);
    if (!flags.cf && !flags.zf) {
        flags.scalar_compare(x[0], x[7], true);
        s.set(0, flags.bits() | 2, 1, 8);
        test((gp[0] >> 8) & 0x44, 1);
        if (flags.pf) gp[0] = greater(x[7], x[0]) ? none : 1;
        else gp[0] = flags.logic(0, 4);
        x[0] = _mm_cvtsi32_ss(x[0], fp::si(gp[0]));
        x[0] = multiply(x[0], local(0x121a02, 0x18));
    }
    test(Byte(gp[2]), 1);
    x[2] = local(0x121a0a, 0x1c);
    x[0] = multiply(x[0], x[3]);
    x[1] = x[0];
    x[0] = multiply(x[0], sse::scalar(read(0x121a17, 0x46a0cc)));
    x[1] = sum(x[1], local(0x121a1f, 0));
    x[0] = sum(x[0], x[1]);
    x[0] = multiply(x[0], x[3]);
    x[0] = sum(x[0], x[6]);
    if (!flags.zf) {
        if (greater(x[2], x[0])) {
            x[3] = local(0x121a37, 0x20);
            x[3] = _mm_sub_ss(x[3], x[2]);
            x[3] = sum(x[3], x[0]);
            x[0] = x[3];
        } else if (greater(x[0], local(0x121a4a, 0x20))) {
            x[3] = local(0x121a51, 0x20);
            x[3] = _mm_sub_ss(x[3], x[2]);
            x[0] = _mm_sub_ss(x[0], x[3]);
        }
    }
    if (greater(x[2], x[0])) x[0] = x[2];
    else {
        x[2] = local(0x121a64, 0x20);
        if (greater(x[0], x[2])) x[0] = x[2];
    }
    result(0x121a72, 0x121a7f);
}
} // namespace halo2::native_frame_callbacks
