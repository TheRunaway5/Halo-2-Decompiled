#pragma once
#include "physics/runtime/native_tu15_update_service.hpp"

namespace halo2::native_update_common::actions {
using moves::add_ss;

// D9A30. A single radial request may reach the object's parent and a
// linked object. The hit record is shared across those calls. Re-read
// handles, mutable flags, distances and tag data at each source boundary.
template<Word Entry, class State, class Route>
struct RadialTargetService : Service<Entry, State, Route> {
    static_assert(Entry == 0xd9a30);
    using Base = Service<Entry, State, Route>;
    using Base::f; using Base::s; using Base::g; using Base::flags; using Base::pop;
    using Base::object_offset; using Base::tag; using Base::call;
    decltype((s.xmm)) x = s.xmm;
    static constexpr Word handle = 0x6c, propagate = 0x70, selected = 0x68;
    static constexpr Word body = 20, model = 36, closest = 40, normal = 52;
    static constexpr Word one = 0x46a0d0, tolerance = 0x46a0ec;
    struct Hit {
        Word definition, flags;
        std::byte reserved[40];
        float origin[3], direction[3], impulse[3];
        float fraction, player_fraction, cone, distance, radial;
        Word inside;
        float axis[3];
    };
    static_assert(offsetof(Hit, axis) == 0x6c && offsetof(Hit, distance) == 0x60);

    bool select() {
        g[edi] = f.read(0xd9a40, g[esp] + handle);
        f.object_table(0xd9a44);
        g[eax] = flags.shift(object_offset(g[edi]), 2, 4);
        f.store(0xd9a5a, g[esp] + 32, g[eax]);
        g[eax] = f.read(0xd9a5e, g[edx] + g[eax] + 8);
        f.store(0xd9a62, g[esp] + body, g[eax]);
        f.push(0xd9a66, g[ebp]);
        g[eax] = g[edi];
        call(0xd9a69, 0xd9830);
        f.push(0xd9a6e, g[ebp]);
        f.push(0xd9a6f, g[edi]);
        g[esi] = g[esp] + 0x70;
        f.store(0xd9a74, g[esp] + 0x70, g[eax], 1);
        call(0xd9a78, 0xd9910);
        f.store(0xd9a7d, g[esp] + 19, g[eax], 1);
        s.set(eax, f.read(0xd9a81, g[esp] + selected, 1), 1);
        return flags.logic(g[eax], 1) != 0;
    }

    void find_closest() {
        g[ecx] = g[edi];
        call(0xd9a8f, 0xd80a0);
        g[ecx] = f.read(0xd9a94, g[ebp] + offsetof(Hit, definition));
        g[edx] = f.read(0xd9a97, moves::animation::globals::tag_instances);
        g[ecx] = flags.logic(g[ecx] & 0xffff, 4);
        f.store(0xd9aa3, g[esp] + model, g[eax]);
        g[ecx] = flags.shift(g[ecx], 4, 4);
        g[eax] = tag(0xd9aaa, g[edx], g[ecx]);
        f.store(0xd9aae, g[esp] + 28, g[eax]);
        g[eax] = f.read(0xd9ab2, g[esp] + handle);
        g[esi] = g[ebp] + offsetof(Hit, origin);
        f.push(0xd9ab9, g[esi]);
        g[edi] = g[esp] + 56;
        g[ebx] = g[esp] + 44;
        f.store(0xd9ac2, g[esp] + 108, 0, 1);
        call(0xd9ac7, 0xbd020);
        x[0] = f.scalar(0xd9acc, g[esp] + closest);
        x[0] = _mm_sub_ss(x[0], f.scalar(0xd9ad2, g[esi]));
        g[ebx] = g[ebp] + offsetof(Hit, direction);
        f.write_scalar(0xd9ad9, g[ebx], x[0]);
        x[0] = f.scalar(0xd9add, g[esp] + closest + 4);
        x[0] = _mm_sub_ss(x[0], f.scalar(0xd9ae3, g[esi] + 4));
        f.write_scalar(0xd9ae8, g[ebx] + 4, x[0]);
        x[0] = f.scalar(0xd9aed, g[esp] + closest + 8);
        x[0] = _mm_sub_ss(x[0], f.scalar(0xd9af3, g[esi] + 8));
        g[eax] = g[ebx];
        f.write_scalar(0xd9afa, g[ebx] + 8, x[0]);
        call(0xd9aff, 0x30bd0);
        g[ecx] = f.read(0xd9b04, g[esp] + body);
        f.write_scalar(0xd9b08, g[ebp] + offsetof(Hit, distance), x[0]);
        g[eax] = f.read(0xd9b0d, g[ecx] + 0xb4);
    }

