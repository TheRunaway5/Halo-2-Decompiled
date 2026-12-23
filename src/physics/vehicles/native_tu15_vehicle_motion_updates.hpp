#pragma once

#include "physics/runtime/native_tu15_observed_contact_frame.hpp"
#include "physics/runtime/native_tu15_matrix_leaves.hpp"
#include "physics/vehicles/physics_vehicle_motion_internal.hpp"
#include <cstdlib>

namespace halo2::native_vehicle_motion_updates {
using namespace native_tu15_contact;
using physics_vehicle_motion_detail::MotionState;
enum Register : unsigned { eax, ecx, edx, ebx, esp, ebp, esi, edi };

inline bool admitted(SourcePhysicsContactImage image) {
    static const bool reference = std::getenv("HALO2_REFERENCE_VEHICLE_MOTION_UPDATES") != nullptr;
    return !reference && image == SourcePhysicsContactImage::TitleUpdate15;
}

// The motion provider reports map-pack instruction addresses. Use the
// verified displacement only for observation, never for the stacked return
// address, a global, or a child target in the selected image.
template<Word Delta> struct Motion : Frame<MotionState, Delta> {
    using Base = Frame<MotionState, Delta>;
    using Base::s;
    using Base::gp;
    using Base::at;
    using Base::read;
    using Base::store;
    decltype(MotionState::xmm)& x = s.xmm;

    void enter(Word site, Word bytes) {
        this->push(site, gp[ebp]);
        at(site + 1); gp[ebp] = gp[esp];
        at(site + 3); gp[esp] = s.flags.logic(gp[esp] & ~15u, 4);
        at(site + 6); gp[esp] = s.flags.minus(gp[esp], bytes, 4);
    }
    void leave(Word site, Word bytes = 0) {
        at(site); gp[esp] = gp[ebp];
        this->pop(site + 2, ebp);
        this->finish(site + 3, bytes);
    }
    __m128 scalar(Word site, Word address) { return _mm_set_ss(f(read(site, address))); }
    void write_scalar(Word site, Word address, unsigned index) {
        store(site, address, 4, u(_mm_cvtss_f32(x[index])));
    }
    void load_vector(Word site, Word address) {
        at(site); x[0] = v(s.memory, address);
    }
    void write_vector(Word site, Word address) {
        at(site); vw(s.memory, s.observe, this->pc(site), address, x[0]);
    }
    void pop_scalar(Word site, Word address) {
        at(site);
        w(s.memory, s.observe, this->pc(site), address, 4, u(spill(s.fp.st(0))));
        s.fp.pop();
    }
};

// Complete 3150E0 including the second read after the first store and
// the tail transfer with the replacement argument in the caller's frame.
struct Bounds : Motion<0x3af0> {
    template<class Dispatch> void publish(Dispatch dispatch) {
        gp[edx] = read(0x3150e0, gp[esp] + 4);
        load_vector(0x3150e4, gp[edx]);
        at(0x3150e7); gp[eax] = gp[ecx] + 0x60;
        write_vector(0x3150ea, gp[eax]);
        load_vector(0x3150ed, gp[edx] + 16);
        write_vector(0x3150f1, gp[eax] + 16);
        store(0x3150f5, gp[esp] + 4, 4, gp[eax]);
        at(0x3150f9); dispatch(s, 0x31fb60, pc(0x3150f9), true);
    }
};

// Component +3C exposes two inertia getters. The first keeps three
// extended-precision reciprocals until the individual FSTP instructions.
// The second transports Z as a word, including any NaN payload.
struct Inertia : Motion<0x3b70> {
    void clear(Word a, Word b, Word c) {
        write_vector(a, gp[eax]);
        write_vector(b, gp[eax] + 16);
        write_vector(c, gp[eax] + 32);
    }
    void reciprocal() {
        enter(0x324be0, 16);
        auto& fp = s.fp;
        fp.push(ext(f(read(0x324be9, 0x46a0d0))));
        gp[eax] = read(0x324bef, gp[ebp] + 8);
        fp.st(0) = divide(fp.st(0), ext(f(read(0x324bf2, gp[ecx] + 0xe0))));
        at(0x324bf8); x[0] = _mm_setzero_ps();
        fp.push(ext(f(read(0x324bfb, 0x46a0d0))));
        fp.st(0) = divide(fp.st(0), ext(f(read(0x324c01, gp[ecx] + 0xe4))));
        fp.push(ext(f(read(0x324c07, 0x46a0d0))));
        fp.st(0) = divide(fp.st(0), ext(f(read(0x324c0d, gp[ecx] + 0xe8))));
        clear(0x324c13, 0x324c16, 0x324c1a);
        pop_scalar(0x324c1e, gp[esp] + 12);
        at(0x324c22); std::swap(fp.st(0), fp.st(1));
        pop_scalar(0x324c24, gp[eax]);
        gp[ecx] = read(0x324c26, gp[esp] + 12);
        pop_scalar(0x324c2a, gp[eax] + 0x14);
        store(0x324c2d, gp[eax] + 0x28, 4, gp[ecx]);
        leave(0x324c30, 4);
    }
    void diagonal() {
        enter(0x324c40, 16);
        auto& fp = s.fp;
        gp[eax] = read(0x324c49, gp[ecx] + 0xe8);
        fp.push(ext(f(read(0x324c4f, gp[ecx] + 0xe0))));
        fp.push(ext(f(read(0x324c55, gp[ecx] + 0xe4))));
        store(0x324c5b, gp[esp] + 12, 4, gp[eax]);
        gp[eax] = read(0x324c5f, gp[ebp] + 8);
        at(0x324c62); std::swap(fp.st(0), fp.st(1));
        gp[ecx] = read(0x324c64, gp[esp] + 12);
        at(0x324c68); x[0] = _mm_setzero_ps();
        clear(0x324c6b, 0x324c6e, 0x324c72);
        pop_scalar(0x324c76, gp[eax]);
        pop_scalar(0x324c78, gp[eax] + 0x14);
        store(0x324c7b, gp[eax] + 0x28, 4, gp[ecx]);
        leave(0x324c7e, 4);
    }
};

// Aligned scratch here is the original caller storage. Axis and origin
// loads are interleaved deliberately, since the input and output can alias.
struct Component : Motion<0x48c0> {
    template<class Dispatch> void set_transform(Dispatch dispatch) {
        enter(0x1d7d70, 0x50);
        gp[ecx] = read(0x1d7d79, gp[ecx] + 0x98);
        at(0x1d7d7f); flags.logic(gp[ecx], 4);
        at(0x1d7d81);
        if (!flags.zf) {
            x[1] = scalar(0x1d7d87, gp[eax] + 16);
            x[0] = scalar(0x1d7d8c, gp[eax] + 4);
            for (Word i = 0; i < 5; ++i) {
                write_scalar(0x1d7d91 + i * 11, gp[esp] + 32 + (i / 3) * 16 + (i % 3) * 4, 1);
                x[1] = scalar(0x1d7d97 + i * 11, gp[eax] + 20 + i * 4);
            }
            write_scalar(0x1d7dc8, gp[esp] + 16, 0);
            x[0] = scalar(0x1d7dce, gp[eax] + 8);
            write_scalar(0x1d7dd3, gp[esp] + 56, 1);
            x[1] = scalar(0x1d7dd9, gp[eax] + 40);
            write_scalar(0x1d7dde, gp[esp] + 20, 0);
            x[0] = scalar(0x1d7de4, gp[eax] + 12);
            write_scalar(0x1d7de9, gp[esp], 1);
            x[1] = scalar(0x1d7dee, gp[eax] + 44);
            write_scalar(0x1d7df3, gp[esp] + 24, 0);
            at(0x1d7df9); x[0] = _mm_setzero_ps();
            write_scalar(0x1d7dfc, gp[esp] + 4, 1);
            x[1] = scalar(0x1d7e02, gp[eax] + 48);
            at(0x1d7e07); gp[edx] = gp[esp] + 16;
            write_scalar(0x1d7e0b, gp[esp] + 28, 0);
            write_scalar(0x1d7e11, gp[esp] + 44, 0);
            write_scalar(0x1d7e17, gp[esp] + 60, 0);
            write_scalar(0x1d7e1d, gp[esp] + 8, 1);
            write_scalar(0x1d7e23, gp[esp] + 12, 0);
            load_vector(0x1d7e29, gp[esp]);
            push(0x1d7e2d, gp[edx]);
            write_vector(0x1d7e2e, gp[esp] + 0x44);
            call(0x1d7e33, 0x1d7e38, 0x31c7a0, dispatch);
        }
        leave(0x1d7e38);
    }

