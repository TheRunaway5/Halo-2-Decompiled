#pragma once

#include "physics/runtime/native_tu15_frame_callbacks.hpp"

namespace halo2::native_frame_callbacks {
struct UpdateContact : Boundary<fp::WorldState> {
    void surface_shape();
    void descriptor_contact();
    void object_contact();

    // Contact effects hold three independent vectors. TU1.5 fetches one
    // lane only after the preceding store, including for aliased records.
    struct Effect {
        static constexpr Word component = 0x24;
        static constexpr Word direction = 0x50, first = 0x5c, second = 0x68;
    };
};

// 1F6790 is the no-instance version of the collision surface request.
// The child owns the five arguments. The caller owns the saved EDI.
inline void UpdateContact::surface_shape() {
    auto& shape = gp[0];
    auto& buffer = gp[1];
    auto& argument = gp[2];
    shape = buffer;
    buffer = slot(0x1f6792, 8);
    if (!test(buffer)) {
        shape = flags.logic(0, 4);
        finish(0x1f67b9, 8);
        return;
    }
    argument = slot(0x1f679a, 4);
    push(0x1f679e, gp[7]);
    push(0x1f679f, 0);
    push(0x1f67a1, argument);
    argument = read(0x1f67a2, shape + 0x30);
    shape = read(0x1f67a5, shape + 0xc);
    push(0x1f67a8, argument);
    push(0x1f67a9, 0);
    push(0x1f67ab, shape);
    gp[7] = flags.logic(0, 4);
    call(0x1f67ae, 0x1f5fe0);
    gp[7] = pop(0x1f67b3);
    finish(0x1f67b4, 8);
}

// 230E40 installs the explicit contact descriptor supplied by 20FBB0.
inline void UpdateContact::descriptor_contact() {
    const Word effect = gp[0];
    auto& direction = gp[1];
    auto& descriptor = gp[2];
    auto& lane = gp[3];
    auto& source = gp[6];
    auto& destination = gp[7];
    x[0] = _mm_setzero_ps();
    push(0x230e43, lane);
    push(0x230e44, source);
    source = descriptor + 0x28;
    lane = read(0x230e48, source);
    push(0x230e4a, destination);
    destination = effect + Effect::first;
    store(0x230e4e, destination, lane);
    lane = read(0x230e50, source + 4);
    store(0x230e53, destination + 4, lane);
    source = read(0x230e56, source + 8);
    store(0x230e59, destination + 8, source);

    descriptor = plus(descriptor, 0x1c);
    destination = read(0x230e5f, descriptor);
    source = effect + Effect::second;
    store(0x230e64, source, destination);
    destination = read(0x230e66, descriptor + 4);
    store(0x230e69, source + 4, destination);
    descriptor = read(0x230e6c, descriptor + 8);
    store(0x230e6f, source + 8, descriptor);
    store(0x230e72, effect + 0x40, 0);
    x[0] = _mm_set_ss(fp::f(slot(0x230e77, 16)));
    store(0x230e7d, effect + 0x44, fp::u(_mm_cvtss_f32(x[0])));

    source = read(0x230e82, direction);
    descriptor = effect + Effect::direction;
    store(0x230e87, descriptor, source);
    source = read(0x230e89, direction + 4);
    store(0x230e8c, descriptor + 4, source);
    direction = read(0x230e8f, direction + 8);
    destination = pop(0x230e92);
    store(0x230e93, descriptor + 8, direction);
    set_byte(2, byte(0x230e96, sp + 16));
    source = pop(0x230e9a);
    store(0x230e9b, effect + 0xf, Byte(descriptor), 1);
    lane = pop(0x230e9e);
    finish(0x230e9f, 8);
}

// 230EB0 refreshes a contact from its component's current object. Both
// children retain the live ABI and may change the source or destination.
inline void UpdateContact::object_contact() {
    auto& value = gp[0];
    auto& field = gp[1];
    auto& source = gp[2];
    auto& object = gp[3];
    auto& direction = gp[6];
    auto& effect = gp[7];
    value = read(0x230eb0, effect + Effect::component);
    field = read(0x230eb3, components);
    value = index(value);
    push(0x230ebe, object);
    push(0x230ebf, direction);
    direction = read(0x230ec0, field + 0x44);
    value = flags.shift(value * 5, 5, 4);
    field = read(0x230ec9, value + direction + 8);
    value = plus(value, direction);
    field = index(field);
    source = field * 3;
    field = read(0x230ed8, objects);
    field = read(0x230ede, field + 0x44);
    object = read(0x230ee1, field + source * 4 + 8);

    source = object + 0x7c;
    direction = read(0x230ee8, source);
    field = effect + Effect::first;
    store(0x230eed, field, direction);
    direction = read(0x230eef, source + 4);
    store(0x230ef2, field + 4, direction);
    source = read(0x230ef5, source + 8);
    store(0x230ef8, field + 8, source);
    value = read(0x230efb, value + 8);
    direction = effect + Effect::second;
    call(0x230f01, 0xbbe00);
    x[0] = _mm_setzero_ps();
    store(0x230f09, effect + 0x40, 0);
    store(0x230f0e, effect + 0x44, 0);

    direction = effect + Effect::direction;
    value = object + 0x88;
    source = read(0x230f1c, value);
    field = direction;
    store(0x230f20, field, source);
    source = read(0x230f22, value + 4);
    store(0x230f25, field + 4, source);
    value = read(0x230f28, value + 8);
    store(0x230f2b, field + 8, value);
    value = direction;
    call(0x230f30, 0x30bd0);
    // LAHF / TEST AH,44h / JP. Only ordered equality takes the
    // replacement path. Unordered results keep the normalized vector.
    flags.scalar_compare(x[0], _mm_set_ss(fp::f(read(0x230f35, 0x46a0e8))), true);
    s.set(0, flags.bits() | 2u, 1, 8);
    flags.logic((value >> 8) & 0x44u, 1);
    if (!flags.pf) {
        object = plus(object, 0x70);
        field = read(0x230f45, object);
        store(0x230f47, direction, field);
        source = read(0x230f49, object + 4);
        store(0x230f4c, direction + 4, source);
        value = read(0x230f4f, object + 8);
        store(0x230f52, direction + 8, value);
    }
    direction = pop(0x230f55);
    object = pop(0x230f56);
    finish(0x230f57);
}
} // namespace halo2::native_frame_callbacks