    bool center_from_cluster() {
        g[ecx] = f.read(0xd9b32, 0x52be5c);
        g[eax] = flags.logic(g[eax] & 0xffff, 4);
        g[edi] = g[eax]*5;
        g[eax] = f.read(0xd9b40, g[ecx] + 0x44);
        g[edi] = flags.shift(g[edi], 5, 4);
        g[edi] = flags.plus(g[edi], g[eax], 4);
        if (flags.zf) return false;
        g[eax] = f.read(0xd9b4a, g[edi] + 0x74);
        if (!flags.logic(g[eax], 4)) return false;
        g[ecx] = g[edi];
        call(0xd9b53, 0xd9a00);
        if (flags.logic(g[eax], 1)) return false;
        g[edx] = f.read(0xd9b5c, g[edi] + 0x70);
        g[eax] = f.read(0xd9b5f, g[edx] + 64);
        g[eax] = f.read(0xd9b62, g[eax] + 60);
        const Fields center(s.memory, g[eax] + 112, 12);
        x[2] = _mm_set_ss(fp::f(f.field(0xd9b65, center, 0)));
        x[1] = _mm_set_ss(fp::f(f.field(0xd9b6a, center, 4)));
        x[0] = _mm_set_ss(fp::f(f.field(0xd9b6f, center, 8)));
        g[eax] = flags.plus(g[eax], 112, 4);
        return true;
    }

    void center_from_object() {
        g[ecx] = f.read(0xd9b79, g[esp] + body);
        g[ecx] = flags.plus(g[ecx], 48, 4);
        {
            const Fields center(s.memory, g[ecx], 12);
            g[edx] = f.field(0xd9b80, center, 0);
            g[eax] = f.field(0xd9b82, center, 4);
            g[ecx] = f.field(0xd9b85, center, 8);
        }
        f.store(0xd9b88, g[esp] + 64, g[edx]);
        x[2] = f.scalar(0xd9b8c, g[esp] + 64);
        f.store(0xd9b92, g[esp] + 68, g[eax]);
        x[1] = f.scalar(0xd9b96, g[esp] + 68);
        f.store(0xd9b9c, g[esp] + 72, g[ecx]);
        x[0] = f.scalar(0xd9ba0, g[esp] + 72);
    }