    template<class Project, class Publish> void set_bounds(Project project, Publish publish) {
        enter(0x1d7e40, 0x90);
        gp[edx] = read(0x1d7e4c, gp[esi] + 0x9c);
        at(0x1d7e52); flags.logic(gp[edx], 4);
        at(0x1d7e54);
        if (flags.zf) return leave(0x1d7fba);
        // Convert min/max pairs to center and half-extents. Z adds high
        // to low in the opposite operand order from the other two axes.
        x[0] = scalar(0x1d7e5a, 0x46a0cc);
        x[1] = scalar(0x1d7e62, gp[eax]);
        x[1] = _mm_add_ss(x[1], scalar(0x1d7e66, gp[eax] + 4));
        x[2] = scalar(0x1d7e6b, gp[eax] + 4);
        x[2] = _mm_sub_ss(x[2], scalar(0x1d7e70, gp[eax]));
        at(0x1d7e74); x[1] = _mm_mul_ss(x[1], x[0]);
        at(0x1d7e78); x[2] = _mm_mul_ss(x[2], x[0]);
        write_scalar(0x1d7e7c, gp[esp] + 32, 1);
        x[1] = scalar(0x1d7e82, gp[eax] + 8);
        x[1] = _mm_add_ss(x[1], scalar(0x1d7e87, gp[eax] + 12));
        at(0x1d7e8c); x[1] = _mm_mul_ss(x[1], x[0]);
        write_scalar(0x1d7e90, gp[esp], 2);
        x[2] = scalar(0x1d7e95, gp[eax] + 12);
        x[2] = _mm_sub_ss(x[2], scalar(0x1d7e9a, gp[eax] + 8));
        at(0x1d7e9f); x[2] = _mm_mul_ss(x[2], x[0]);
        write_scalar(0x1d7ea3, gp[esp] + 36, 1);
        x[1] = scalar(0x1d7ea9, gp[eax] + 20);
        x[1] = _mm_add_ss(x[1], scalar(0x1d7eae, gp[eax] + 16));
        at(0x1d7eb3); x[1] = _mm_mul_ss(x[1], x[0]);
        write_scalar(0x1d7eb7, gp[esp] + 4, 2);
        x[2] = scalar(0x1d7ebd, gp[eax] + 20);
        x[2] = _mm_sub_ss(x[2], scalar(0x1d7ec2, gp[eax] + 16));
        at(0x1d7ec7); x[2] = _mm_mul_ss(x[2], x[0]);

        for (Word i = 0; i < 9; ++i) {
            x[0] = scalar(0x1d7ecb + i * 11, gp[ecx] + 4 + i * 4);
            write_scalar(0x1d7ed0 + i * 11, gp[esp] + 48 + (i / 3) * 16 + (i % 3) * 4, 0);
        }
        x[0] = scalar(0x1d7f2e, gp[ecx] + 40);
        write_scalar(0x1d7f33, gp[esp] + 16, 0);
        x[0] = scalar(0x1d7f39, gp[ecx] + 44);
        at(0x1d7f3e); gp[eax] = gp[esp] + 0x70;
        push(0x1d7f42, gp[eax]);
        write_scalar(0x1d7f43, gp[esp] + 0x18, 0);
        x[0] = scalar(0x1d7f49, gp[ecx] + 48);
        push(0x1d7f4e, 0);
        at(0x1d7f50); gp[ecx] = gp[esp] + 0x28;
        push(0x1d7f54, gp[ecx]);
        at(0x1d7f55); gp[edx] = gp[esp] + 12;
        write_scalar(0x1d7f59, gp[esp] + 0x34, 1);
        at(0x1d7f5f); x[1] = _mm_setzero_ps();
        push(0x1d7f62, gp[edx]);
        at(0x1d7f63); gp[eax] = gp[esp] + 0x40;
        write_scalar(0x1d7f67, gp[esp] + 0x28, 0);
        write_scalar(0x1d7f6d, gp[esp] + 0x2c, 1);
        load_vector(0x1d7f73, gp[esp] + 0x20);
        push(0x1d7f78, gp[eax]);
        write_scalar(0x1d7f79, gp[esp] + 0x40, 1);
        write_scalar(0x1d7f7f, gp[esp] + 0x1c, 2);
        write_scalar(0x1d7f85, gp[esp] + 0x20, 1);
        for (Word i = 0; i < 3; ++i) write_scalar(0x1d7f8b + i * 6, gp[esp] + 0x50 + 16 * i, 1);
        write_vector(0x1d7f9d, gp[esp] + 0x74);
        push(0x1d7fa2, 0x1d7fa7); project(s);
        at(0x1d7fa7); gp[esp] = flags.plus(gp[esp], 20, 4);
        at(0x1d7faa); gp[ecx] = gp[esp] + 0x70;
        push(0x1d7fae, gp[ecx]);
        gp[ecx] = read(0x1d7faf, gp[esi] + 0x9c);
        push(0x1d7fb5, 0x1d7fba); publish(s);
        leave(0x1d7fba);
    }

    void select_body(Word site) {
        at(site); gp[eax] *= 3;
        at(site + 3); gp[eax] = flags.shift(gp[eax], 5, 4);
        gp[eax] = read(site + 6, gp[edx] + gp[eax] + 0x40);
        gp[ecx] = read(site + 10, gp[eax] + 0x3c);
    }
    template<class Dispatch> void inertia(Dispatch dispatch) {
        enter(0x1d8dd0, 48);
        gp[edx] = read(0x1d8dd9, gp[ecx] + 0x70);
        select_body(0x1d8ddc);
        gp[edx] = read(0x1d8de9, gp[ecx]);
        at(0x1d8deb); gp[eax] = gp[esp];
        push(0x1d8dee, gp[eax]);
        indirect(0x1d8def, 0x1d8df2, gp[edx] + 0x24, dispatch);
        // Strip the padding lane of each returned row in source order.
        for (Word i = 0; i < 9; ++i) {
            const Word site = 0x1d8df2 + i * 11 - 2 * (i != 0);
            x[0] = scalar(site, gp[esp] + (i / 3) * 16 + (i % 3) * 4);
            write_scalar(site + (i ? 6 : 5), gp[esi] + i * 4, 0);
        }
        leave(0x1d8e53);
    }

    void mass() {
        gp[edx] = read(0x1d8e60, gp[ecx] + 0x70);
        at(0x1d8e63); x[3] = _mm_setzero_ps();
        x[0] = scalar(0x1d8e66, 0x46a0d0);
        select_body(0x1d8e6e);
        x[2] = scalar(0x1d8e7b, gp[ecx] + 0x2c);
        at(0x1d8e80); flags.scalar_compare(x[2], x[3], true);
        at(0x1d8e83); s.set(eax, flags.bits() | 2u, 1, 8);
        at(0x1d8e84); flags.logic(s.reg(eax, 1, 8) & 0x44, 1);
        at(0x1d8e87);
        if (!flags.pf) return finish(0x1d8ea9, 0);
        at(0x1d8e89); x[1] = x[0];
        at(0x1d8e8c); x[1] = _mm_div_ss(x[1], x[2]);
        at(0x1d8e90); flags.scalar_compare(x[0], x[1], false);
        at(0x1d8e93);
        if (!flags.cf && !flags.zf) return finish(0x1d8ea9, 0);
        at(0x1d8e95); x[1] = x[2];
        at(0x1d8e98); flags.scalar_compare(x[1], x[3], true);
        at(0x1d8e9b); s.set(eax, flags.bits() | 2u, 1, 8);
        at(0x1d8e9c); flags.logic(s.reg(eax, 1, 8) & 0x44, 1);
        at(0x1d8e9f);
        if (!flags.pf) {
            at(0x1d8ea1); x[0] = x[3];
            return finish(0x1d8ea4, 0);
        }
        at(0x1d8ea5); x[0] = _mm_div_ss(x[0], x[1]);
        finish(0x1d8ea9, 0);
    }
};


// 2B3E0 intentionally uses the rounded length for the SSE quotient
// but the extended length for the threshold comparison.
struct Direction : Motion<0> {
    void normalize_pair() {
        auto& fp=s.fp;
        push(0x2b3e0, gp[ecx]);
        fp.push(ext(f(read(0x2b3e1, gp[eax] + 4))));
        fp.push(ext(f(read(0x2b3e4, gp[eax]))));
        at(0x2b3e6); fp.push(fp.st(0));
        at(0x2b3e8); fp.st(0) = mul(fp.st(0), fp.st(1));
        at(0x2b3ea); fp.push(fp.st(2));
        at(0x2b3ec); fp.st(0) = mul(fp.st(0), fp.st(3));
        at(0x2b3ee); fp.st(1) = add(fp.st(1), fp.st(0)); fp.pop();
        at(0x2b3f0); fp.st(0) = root(fp.st(0));
        at(0x2b3f2); fp.st(2) = fp.st(0); fp.status &= ~0x200; fp.pop();
        at(0x2b3f4); fp.status &= ~0x200; fp.pop();
        at(0x2b3f6); w(s.memory, s.observe, 0x2b3f6, gp[esp], 4, u(spill(fp.st(0))));
        at(0x2b3f9); fp.st(0) = std::fabs(fp.st(0));
        fp.push(ext(f(read(0x2b3fb, 0x46a0ec))));
        at(0x2b401); s.compare_and_pop(fp.st(1));
        at(0x2b403); fp.status &= ~0x200; fp.pop();
        at(0x2b405);
        if (!flags.cf && !flags.zf) {
            at(0x2b430); x[0] = _mm_setzero_ps();
            pop(0x2b433, ecx);
            return finish(0x2b434, 0);
        }
        x[1] = scalar(0x2b407, 0x46a0d0);
        x[0] = scalar(0x2b40f, gp[esp]);
        x[2] = scalar(0x2b414, gp[eax]);
        at(0x2b418); x[1] = _mm_div_ss(x[1], x[0]);
        at(0x2b41c); x[2] = _mm_mul_ss(x[2], x[1]);
        x[1] = _mm_mul_ss(x[1], scalar(0x2b420, gp[eax] + 4));
        write_scalar(0x2b425, gp[eax], 2);
        write_scalar(0x2b429, gp[eax] + 4, 1);
        pop(0x2b42e, ecx);
        finish(0x2b42f, 0);
    }
};

struct Velocity : Motion<0x9450> {
    void clamp() {
        push(0xb17d0, gp[ecx]);
        x[2] = scalar(0xb17d1, gp[eax] + 4);
        x[1] = scalar(0xb17d6, gp[eax] + 8);
        x[0] = scalar(0xb17db, gp[eax]);
        at(0xb17df); x[3] = x[2];
        at(0xb17e2); x[3] = _mm_mul_ss(x[3], x[2]);
        at(0xb17e6); x[0] = _mm_mul_ss(x[0], x[0]);
        at(0xb17ea); x[2] = x[1];
        at(0xb17ed); x[2] = _mm_mul_ss(x[2], x[1]);
        x[1] = scalar(0xb17f1, gp[esp] + 8);
        at(0xb17f7); x[0] = _mm_add_ss(x[0], x[3]);
        at(0xb17fb); x[0] = _mm_add_ss(x[0], x[2]);
        at(0xb17ff); x[2] = x[1];
        at(0xb1802); x[2] = _mm_mul_ss(x[2], x[1]);
        at(0xb1806); flags.scalar_compare(x[0], x[2], false);
        write_scalar(0xb1809, gp[esp], 0);
        at(0xb180e);
        if (flags.cf || flags.zf) {
            at(0xb1833); s.set(eax, flags.logic(0, 1), 1, 0);
            pop(0xb1835, ecx);
            return finish(0xb1836, 4);
        }
        auto& fp=s.fp;
        fp.push(ext(f(read(0xb1810, gp[esp]))));
        at(0xb1813); fp.st(0) = root(fp.st(0));
        fp.st(0) = divide(ext(f(read(0xb1815, gp[esp] + 8))), fp.st(0));
        at(0xb1819); fp.push(fp.st(0));
        fp.st(0) = mul(fp.st(0), ext(f(read(0xb181b, gp[eax]))));
        pop_scalar(0xb181d, gp[eax]);
        at(0xb181f); fp.push(fp.st(0));
        fp.st(0) = mul(fp.st(0), ext(f(read(0xb1821, gp[eax] + 4))));
        pop_scalar(0xb1824, gp[eax] + 4);
        fp.st(0) = mul(fp.st(0), ext(f(read(0xb1827, gp[eax] + 8))));
        pop_scalar(0xb182a, gp[eax] + 8);
        at(0xb182d); s.set(eax, 1, 1, 0);
        pop(0xb182f, ecx);
        finish(0xb1830, 4);
    }
};

struct Matrix : Motion<0x1390> {
    void transpose() {
        at(0x145680); flags.minus(gp[ecx], gp[eax], 4);
        at(0x145682);
        if (flags.zf) {
            gp[edx] = read(0x145684, gp[ecx] + 12);
            x[0] = scalar(0x145687, gp[ecx] + 4);
            store(0x14568c, gp[eax] + 4, 4, gp[edx]);
            write_scalar(0x14568f, gp[eax] + 12, 0);
            x[0] = scalar(0x145694, gp[ecx] + 8);
            gp[edx] = read(0x145699, gp[ecx] + 24);
            store(0x14569c, gp[eax] + 8, 4, gp[edx]);
            write_scalar(0x14569f, gp[eax] + 24, 0);
            x[0] = scalar(0x1456a4, gp[ecx] + 20);
            gp[ecx] = read(0x1456a9, gp[ecx] + 28);
            store(0x1456ac, gp[eax] + 20, 4, gp[ecx]);
            write_scalar(0x1456af, gp[eax] + 28, 0);
            return finish(0x1456b4, 0);
        }
        for (Word i = 0; i < 9; ++i) {
            const Word reg = i == 8 ? ecx : edx;
            const Word site = 0x1456b5 + 6 * i - 2 * (i != 0);
            gp[reg] = read(site, gp[ecx] + (i % 3) * 12 + (i / 3) * 4);
            store(site + (i ? 3 : 2), gp[eax] + i * 4, 4, gp[reg]);
        }
        finish(0x1456e9, 0);
    }

