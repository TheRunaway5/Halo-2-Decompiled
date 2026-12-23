#pragma once

#include "physics/runtime/native_tu15_frame_update_agents.hpp"
#include "physics/runtime/native_tu15_packed_sse.hpp"

namespace halo2::native_frame_callbacks {
struct DeathConstraints : UpdateAgents {
    void validate_axes();
    void initialize_constraint();
    void initialize_bodies();
    void apply_parameters();
    void reset_parameters();
    void describe_solver();
    void notify_detached();
    void reset_storage();
    void initialize_storage();
    void release_constraint();

    __m128 vector(Word pc, Word address) const {
        at(pc);
        return fp::v(s.memory, address);
    }
    void publish(Word pc, Word address) const {
        fp::vw(s.memory, s.observe, at(pc), address, x[0]);
    }
};

// 3233A0 and 325A60. The embedded storage is also initialized independently.
inline void DeathConstraints::reset_storage() {
    gp[0] = gp[1];
    gp[1] = flags.logic(0, 4);
    store(0x3233a4, gp[0], gp[1]);
    store(0x3233a6, gp[0] + 4, gp[1]);
    store(0x3233a9, gp[0] + 8, gp[1]);
    finish(0x3233ac);
}

inline void DeathConstraints::initialize_storage() {
    push(0x325a60, gp[6]);
    gp[6] = gp[1];
    call(0x325a63);
    gp[0] = gp[6];
    gp[6] = pop(0x325a6a);
    finish(0x325a6b);
}

// 31EC50 and 325AA0 delegate the return to their real target. No extra
// return address, local cleanup or cursor re-entry belongs to these edges.
inline void DeathConstraints::release_constraint() {
    child(s, at(0x31ec50), 0x325af0);
}

inline void DeathConstraints::notify_detached() {
    gp[0] = read(0x325aa0, gp[1] + 12);
    if (!test(gp[0])) {
        finish(0x325ab5, 4);
        return;
    }
    gp[2] = read(0x325aa7, gp[0]);
    gp[1] = plus(gp[1], 0xfffffff8);
    save(0x325aac, 4, gp[1]);
    gp[1] = gp[0];
    child(s, 0x325ab2, read(0x325ab2, gp[2] + 4));
}

// 31D420. Seven aligned vectors followed by the original angular limits.
inline void DeathConstraints::reset_parameters() {
    push(0x31d420, gp[6]);
    gp[6] = gp[1];
    call(0x31d423);
    x[0] = _mm_setzero_ps();
    for (Word i = 0; i != 7; ++i) publish(0x31d42b + i * 4, gp[6] + (i + 1) * 16);
    store(0x31d447, gp[6] + 0x80, 0xc0490fdb);
    store(0x31d451, gp[6] + 0x84, 0x40490fdb);
    store(0x31d45b, gp[6] + 0x88, 0);
    gp[0] = gp[6];
    gp[6] = pop(0x31d467);
    finish(0x31d468);
}

// 31D530. Publish the two reference frames in the source order. Callers
// may alias the parameter block and the destination or fault on either
// half of a row. The last vector is read before the virtual table lookup.
inline void DeathConstraints::apply_parameters() {
    auto& source = gp[0];
    auto& owner = gp[1];
    auto& temp = gp[2];
    source = slot(0x31d530, 4);
    for (Word i = 0; i != 3; ++i) {
        temp = read(0x31d534 + 12 * i, source + 0x80 + i * 4);
        store(0x31d53a + 12 * i, owner + 0xc8 + i * 4, temp);
    }
    constexpr Word offsets[]{0x10, 0x30, 0x50, 0x60, 0x20, 0x40};
    for (Word i = 0; i != 6; ++i) {
        x[0] = vector(0x31d558 + i * 8, source + offsets[i]);
        publish(0x31d55c + i * 8, owner + 0x20 + i * 16);
    }
    x[0] = vector(0x31d588, source + 0x70);
    source = read(0x31d58c, owner);
    temp = sp + 4;
    push(0x31d592, temp);
    publish(0x31d593, owner + 0x80);
    store(0x31d59a, owner + 0xd4, 0);
    call(0x31d5a4, read(0x31d5a4, source + 0x1c), 3);
    finish(0x31d5a7, 4);
}

inline void DeathConstraints::describe_solver() {
    gp[0] = slot(0x31d630, 4);
    store(0x31d634, gp[0], 0);
    store(0x31d63a, gp[0] + 8, 0x44);
    store(0x31d641, gp[0] + 4, 0x110);
    store(0x31d648, gp[0] + 12, 7);
    finish(0x31d64f, 4);
}

// 325CE0. Keep the nested FS exception link and construction phase
// visible through both independent body setter calls.
inline void DeathConstraints::initialize_bodies() {
    auto& [value, field, data, saved, stack, frame, owner, parameters] = gp;
    enter_handler(0x325ce0, 0x37ff53);
    push(0x325cf5, field);
    push(0x325cf6, owner);
    owner = field;
    field = 1;
    push(0x325cfe, parameters);
    save(0x325cff, 8, owner);
    store(0x325d03, owner + 6, field, 2);
    value = flags.logic(0, 4);
    save(0x325d09, 20, value);
    store(0x325d0d, owner + 8, 0x41f3f0);
    parameters = slot(0x325d14, 28);
    store(0x325d18, owner, 0x41f410);
    store(0x325d1e, owner + 8, 0x41f400);
    store(0x325d25, owner + 20, value);
    store(0x325d28, owner + 12, value);
    store(0x325d2b, owner + 16, value);
    value = read(0x325d2e, parameters);
    store(0x325d30, sp + 20, field, 1);
    push(0x325d34, value);
    field = owner;
    call(0x325d37);
    field = read(0x325d3c, parameters + 4);
    push(0x325d3f, field);
    field = owner;
    call(0x325d42);
    data = read(0x325d47, parameters + 8);
    field = slot(0x325d4a, 12);
    store(0x325d4e, owner + 24, data);
    parameters = pop(0x325d51);
    value = owner;
    owner = pop(0x325d54);
    store(0x325d55, s.fs_base, field);
    release(16);
    finish(0x325d5f, 4);
}

// 31D660. The body setters, reset state and final parameter callback
// remain ordered. Each child uses the original linked exception context.
inline void DeathConstraints::initialize_constraint() {
    auto& [value, field, data, saved, stack, frame, owner, parameters] = gp;
    enter_handler(0x31d660, 0x37fb08);
    push(0x31d675, field);
    push(0x31d676, owner);
    push(0x31d677, parameters);
    parameters = slot(0x31d678, 28);
    owner = field;
    push(0x31d67e, parameters);
    save(0x31d67f, 12, owner);
    call(0x31d683);
    field = flags.logic(0, 4);
    store(0x31d68a, owner, 0x41e910);
    store(0x31d690, owner + 8, 0x41e79c);
    store(0x31d697, owner + 0x90, field);
    store(0x31d69d, owner + 0x94, field);
    value = owner + 0x90;
    for (Word i = 0; i != 2; ++i) {
        store(0x31d6a9 + 9 * i, value + 8, field);
        store(0x31d6ac + 9 * i, value + 12, field);
        value = plus(value, 8);
    }
    value = plus(value, 8);
    for (Word i = 0; i != 3; ++i) {
        store(0x31d6be + 8 * i, value, field);
        store(0x31d6c0 + 8 * i, value + 4, field);
        value = plus(value, 8);
    }
    save(0x31d6d6, 20, field);
    store(0x31d6da, value, field);
    store(0x31d6dc, value + 4, field);
    push(0x31d6df, parameters);
    field = owner;
    call(0x31d6e2);
    field = slot(0x31d6e7, 12);
    parameters = pop(0x31d6eb);
    value = owner;
    owner = pop(0x31d6ee);
    store(0x31d6ef, s.fs_base, field);
    release(16);
    finish(0x31d6f9, 4);
}

// 31D710. The two orthogonality checks and four unit-length checks each
// spill a single-precision dot product. TU1.5 reloads from that exact stack
// slot and tests the x87 condition bits, including unordered comparisons.
inline void DeathConstraints::validate_axes() {
    auto& result = gp[0];
    auto& owner = gp[1];
    auto& frame = gp[5];
    push(0x31d710, frame);
    frame = sp;
    sp = flags.logic(sp & ~15u, 4);
    reserve(16);
    const auto scalar = [&](Word pc, Word address) {
        return fp::ext(fp::f(read(pc, address)));
    };
    const auto compare = [&](Word pc, Word address, Word mask) {
        s.fp.comparison(scalar(pc, address), 1);
        set_half(0, s.fp.word());
        test((result >> 8) & mask, 1);
        return flags.pf;
    };
    const auto accumulate = [](__m128 a, __m128 b) {
        return _mm_move_ss(a, sse::scalar(sse::add(sse::bits(a), sse::bits(b))));
    };
    struct Axis {
        Word left, right, left_pc, right_pc, address_reg, store_pc, compare_pc;
    };
    constexpr Axis axes[]{
        {0x40, 0x50, 0x31d71d, 0x31d719, 0, 0x31d73e, 0x31d74a},
        {0x80, 0x70, 0x31d75f, 0x31d75b, 2, 0x31d783, 0x31d78f},
        {0x40, 0,    0x31d7a0, 0,        0, 0x31d7c1, 0x31d7d1},
        {0x50, 0,    0x31d7e2, 0,        2, 0x31d803, 0x31d813},
        {0x70, 0,    0x31d820, 0,        0, 0x31d841, 0x31d851},
        {0x30, 0,    0x31d85e, 0,        2, 0x31d87f, 0x31d88f},
    };
    bool valid = true;
    for (const auto& axis : axes) {
        if (axis.right) x[1] = vector(axis.right_pc, owner + axis.right);
        x[0] = vector(axis.left_pc, owner + axis.left);
        x[0] = native_packed_sse::multiply(x[0], axis.right ? x[1] : x[0]);
        x[1] = accumulate(native_packed_sse::broadcast<1>(x[0]), x[0]);
        x[2] = accumulate(native_packed_sse::broadcast<2>(x[0]), x[1]);
        gp[axis.address_reg] = sp + 12;
        save(axis.store_pc, 12, sse::bits(x[2]));
        s.fp.push(scalar(axis.store_pc + 4, sp + 12));
        if (axis.right) s.fp.st(0) = std::fabs(s.fp.st(0));
        else s.fp.st(0) = fp::sub(s.fp.st(0), scalar(axis.store_pc + 8, 0x46a0d0));
        s.fp.st(0) = std::fabs(s.fp.st(0));
        if (compare(axis.compare_pc, 0x41c3bc, 5)) {
            valid = false;
            break;
        }
    }
    if (valid) {
        s.fp.push(scalar(0x31d8a8, owner + 0xc8));
        bool difference = compare(0x31d8ae, 0x46a0e8, 0x41);
        if (!difference) {
            s.fp.push(scalar(0x31d8bb, owner + 0xcc));
            difference = compare(0x31d8c1, 0x46a0e8, 0x41);
        }
        if (difference) {
            s.fp.push(scalar(0x31d8de, owner + 0xcc));
            s.fp.st(0) = fp::sub(s.fp.st(0), scalar(0x31d8e4, owner + 0xc8));
        } else {
            s.fp.push(scalar(0x31d8ce, owner + 0xc8));
            s.fp.st(0) = std::fabs(s.fp.st(0));
            s.fp.st(0) = fp::add(s.fp.st(0), scalar(0x31d8d6, owner + 0xcc));
        }
        compare(0x31d8ea, 0x41c4c8, 0x41);
        result = read(0x31d8f5, frame + 8);
        valid = !flags.zf;
    } else {
        result = read(0x31d89c, frame + 8);
    }
    store(valid ? 0x31d8fa : 0x31d89f, result, valid, 1);
    sp = frame;
    frame = pop(valid ? 0x31d8ff : 0x31d8a4);
    finish(valid ? 0x31d900 : 0x31d8a5, 4);
}
} // namespace halo2::native_frame_callbacks