    void impulse() {
        if (!flags.minus(g[eax], none, 4)) {
            f.reached(1);
            g[eax] = g[ebx];
            g[ecx] = f.read(0xd9b1a, g[eax]);
            g[edx] = g[ebp] + offsetof(Hit, impulse);
            f.store(0xd9b1f, g[edx], g[ecx]);
            {
                const Fields direction(s.memory, g[eax] + 4, 8);
                g[ecx] = f.field(0xd9b21, direction, 0);
                g[eax] = f.field(0xd9b24, direction, 4);
            }
            f.store(0xd9b27, g[edx] + 4, g[ecx]);
            f.store(0xd9b2a, g[edx] + 8, g[eax]);
            x[1] = _mm_setzero_ps();
            return;
        }
        if (!center_from_cluster()) center_from_object();
        x[2] = _mm_sub_ss(x[2], f.scalar(0xd9ba6, g[esi]));
        g[edi] = g[ebp] + offsetof(Hit, impulse);
        f.write_scalar(0xd9bad, g[edi], x[2]);
        x[1] = _mm_sub_ss(x[1], f.scalar(0xd9bb1, g[esi] + 4));
        f.write_scalar(0xd9bb6, g[edi] + 4, x[1]);
        x[0] = _mm_sub_ss(x[0], f.scalar(0xd9bbb, g[esi] + 8));
        g[eax] = g[edi];
        f.write_scalar(0xd9bc2, g[edi] + 8, x[0]);
        call(0xd9bc7, 0x30bd0);
        x[2] = f.scalar(0xd9bcc, g[esi] + 8);
        x[2] = _mm_sub_ss(x[2], f.scalar(0xd9bd1, g[esp] + closest + 8));
        x[1] = f.scalar(0xd9bd7, g[esi] + 4);
        x[1] = _mm_sub_ss(x[1], f.scalar(0xd9bdc, g[esp] + closest + 4));
        x[0] = f.scalar(0xd9be2, g[esi]);
        x[0] = _mm_sub_ss(x[0], f.scalar(0xd9be6, g[esp] + closest));
        x[3] = mul_ss(x[2], x[2]);
        x[2] = mul_ss(x[1], x[1]);
        x[1] = mul_ss(x[0], x[0]);
        x[0] = f.scalar(0xd9c01, 0x46a6e0);
        x[3] = add_ss(add_ss(x[3], x[2]), x[1]);
        flags.scalar_compare(x[0], x[3], false);
        if (!flags.cf && !flags.zf) {
            f.reached(2);
            x[1] = _mm_setzero_ps();
            x[4] = f.scalar(0xd9c19, g[edi]);
            x[0] = x[1];
            x[0] = _mm_sub_ss(x[0], f.scalar(0xd9c20, g[esp] + normal));
            x[4] = add_ss(x[4], x[0]);
            f.write_scalar(0xd9c2a, g[esp] + normal, x[0]);
            f.write_scalar(0xd9c30, g[edi], x[4]);
            x[0] = f.scalar(0xd9c34, g[edi] + 4);
            x[2] = x[1];
            x[2] = _mm_sub_ss(x[2], f.scalar(0xd9c3c, g[esp] + normal + 4));
            x[0] = add_ss(x[0], x[2]);
            f.write_scalar(0xd9c46, g[edi] + 4, x[0]);
            x[0] = f.scalar(0xd9c4b, g[edi] + 8);
            x[3] = x[1];
            x[3] = _mm_sub_ss(x[3], f.scalar(0xd9c53, g[esp] + normal + 8));
            x[0] = add_ss(x[0], x[3]);
            f.write_scalar(0xd9c5d, g[esp] + normal + 4, x[2]);
            f.write_scalar(0xd9c63, g[esp] + normal + 8, x[3]);
            f.write_scalar(0xd9c69, g[edi] + 8, x[0]);
        } else {
            f.reached(3);
            x[0] = f.scalar(0xd9c70, g[edi]);
            x[0] = add_ss(x[0], f.scalar(0xd9c74, g[ebx]));
            f.write_scalar(0xd9c78, g[edi], x[0]);
            x[0] = f.scalar(0xd9c7c, g[edi] + 4);
            x[0] = add_ss(x[0], f.scalar(0xd9c81, g[ebx] + 4));
            f.write_scalar(0xd9c86, g[edi] + 4, x[0]);
            x[0] = f.scalar(0xd9c8b, g[edi] + 8);
            x[0] = add_ss(x[0], f.scalar(0xd9c90, g[ebx] + 8));
            g[eax] = g[edi];
            f.write_scalar(0xd9c97, g[edi] + 8, x[0]);
            call(0xd9c9c, 0x30bd0);
            x[1] = _mm_setzero_ps();
        }
    }