    // MotionState also exposes every intermediate arithmetic instruction
    // to its observer, including the stores interleaved with the cross product.
    void basis() {
        // MULSS keeps its destination's payload when both inputs are NaNs.
        // An intrinsic alone lets the compiler swap these six operands.
        using native_tu15_leaves::ordered_mul_ss;
        x[0] = scalar(0x144bf0, 0x46a0d0);
        write_scalar(0x144bf8, gp[edx], 0);
        push(0x144bfc, gp[ebx]);
        push(0x144bfd, gp[ebp]);
        push(0x144bfe, gp[edi]);
        at(0x144bff); gp[ebx] = gp[ecx];
        gp[ebp] = read(0x144c01, gp[ebx]);
        at(0x144c03); gp[edi] = gp[edx] + 4;
        store(0x144c06, gp[edi], 4, gp[ebp]);
        gp[ebp] = read(0x144c08, gp[ebx] + 4);
        store(0x144c0b, gp[edi] + 4, 4, gp[ebp]);
        gp[ebx] = read(0x144c0e, gp[ebx] + 8);
        store(0x144c11, gp[edi] + 8, 4, gp[ebx]);
        x[0] = scalar(0x144c14, gp[ecx] + 4);
        x[1] = scalar(0x144c19, gp[ecx]);
        x[1] = ordered_mul_ss(x[1], scalar(0x144c1d, gp[eax] + 4));
        x[0] = ordered_mul_ss(x[0], scalar(0x144c22, gp[eax]));
        x[2] = scalar(0x144c26, gp[ecx] + 8);
        x[2] = ordered_mul_ss(x[2], scalar(0x144c2b, gp[eax]));
        x[3] = scalar(0x144c2f, gp[eax] + 8);
        x[3] = ordered_mul_ss(x[3], scalar(0x144c34, gp[ecx] + 4));
        at(0x144c39); x[0] = _mm_sub_ss(x[0], x[1]);
        x[1] = scalar(0x144c3d, gp[eax] + 8);
        x[1] = ordered_mul_ss(x[1], scalar(0x144c42, gp[ecx]));
        at(0x144c46); x[1] = _mm_sub_ss(x[1], x[2]);
        x[2] = scalar(0x144c4a, gp[ecx] + 8);
        x[2] = ordered_mul_ss(x[2], scalar(0x144c4f, gp[eax] + 4));
        write_scalar(0x144c54, gp[edx] + 24, 0);
        at(0x144c59); x[0] = _mm_setzero_ps();
        write_scalar(0x144c5c, gp[edx] + 20, 1);
        at(0x144c61); x[2] = _mm_sub_ss(x[2], x[3]);
        write_scalar(0x144c65, gp[edx] + 16, 2);
        gp[edi] = read(0x144c6a, gp[eax]);
        at(0x144c6c); gp[ecx] = gp[edx] + 28;
        store(0x144c6f, gp[ecx], 4, gp[edi]);
        gp[edi] = read(0x144c71, gp[eax] + 4);
        store(0x144c74, gp[ecx] + 4, 4, gp[edi]);
        gp[eax] = read(0x144c77, gp[eax] + 8);
        store(0x144c7a, gp[ecx] + 8, 4, gp[eax]);
        at(0x144c7d); gp[eax] = gp[edx] + 40;
        write_scalar(0x144c80, gp[eax], 0);
        write_scalar(0x144c84, gp[eax] + 4, 0);
        write_scalar(0x144c89, gp[eax] + 8, 0);
        gp[ecx] = read(0x144c8e, gp[esi]);
        store(0x144c90, gp[eax], 4, gp[ecx]);
        gp[edx] = read(0x144c92, gp[esi] + 4);
        pop(0x144c95, edi);
        store(0x144c96, gp[eax] + 4, 4, gp[edx]);
        gp[ecx] = read(0x144c99, gp[esi] + 8);
        pop(0x144c9c, ebp);
        store(0x144c9d, gp[eax] + 8, 4, gp[ecx]);
        pop(0x144ca0, ebx);
        finish(0x144ca1, 0);
    }
};

struct Placement : Motion<0x1140> {
    template<class Basis, class Compose> void world(Basis basis, Compose compose) {
        push(0xbc190, gp[ebx]);
        gp[ebx] = read(0xbc191, gp[esp] + 8);
        push(0xbc195, gp[ebp]);
        gp[ebp] = read(0xbc196, 0x4ecbd0);
        gp[ecx] = read(0xbc19c, gp[ebp] + 0x44);
        at(0xbc19f); gp[eax] = flags.logic(gp[eax] & 0xffff, 4);
        push(0xbc1a4, gp[esi]);
        at(0xbc1a5); gp[eax] *= 3;
        push(0xbc1a8, gp[edi]);
        gp[edi] = read(0xbc1a9, gp[ecx] + gp[eax] * 4 + 8);
        at(0xbc1ad); gp[eax] = gp[edi] + 0x7c;
        at(0xbc1b0); gp[ecx] = gp[edi] + 0x70;
        at(0xbc1b3); gp[esi] = gp[edi] + 0x64;
        at(0xbc1b6); gp[edx] = gp[ebx];
        push(0xbc1b8, 0xbc1bd); basis(s);
        gp[eax] = read(0xbc1bd, gp[edi] + 0x14);
        at(0xbc1c0); flags.minus(gp[eax], ~0u, 4);
        at(0xbc1c3);
        if (!flags.zf) {
            at(0xbc1c5); gp[eax] = flags.logic(gp[eax] & 0xffff, 4);
            at(0xbc1ca); gp[edx] = gp[eax] * 3;
            gp[eax] = read(0xbc1cd, gp[ebp] + 0x44);
            gp[eax] = read(0xbc1d0, gp[eax] + gp[edx] * 4 + 8);
            gp[edx] = Word(std::bit_cast<std::int8_t>(std::uint8_t(read(0xbc1d4, gp[edi] + 0x18, 1))));
            gp[ecx] = Word(std::bit_cast<std::int16_t>(std::uint16_t(read(0xbc1d8, gp[eax] + 0x116, 2))));
            at(0xbc1df); gp[edx] = flags.product(gp[edx], 52);
            at(0xbc1e2); gp[edx] = flags.plus(gp[edx], gp[eax], 4);
            at(0xbc1e4); gp[ecx] = flags.plus(gp[ecx], gp[edx], 4);
            push(0xbc1e6, gp[ebx]);
            at(0xbc1e7); gp[edx] = gp[ebx];
            push(0xbc1e9, 0xbc1ee); compose(s);
        }
        pop(0xbc1ee, edi);
        pop(0xbc1ef, esi);
        pop(0xbc1f0, ebp);
        at(0xbc1f1); gp[eax] = gp[ebx];
        pop(0xbc1f3, ebx);
        finish(0xbc1f4, 4);
    }
};

struct Suspension : Motion<0xf20> {
    template<class Dispatch> void select(Dispatch dispatch) {
        gp[edx] = read(0xf8570, 0x4ecbd0);
        gp[edx] = read(0xf8576, gp[edx] + 0x44);
        at(0xf8579); gp[eax] = gp[ecx];
        at(0xf857b); gp[eax] = flags.logic(gp[eax] & 0xffff, 4);
        at(0xf8580); gp[eax] *= 3;
        gp[eax] = read(0xf8583, gp[edx] + gp[eax] * 4 + 8);
        gp[edx] = read(0xf8587, gp[eax]);
        gp[eax] = read(0xf8589, 0x4f0414);
        at(0xf858e); gp[edx] = flags.logic(gp[edx] & 0xffff, 4);
        at(0xf8594); gp[edx] = flags.shift(gp[edx], 4, 4);
        gp[edx] = read(0xf8597, gp[edx] + gp[eax] + 8);
        gp[eax] = Word(std::bit_cast<std::int16_t>(std::uint16_t(read(0xf859b, gp[edx] + 0x1f0, 2))));
        at(0xf85a2); gp[eax] = flags.minus(gp[eax], 3, 4);
        at(0xf85a5);
        if (flags.zf) {
            push(0xf85b1, gp[ecx]);
            call(0xf85b2, 0xf85b7, 0xf85c0, dispatch);
        } else {
            at(0xf85a7); gp[eax] = flags.increment(gp[eax], 4, true);
            at(0xf85a8);
            if (flags.zf) {
                push(0xf85aa, gp[ecx]);
                call(0xf85ab, 0xf85b0, 0xf8850, dispatch);
                return finish(0xf85b0, 0);
            }
        }
        finish(0xf85b7, 0);
    }

