#pragma once

#include "physics/runtime/native_tu15_frame_callbacks.hpp"

namespace halo2::native_frame_callbacks {
struct UpdateMass : Boundary<fp::WorldState> {
    void move_center();
    void set_mass();
    void set_inverse_mass();
    void invert_inertia();

    void reciprocal(Word push_pc, Word divisor_pc, Word address) {
        s.fp.push(fp::ext(fp::f(read(push_pc, 0x46a0d0))));
        s.fp.st(0) = fp::divide(s.fp.st(0), fp::ext(fp::f(read(divisor_pc, address))));
    }
    void publish(Word pc, Word address) {
        at(pc);
        store(pc, address, fp::u(fp::spill(s.fp.st(0))));
        s.fp.pop();
    }
};

// 3238B0. Preserve the center vector's fourth lane across both the
// incoming vector copy and the registered transform update.
inline void UpdateMass::move_center() {
    auto& value = gp[0];
    auto& field = gp[1];
    auto& data = gp[2];
    auto& body = gp[6];
    push(0x3238b0, body);
    body = field;
    s.fp.push(fp::ext(fp::f(read(0x3238b3, body + 0x6c))));
    field = slot(0x3238b6, 8);
    s.fp.st(0) = fp::add(s.fp.st(0), fp::ext(fp::f(read(0x3238ba, 0x41bf00))));
    value = body + 32;
    push(0x3238c3, value);
    publish(0x3238c4, body + 0x6c);
    at(0x3238c7);
    x[0] = fp::v(s.memory, field);
    s.fp.push(fp::ext(fp::f(read(0x3238ca, body + 0x2c))));
    data = read(0x3238cd, body + 0x7c);
    fp::vw(s.memory, s.observe, at(0x3238d0), value, x[0]);
    publish(0x3238d3, body + 0x2c);
    value = body + 0x80;
    push(0x3238dc, value);
    field = body + 0x70;
    save(0x3238e0, 16, data);
    call(0x3238e4);
    field = slot(0x3238e9, 8);
    store(0x3238ed, body + 0x7c, field);
    body = pop(0x3238f0);
    finish(0x3238f1, 4);
}

// 324BC0. The virtual method receives the binary32 reciprocal even for
// zeros and non-finite values. Its own stack cleanup precedes the return.
inline void UpdateMass::set_mass() {
    s.fp.push(fp::ext(fp::f(read(0x324bc0, 0x46a0d0))));
    gp[0] = read(0x324bc6, gp[1]);
    s.fp.st(0) = fp::divide(s.fp.st(0), fp::ext(fp::f(slot(0x324bc8, 4))));
    push(0x324bcc, gp[1]);
    publish(0x324bcd, sp);
    call(0x324bd0, read(0x324bd0, gp[0] + 32), 3);
    finish(0x324bd3, 4);
}

inline void UpdateMass::set_inverse_mass() {
    gp[0] = slot(0x324d90, 4);
    gp[2] = gp[0];
    store(0x324d96, gp[1] + 0x2c, gp[0]);
    store(0x324d99, gp[1] + 0xec, gp[2]);
    finish(0x324d9f, 4);
}

// 324F00. Keep the diagonal load sequence Y,Z,X, then store X,Y,Z
// and preserve the previous inverse mass in the fourth lane.
inline void UpdateMass::invert_inertia() {
    gp[0] = slot(0x324f00, 4);
    reciprocal(0x324f04, 0x324f0a, gp[0] + 20);
    gp[2] = read(0x324f0d, gp[1] + 0xec);
    save(0x324f13, 4, gp[2]);
    reciprocal(0x324f17, 0x324f1d, gp[0] + 40);
    reciprocal(0x324f20, 0x324f26, gp[0]);
    gp[0] = gp[2];
    publish(0x324f2a, gp[1] + 0xe0);
    std::swap(s.fp.st(0), s.fp.st(1));
    publish(0x324f32, gp[1] + 0xe4);
    publish(0x324f38, gp[1] + 0xe8);
    store(0x324f3e, gp[1] + 0xec, gp[0]);
    finish(0x324f44, 4);
}
} // namespace halo2::native_frame_callbacks