    bool directional() {
        g[esi] = f.read(0xd9ca4, g[esp] + 28);
        x[0] = f.scalar(0xd9ca8, g[esi] + 44);
        flags.scalar_compare(x[0], x[1], true);
        s.set(eax, flags.bits() | 2, 1, 8);
        flags.logic((g[eax] >> 8) & 0x44, 1);
        if (!flags.pf) return false;

        // The unit-vector check uses extended precision and up to five
        // temporary slots. A nearly full x87 stack may fault on any push.
        auto &st = s.fp;
        const Fields axis(s.memory, g[ebp] + offsetof(Hit, axis), 12);
        st.push(fp::ext(fp::f(f.field(0xd9cba, axis, 8))));
        st.push(fp::ext(fp::f(f.field(0xd9cbd, axis, 4))));
        st.push(fp::ext(fp::f(f.field(0xd9cc0, axis, 0))));
        f.position(0xd9cc3);
        st.push(st.st(0));
        st.st(0) = fp::mul(st.st(0), st.st(1));
        f.position(0xd9cc7);
        st.push(st.st(2));
        st.st(0) = fp::mul(st.st(0), st.st(3));
        st.st(1) = fp::add(st.st(1), st.st(0));
        st.pop();
        f.position(0xd9ccd);
        st.push(st.st(3));
        st.st(0) = fp::mul(st.st(0), st.st(4));
        st.st(1) = fp::add(st.st(1), st.st(0));
        st.pop();
        st.st(0) = fp::sub(fp::ext(fp::f(f.read(0xd9cd3, one))), st.st(0));
        st.st(3) = std::fabs(st.st(0));
        st.pop();
        st.pop();
        st.pop();
        st.push(fp::ext(fp::f(f.read(0xd9ce1, tolerance))));
        std::swap(st.st(0), st.st(1));
        s.compare_and_pop(st.st(1));
        st.pop();
        return flags.cf || flags.zf;
    }

    void angle() {
        constexpr Word axis = offsetof(Hit, axis);
        x[0] = f.scalar(0xd9cf3, g[ebp] + axis + 8);
        x[0] = mul_ss(x[0], f.scalar(0xd9cf8, g[ebx] + 8));
        x[1] = f.scalar(0xd9cfd, g[ebp] + axis + 4);
        x[1] = mul_ss(x[1], f.scalar(0xd9d02, g[ebx] + 4));
        x[0] = add_ss(x[0], x[1]);
        x[1] = f.scalar(0xd9d0b, g[ebp] + axis);
        x[1] = mul_ss(x[1], f.scalar(0xd9d10, g[ebx]));
        x[0] = add_ss(x[0], x[1]);
        x[1] = f.scalar(0xd9d18, 0x46a0dc);
        flags.scalar_compare(x[1], x[0], false);
        if (!flags.cf && !flags.zf) {
            f.write_scalar(0xd9d25, g[esp] + 24, x[1]);
        } else {
            x[1] = f.scalar(0xd9d2d, one);
            flags.scalar_compare(x[0], x[1], false);
            f.write_scalar(0xd9d38, g[esp] + 24, x[1]);
            if (flags.cf || flags.zf) f.write_scalar(0xd9d40, g[esp] + 24, x[0]);
        }
        auto &st = s.fp;
        st.push(fp::ext(fp::f(f.read(0xd9d46, g[esp] + 24))));
        call(0xd9d4a, 0x32ccd8);
        x[3] = f.scalar(0xd9d4f, one);
        f.position(0xd9d57);
        f.store(0xd9d57, g[esp] + 28, fp::u(fp::spill(st.st(0))));
        st.pop();
        st.push(fp::ext(fp::f(f.read(0xd9d5b, g[esi] + 40))));
        st.st(0) = fp::add(st.st(0), fp::ext(fp::f(f.read(0xd9d5e, tolerance))));
        st.push(fp::ext(fp::f(f.read(0xd9d64, g[esp] + 28))));
        std::swap(st.st(0), st.st(1));
        s.compare_and_pop(st.st(1));
        st.pop();
    }