    // Both contact lists use signed counts and stop at the first active
    // row. Keep the distinct strides, record offsets and end-of-list PCs.
    bool active(Word site, Word stride) {
        for (;;) {
            flags.minus(read(site, gp[edx], 1), s.reg(ebx, 1, 0), 1);
            at(site + 2);
            if (!flags.zf) return true;
            at(site + 4); gp[ecx] = flags.increment(gp[ecx], 4, false);
            at(site + 5); gp[edx] = flags.plus(gp[edx], stride, 4);
            at(site + 11); flags.minus(gp[ecx], gp[esi], 4);
            at(site + 13);
            if (flags.sf == flags.of) {
                at(site + 15);
                return false;
            }
        }
    }
    void increment_byte(Word site, Word address) {
        at(site); s.set(ecx, flags.increment(s.reg(ecx, 1, 0), 1, false), 1, 0);
        store(site + 2, address, 1, s.reg(ecx, 1, 0));
    }
    void update() {
        gp[ecx] = read(0xf9130, 0x4ecbd0);
        gp[edx] = read(0xf9136, gp[ecx] + 0x44);
        x[0] = scalar(0xf9139, 0x46a44c);
        at(0xf9141); gp[eax] = flags.logic(gp[eax] & 0xffff, 4);
        at(0xf9146); gp[eax] *= 3;
        gp[eax] = read(0xf9149, gp[edx] + gp[eax] * 4 + 8);
        gp[ecx] = read(0xf914d, gp[eax]);
        gp[edx] = read(0xf914f, 0x4f0414);
        push(0xf9155, gp[ebx]);
        push(0xf9156, gp[ebp]);
        gp[ebp] = read(0xf9157, gp[esp] + 12);
        at(0xf915b); gp[ecx] = flags.logic(gp[ecx] & 0xffff, 4);
        push(0xf9161, gp[esi]);
        at(0xf9162); gp[ecx] = flags.shift(gp[ecx], 4, 4);
        push(0xf9165, gp[edi]);
        gp[edi] = read(0xf9166, gp[ecx] + gp[edx] + 8);
        flags.minus(read(0xf916a, gp[edi] + 0x1f0, 2), 5, 2);
        at(0xf9172);
        if (!flags.zf) { at(0xf9174); x[0] = _mm_setzero_ps(); }
        s.set(ecx, read(0xf9177, gp[eax] + 0x34c, 1), 1, 0);
        at(0xf917d); gp[ebx] = flags.logic(0, 4);
        at(0xf917f); flags.minus(s.reg(ecx, 1, 0), 255, 1);
        store(0xf9182, gp[esp] + 20, 1, gp[ebx]);
        at(0xf9186);
        if (flags.cf) increment_byte(0xf9188, gp[eax] + 0x34c);

        gp[esi] = read(0xf9190, gp[edi] + 0x2e8);
        at(0xf9196); gp[ecx] = flags.logic(0, 4);
        at(0xf9198); flags.minus(gp[esi], gp[ebx], 4);
        at(0xf919a);
        if (!flags.zf && flags.sf == flags.of) {
            at(0xf919c); gp[edx] = gp[ebp] + 0x110;
            if (active(0xf91a2, 0xa8)) store(0xf91b3, gp[eax] + 0x34c, 1, gp[ebx]);
        }
        gp[esi] = read(0xf91b9, gp[edi] + 0x2f0);
        at(0xf91bf); gp[ecx] = flags.logic(0, 4);
        at(0xf91c1); flags.minus(gp[esi], gp[ebx], 4);
        at(0xf91c3);
        if (!flags.zf && flags.sf == flags.of) {
            at(0xf91c5); gp[edx] = gp[ebp] + 0xb90;
            at(0xf91cb);
            if (active(0xf91d0, 0xd8)) store(0xf91e1, gp[esp] + 20, 1, 1);
        }

        gp[ecx] = read(0xf91e6, gp[eax] + 0xb4);
        at(0xf91ec); flags.minus(gp[ecx], ~0u, 4);
        at(0xf91ef);
        bool awake=false;
        if (!flags.zf) {
            gp[edx] = read(0xf91f1, 0x52be5c);
            gp[edx] = read(0xf91f7, gp[edx] + 0x44);
            at(0xf91fa); gp[ecx] = flags.logic(gp[ecx] & 0xffff, 4);
            at(0xf9200); gp[ecx] *= 5;
            at(0xf9203); gp[ecx] = flags.shift(gp[ecx], 5, 4);
            flags.minus(read(0xf9206, gp[ecx] + gp[edx] + 0x8c), gp[ebx], 4);
            at(0xf920d); awake = !flags.zf;
        }
        if (!awake) {
            flags.minus(read(0xf920f, gp[esp] + 20, 1), s.reg(ebx, 1, 0), 1);
            at(0xf9213); awake = !flags.zf;
        }
        bool clear=true;
        if (awake) {
            s.set(ecx, read(0xf9215, gp[eax] + 0x34f, 1), 1, 0);
            at(0xf921b); flags.minus(s.reg(ecx, 1, 0), 255, 1);
            at(0xf921e);
            if (flags.cf) increment_byte(0xf9220, gp[eax] + 0x34f);
            flags.scalar_compare(x[0], scalar(0xf9228, gp[eax] + 0x84), false);
            store(0xf922f, gp[eax] + 0x34c, 1, gp[ebx]);
            at(0xf9235);
            clear=flags.cf || flags.zf;
            if (!clear) {
                s.set(ecx, read(0xf9237, gp[eax] + 0x34b, 1), 1, 0);
                at(0xf923d); flags.minus(s.reg(ecx, 1, 0), 255, 1);
                at(0xf9240);
                if (flags.cf) {
                    pop(0xf9242, edi);
                    pop(0xf9243, esi);
                    at(0xf9244); s.set(ecx, flags.increment(s.reg(ecx, 1, 0), 1, false), 1, 0);
                    pop(0xf9246, ebp);
                    store(0xf9247, gp[eax] + 0x34b, 1, s.reg(ecx, 1, 0));
                    pop(0xf924d, ebx);
                    return finish(0xf924e, 4);
                }
            }
        } else store(0xf9251, gp[eax] + 0x34f, 1, gp[ebx]);
        if (clear) store(0xf9257, gp[eax] + 0x34b, 1, gp[ebx]);
        pop(0xf925d, edi);
        pop(0xf925e, esi);
        pop(0xf925f, ebp);
        pop(0xf9260, ebx);
        finish(0xf9261, 4);
    }
};

// Contact and gear queries all read the same two runtime tables. The
// original loads are kept at each entry so faults retain the caller's PC.
struct Contact : Motion<0xf20> {
    static Word sx8(Word b) { return Word(std::bit_cast<std::int8_t>(std::uint8_t(b))); }
    static Word sx16(Word w) { return Word(std::bit_cast<std::int16_t>(std::uint16_t(w))); }
    bool above() const { return !flags.cf && !flags.zf; }
    bool greater() const { return !flags.zf && flags.sf == flags.of; }

    void copy_contact() {
        gp[ecx] = read(0xf41e0, 0x4ecbd0);
        gp[ecx] = read(0xf41e6, gp[ecx] + 0x44);
        at(0xf41e9); gp[eax] = flags.logic(gp[eax] & 0xffff, 4);
        at(0xf41ee); gp[eax] *= 3;
        push(0xf41f1, gp[esi]);
        gp[esi] = read(0xf41f2, gp[ecx] + gp[eax] * 4 + 8);
        gp[eax] = read(0xf41f6, gp[edx] + 0x70);
        store(0xf41f9, gp[esi] + 0x37c, 4, gp[eax]);
        gp[ecx] = read(0xf41ff, gp[edx] + 4);
        gp[ecx] = read(0xf4202, gp[ecx] + 0x44);
        at(0xf4205); gp[eax] = flags.logic(0, 4);
        at(0xf4207); flags.logic(gp[ecx], 4);
        at(0xf4209);
        bool active = false;
        if (greater()) {
            at(0xf420b); gp[edx] = flags.plus(gp[edx], 0xb90, 4);
            do {
                flags.minus(read(0xf4211, gp[edx], 1), 0, 1);
                at(0xf4214);
                if (!flags.zf) { active = true; break; }
                at(0xf4216); gp[eax] = flags.increment(gp[eax], 4, false);
                at(0xf4217); gp[edx] = flags.plus(gp[edx], 0xd8, 4);
                at(0xf421d); flags.minus(gp[eax], gp[ecx], 4);
                at(0xf421f);
            } while (flags.sf != flags.of);
        }
        if (!active) store(0xf4221, gp[esi] + 0x387, 1, 0);
        pop(0xf4228, esi);
        finish(0xf4229, 0);
    }

