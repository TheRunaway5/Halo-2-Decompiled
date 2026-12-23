#pragma once

#include "physics/runtime/native_tu15_frame_callbacks.hpp"
#include "physics/runtime/native_tu15_packed_sse.hpp"

namespace halo2::native_frame_callbacks {
struct UpdateTransform : Boundary<fp::WorldState> {
    void invert();
    void accumulate();
    void multiply();
    void transpose_multiply();
    void transform_tensor();

    __m128 vector(Word pc, Word ptr) const {
        at(pc);
        return fp::v(s.memory, ptr);
    }
    void publish(Word pc, Word ptr, __m128 row) const {
        fp::vw(s.memory, s.observe, at(pc), ptr, row);
    }
    void align() const { sp = flags.logic(sp & ~15u, 4); }

    // Columns two and one have been read at this point. The last load is
    // deliberately late, after computing those two products.
    void rotate(Word pc, Word matrix) const {
        namespace lanes = native_packed_sse;
        x[1] = lanes::broadcast<2>(x[0]);
        x[2] = lanes::multiply(x[2], x[1]);
        x[1] = lanes::broadcast<1>(x[0]);
        x[3] = lanes::multiply(x[3], x[1]);
        x[1] = lanes::broadcast<0>(x[0]);
        x[0] = vector(pc, matrix);
        x[0] = lanes::multiply(x[0], x[1]);
        x[0] = lanes::add(x[0], x[3]);
        x[0] = lanes::add(x[0], x[2]);
    }
};

// 2E4470. The registered child transposes the rotation. Apply it to the
// negated translation, keeping the fourth lane and the ordered half stores.
inline void UpdateTransform::invert() {
    auto& base = gp[5];
    auto& target = gp[6];
    auto& source = gp[7];
    push(0x2e4470, base);
    base = sp;
    align();
    reserve(8);
    push(0x2e4479, target);
    push(0x2e447a, source);
    source = read(0x2e447b, base + 8);
    push(0x2e447e, source);
    target = gp[1];
    call(0x2e4481);
    x[1] = vector(0x2e4486, 0x461960);
    x[0] = vector(0x2e448d, source + 48);
    x[2] = vector(0x2e4491, target + 32);
    x[3] = vector(0x2e4495, target + 16);
    x[0] = _mm_xor_ps(x[0], x[1]);
    rotate(0x2e44b7, target);
    source = pop(0x2e44c3);
    publish(0x2e44c4, target + 48, x[0]);
    target = pop(0x2e44c8);
    sp = base;
    base = pop(0x2e44cb);
    finish(0x2e44cc, 4);
}

// 2E4900. Read, add and publish one column at a time, including when the
// arguments overlap. Stack alignment is visible on the final write.
inline void UpdateTransform::accumulate() {
    auto& base = gp[5];
    push(0x2e4900, base);
    base = sp;
    gp[0] = read(0x2e4903, base + 8);
    const auto add = [&](Word offset, Word left, Word right) {
        x[0] = vector(left, gp[0] + offset);
        x[1] = vector(right, gp[1] + offset);
        x[1] = native_packed_sse::add(x[1], x[0]);
    };
    add(0, 0x2e4906, 0x2e4909);
    publish(0x2e490f, gp[1], x[1]);
    add(16, 0x2e4912, 0x2e4916);
    publish(0x2e491d, gp[1] + 16, x[1]);
    add(32, 0x2e4921, 0x2e4925);
    align();
    publish(0x2e492f, gp[1] + 32, x[1]);
    sp = base;
    base = pop(0x2e4935);
    finish(0x2e4936, 4);
}

// 2E4940. Left times right, with an independently visible column store
// before advancing either source or destination.
inline void UpdateTransform::multiply() {
    auto& [right, destination, left, saved, stack, base, count, temp] = gp;
    push(0x2e4940, base);
    base = sp;
    align();
    reserve(12);
    right = read(0x2e4949, base + 12);
    left = read(0x2e494c, base + 8);
    push(0x2e494f, count);
    destination = flags.minus(destination, right, 4);
    count = 3;
    do {
        x[0] = vector(0x2e4960, right);
        x[2] = vector(0x2e4963, left + 32);
        x[3] = vector(0x2e4967, left + 16);
        rotate(0x2e4986, left);
        publish(0x2e4992, destination + right, x[0]);
        right = plus(right, 16);
        count = flags.increment(count, 4, true);
    } while (!flags.zf);
    count = pop(0x2e499c);
    sp = base;
    base = pop(0x2e499f);
    finish(0x2e49a0, 8);
}

// 2E49B0. Transpose the right operand in the aligned local matrix. The
// three exchanges use the original x87 widening and binary32 store, with
// each pop after the observed store. Padding lanes stay in their columns.
inline void UpdateTransform::transpose_multiply() {
    auto& value = gp[0];
    auto& data = gp[2];
    auto& base = gp[5];
    const auto widen = [&](Word pc, Word offset) { s.fp.push(fp::ext(fp::f(slot(pc, offset)))); };
    const auto spill = [&](Word pc, Word offset) {
        at(pc);
        save(pc, offset, fp::u(fp::spill(s.fp.st(0))));
        s.fp.pop();
    };
    push(0x2e49b0, base);
    base = sp;
    align();
    reserve(48);
    value = read(0x2e49b9, base + 12);
    x[0] = vector(0x2e49bc, value);
    publish(0x2e49bf, sp, x[0]);
    x[0] = vector(0x2e49c3, value + 16);
    data = slot(0x2e49c7, 8);
    publish(0x2e49cb, sp + 16, x[0]);
    widen(0x2e49d0, 16);
    x[0] = vector(0x2e49d4, value + 32);
    value = slot(0x2e49d8, 4);
    spill(0x2e49dc, 4);
    publish(0x2e49e0, sp + 32, x[0]);
    widen(0x2e49e5, 32);
    save(0x2e49e9, 16, value);
    spill(0x2e49ed, 8);
    value = slot(0x2e49f1, 24);
    widen(0x2e49f5, 36);
    save(0x2e49f9, 32, data);
    spill(0x2e49fd, 24);
    data = sp;
    save(0x2e4a04, 36, value);
    value = read(0x2e4a08, base + 8);
    push(0x2e4a0b, data);
    push(0x2e4a0c, value);
    call(0x2e4a0d);
    sp = base;
    base = pop(0x2e4a14);
    finish(0x2e4a15, 8);
}

// 2E4A20. Two matrix products around the current tensor. Each call can
// independently acquire a trace, fail or publish a partially written row.
inline void UpdateTransform::transform_tensor() {
    auto& base = gp[5];
    auto& tensor = gp[6];
    auto& rotation = gp[7];
    push(0x2e4a20, base);
    base = sp;
    align();
    reserve(56);
    push(0x2e4a29, tensor);
    push(0x2e4a2a, rotation);
    rotation = read(0x2e4a2b, base + 8);
    tensor = gp[1];
    push(0x2e4a30, rotation);
    push(0x2e4a31, tensor);
    gp[1] = sp + 24;
    call(0x2e4a36);
    gp[0] = sp + 16;
    push(0x2e4a3f, gp[0]);
    push(0x2e4a40, rotation);
    gp[1] = tensor;
    call(0x2e4a43);
    rotation = pop(0x2e4a48);
    tensor = pop(0x2e4a49);
    sp = base;
    base = pop(0x2e4a4c);
    finish(0x2e4a4d, 4);
}
} // namespace halo2::native_frame_callbacks