    bool within_cone() {
        if (!directional()) {
            x[3] = f.scalar(0xd9ded, one);
            return true;
        }
        f.reached(4);
        angle();
        if (flags.cf || flags.zf) {
            x[0] = f.scalar(0xd9d70, g[esi] + 44);
            x[1] = f.scalar(0xd9d75, g[esp] + 28);
            flags.scalar_compare(x[0], x[1], false);
            if (flags.cf || flags.zf) {
                x[0] = _mm_setzero_ps();
                s.set(eax, 1, 1);
                x[1] = x[0];
                return false;
            }
            x[0] = _mm_sub_ss(x[0], f.scalar(0xd9d80, g[esi] + 40));
            x[1] = _mm_sub_ss(x[1], f.scalar(0xd9d85, g[esi] + 40));
            x[1] = _mm_div_ss(x[1], x[0]);
            x[0] = _mm_sub_ss(x[3], x[1]);
            x[1] = _mm_setzero_ps();
            flags.scalar_compare(x[1], x[0], false);
            if (!flags.cf && !flags.zf) x[0] = x[1];
            else {
                flags.scalar_compare(x[0], x[3], false);
                if (!flags.cf && !flags.zf) x[0] = x[3];
            }
            f.write_scalar(0xd9daa, g[ebp] + offsetof(Hit, cone), x[0]);
        }
        x[1] = _mm_setzero_ps();
        return true;
    }
    void attenuation() {
        if (within_cone()) {
            x[2] = f.scalar(0xd9db2, g[esi] + 4);
            x[2] = _mm_sub_ss(x[2], f.scalar(0xd9db7, g[esi]));
            flags.scalar_compare(x[2], x[1], false);
            x[0] = x[3];
            if (!flags.cf && !flags.zf) {
                x[4] = f.scalar(0xd9dc3, g[ebp] + offsetof(Hit, distance));
                x[4] = _mm_sub_ss(x[4], f.scalar(0xd9dc8, g[esi]));
                x[4] = _mm_div_ss(x[4], x[2]);
                x[0] = _mm_sub_ss(x[0], x[4]);
                flags.scalar_compare(x[1], x[0], false);
                if (!flags.cf && !flags.zf) {
                    f.store(0xd9dd9, g[esp] + selected, 1, 1);
                    x[0] = x[1];
                } else {
                    flags.scalar_compare(x[0], x[3], false);
                    if (!flags.cf && !flags.zf) x[0] = x[3];
                }
            }
            s.set(eax, f.read(0xd9dff, g[esp] + selected, 1), 1);
        }
        flags.logic(g[eax], 1);
        f.write_scalar(0xd9e05, g[ebp] + offsetof(Hit, radial), x[0]);
        f.write_scalar(0xd9e0a, g[ebp] + offsetof(Hit, player_fraction), x[0]);
        if (!flags.zf) {
            g[eax] = f.read(0xd9e11, g[ebp] + offsetof(Hit, flags));
            g[eax] = flags.logic(g[eax] | 0x2000, 4);
            f.write_scalar(0xd9e19, g[ebp] + offsetof(Hit, cone), x[1]);
            f.store(0xd9e1e, g[ebp] + offsetof(Hit, flags), g[eax]);
        }
        if (!flags.logic(f.read(0xd9e21, g[esi] + 12, 1) & 1, 1))
            f.write_scalar(0xd9e27, g[ebp] + offsetof(Hit, fraction), x[0]);
    }