    void recent() {
        gp[ecx] = read(0xf82d0, 0x4ecbd0);
        gp[edx] = read(0xf82d6, gp[ecx] + 0x44);
        at(0xf82d9); gp[eax] = flags.logic(gp[eax] & 0xffff, 4);
        at(0xf82de); gp[eax] *= 3;
        gp[ecx] = read(0xf82e1, gp[edx] + gp[eax] * 4 + 8);
        s.set(eax, read(0xf82e5, gp[ecx] + 0x384, 1), 1, 0);
        at(0xf82eb); flags.logic(s.reg(eax, 1, 0), 1);
        at(0xf82ed);
        if (!flags.zf) {
            gp[edx] = read(0xf82ef, 0x51df54);
            x[1] = scalar(0xf82f5, 0x46a0cc);
            at(0xf82fd); gp[eax] &= 0xff;
            at(0xf8300); x[0] = _mm_cvtsi32_ss(x[0], si(gp[eax]));
            x[0] = _mm_mul_ss(x[0], scalar(0xf8304, gp[edx] + 4));
            at(0xf8309); flags.scalar_compare(x[1], x[0], false);
            at(0xf830c);
            bool keep = above();
            if (!keep) {
                flags.logic(read(0xf830e, gp[ecx] + 0x148, 1) & 2, 1);
                at(0xf8315); keep = !flags.zf;
            }
            if (keep) {
                at(0xf8317); gp[eax] = 1;
                return finish(0xf831c, 0);
            }
        }
        at(0xf831d); gp[eax] = flags.logic(0, 4);
        finish(0xf831f, 0);
    }

    void ratio() {
        at(0xf3a50); gp[eax] = sx16(gp[eax]);
        at(0xf3a53); flags.minus(gp[eax], ~0u, 4);
        at(0xf3a56);
        if (flags.zf) {
            at(0xf3a93); x[0] = _mm_setzero_ps();
            return finish(0xf3a96, 0);
        }
        gp[edx] = read(0xf3a58, 0x4ecbd0);
        gp[edx] = read(0xf3a5e, gp[edx] + 0x44);
        at(0xf3a61); gp[ecx] = flags.logic(gp[ecx] & 0xffff, 4);
        at(0xf3a67); gp[ecx] *= 3;
        gp[ecx] = read(0xf3a6a, gp[edx] + gp[ecx] * 4 + 8);
        gp[edx] = read(0xf3a6e, gp[ecx]);
        gp[ecx] = read(0xf3a70, 0x4f0414);
        at(0xf3a76); gp[edx] = flags.logic(gp[edx] & 0xffff, 4);
        at(0xf3a7c); gp[edx] = flags.shift(gp[edx], 4, 4);
        at(0xf3a7f); gp[eax] = flags.product(gp[eax], 0x44);
        gp[edx] = read(0xf3a82, gp[edx] + gp[ecx] + 8);
        gp[ecx] = read(0xf3a86, gp[edx] + 0x26c);
        x[0] = scalar(0xf3a8c, gp[ecx] + gp[eax] + 0x38);
        finish(0xf3a92, 0);
    }

    void weight() {
        at(0xf8360); gp[esp] = flags.minus(gp[esp], 8, 4);
        gp[ecx] = read(0xf8363, 0x4ecbd0);
        gp[edx] = read(0xf8369, gp[ecx] + 0x44);
        x[5] = scalar(0xf836c, 0x46a330);
        at(0xf8374); gp[eax] = flags.logic(gp[eax] & 0xffff, 4);
        at(0xf8379); gp[eax] *= 3;
        gp[eax] = read(0xf837c, gp[edx] + gp[eax] * 4 + 8);
        gp[edx] = read(0xf8380, 0x51df54);
        gp[ecx] = sx16(read(0xf8386, gp[edx] + 2, 2));
        at(0xf838a); x[0] = _mm_cvtsi32_ss(x[0], si(gp[ecx]));
        at(0xf838e); x[0] = _mm_mul_ss(x[0], x[5]);
        write_scalar(0xf8392, gp[esp], 0);
        s.fp.push(ext(f(read(0xf8397, gp[esp]))));
        at(0xf839a);
        w(s.memory, s.observe, pc(0xf839a), gp[esp] + 4, 4, integer_spill(s.fp.st(0)));
        s.fp.pop();
        gp[ecx] = sx8(read(0xf839e, gp[eax] + 0x34a, 1));
        flags.minus(gp[ecx], read(0xf83a5, gp[esp] + 4), 4);
        at(0xf83a9); x[4] = _mm_setzero_ps();
        at(0xf83ac); x[0] = x[4];
        at(0xf83af);
        bool blend = greater();
        if (blend) {
            flags.minus(read(0xf83b1, gp[eax] + 0x248), ~0u, 4);
            at(0xf83b8);
            if (!flags.zf) {
                x[3] = scalar(0xf83ba, gp[eax] + 0x88);
                x[2] = scalar(0xf83c2, gp[eax] + 0x8c);
                x[1] = scalar(0xf83ca, gp[eax] + 0x90);
                at(0xf83d2); x[6] = x[3];
                at(0xf83d5); x[6] = _mm_mul_ss(x[6], x[3]);
                at(0xf83d9); x[3] = x[2];
                at(0xf83dc); x[3] = _mm_mul_ss(x[3], x[2]);
                at(0xf83e0); x[2] = x[1];
                at(0xf83e3); x[2] = _mm_mul_ss(x[2], x[1]);
                x[1] = scalar(0xf83e7, 0x46a450);
                at(0xf83ef); x[6] = _mm_add_ss(x[6], x[3]);
                at(0xf83f3); x[6] = _mm_add_ss(x[6], x[2]);
                at(0xf83f7); flags.scalar_compare(x[1], x[6], false);
                at(0xf83fa); blend = above();
            }
        }
        if (blend) {
            at(0xf83fc); x[0] = _mm_cvtsi32_ss(x[0], si(gp[ecx]));
            x[0] = _mm_mul_ss(x[0], scalar(0xf8400, gp[edx] + 4));
            at(0xf8405); x[0] = _mm_sub_ss(x[0], x[5]);
            x[0] = _mm_mul_ss(x[0], scalar(0xf8409, 0x46a198));
            at(0xf8411); flags.scalar_compare(x[4], x[0], false);
            at(0xf8414);
            if (above()) {
                at(0xf8416); x[0] = x[4];
                at(0xf8419); gp[esp] = flags.plus(gp[esp], 8, 4);
                return finish(0xf841c, 0);
            }
            x[1] = scalar(0xf841d, 0x46a0d0);
            at(0xf8425); flags.scalar_compare(x[0], x[1], false);
            at(0xf8428);
            if (above()) { at(0xf842a); x[0] = x[1]; }
        }
        at(0xf842d); gp[esp] = flags.plus(gp[esp], 8, 4);
        finish(0xf8430, 0);
    }

    bool exceeds(Word site, Word offset, Word threshold) {
        x[2] = scalar(site, gp[esi] + offset);
        x[1] = scalar(site + 8, gp[esi] + offset + 4);
        x[0] = scalar(site + 16, gp[esi] + offset + 8);
        at(site + 24); x[3] = x[2];
        at(site + 27); x[3] = _mm_mul_ss(x[3], x[2]);
        at(site + 31); x[2] = x[1];
        at(site + 34); x[2] = _mm_mul_ss(x[2], x[1]);
        at(site + 38); x[1] = x[0];
        at(site + 41); x[3] = _mm_add_ss(x[3], x[2]);
        at(site + 45); x[1] = _mm_mul_ss(x[1], x[0]);
        at(site + 49); x[3] = _mm_add_ss(x[3], x[1]);
        flags.scalar_compare(x[3], scalar(site + 53, threshold), false);
        at(site + 60);
        return above();
    }

    template<class Recent> void update_time(Recent recent_check) {
        gp[edx] = read(0xf8440, 0x4ecbd0);
        gp[edx] = read(0xf8446, gp[edx] + 0x44);
        at(0xf8449); gp[ecx] = gp[eax];
        at(0xf844b); gp[ecx] = flags.logic(gp[ecx] & 0xffff, 4);
        at(0xf8451); gp[ecx] *= 3;
        push(0xf8454, gp[esi]);
        gp[esi] = read(0xf8455, gp[edx] + gp[ecx] * 4 + 8);
        gp[ecx] = read(0xf8459, gp[esi]);
        gp[edx] = read(0xf845b, 0x4f0414);
        at(0xf8461); gp[ecx] = flags.logic(gp[ecx] & 0xffff, 4);
        at(0xf8467); gp[ecx] = flags.shift(gp[ecx], 4, 4);
        push(0xf846a, gp[edi]);
        gp[edi] = read(0xf846b, gp[ecx] + gp[edx] + 8);
        flags.minus(read(0xf846f, gp[edi] + 0x1f0, 2), 1, 2);
        at(0xf8477);
        bool check;
        if (flags.zf) {
            x[1] = scalar(0xf8479, gp[esi] + 0x1b0);
            at(0xf8481); x[0] = _mm_setzero_ps();
            at(0xf8484); flags.scalar_compare(x[1], x[0], false);
            at(0xf8487);
            if (!flags.cf) {
                at(0xf8489); x[0] = x[1];
                at(0xf848c);
            } else x[0] = _mm_sub_ss(x[0], scalar(0xf848e, gp[esi] + 0x1b0));
            flags.scalar_compare(x[0], scalar(0xf8496, 0x46a180), false);
            at(0xf849d); check = above();
            if (!check) at(0xf849f);
        } else check = exceeds(0xf84a1, 0x1b0, 0x46a454);

        bool reset = false;
        if (check) {
            push(0xf84df, 0xf84e4); recent_check(s);
            at(0xf84e4); flags.logic(s.reg(eax, 1, 0), 1);
            at(0xf84e6); reset = flags.zf;
        }
        if (!reset) {
            gp[ecx] = read(0xf84e8, gp[edi] + 0x2f0);
            at(0xf84ee); gp[eax] = 1;
            at(0xf84f3); gp[eax] = flags.shift(gp[eax], s.reg(ecx, 1, 0), 4);
            gp[ecx] = sx16(read(0xf84f5, gp[esi] + 0x38e, 2));
            at(0xf84fc); gp[eax] = flags.increment(gp[eax], 4, true);
            at(0xf84fd); flags.minus(gp[ecx], gp[eax], 4);
            at(0xf84ff); reset = flags.zf;
        }
        if (!reset) {
            flags.minus(read(0xf8501, gp[esi] + 0x248), ~0u, 4);
            at(0xf8508);
            reset = !flags.zf && exceeds(0xf850a, 0x88, 0x46a450);
        }
        if (reset) {
            pop(0xf8563, edi);
            store(0xf8564, gp[esi] + 0x34a, 1, 0);
            pop(0xf856b, esi);
            return finish(0xf856c, 0);
        }
        gp[eax] = sx8(read(0xf8548, gp[esi] + 0x34a, 1));
        at(0xf854f); gp[eax] = flags.increment(gp[eax], 4, false);
        at(0xf8550); flags.minus(gp[eax], 0x7e, 4);
        at(0xf8553);
        if (greater()) { at(0xf8555); gp[eax] = 0x7e; }
        pop(0xf855a, edi);
        store(0xf855b, gp[esi] + 0x34a, 1, gp[eax] & 0xff);
        pop(0xf8561, esi);
        finish(0xf8562, 0);
    }