    void player_weight() {
        x[2] = f.scalar(0xd9e2c, g[esi] + 100);
        flags.scalar_compare(x[2], x[1], false);
        if (flags.cf || flags.zf) return;
        g[eax] = f.read(0xd9e36, g[esp] + handle);
        f.push(0xd9e3a, 3);
        call(0xd9e3c, 0xbcdf0);
        if (!flags.logic(g[eax], 4) || !flags.minus(f.read(0xd9e45, g[eax] + 0x13c), none, 4)) {
            f.write_scalar(0xd9e7e, g[ebp] + offsetof(Hit, player_fraction), x[1]);
            return;
        }
        x[2] = f.scalar(0xd9e4e, g[ebp] + offsetof(Hit, distance));
        x[2] = _mm_div_ss(x[2], f.scalar(0xd9e53, g[esi] + 100));
        flags.scalar_compare(x[1], x[2], false);
        if (!flags.cf && !flags.zf) {
            x[2] = x[1];
            x[3] = _mm_sub_ss(x[3], x[2]);
            f.write_scalar(0xd9e64, g[ebp] + offsetof(Hit, player_fraction), x[3]);
        } else {
            flags.scalar_compare(x[2], x[3], false);
            if (!flags.cf && !flags.zf) x[2] = x[3];
            x[3] = _mm_sub_ss(x[3], x[2]);
            f.write_scalar(0xd9e77, g[ebp] + offsetof(Hit, player_fraction), x[3]);
        }
    }
    bool in_range() {
        x[2] = f.scalar(0xd9e83, g[esi] + 104);
        flags.scalar_compare(x[2], f.scalar(0xd9e88, g[ebp] + offsetof(Hit, distance)), false);
        g[eax] = !flags.cf && !flags.zf ? 1 : flags.logic(0, 4);
        flags.scalar_compare(x[0], x[1], false);
        f.store(0xd9e9a, g[ebp] + offsetof(Hit, inside), g[eax], 1);
        if ((!flags.cf && !flags.zf) || flags.logic(g[eax], 1)) return true;
        x[0] = f.scalar(0xd9ea3, g[ebp] + offsetof(Hit, player_fraction));
        flags.scalar_compare(x[0], x[1], false);
        return !flags.cf && !flags.zf;
    }

    bool blocked() {
        s.set(eax, f.read(0xd9eb1, g[esp] + propagate, 1), 1);
        if (flags.logic(g[eax], 1)) return false;
        g[ebx] = f.read(0xd9eb9, g[esp] + handle);
        f.push(0xd9ebd, g[ebp]);
        g[esi] = g[esp] + 44;
        call(0xd9ec2, 0xd94e0);
        if (flags.logic(g[eax], 1)) return true;
        x[1] = _mm_setzero_ps();
        return false;
    }

    void local_feedback() {
        g[ecx] = f.read(0xd9ee2, g[esp] + body);
        s.set(ecx, f.read(0xd9ee6, g[ecx] + 0xaa, 1), 1);
        g[eax] = flags.shift(1, g[ecx] & 255, 4);
        if (!flags.logic(g[eax] & 3, 1)) return;
        g[edi] = f.read(0xd9efb, g[ebp] + offsetof(Hit, definition));
        if (!flags.minus(g[edi], none, 4)) return;
        g[edx] = f.read(0xd9f07, moves::object::globals::object_headers);
        g[eax] = f.read(0xd9f0d, g[edx] + 68);
        g[ecx] = f.read(0xd9f10, g[esp] + 32);
        g[esi] = f.read(0xd9f14, g[eax] + g[ecx] + 8);
        g[eax] = f.read(0xd9f18, g[esp] + handle);
        call(0xd9f1c, 0x1509b0);
        g[ebx] = flags.logic(none, 4);
        if (!flags.minus(g[eax], g[ebx], 4)) return;
        g[eax] = f.read(0xd9f2c, g[esp] + handle);
        call(0xd9f30, 0x1509b0);
        g[edx] = f.read(0xd9f35, 0x4f54f4);
        g[ecx] = f.read(0xd9f3b, g[edx] + 68);
        g[eax] = flags.product(flags.logic(g[eax] & 0xffff, 4), 0x21c);
        g[eax] = signed_word(f.read(0xd9f49, g[eax] + g[ecx] + 40, 2));
        if (!flags.minus(g[eax], g[ebx], 4)) return;
        f.reached(5);
        g[edx] = flags.logic(0, 4);
        f.store(0xd9f58, g[esp] + 80, g[edx]);
        f.push(0xd9f5c, g[edx]);
        f.push(0xd9f5d, fp::u(1.f));
        f.push(0xd9f62, fp::u(1.f));
        f.store(0xd9f67, g[esp] + 96, g[edx]);
        g[ecx] = g[esp] + 88;
        f.push(0xd9f6f, g[ecx]);
        g[edx] = g[esp] + 104;
        x[0] = x[1];
        x[0] = _mm_sub_ss(x[0], f.scalar(0xd9f77, g[esi] + 0x168));
        f.push(0xd9f7f, g[edx]);
        f.write_scalar(0xd9f80, g[esp] + 96, x[0]);
        x[0] = x[1];
        x[0] = _mm_sub_ss(x[0], f.scalar(0xd9f89, g[esi] + 0x16c));
        x[1] = _mm_sub_ss(x[1], f.scalar(0xd9f91, g[esi] + 0x170));
        f.push(0xd9f99, g[edi]);
        f.push(0xd9f9a, g[eax]);
        f.store(0xd9f9b, g[esp] + 116, g[ebx]);
        f.store(0xd9f9f, g[esp] + 120, g[ebx]);
        f.store(0xd9fa3, g[esp] + 124, g[ebx], 2);
        f.store(0xd9fa8, g[esp] + 126, 0, 2);
        f.write_scalar(0xd9faf, g[esp] + 108, x[0]);
        f.write_scalar(0xd9fb5, g[esp] + 112, x[1]);
        call(0xd9fbb, 0x156840);
    }