    bool opposed(bool negative) {
        // The last product uses opposite operand order in the two paths.
        const Word site = negative ? 0xf81d6 : 0xf821e;
        x[1] = scalar(site, gp[esi] + 0x74);
        x[1] = _mm_mul_ss(x[1], scalar(site + 5, gp[esp] + 8));
        x[2] = scalar(site + 11, gp[esi] + 0x78);
        x[2] = _mm_mul_ss(x[2], scalar(site + 16, gp[esp] + 12));
        at(site + 22); x[1] = _mm_add_ss(x[1], x[2]);
        if (negative) {
            x[2] = scalar(0xf81f0, gp[esi] + 0x70);
            x[2] = _mm_mul_ss(x[2], scalar(0xf81f5, gp[esp] + 4));
            at(0xf81fb); x[1] = _mm_add_ss(x[1], x[2]);
            at(0xf81ff); flags.scalar_compare(x[1], x[0], false);
            at(0xf8202);
        } else {
            x[2] = scalar(0xf8238, gp[esp] + 4);
            x[2] = _mm_mul_ss(x[2], scalar(0xf823e, gp[esi] + 0x70));
            at(0xf8243); x[1] = _mm_add_ss(x[1], x[2]);
            at(0xf8247); flags.scalar_compare(x[0], x[1], false);
            at(0xf824a);
        }
        return above();
    }

    template<class Dispatch, class Normalize> bool reversing(Dispatch dispatch, Normalize normalize) {
        flags.minus(read(0xf817f, gp[eax] + 0x1f0, 2), 1, 2);
        at(0xf8187); if (!flags.zf) return false;
        flags.logic(read(0xf8189, gp[esi] + 0x148, 1) & 2, 1);
        at(0xf8190); if (!flags.zf) return true;
        x[0] = scalar(0xf8196, gp[esi] + 0x1b0);
        flags.scalar_compare(x[0], scalar(0xf819e, 0x46a0e8), true);
        at(0xf81a5); s.set(eax, flags.bits() | 2u, 1, 8);
        at(0xf81a6); flags.logic(s.reg(eax, 1, 8) & 0x44, 1);
        at(0xf81a9); if (!flags.pf) return false;
        push(0xf81ab, 0);
        at(0xf81ad); gp[ecx] = gp[esp] + 8;
        at(0xf81b1); gp[eax] = gp[edx];
        call(0xf81b3, 0xf81b8, 0xbc200, dispatch);
        at(0xf81b8); gp[eax] = gp[esp] + 4;
        push(0xf81bc, 0xf81c1); normalize(s);
        flags.scalar_compare(x[0], scalar(0xf81c1, 0x46a0d0), false);
        at(0xf81c8); if (!above()) return false;
        at(0xf81ca); x[0] = _mm_setzero_ps();
        flags.scalar_compare(x[0], scalar(0xf81cd, gp[esi] + 0x1b0), false);
        at(0xf81d4);
        if (above()) return opposed(true);
        x[1] = scalar(0xf8211, gp[esi] + 0x1b0);
        at(0xf8219); flags.scalar_compare(x[1], x[0], false);
        at(0xf821c);
        return above() && opposed(false);
    }

    template<class Dispatch, class Normalize> void update_reverse(Dispatch dispatch, Normalize normalize) {
        gp[ecx] = read(0xf8150, 0x4ecbd0);
        gp[ecx] = read(0xf8156, gp[ecx] + 0x44);
        at(0xf8159); gp[eax] = gp[edx];
        at(0xf815b); gp[eax] = flags.logic(gp[eax] & 0xffff, 4);
        at(0xf8160); gp[eax] *= 3;
        at(0xf8163); gp[esp] = flags.minus(gp[esp], 12, 4);
        push(0xf8166, gp[esi]);
        gp[esi] = read(0xf8167, gp[ecx] + gp[eax] * 4 + 8);
        gp[eax] = read(0xf816b, gp[esi]);
        gp[ecx] = read(0xf816d, 0x4f0414);
        at(0xf8173); gp[eax] = flags.logic(gp[eax] & 0xffff, 4);
        at(0xf8178); gp[eax] = flags.shift(gp[eax], 4, 4);
        gp[eax] = read(0xf817b, gp[eax] + gp[ecx] + 8);
        if (!reversing(dispatch, normalize)) {
            at(0xf8204); gp[eax] = flags.logic(0, 4);
        } else {
            gp[eax] = read(0xf824c, gp[esi] + 0x384, 1);
            at(0xf8253); gp[eax] = flags.increment(gp[eax], 4, false);
            at(0xf8254); flags.minus(gp[eax], 0xfe, 4);
            at(0xf8259);
            if (greater()) {
                at(0xf825b); gp[eax] = 0xfe;
                store(0xf8260, gp[esi] + 0x384, 1, gp[eax] & 0xff);
                pop(0xf8266, esi);
                at(0xf8267); gp[esp] = flags.plus(gp[esp], 12, 4);
                return finish(0xf826a, 0);
            }
        }
        store(0xf8206, gp[esi] + 0x384, 1, gp[eax] & 0xff);
        pop(0xf820c, esi);
        at(0xf820d); gp[esp] = flags.plus(gp[esp], 12, 4);
        finish(0xf8210, 0);
    }
};

// The selector returns only AX, restoring the other saved registers even
// on early exits. All three changes of direction have distinct epilogues.
struct Gear : Contact {
    void return_index(Word site) {
        at(site); s.set(eax, s.reg(esi, 2, 0), 2, 0);
        pop(site + 3, esi);
        pop(site + 4, ebp);
        pop(site + 5, ebx);
        pop(site + 6, ecx);
        finish(site + 7, 4);
    }
    void first() {
        at(0xf3df8); gp[esi] = 1;
        return_index(0xf3dfd);
    }
    void idle() {
        x[0] = scalar(0xf3d74, gp[edx] + 0x264);
        x[0] = _mm_mul_ss(x[0], scalar(0xf3d7c, 0x46a130));
        at(0xf3d84); flags.scalar_compare(x[0], x[2], false);
        at(0xf3d87);
        if (!above()) {
            flags.minus(read(0xf3d89, gp[ecx] + 0x248), ~0u, 4);
            at(0xf3d90); if (!flags.zf) return return_index(0xf3e98);
            gp[ecx] = read(0xf3d96, gp[ecx] + 0x386, 1);
            at(0xf3d9d); x[0] = _mm_cvtsi32_ss(x[0], si(gp[ecx]));
            x[0] = _mm_mul_ss(x[0], scalar(0xf3da1, gp[ebp] + 4));
            at(0xf3da6); flags.scalar_compare(x[0], x[4], false);
            at(0xf3da9); if (!above()) return return_index(0xf3e98);
        }
        at(0xf3daf); gp[esi] = flags.logic(~0u, 4);
        return_index(0xf3db2);
    }

    void upshift() {
        at(0xf3e37); gp[esi] = gp[ebx] + 1;
        at(0xf3e3a); flags.minus(gp[esi], 1, 4);
        at(0xf3e3d);
        if (flags.sf != flags.of) {
            at(0xf3e3f); gp[esi] = 1;
            at(0xf3e44);
            return;
        }
        gp[edi] = read(0xf3e46, gp[edx] + 0x268);
        at(0xf3e4c); gp[edi] = flags.increment(gp[edi], 4, true);
        at(0xf3e4d); flags.minus(gp[esi], gp[edi], 4);
        at(0xf3e4f);
        if (greater()) { at(0xf3e51); gp[esi] = gp[edi]; }
    }

    void evaluate_upshift() {
        at(0xf3e07); gp[ebx] = sx8(gp[ebx]);
        at(0xf3e0a); gp[eax] = gp[ebx];
        at(0xf3e0c); gp[eax] = flags.product(gp[eax], 0x44);
        push(0xf3e0f, gp[edi]);
        gp[eax] = flags.plus(gp[eax], read(0xf3e10, gp[edx] + 0x26c), 4);
        gp[edi] = read(0xf3e16, gp[ecx] + 0x387, 1);
        at(0xf3e1d); x[1] = _mm_cvtsi32_ss(x[1], si(gp[edi]));
        x[1] = _mm_mul_ss(x[1], scalar(0xf3e21, gp[ebp] + 4));
        flags.scalar_compare(x[1], scalar(0xf3e26, gp[eax] + 0x30), false);
        at(0xf3e2a); if (!above()) return;
        at(0xf3e2c); flags.scalar_compare(x[3], x[0], false);
        at(0xf3e2f); if (flags.cf) return;
        flags.scalar_compare(x[0], scalar(0xf3e31, gp[eax] + 0x34), false);
        at(0xf3e35);
        if (above()) upshift();
    }

    void evaluate_downshift() {
        gp[ecx] = read(0xf3e53, gp[ecx] + 0x388, 1);
        at(0xf3e5a); x[1] = _mm_cvtsi32_ss(x[1], si(gp[ecx]));
        x[1] = _mm_mul_ss(x[1], scalar(0xf3e5e, gp[ebp] + 4));
        flags.scalar_compare(x[1], scalar(0xf3e63, gp[eax] + 0x3c), false);
        pop(0xf3e67, edi);
        at(0xf3e68); if (!above()) return return_index(0xf3e98);
        x[1] = scalar(0xf3e6a, gp[eax] + 0x40);
        at(0xf3e6f); flags.scalar_compare(x[1], x[0], false);
        at(0xf3e72); if (!above()) return return_index(0xf3e98);
        at(0xf3e74); flags.logic(s.reg(esi, 2, 0), 2);
        at(0xf3e77); if (!greater()) return first();
        at(0xf3e7d); gp[eax] = gp[ebx] - 1;
        at(0xf3e80); flags.minus(gp[eax], 1, 4);
        at(0xf3e83); if (flags.sf != flags.of) return first();
        gp[edx] = read(0xf3e89, gp[edx] + 0x268);
        at(0xf3e8f); gp[esi] = gp[edx] - 1;
        at(0xf3e92); flags.minus(gp[eax], gp[esi], 4);
        at(0xf3e94);
        if (!greater()) { at(0xf3e96); gp[esi] = gp[eax]; }
        return_index(0xf3e98);
    }

    void select() {
        push(0xf3ca0, gp[ecx]);
        gp[ecx] = read(0xf3ca1, 0x4ecbd0);
        gp[edx] = read(0xf3ca7, gp[ecx] + 0x44);
        at(0xf3caa); gp[eax] = flags.logic(gp[eax] & 0xffff, 4);
        at(0xf3caf); gp[eax] *= 3;
        gp[ecx] = read(0xf3cb2, gp[edx] + gp[eax] * 4 + 8);
        gp[eax] = read(0xf3cb6, gp[ecx]);
        gp[edx] = read(0xf3cb8, 0x4f0414);
        at(0xf3cbe); gp[eax] = flags.logic(gp[eax] & 0xffff, 4);
        at(0xf3cc3); gp[eax] = flags.shift(gp[eax], 4, 4);
        gp[edx] = read(0xf3cc6, gp[eax] + gp[edx] + 8);
        s.set(eax, read(0xf3cca, gp[ecx] + 0x384, 1), 1, 0);
        at(0xf3cd0); flags.logic(s.reg(eax, 1, 0), 1);
        push(0xf3cd2, gp[ebx]);
        push(0xf3cd3, gp[ebp]);
        gp[ebp] = read(0xf3cd4, 0x51df54);
        push(0xf3cda, gp[esi]);
        at(0xf3cdb);
        bool hold = false;
        if (!flags.zf) {
            x[1] = scalar(0xf3cdd, 0x46a0cc);
            at(0xf3ce5); gp[eax] &= 0xff;
            at(0xf3ce8); x[0] = _mm_cvtsi32_ss(x[0], si(gp[eax]));
            x[0] = _mm_mul_ss(x[0], scalar(0xf3cec, gp[ebp] + 4));
            at(0xf3cf1); flags.scalar_compare(x[1], x[0], false);
            at(0xf3cf4); hold = above();
            if (!hold) {
                flags.logic(read(0xf3cf6, gp[ecx] + 0x148, 1) & 2, 1);
                at(0xf3cfd); hold = !flags.zf;
            }
        }
        if (hold) {
            store(0xf3cff, gp[esp] + 15, 1, 1);
            at(0xf3d04);
        } else store(0xf3d06, gp[esp] + 15, 1, 0);
        s.set(ebx, read(0xf3d0b, gp[ecx] + 0x38b, 1), 1, 0);
        x[0] = scalar(0xf3d11, gp[edx] + 0x264);
        flags.scalar_compare(x[0], scalar(0xf3d19, 0x46a180), false);
        at(0xf3d20); s.set(esi, sx8(gp[ebx]), 2, 0);
        at(0xf3d24); if (flags.cf) return return_index(0xf3e98);
        s.set(eax, read(0xf3d2a, gp[esp] + 15, 1), 1, 0);
        at(0xf3d2e); flags.logic(s.reg(eax, 1, 0), 1);
        at(0xf3d30); x[1] = _mm_setzero_ps();
        at(0xf3d33); x[3] = x[1];
        at(0xf3d36);
        if (flags.zf) x[3] = scalar(0xf3d38, gp[esp] + 20);
        x[2] = scalar(0xf3d3e, gp[ecx] + 0x378);
        x[4] = scalar(0xf3d46, 0x46a0d0);
        at(0xf3d4e); x[0] = x[2];
        x[0] = _mm_div_ss(x[0], scalar(0xf3d51, gp[edx] + 0x264));
        at(0xf3d59); flags.scalar_compare(x[1], x[0], false);
        at(0xf3d5c);
        if (above()) {
            at(0xf3d5e); x[0] = x[1];
            at(0xf3d61);
        } else {
            at(0xf3d63); flags.scalar_compare(x[0], x[4], false);
            at(0xf3d66);
            if (above()) { at(0xf3d68); x[0] = x[4]; }
        }
        at(0xf3d6b); flags.scalar_compare(x[3], x[1], true);
        at(0xf3d6e); s.set(eax, flags.bits() | 2u, 1, 8);
        at(0xf3d6f); flags.logic(s.reg(eax, 1, 8) & 0x44, 1);
        at(0xf3d72); if (!flags.pf) return idle();
        flags.minus(read(0xf3dbc, gp[edx] + 0x1f0, 2), 1, 2);
        at(0xf3dc4); if (!flags.zf) return return_index(0xf3e98);
        at(0xf3dca); flags.scalar_compare(x[1], x[3], false);
        at(0xf3dcd);
        if (above()) {
            s.set(eax, read(0xf3dcf, gp[esp] + 15, 1), 1, 0);
            at(0xf3dd3); flags.logic(s.reg(eax, 1, 0), 1);
            at(0xf3dd5); if (!flags.zf) return return_index(0xf3e98);
            at(0xf3ddb); gp[esi] = flags.logic(0, 4);
            return return_index(0xf3ddd);
        }
        at(0xf3de7); flags.minus(s.reg(ebx, 1, 0), 1, 1);
        at(0xf3dea);
        if (flags.sf != flags.of) {
            s.set(eax, read(0xf3dec, gp[esp] + 15, 1), 1, 0);
            at(0xf3df0); flags.logic(s.reg(eax, 1, 0), 1);
            at(0xf3df2); if (!flags.zf) return return_index(0xf3e98);
            return first();
        }
        evaluate_upshift();
        evaluate_downshift();
    }

    // Keep the selected-image stack layout. The ratio replaces the
    // throttle argument, and the transition delay reuses the gear argument.
    void interpolate() {
        x[0] = scalar(0xf3f34, gp[ebp] + 0x264);
        x[0] = _mm_mul_ss(x[0], scalar(0xf3f3c, 0x46a0d4));
        flags.scalar_compare(x[0], scalar(0xf3f44, gp[esi] + 0x378), false);
        at(0xf3f4b);
        if (!above()) {
            x[0] = scalar(0xf3f4d, gp[ebp] + 0x264);
            x[0] = _mm_mul_ss(x[0], scalar(0xf3f55, 0x449fd4));
            x[3] = scalar(0xf3f5d, gp[esi] + 0x378);
            at(0xf3f65); flags.scalar_compare(x[3], x[0], false);
            at(0xf3f68);
            if (!above()) { at(0xf3f6a); x[0] = x[3]; }
        }
        s.set(edx, read(0xf3f6d, gp[esp] + 28, 2), 2, 0);
        at(0xf3f72); flags.minus(s.reg(edx, 2, 0), 0xfffffffeu, 2);
        x[0] = _mm_div_ss(x[0], scalar(0xf3f76, gp[ebp] + 0x264));
        at(0xf3f7e);
        if (!flags.zf) {
            at(0xf3f80); gp[eax] = flags.logic(0, 4);
            at(0xf3f82); flags.minus(s.reg(ebx, 1, 0), 1, 1);
            at(0xf3f85); s.set(eax, flags.sf == flags.of, 1, 0);
            at(0xf3f88); gp[ecx] = flags.logic(0, 4);
            at(0xf3f8a); flags.minus(s.reg(edx, 2, 0), 1, 2);
            at(0xf3f8e); s.set(ecx, flags.sf == flags.of, 1, 0);
            at(0xf3f91); flags.minus(gp[ecx], gp[eax], 4);
            at(0xf3f93);
        }
        if (flags.zf) {
            at(0xf3f99); s.set(eax, flags.logic(0, 1), 1, 0);
        } else {
            at(0xf3f95); s.set(eax, 1, 1, 0);
            at(0xf3f97);
        }
        gp[ecx] = read(0xf3f9b, 0x51df54);
        x[3] = scalar(0xf3fa1, gp[ecx] + 4);
        x[3] = _mm_mul_ss(x[3], scalar(0xf3fa6, 0x46a790));
        at(0xf3fae); x[1] = _mm_sub_ss(x[1], x[0]);
        at(0xf3fb2); x[1] = _mm_mul_ss(x[1], x[3]);
        x[1] = _mm_add_ss(x[1], scalar(0xf3fb6, gp[esi] + 0x380));
        at(0xf3fbe); flags.scalar_compare(x[2], x[1], false);
        write_scalar(0xf3fc1, gp[esi] + 0x380, 1);
        at(0xf3fc9);
        if (!above()) {
            x[2] = scalar(0xf3fcb, 0x46a0d0);
            at(0xf3fd3); flags.scalar_compare(x[1], x[2], false);
            at(0xf3fd6);
        }
        if (above()) { at(0xf3fd8); x[1] = x[2]; }
        at(0xf3fdb); flags.logic(s.reg(eax, 1, 0), 1);
        write_scalar(0xf3fdd, gp[esi] + 0x380, 1);
    }

    void elapsed(Word site, Word reg, Word offset, Word compare_bytes) {
        gp[reg] = read(site, gp[esi] + offset, 1);
        at(site + 7); gp[reg] = flags.increment(gp[reg], 4, false);
        at(site + 8); flags.minus(gp[reg], 0xff, 4);
        at(site + 8 + compare_bytes);
        if (greater()) {
            at(site + 10 + compare_bytes); gp[reg] = 0xff;
        }
        store(site + 15 + compare_bytes, gp[esi] + offset, 1, gp[reg] & 0xff);
    }