    void apply() {
        f.reached(6);
        g[eax] = f.read(0xd9fc2, g[esp] + handle);
        f.push(0xd9fc6, 0);
        f.push(0xd9fc8, none);
        f.push(0xd9fca, none);
        f.push(0xd9fcc, none);
        f.push(0xd9fce, g[eax]);
        f.push(0xd9fcf, g[ebp]);
        call(0xd9fd0, 0xda0d0);
        s.set(eax, f.read(0xd9fd5, g[esp] + 19, 1), 1);
        if (flags.logic(g[eax], 1)) {
            const Word address = g[ebp] + offsetof(Hit, flags);
            f.store(0xd9fdd, address, flags.logic(f.read(0xd9fdd, address) | 0x40, 4));
        }
        g[eax] = f.read(0xd9fe1, g[esp] + model);
        if (!flags.logic(g[eax], 4) || !flags.logic(f.read(0xd9fe9, g[eax], 1) & 8, 1)) return;
        g[ecx] = f.read(0xd9fee, g[esp] + body);
        g[eax] = f.read(0xd9ff2, g[ecx] + 16);
        if (!flags.minus(g[eax], none, 4)) return;
        f.reached(7);
        f.push(0xd9ffa, 1);
        f.push(0xd9ffc, g[eax]);
        f.push(0xd9ffd, g[ebp]);
        call(0xd9ffe, 0xd9a30);
    }
    bool parent() {
        s.set(eax, f.read(0xda003, g[esp] + propagate, 1), 1);
        if (!flags.logic(g[eax], 1)) return false;
        g[edx] = f.read(0xda00b, g[esp] + body);
        g[eax] = f.read(0xda00f, g[edx] + 12);
        if (!flags.minus(g[eax], none, 4)) return false;
        f.reached(8);
        f.store(0xda017, g[esp] + propagate, 1, 1);
        f.store(0xda01c, g[esp] + handle, g[eax]);
        return true;
    }
    Word run() {
        g[esp] = flags.minus(g[esp], 84, 4);
        f.push(0xd9a33, g[ebx]);
        f.push(0xd9a34, g[ebp]);
        g[ebp] = f.read(0xd9a35, g[esp] + 96);
        f.push(0xd9a39, g[esi]);
        f.push(0xd9a3a, g[edi]);
        do {
            if (!select()) continue;
            f.reached(0);
            find_closest();
            impulse();
            attenuation();
            player_weight();
            if (!in_range()) continue;
            if (blocked()) break;
            g[edx] = f.read(0xd9ed2, 0x4f3218);
            if (!flags.minus(f.read(0xd9ed8, g[edx] + 12, 1), 4, 1)) local_feedback();
            else apply();
        } while (parent());
        const Fields saved(s.memory, g[esp], 16);
        g[edi] = f.pop(0xda025, saved);
        g[esi] = f.pop(0xda026, saved);
        g[ebp] = f.pop(0xda027, saved);
        g[ebx] = f.pop(0xda028, saved);
        return f.finish(0xda02c, 84, 12, Fields(s.memory, g[esp] + 84, 4));
    }
};
} // namespace halo2::native_update_common::actions