    void stable() {
        gp[eax] = read(0xf400f, gp[esi] + 0x386, 1);
        at(0xf4016); gp[eax] = flags.increment(gp[eax], 4, false);
        at(0xf4017); flags.minus(gp[eax], 0xff, 4);
        store(0xf401c, gp[esi] + 0x385, 1, 0);
        at(0xf4023);
        if (greater()) { at(0xf4025); gp[eax] = 0xff; }
        at(0xf402a); flags.logic(s.reg(ebx, 1, 0), 1);
        store(0xf402c, gp[esi] + 0x386, 1, gp[eax] & 0xff);
        at(0xf4032);
        if (flags.sf != flags.of) return;
        gp[ecx] = read(0xf4038, gp[ebp] + 0x26c);
        at(0xf403e); gp[eax] = sx8(gp[ebx]);
        at(0xf4041); gp[eax] = flags.product(gp[eax], 0x44);
        at(0xf4044); gp[eax] = flags.plus(gp[eax], gp[ecx], 4);
        flags.scalar_compare(x[0], scalar(0xf4046, gp[eax] + 0x34), false);
        at(0xf404a);
        if (above()) {
            elapsed(0xf404c, ecx, 0x387, 6);
            at(0xf4067);
        } else store(0xf4069, gp[esi] + 0x387, 1, 0);
        x[1] = scalar(0xf4070, gp[eax] + 0x40);
        at(0xf4075); flags.scalar_compare(x[1], x[0], false);
        at(0xf4078);
        if (above()) {
            elapsed(0xf407e, eax, 0x388, 5);
            at(0xf4098);
        } else store(0xf4121, gp[esi] + 0x388, 1, 0);
    }

    bool delayed() {
        gp[eax] = sx16(read(0xf409d, gp[ecx] + 2, 2));
        at(0xf40a1); x[0] = _mm_cvtsi32_ss(x[0], si(gp[eax]));
        x[0] = _mm_mul_ss(x[0], scalar(0xf40a5, 0x46a12c));
        write_scalar(0xf40ad, gp[esp] + 28, 0);
        x[0] = scalar(0xf40b3, gp[esp] + 28);
        at(0xf40b9); gp[eax] = Word(_mm_cvttss_si32(x[0]));
        at(0xf40bd); flags.minus(gp[eax], 1, 4);
        at(0xf40c0);
        if (!greater()) { at(0xf40c2); gp[eax] = 1; }
        s.set(ecx, read(0xf40c7, gp[esi] + 0x385, 1), 1, 0);
        at(0xf40cd); flags.logic(s.reg(ecx, 1, 0), 1);
        at(0xf40cf);
        if (flags.zf) {
            store(0xf40d1, gp[esi] + 0x38c, 1, gp[edx] & 0xff);
            store(0xf40d7, gp[esi] + 0x385, 1, 1);
            at(0xf40de);
            return true;
        }
        at(0xf40e0); gp[edx] = s.reg(ecx, 1, 0);
        at(0xf40e3); flags.minus(gp[edx], gp[eax], 4);
        at(0xf40e5);
        if (!flags.zf) {
            at(0xf40f5); s.set(ecx, flags.increment(s.reg(ecx, 1, 0), 1, false), 1, 0);
            store(0xf40f7, gp[esi] + 0x385, 1, gp[ecx] & 0xff);
            at(0xf40fd);
            return true;
        }
        s.set(eax, read(0xf40e7, gp[esi] + 0x38c, 1), 1, 0);
        store(0xf40ed, gp[esi] + 0x38b, 1, gp[eax] & 0xff);
        at(0xf40f3);
        return false;
    }

    void transition() {
        at(0xf3fe5);
        bool immediate = !flags.zf;
        if (!immediate) {
            at(0xf3feb); flags.minus(s.reg(ebx, 1, 0), 0xff, 1);
            at(0xf3fee);
            if (flags.zf) {
                at(0xf3ff0); flags.minus(s.reg(edx, 2, 0), s.reg(edi, 2, 0), 2);
                at(0xf3ff3); immediate = !flags.zf;
            }
        }
        if (immediate) store(0xf40ff, gp[esi] + 0x38b, 1, gp[edx] & 0xff);
        else {
            flags.minus(read(0xf3ff9, gp[esi] + 0x38c, 1), 0xfe, 1);
            at(0xf4000);
            if (flags.zf) {
                at(0xf4006); flags.minus(s.reg(edx, 2, 0), s.reg(edi, 2, 0), 2);
                at(0xf4009);
                if (flags.zf) return stable();
            }
            if (delayed()) return;
        }
        store(0xf4105, gp[esi] + 0x38c, 1, 0xfe);
        store(0xf410c, gp[esi] + 0x386, 1, 0);
        store(0xf4113, gp[esi] + 0x387, 1, 0);
        store(0xf411a, gp[esi] + 0x385, 1, 0);
        store(0xf4121, gp[esi] + 0x388, 1, 0);
    }

    template<class Torque> void integrate(Torque torque) {
        s.set(eax, read(0xf4128, gp[esi] + 0x38b, 1), 1, 0);
        at(0xf412e); flags.logic(s.reg(eax, 1, 0), 1);
        at(0xf4130);
        if (flags.sf != flags.of) {
            x[0] = scalar(0xf41bb, gp[esi] + 0x378);
            x[0] = _mm_mul_ss(x[0], scalar(0xf41c3, 0x46a2bc));
        } else {
            gp[ecx] = read(0xf4136, gp[esi] + 0x378);
            gp[ebx] = read(0xf413c, gp[esp] + 20);
            at(0xf4140); s.set(edx, sx8(gp[eax]), 2, 0);
            push(0xf4144, gp[ecx]);
            push(0xf4145, gp[edx]);
            push(0xf4146, 0xf414b); torque(s);
            x[1] = scalar(0xf414b, gp[esi] + 0x37c);
            x[1] = _mm_mul_ss(x[1], scalar(0xf4153, gp[esp] + 24));
            gp[eax] = read(0xf4159, 0x51df54);
            at(0xf415e); x[1] = _mm_add_ss(x[1], x[0]);
            x[1] = _mm_div_ss(x[1], scalar(0xf4162, gp[ebp] + 0x260));
            x[1] = _mm_mul_ss(x[1], scalar(0xf416a, gp[eax] + 4));
            x[1] = _mm_add_ss(x[1], scalar(0xf416f, gp[esi] + 0x378));
            write_scalar(0xf4177, gp[esi] + 0x378, 1);
            x[0] = scalar(0xf417f, gp[ebp] + 0x264);
            x[0] = _mm_mul_ss(x[0], scalar(0xf4187, 0x46a12c));
            at(0xf418f); flags.scalar_compare(x[0], x[1], false);
            at(0xf4192);
            if (!above()) {
                x[0] = scalar(0xf4194, gp[ebp] + 0x264);
                x[0] = _mm_mul_ss(x[0], scalar(0xf419c, 0x46a35c));
                at(0xf41a4); flags.scalar_compare(x[1], x[0], false);
                at(0xf41a7);
                if (!above()) {
                    pop(0xf41a9, edi);
                    pop(0xf41aa, ebx);
                    at(0xf41ab); x[0] = x[1];
                    write_scalar(0xf41ae, gp[esi] + 0x378, 0);
                    pop(0xf41b6, esi);
                    pop(0xf41b7, ebp);
                    return finish(0xf41b8, 12);
                }
            }
        }
        pop(0xf41cb, edi);
        write_scalar(0xf41cc, gp[esi] + 0x378, 0);
        pop(0xf41d4, ebx);
        pop(0xf41d5, esi);
        pop(0xf41d6, ebp);
        finish(0xf41d7, 12);
    }

    template<class Recent, class Ratio, class Torque>
    void update(Recent recent_check, Ratio lookup, Torque torque) {
        gp[ecx] = read(0xf3eb0, gp[esp] + 4);
        gp[edx] = read(0xf3eb4, 0x4ecbd0);
        gp[edx] = read(0xf3eba, gp[edx] + 0x44);
        at(0xf3ebd); gp[eax] = gp[ecx];
        at(0xf3ebf); gp[eax] = flags.logic(gp[eax] & 0xffff, 4);
        at(0xf3ec4); gp[eax] *= 3;
        push(0xf3ec7, gp[ebp]);
        push(0xf3ec8, gp[esi]);
        gp[esi] = read(0xf3ec9, gp[edx] + gp[eax] * 4 + 8);
        gp[eax] = read(0xf3ecd, gp[esi]);
        gp[edx] = read(0xf3ecf, 0x4f0414);
        at(0xf3ed5); gp[eax] = flags.logic(gp[eax] & 0xffff, 4);
        at(0xf3eda); gp[eax] = flags.shift(gp[eax], 4, 4);
        gp[ebp] = read(0xf3edd, gp[eax] + gp[edx] + 8);
        x[0] = scalar(0xf3ee1, gp[ebp] + 0x264);
        flags.scalar_compare(x[0], scalar(0xf3ee9, 0x46a180), false);
        at(0xf3ef0);
        if (!above()) {
            pop(0xf41d5, esi);
            pop(0xf41d6, ebp);
            return finish(0xf41d7, 12);
        }
        s.set(eax, read(0xf3ef6, gp[esi] + 0x385, 1), 1, 0);
        at(0xf3efc); flags.logic(s.reg(eax, 1, 0), 1);
        at(0xf3efe); x[2] = _mm_setzero_ps();
        at(0xf3f01);
        if (flags.zf) {
            at(0xf3f03); gp[eax] = gp[ecx];
            push(0xf3f05, 0xf3f0a); recent_check(s);
            at(0xf3f0a); flags.logic(s.reg(eax, 1, 0), 1);
            x[1] = scalar(0xf3f0c, gp[esp] + 16);
            at(0xf3f12);
        }
        if (!flags.zf) { at(0xf3f14); x[1] = x[2]; }
        gp[ecx] = read(0xf3f17, gp[esp] + 12);
        push(0xf3f1b, gp[ebx]);
        s.set(ebx, read(0xf3f1c, gp[esi] + 0x38b, 1), 1, 0);
        push(0xf3f22, gp[edi]);
        at(0xf3f23); s.set(edi, sx8(gp[ebx]), 2, 0);
        at(0xf3f27); gp[eax] = gp[edi];
        push(0xf3f29, 0xf3f2e); lookup(s);
        write_scalar(0xf3f2e, gp[esp] + 24, 0);
        interpolate();
        transition();
        integrate(torque);
    }
};

} // namespace halo2::native_vehicle_motion_updates
