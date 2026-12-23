#pragma once

#include "gameplay/native_tu15_x87_helpers.hpp"
#include "physics/runtime/native_tu15_frame_perpendicular.hpp"
#include "physics/runtime/native_tu15_motion_call.hpp"

namespace halo2::native_object_motion_tail::object_state {
namespace fp = physics_step_detail;

enum Path : unsigned {
    refresh, skip_refresh, no_mode, query_mode, mode_first, mode_second, mode_other,
    axis_above, axis_below, axis_valid, axis_small, random_axis, fixed_state, default_state,
    timed_clear, timed_default, timed_local, projected, projected_forward, horizontal,
    horizontal_forward, side_positive, side_negative, blocked_state, blocked_mode,
    blocked_bit, within_limit, blocked_definition, turn_requested, negate_sine, turn_in_plane,
    turn_xy, short_projection, realigned, realigned_xy, partial_turn, no_attached, inactive_attached,
    small_turn, empty_nodes, turn_nodes, preserve_direction, target_slot, first_missing,
    second_missing, angle_low, angle_middle, angle_high, extra_angle, skip_direction, inactive_state,
    path_count
};
static_assert(path_count <= 64);
inline std::atomic<std::uint64_t> coverage{};

// DF880 passes the same live object to E2720 and, on the transition path,
// E6620. Nothing read through the World before a call is assumed stable
// after the child returns unless the original held it in a register.
template<Word Entry, class State, class Route> struct ObjectUpdate : MotionCall<State, Route> {
    using MotionCall<State, Route>::MotionCall;
    using MotionCall<State, Route>::s;
    using MotionCall<State, Route>::gp;
    using MotionCall<State, Route>::flags;
    using MotionCall<State, Route>::reached;
    using MotionCall<State, Route>::read;
    using MotionCall<State, Route>::store;
    using MotionCall<State, Route>::push;
    using MotionCall<State, Route>::pop;
    using MotionCall<State, Route>::child;
    using MotionCall<State, Route>::signed_byte;
    using MotionCall<State, Route>::signed_short;
    using MotionCall<State, Route>::less;
    using MotionCall<State, Route>::load;
    using MotionCall<State, Route>::slot;
    using MotionCall<State, Route>::save;
    using MotionCall<State, Route>::scalar;
    using MotionCall<State, Route>::spill;
    using MotionCall<State, Route>::extend;
    using MotionCall<State, Route>::round_time;
    using MotionCall<State, Route>::finish;
    using MotionCall<State, Route>::write_scalar;

    long double number(Word pc, Word at) {
        return fp::ext(std::bit_cast<float>(load(pc, at)));
    }

    void round_top(Word pc, Word offset) {
        this->at(pc);
        save(pc, offset, std::bit_cast<Word>(fp::spill(s.fp.st(0))));
        s.fp.pop();
    }

    void angle_component(bool cosine) {
        std::uint16_t status;
        auto &angle = s.fp.st(0);
        angle = cosine ? native_tu15_x87::fcos(angle, status) : native_tu15_x87::fsin(angle, status);
        s.fp.status = (s.fp.status & ~0x600u) | (status & 0x600u);
    }

    // The original first stores the updated random seed, then writes the
    // high word as a signed dword and reads it back for the x87 conversion.
    void random_fraction(Word start, Word offset) {
        gp[eax] = load(start, gp[ebx]);
        gp[eax] = flags.product(gp[eax], 0x19660du);
        gp[eax] = flags.plus(gp[eax], 0x3c6ef35fu, 4);
        store(start + 0xdu, gp[ebx], 4, gp[eax]);
        gp[eax] = flags.right(gp[eax], 16, 4, false);
        flags.logic(gp[eax], 4);
        save(start + 0x14u, offset, gp[eax]);
        s.fp.push(static_cast<long double>(std::bit_cast<std::int32_t>(slot(start + 0x18u, offset))));
        s.fp.st(0) = fp::mul(s.fp.st(0), number(start + 0x24u, 0x46a160u));
    }

    bool perpendicular_axis() {
        auto &x = s.xmm[0];
        auto &y = s.xmm[1];
        if (flags.cf || flags.zf) {
            reached(axis_below);
            return false;
        }
        reached(axis_above);
        gp[eax] = load(0xe66ee, 0x474d10);
        y = scalar(0xe66f3, gp[eax] + 4);
        y = _mm_mul_ss(y, scalar(0xe66f8, gp[esi] + 0x84));
        x = scalar(0xe6700, gp[esi] + 0x80);
        x = _mm_sub_ss(_mm_mul_ss(x, scalar(0xe6708, gp[eax] + 8)), y);
        y = scalar(0xe6711, gp[esi] + 0x7c);
        y = _mm_mul_ss(y, scalar(0xe6716, gp[eax] + 8));
        spill(0xe671b, 0x14, x);
        x = scalar(0xe6721, gp[eax]);
        x = _mm_sub_ss(_mm_mul_ss(x, scalar(0xe6725, gp[esi] + 0x84)), y);
        y = scalar(0xe6731, gp[esi] + 0x80);
        y = _mm_mul_ss(y, scalar(0xe6739, gp[eax]));
        spill(0xe673d, 0x18, x);
        x = scalar(0xe6743, gp[eax] + 4);
        x = _mm_sub_ss(_mm_mul_ss(x, scalar(0xe6748, gp[esi] + 0x7c)), y);
        gp[eax] = gp[esp] + 0x14;
        spill(0xe6755, 0x1c, x);
        child(0xe675b, 0xe6760, 0x30bd0);
        flags.scalar_compare(x, scalar(0xe6760, 0x46a0e8), false);
        const bool valid = !flags.cf && !flags.zf;
        reached(valid ? axis_valid : axis_small);
        return valid;
    }

    void angular_change() {
        auto &magnitude = s.xmm[0];
        auto &z = s.xmm[1];
        auto &axis = s.xmm[2];
        gp[ebx] = load(0xe669d, 0x4f3cd8);
        random_fraction(0xe66a3, 0x24);
        magnitude = scalar(0xe66cd, 0x456910);
        flags.scalar_compare(magnitude, scalar(0xe66d5, gp[esi] + 0x84), false);
        s.fp.st(0) = fp::mul(s.fp.st(0), number(0xe66dc, 0x46ab80));
        s.fp.st(0) = fp::add(s.fp.st(0), number(0xe66e2, 0x41c4cc));
        round_top(0xe66e8, 0x24);
        if (perpendicular_axis()) {
            z = scalar(0xe67ac, gp[esp] + 0x1c);
        } else {
            reached(random_axis);
            random_fraction(0xe6769, 0x10);
            z = _mm_setzero_ps();
            s.fp.st(0) = fp::mul(s.fp.st(0), number(0xe6796, 0x44923c));
            s.fp.push(s.fp.st(0));
            angle_component(true);
            round_top(0xe67a0, 0x14);
            angle_component(false);
            round_top(0xe67a6, 0x18);
        }
        gp[ecx] = load(0xe67b2, 0x51df54);
        magnitude = scalar(0xe67b8, gp[ecx] + 4);
        magnitude = _mm_mul_ss(magnitude, scalar(0xe67bd, gp[esp] + 0x24));
        axis = _mm_mul_ss(magnitude, scalar(0xe67c6, gp[esp] + 0x14));
        axis = _mm_add_ss(axis, scalar(0xe67cc, gp[esi] + 0x94));
        write_scalar(0xe67d4, gp[esi] + 0x94, axis);
        axis = _mm_mul_ss(scalar(0xe67dc, gp[esp] + 0x18), magnitude);
        axis = _mm_add_ss(axis, scalar(0xe67e6, gp[esi] + 0x98));
        write_scalar(0xe67ee, gp[esi] + 0x98, axis);
        z = _mm_mul_ss(z, magnitude);
        z = _mm_add_ss(z, scalar(0xe67fa, gp[esi] + 0x9c));
        write_scalar(0xe6802, gp[esi] + 0x9c, z);
    }

    void enter_mode() {
        reached(query_mode);
        gp[eax] = gp[ebp];
        child(0xe6686, 0xe668b, 0x111fd0);
        flags.minus(gp[eax], 0xe000038u, 4);
        if (flags.zf) {
            reached(mode_first);
            angular_change();
        } else {
            flags.minus(gp[eax], 0xa000040u, 4);
            if (flags.zf) {
                reached(mode_second);
                angular_change();
            } else reached(mode_other);
        }
        gp[eax] = gp[ebp];
        child(0xe680c, 0xe6811, 0xe5e60);
    }

    void transition() {
        gp[ecx] = load(0xe6620, 0x4ecbd0);
        gp[edx] = load(0xe6626, gp[ecx] + 0x44);
        gp[ecx] = load(0xe6629, 0x4f0414);
        gp[esp] = flags.minus(gp[esp], 0x10, 4);
        push(0xe6632, gp[ebx]);
        push(0xe6633, gp[ebp]);
        gp[ebp] = slot(0xe6634, 0x1c);
        gp[eax] = flags.logic(gp[ebp] & 0xffffu, 4) * 3;
        push(0xe6642, gp[esi]);
        gp[esi] = load(0xe6643, gp[edx] + 4 * gp[eax] + 8);
        gp[eax] = load(0xe6647, gp[esi]);
        gp[edx] = load(0xe6649, 0x4f3218);
        gp[eax] = flags.logic(gp[eax] & 0xffffu, 4);
        push(0xe6654, gp[edi]);
        gp[edi] = signed_short(read(0xe6655, gp[esi] + 0x12a, 2));
        gp[eax] = flags.shift(gp[eax], 4, 4);
        gp[ebx] = load(0xe665f, gp[eax] + gp[ecx] + 8);
        gp[eax] = (gp[eax] & ~255u) | read(0xe6663, gp[edx] + 0xc, 1);
        gp[edi] = flags.plus(gp[edi], gp[esi], 4);
        flags.minus(gp[eax] & 255u, 4, 1);
        if (!flags.zf) {
            reached(refresh);
            gp[eax] = gp[ebp];
            child(0xe666e, 0xe6673, 0xe5c50);
        } else reached(skip_refresh);
        gp[eax] = flags.right(load(0xe6673, gp[ebx] + 0x1f0), 3, 4, false);
        flags.logic(gp[eax] & 1u, 1);
        if (!flags.zf) enter_mode();
        else reached(no_mode);
        gp[edi] = load(0xe6811, gp[edi] + 0x7c);
        flags.minus(gp[edi], 0xa00003eu, 4);
        if (!flags.zf) flags.minus(gp[edi], 0xd00003fu, 4);
        const bool fixed = flags.zf;
        reached(fixed ? fixed_state : default_state);
        auto &output = gp[fixed ? eax : edx];
        output = slot(fixed ? 0xe6839 : 0xe6824, 0x28);
        gp[edi] = pop(fixed ? 0xe683d : 0xe6828);
        gp[esi] = pop(fixed ? 0xe683e : 0xe6829);
        gp[ebp] = pop(fixed ? 0xe683f : 0xe682a);
        store(fixed ? 0xe6840 : 0xe682b, output + 4, 4, fixed ? 0xd00003fu : 0x800001eu);
        gp[ebx] = pop(fixed ? 0xe6847 : 0xe6832);
        gp[esp] = flags.plus(gp[esp], 0x10, 4);
        finish(fixed ? 0xe684b : 0xe6836, 8);
    }


    static void low(Word &dest, Word value) {
        dest = (dest & 0xffffff00u) | (value & 0xffu);
    }

    __m128 local(Word pc, Word offset) { return scalar(pc, gp[esp] + offset); }
    __m128 field(Word pc, Word offset) { return scalar(pc, gp[edi] + offset); }

    void timed_direction() {
        gp[eax] = load(0xe2787, gp[edi] + 0x3ec);
        flags.logic(gp[eax], 4);
        if (!flags.zf && !less()) {
            reached(timed_clear);
            s.xmm[0] = _mm_setzero_ps();
            write_scalar(0xe27e4, gp[edi] + 0x3a0, s.xmm[0]);
            return;
        }
        flags.logic(read(0xe2791, gp[edi] + 0x148, 1) & 8, 1);
        s.xmm[0] = scalar(0xe2798, 0x46a63c);
        if (flags.zf) {
            reached(timed_local);
            s.xmm[0] = scalar(0xe27a2, gp[ecx] + 0x24c);
        } else reached(timed_default);
        spill(0xe27aa, 0x18, s.xmm[0]);
        gp[eax] = slot(0xe27b0, 0x18);
        gp[edx] = gp[edi] + 0x3a0;
        push(0xe27ba, gp[edx]);
        push(0xe27bb, gp[eax]);
        gp[eax] = slot(0xe27bc, 0x94);
        gp[edx] = gp[edi] + 0x1b0;
        push(0xe27c9, gp[edx]);
        gp[ecx] = flags.plus(gp[ecx], 0x2cc, 4);
        gp[ebx] = gp[edi] + 0x150;
        push(0xe27d6, gp[ecx]);
        child(0xe27d7, 0xe27dc, 0x203240);
    }

    // UCOMISS followed by LAHF and TEST AH,44. Preserve the unordered
    // case and the high byte returned to the surrounding object update.
    bool direction_degenerate(__m128 threshold) {
        flags.scalar_compare(s.xmm[0], threshold, true);
        gp[eax] = (gp[eax] & ~0xff00u) | (((flags.bits() | 2u) & 255u) << 8);
        flags.logic((gp[eax] >> 8) & 0x44, 1);
        return !flags.pf;
    }

    // Form (up x desired) x up and normalize through 30BD0. The normalized
    // direction and its signed difference from forward are used below.
    void projected_direction() {
        reached(projected);
        auto &v = s.xmm;
        v[1] = field(0xe282e, 0x154);
        v[1] = _mm_mul_ss(v[1], field(0xe2836, 0x84));
        v[0] = field(0xe283e, 0x80);
        v[0] = _mm_mul_ss(v[0], field(0xe2846, 0x158));
        v[2] = field(0xe284e, 0x158);
        v[2] = _mm_mul_ss(v[2], field(0xe2856, 0x7c));
        v[3] = field(0xe285b, 0x80);
        v[3] = _mm_mul_ss(v[3], field(0xe2863, 0x150));
        v[0] = _mm_sub_ss(v[0], v[1]);
        v[1] = field(0xe286f, 0x150);
        v[1] = _mm_sub_ss(_mm_mul_ss(v[1], field(0xe2877, 0x84)), v[2]);
        v[2] = field(0xe2883, 0x154);
        v[2] = _mm_sub_ss(_mm_mul_ss(v[2], field(0xe288b, 0x7c)), v[3]);
        v[4] = _mm_mul_ss(v[2], field(0xe2897, 0x80));
        v[3] = _mm_sub_ss(_mm_mul_ss(v[1], field(0xe28a2, 0x84)), v[4]);
        spill(0xe28ae, 0x28, v[3]);
        v[3] = _mm_mul_ss(field(0xe28b4, 0x7c), v[2]);
        v[2] = _mm_mul_ss(v[0], field(0xe28c0, 0x84));
        v[0] = _mm_mul_ss(v[0], field(0xe28c8, 0x80));
        v[3] = _mm_sub_ss(v[3], v[2]);
        v[2] = _mm_mul_ss(field(0xe28d4, 0x7c), v[1]);
        v[0] = _mm_sub_ss(v[0], v[2]);
        gp[eax] = gp[esp] + 0x28;
        spill(0xe28e5, 0x2c, v[3]);
        spill(0xe28eb, 0x30, v[0]);
        child(0xe28f1, 0xe28f6, 0x30bd0);
        v[5] = _mm_setzero_ps();
        if (direction_degenerate(v[5])) {
            reached(projected_forward);
            gp[eax] = gp[edi] + 0x70;
            gp[ecx] = load(0xe2905, gp[eax]);
            gp[edx] = load(0xe2907, gp[eax] + 4);
            gp[eax] = load(0xe290a, gp[eax] + 8);
            save(0xe290d, 0x28, gp[ecx]);
            save(0xe2911, 0x2c, gp[edx]);
            save(0xe2915, 0x30, gp[eax]);
        }
        v[7] = local(0xe2919, 0x2c);
        v[4] = local(0xe291f, 0x30);
        v[6] = local(0xe2925, 0x28);
        v[3] = field(0xe292b, 0x70);
        gp[ebx] = gp[edi] + 0x70;
        v[0] = _mm_mul_ss(v[7], scalar(0xe2936, gp[ebx] + 8));
        v[1] = _mm_mul_ss(v[4], scalar(0xe293e, gp[ebx] + 4));
        v[0] = _mm_mul_ss(_mm_sub_ss(v[0], v[1]), field(0xe2947, 0x7c));
        v[1] = _mm_mul_ss(v[6], scalar(0xe294f, gp[ebx] + 8));
        v[3] = _mm_sub_ss(_mm_mul_ss(v[3], v[4]), v[1]);
        v[1] = _mm_mul_ss(scalar(0xe295c, gp[ebx]), v[7]);
        v[2] = _mm_sub_ss(_mm_mul_ss(v[6], scalar(0xe2967, gp[ebx] + 4)), v[1]);
        v[1] = _mm_mul_ss(field(0xe2970, 0x84), v[2]);
        v[2] = _mm_mul_ss(field(0xe297c, 0x80), v[3]);
        v[1] = _mm_add_ss(v[1], v[2]);
        v[2] = scalar(0xe298c, gp[ebx] + 8);
        v[1] = _mm_add_ss(v[1], v[0]);
        v[0] = _mm_mul_ss(scalar(0xe2995, gp[ebx] + 4), v[7]);
        v[2] = _mm_mul_ss(v[2], v[4]);
        v[0] = _mm_add_ss(v[0], v[2]);
    }

    void horizontal_direction() {
        reached(horizontal);
        auto &v = s.xmm;
        v[0] = _mm_setzero_ps();
        gp[ecx] = gp[edi] + 0x150;
        gp[edx] = load(0xe29b4, gp[ecx]);
        gp[eax] = load(0xe29b6, gp[ecx] + 4);
        gp[ecx] = load(0xe29b9, gp[ecx] + 8);
        save(0xe29bc, 0x2c, gp[eax]);
        save(0xe29c0, 0x30, gp[ecx]);
        gp[eax] = gp[esp] + 0x28;
        save(0xe29c8, 0x28, gp[edx]);
        spill(0xe29cc, 0x30, v[0]);
        child(0xe29d2, 0xe29d7, 0x2b3e0);
        if (direction_degenerate(scalar(0xe29d7, 0x46a0e8))) {
            reached(horizontal_forward);
            gp[edx] = gp[edi] + 0x70;
            gp[eax] = load(0xe29e7, gp[edx]);
            gp[ecx] = load(0xe29e9, gp[edx] + 4);
            gp[edx] = load(0xe29ec, gp[edx] + 8);
            save(0xe29ef, 0x28, gp[eax]);
            save(0xe29f3, 0x2c, gp[ecx]);
            save(0xe29f7, 0x30, gp[edx]);
        }
        v[7] = local(0xe29fb, 0x2c);
        v[1] = field(0xe2a01, 0x74);
        v[6] = local(0xe2a06, 0x28);
        v[0] = field(0xe2a0c, 0x70);
        v[5] = _mm_setzero_ps();
        gp[ebx] = gp[edi] + 0x70;
        v[0] = _mm_mul_ss(v[0], v[7]);
        v[1] = _mm_sub_ss(_mm_mul_ss(v[1], v[6]), v[0]);
        v[0] = _mm_mul_ss(scalar(0xe2a23, gp[ebx] + 4), v[7]);
    }

    void turn_side() {
        auto &v = s.xmm;
        flags.scalar_compare(v[1], v[5], false);
        v[2] = _mm_mul_ss(scalar(0xe2a2f, gp[ebx]), v[6]);
        v[0] = _mm_add_ss(v[0], v[2]);
        if (!flags.cf && !flags.zf) low(gp[eax], 1);
        else low(gp[eax], flags.logic(0, 1));
        v[1] = scalar(0xe2a43, 0x46a8fc);
        flags.scalar_compare(v[1], v[0], false);
        if (flags.cf || flags.zf) return;
        gp[esi] = load(0xe2a50, gp[esi] + 0x7c);
        flags.minus(gp[esi], 0xa00000fu, 4);
        if (flags.zf) {
            reached(side_positive);
            low(gp[eax], 1);
        } else {
            flags.minus(gp[esi], 0x900000eu, 4);
            if (flags.zf) {
                reached(side_negative);
                low(gp[eax], flags.logic(0, 1));
            }
        }
    }

    void request_turn() {
        flags.logic(gp[ecx] & 255u, 1);
        if (!flags.zf) { reached(blocked_state); return; }
        low(gp[ecx], read(0xe2a8d, gp[esp] + 0x12, 1));
        flags.logic(gp[ecx] & 255u, 1);
        if (!flags.zf) { reached(blocked_mode); return; }
        gp[ecx] = flags.right(load(0xe2a99, gp[edi] + 0x134), 11, 4, false);
        flags.logic(gp[ecx] & 1, 1);
        if (!flags.zf) { reached(blocked_bit); return; }
        flags.logic(read(0xe2aab, gp[edi] + 0x148, 1) & 8, 1);
        auto &limit = s.xmm[1];
        limit = scalar(0xe2ab2, 0x46a63c);
        if (flags.zf) {
            limit = scalar(0xe2abc, gp[edx] + 0x24c);
            limit = _mm_add_ss(limit, scalar(0xe2ac4, 0x46a0ec));
        }
        flags.scalar_compare(limit, s.xmm[0], false);
        if (flags.cf) { reached(within_limit); return; }
        gp[edx] = flags.right(load(0xe2ad5, gp[edx] + 0xbc), 20, 4, false);
        flags.logic(gp[edx] & 1, 1);
        if (!flags.zf) { reached(blocked_definition); return; }
        reached(turn_requested);
        gp[ecx] = slot(0xe2ae7, 0x90);
        low(gp[eax], flags.minus(0, gp[eax] & 255u, 1));
        gp[eax] = flags.borrow(gp[eax], gp[eax], 4);
        gp[eax] = flags.logic(gp[eax] & 0x1000001, 4);
        gp[eax] = flags.plus(gp[eax], 0x900000e, 4);
        store(0xe2afc, gp[ecx] + 4, 4, gp[eax]);
    }

    void turn_angle() {
        flags.logic(gp[eax] & 255u, 1);
        gp[ecx] = load(0xe2b06, 0x51df54);
        extend(0xe2b0c, gp[ecx] + 4);
        s.fp.st(0) = fp::mul(s.fp.st(0), number(0xe2b0f, gp[edx] + 0x1ec));
        gp[edx] = gp[ebx];
        gp[ecx] = load(0xe2b17, gp[edx]);
        save(0xe2b19, 0x1c, gp[ecx]);
        s.fp.push(s.fp.st(0));
        gp[ecx] = load(0xe2b1f, gp[edx] + 4);
        angle_component(true);
        gp[edx] = load(0xe2b24, gp[edx] + 8);
        save(0xe2b27, 0x20, gp[ecx]);
        save(0xe2b2b, 0x24, gp[edx]);
        round_top(0xe2b2f, 0x18);
        angle_component(false);
        round_top(0xe2b35, 0x14);
        if (!flags.zf) {
            reached(negate_sine);
            s.xmm[1] = _mm_sub_ss(s.xmm[5], local(0xe2b3e, 0x14));
            spill(0xe2b44, 0x14, s.xmm[1]);
        } else s.xmm[1] = local(0xe2b4c, 0x14);
        low(gp[ecx], read(0xe2b52, gp[esp] + 0x13, 1));
        flags.logic(gp[ecx] & 255u, 1);
    }

    // Rodrigues rotation about the object's up vector. Keep the original
    // multiply/add grouping and spilled components for the overshoot test.
    void turn_projected() {
        reached(turn_in_plane);
        auto &v = s.xmm;
        v[1] = local(0xe2b5e, 0x20);
        v[2] = local(0xe2b64, 0x24);
        v[4] = field(0xe2b6a, 0x7c);
        v[6] = local(0xe2b6f, 0x18);
        v[5] = field(0xe2b75, 0x7c);
        v[7] = field(0xe2b7a, 0x7c);
        v[3] = _mm_mul_ss(v[2], field(0xe2b82, 0x84));
        v[5] = _mm_mul_ss(v[5], v[2]);
        v[0] = _mm_add_ss(_mm_mul_ss(v[1], field(0xe2b91, 0x80)), v[3]);
        v[3] = local(0xe2b9d, 0x1c);
        v[4] = _mm_mul_ss(v[4], v[3]);
        v[0] = _mm_add_ss(v[0], v[4]);
        v[4] = _mm_sub_ss(scalar(0xe2bab, 0x46a0d0), v[6]);
        v[0] = _mm_mul_ss(v[0], v[4]);
        v[7] = _mm_mul_ss(v[7], v[1]);
        v[4] = _mm_mul_ss(v[3], field(0xe2bc2, 0x84));
        v[5] = _mm_sub_ss(v[5], v[4]);
        v[4] = _mm_sub_ss(_mm_mul_ss(v[3], field(0xe2bd1, 0x80)), v[7]);
        v[3] = _mm_mul_ss(v[3], v[6]);
        v[6] = _mm_mul_ss(field(0xe2be1, 0x7c), v[0]);
        v[3] = _mm_add_ss(v[3], v[6]);
        v[6] = _mm_mul_ss(v[2], field(0xe2bf1, 0x80));
        v[2] = _mm_mul_ss(v[2], local(0xe2bf9, 0x18));
        v[7] = _mm_mul_ss(v[1], field(0xe2c02, 0x84));
        v[1] = _mm_mul_ss(v[1], local(0xe2c0a, 0x18));
        v[7] = _mm_sub_ss(v[7], v[6]);
        v[6] = local(0xe2c14, 0x14);
        v[7] = _mm_mul_ss(v[7], v[6]);
        v[3] = _mm_sub_ss(v[3], v[7]);
        v[7] = v[0];
        v[0] = _mm_mul_ss(v[0], field(0xe2c25, 0x84));
        v[7] = _mm_mul_ss(v[7], field(0xe2c2d, 0x80));
        v[2] = _mm_add_ss(v[2], v[0]);
        v[5] = _mm_mul_ss(v[5], v[6]);
        v[4] = _mm_mul_ss(v[4], v[6]);
        v[6] = local(0xe2c41, 0x28);
        v[2] = _mm_sub_ss(v[2], v[4]);
        v[0] = v[2];
        v[1] = _mm_add_ss(v[1], v[7]);
        v[7] = local(0xe2c52, 0x2c);
        v[1] = _mm_sub_ss(v[1], v[5]);
        v[5] = local(0xe2c5c, 0x30);
        spill(0xe2c62, 0x24, v[2]);
        v[2] = _mm_mul_ss(v[2], v[6]);
        v[0] = _mm_mul_ss(v[0], v[7]);
        v[4] = _mm_mul_ss(v[1], v[5]);
        v[0] = _mm_mul_ss(_mm_sub_ss(v[0], v[4]), field(0xe2c7b, 0x7c));
        v[4] = _mm_sub_ss(_mm_mul_ss(v[3], v[5]), v[2]);
        v[5] = _mm_mul_ss(v[1], v[6]);
        v[2] = _mm_mul_ss(v[3], v[7]);
        v[5] = _mm_sub_ss(v[5], v[2]);
        v[2] = _mm_mul_ss(field(0xe2c9d, 0x84), v[5]);
        v[5] = _mm_mul_ss(field(0xe2ca9, 0x80), v[4]);
        v[2] = _mm_add_ss(v[2], v[5]);
        spill(0xe2cb9, 0x1c, v[3]);
        spill(0xe2cbf, 0x20, v[1]);
        v[2] = _mm_add_ss(v[2], v[0]);
    }

    void turn_horizontal() {
        reached(turn_xy);
        auto &v = s.xmm;
        v[0] = local(0xe2ccb, 0x20);
        v[3] = local(0xe2cd1, 0x1c);
        v[4] = local(0xe2cd7, 0x18);
        v[2] = v[0];
        v[5] = v[3];
        v[0] = _mm_mul_ss(v[0], v[1]);
        v[2] = _mm_mul_ss(v[2], v[4]);
        v[5] = _mm_mul_ss(v[5], v[1]);
        v[2] = _mm_add_ss(v[2], v[5]);
        v[3] = _mm_sub_ss(_mm_mul_ss(v[3], v[4]), v[0]);
        v[1] = v[2];
        v[0] = v[3];
        v[2] = _mm_mul_ss(v[2], v[6]);
        v[0] = _mm_mul_ss(v[0], v[7]);
        spill(0xe2d09, 0x1c, v[3]);
        spill(0xe2d0f, 0x20, v[1]);
        v[2] = _mm_sub_ss(v[2], v[0]);
    }

    // Align to the goal when the signed difference changes sign during a
    // turn. Preserve the last rotated frame if the projected axis is short.
    void align_projected() {
        auto &v = s.xmm;
        v[0] = local(0xe2d3b, 0x30);
        v[1] = field(0xe2d41, 0x80);
        v[2] = field(0xe2d49, 0x84);
        v[1] = _mm_mul_ss(v[1], v[0]);
        v[2] = _mm_mul_ss(v[2], v[7]);
        v[1] = _mm_sub_ss(v[1], v[2]);
        v[2] = field(0xe2d5d, 0x7c);
        spill(0xe2d62, 0x28, v[1]);
        v[1] = field(0xe2d68, 0x84);
        v[2] = _mm_mul_ss(v[2], v[0]);
        v[0] = field(0xe2d74, 0x7c);
        v[1] = _mm_sub_ss(_mm_mul_ss(v[1], v[6]), v[2]);
        spill(0xe2d81, 0x2c, v[1]);
        v[1] = field(0xe2d87, 0x80);
        v[0] = _mm_mul_ss(v[0], v[7]);
        v[1] = _mm_mul_ss(v[1], v[6]);
        v[0] = _mm_sub_ss(v[0], v[1]);
        gp[eax] = gp[esp] + 0x28;
        spill(0xe2d9f, 0x30, v[0]);
        child(0xe2da5, 0xe2daa, 0x30bd0);
        flags.scalar_compare(v[0], scalar(0xe2daa, 0x46a0e8), false);
        if (flags.cf || flags.zf) { reached(short_projection); return; }
        reached(realigned);
        v[0] = local(0xe2db7, 0x30);
        v[1] = local(0xe2dbd, 0x2c);
        v[3] = _mm_mul_ss(v[0], field(0xe2dc6, 0x80));
        v[2] = _mm_sub_ss(_mm_mul_ss(v[1], field(0xe2dd1, 0x84)), v[3]);
        spill(0xe2ddd, 0x1c, v[2]);
        v[2] = _mm_mul_ss(field(0xe2de3, 0x7c), v[0]);
        v[0] = local(0xe2dec, 0x28);
        v[3] = _mm_mul_ss(v[0], field(0xe2df5, 0x84));
        v[0] = _mm_mul_ss(v[0], field(0xe2dfd, 0x80));
        v[2] = _mm_sub_ss(v[2], v[3]);
        spill(0xe2e09, 0x20, v[2]);
        v[2] = _mm_mul_ss(field(0xe2e0f, 0x7c), v[1]);
        v[0] = _mm_sub_ss(v[0], v[2]);
        spill(0xe2e43, 0x24, v[0]);
    }

    void align_horizontal() {
        reached(realigned_xy);
        gp[ecx] = load(0xe2e1e, 0x474d10);
        gp[edx] = load(0xe2e24, gp[ecx]);
        gp[eax] = gp[edi] + 0x7c;
        store(0xe2e29, gp[eax], 4, gp[edx]);
        gp[edx] = load(0xe2e2b, gp[ecx] + 4);
        store(0xe2e2e, gp[eax] + 4, 4, gp[edx]);
        gp[ecx] = load(0xe2e31, gp[ecx] + 8);
        spill(0xe2e34, 0x1c, s.xmm[6]);
        spill(0xe2e3a, 0x20, s.xmm[7]);
        store(0xe2e40, gp[eax] + 8, 4, gp[ecx]);
        spill(0xe2e43, 0x24, s.xmm[0]);
    }

    void check_overshoot() {
        auto &v = s.xmm;
        flags.logic(gp[eax] & 255u, 1);
        v[0] = _mm_setzero_ps();
        if (flags.zf) flags.scalar_compare(v[2], v[0], false);
        else flags.scalar_compare(v[0], v[2], false);
        if (flags.cf || flags.zf) { reached(partial_turn); return; }
        flags.logic(gp[ecx] & 255u, 1);
        if (flags.zf) align_horizontal();
        else align_projected();
        gp[eax] = gp[esp] + 0x1c;
        child(0xe2e4d, 0xe2e52, 0x30bd0);
        v[3] = local(0xe2e52, 0x1c);
        v[1] = local(0xe2e58, 0x20);
    }

    void rotate_attached() {
        flags.minus(load(0xe2e5e, gp[edi] + 0x13c), 0xffffffffu, 4);
        if (flags.zf) { reached(no_attached); return; }
        gp[eax] = slot(0xe2e6b, 0x8c);
        child(0xe2e72, 0xe2e77, 0xc1600);
        flags.logic(gp[eax] & 255u, 1);
        if (flags.zf) { reached(inactive_attached); return; }
        auto &v = s.xmm;
        v[0] = _mm_mul_ss(scalar(0xe2e7b, gp[ebx] + 4), v[1]);
        v[1] = _mm_mul_ss(scalar(0xe2e84, gp[ebx]), v[3]);
        v[0] = _mm_add_ss(v[0], v[1]);
        v[1] = scalar(0xe2e90, 0x46a1ac);
        flags.scalar_compare(v[1], v[0], false);
        if (flags.cf || flags.zf) { reached(small_turn); return; }
        gp[edx] = gp[esp] + 0x54;
        push(0xe2ea1, gp[edx]);
        gp[edx] = gp[ebx];
        gp[ecx] = gp[esp] + 0x20;
        child(0xe2ea8, 0xe2ead, 0x1442b0);
        gp[eax] = gp[esp] + 0x34;
        gp[esi] = gp[esp] + 0x54;
        child(0xe2eb5, 0xe2eba, 0x144e60);
        gp[eax] = signed_short(read(0xe2eba, gp[edi] + 0x10c, 2));
        gp[edx] = signed_short(read(0xe2ec1, gp[edi] + 0x112, 2));
        gp[esi] = signed_short(read(0xe2ec8, gp[edi] + 0x10e, 2));
        gp[eax] = flags.right(gp[eax], 5, 4, false);
        gp[edx] = flags.plus(gp[edx], gp[edi], 4);
        gp[esi] = flags.plus(gp[esi], gp[edi], 4);
        flags.logic(gp[eax], 4);
        if (flags.zf || less()) { reached(empty_nodes); return; }
        reached(turn_nodes);
        push(0xe2eda, gp[edx]);
        gp[ecx] = gp[esp] + 0x38;
        push(0xe2edf, gp[ecx]);
        child(0xe2ee0, 0xe2ee5, 0x120570);
        push(0xe2ee5, gp[esi]);
        gp[edx] = gp[esp] + 0x38;
        push(0xe2eea, gp[edx]);
        gp[edx] = gp[esi];
        child(0xe2eed, 0xe2ef2, 0x120570);
    }

    void update_direction() {
        gp[eax] = load(0xe27f9, gp[esi] + 0x70);
        flags.minus(gp[eax], 0x6000084u, 4);
        store(0xe2801, gp[esp] + 0x12, 1, 0);
        if (flags.zf) { reached(preserve_direction); return; }
        flags.minus(gp[eax], 0x7000039u, 4);
        if (flags.zf) store(0xe2813, gp[esp] + 0x12, 1, 1);
        gp[ecx] = flags.right(load(0xe2818, gp[ecx] + 0x264), 3, 4, false);
        low(gp[ecx], flags.logic(gp[ecx] & 1, 1));
        store(0xe2824, gp[esp] + 0x13, 1, gp[ecx] & 255u);
        if (flags.zf) horizontal_direction();
        else projected_direction();
        turn_side();
        low(gp[ecx], read(0xe2a69, gp[edi] + 0x34a, 1));
        flags.minus(gp[ecx] & 255u, 1, 1);
        gp[edx] = slot(0xe2a72, 0x18);
        if (!flags.zf) {
            flags.logic(read(0xe2a7c, gp[edx] + 0x1f0, 1) & 1, 1);
            if (flags.zf) { request_turn(); return; }
        }
        turn_angle();
        if (flags.zf) turn_horizontal();
        else turn_projected();
        check_overshoot();
        rotate_attached();
        gp[eax] = slot(0xe2ef2, 0x1c);
        gp[ecx] = slot(0xe2ef6, 0x20);
        gp[edx] = slot(0xe2efa, 0x24);
        store(0xe2efe, gp[ebx], 4, gp[eax]);
        store(0xe2f00, gp[ebx] + 4, 4, gp[ecx]);
        store(0xe2f03, gp[ebx] + 8, 4, gp[edx]);
    }

    bool resolve_turn_targets() {
        auto &step = s.xmm[0];
        gp[ecx] = load(0xe2f22, 0x51df54);
        step = scalar(0xe2f28, gp[ecx] + 4);
        gp[ebx] = slot(0xe2f2d, 0x8c);
        step = _mm_mul_ss(step, scalar(0xe2f34, 0x46a8f8));
        gp[edx] = gp[esp] + 0x28;
        push(0xe2f40, gp[edx]);
        gp[ecx] = gp[edi] + 0x444;
        push(0xe2f47, gp[ecx]);
        push(0xe2f48, gp[eax]);
        gp[eax] = gp[ebx];
        spill(0xe2f4b, 0x24, step);
        child(0xe2f51, 0xe2f56, 0xe82a0);
        gp[edx] = load(0xe2f56, 0x4ecbd0);
        gp[eax] = load(0xe2f5c, gp[edx] + 0x44);
        gp[eax] = load(0xe2f5f, gp[eax] + gp[ebp] + 8);
        gp[edx] = (gp[edx] & 0xffff0000u) | (signed_byte(read(0xe2f63, gp[eax] + 0x212, 1)) & 0xffff);
        gp[ecx] = flags.logic(0xffffffffu, 4);
        flags.minus(gp[edx] & 0xffff, 0xffffffffu, 2);
        if (!flags.zf) {
            reached(target_slot);
            gp[ecx] = signed_short(gp[edx] & 0xffff);
            gp[ecx] = load(0xe2f77, gp[eax] + gp[ecx] * 4 + 0x218);
        }
        child(0xe2f7e, 0xe2f83, 0x106390);
        low(gp[edx], gp[eax]);
        gp[ecx] = gp[esp] + 0x28;
        child(0xe2f89, 0xe2f8e, 0xe8900);
        flags.logic(gp[eax] & 255u, 1);
        if (flags.zf) { reached(first_missing); return false; }
        gp[eax] = load(0xe2f96, gp[edi] + 0x390);
        gp[edx] = gp[esp] + 0x1c;
        push(0xe2fa0, gp[edx]);
        gp[esi] = gp[edi] + 0x168;
        push(0xe2fa7, gp[esi]);
        push(0xe2fa8, gp[eax]);
        gp[eax] = gp[ebx];
        child(0xe2fab, 0xe2fb0, 0xe82a0);
        gp[ecx] = load(0xe2fb0, 0x4ecbd0);
        gp[edx] = load(0xe2fb6, gp[ecx] + 0x44);
        gp[eax] = load(0xe2fb9, gp[edx] + gp[ebp] + 8);
        gp[ecx] = (gp[ecx] & 0xffff0000u) | (signed_byte(read(0xe2fbd, gp[eax] + 0x212, 1)) & 0xffff);
        gp[eax] = gp[ebx];
        child(0xe2fc7, 0xe2fcc, 0xce230);
        gp[ecx] = gp[eax];
        child(0xe2fce, 0xe2fd3, 0x106390);
        low(gp[edx], gp[eax]);
        gp[ecx] = gp[esp] + 0x1c;
        child(0xe2fd9, 0xe2fde, 0xe8900);
        flags.logic(gp[eax] & 255u, 1);
        if (flags.zf) { reached(second_missing); return false; }
        return true;
    }

    void clamp_angle(Word start, Word offset) {
        auto &v = s.xmm;
        v[0] = local(start, offset);
        flags.scalar_compare(v[6], v[0], false);
        if (!flags.cf && !flags.zf) {
            reached(angle_low);
            spill(start + 11, 0x18, v[6]);
        } else {
            flags.scalar_compare(v[0], v[7], false);
            spill(start + 22, 0x18, v[7]);
            if (flags.cf || flags.zf) {
                reached(angle_middle);
                spill(start + 30, 0x18, v[0]);
            } else reached(angle_high);
        }
    }

    void first_rotation() {
        auto &v = s.xmm;
        v[0] = _mm_setzero_ps();
        v[7] = local(0xe2fe9, 0x18);
        v[0] = _mm_sub_ss(v[0], v[7]);
        v[6] = v[0];
        clamp_angle(0xe2ff6, 0x1c);
        gp[edx] = gp[esp] + 0x28;
        gp[ecx] = gp[esi];
        if (!native_frame_perpendicular::transfer_port(*this, 0xe3020u, 0xe3025u))
            child(0xe3020, 0xe3025, 0x11fa50);
        extend(0xe3025, gp[esp] + 0x18);
        angle_component(false);
        v[0] = scalar(0xe302b, gp[esi] + 8);
        v[2] = local(0xe3030, 0x2c);
        v[3] = scalar(0xe3036, gp[esi] + 4);
        v[1] = local(0xe303b, 0x30);
        v[4] = local(0xe3041, 0x28);
        v[3] = _mm_mul_ss(v[3], v[1]);
        v[1] = _mm_mul_ss(v[1], scalar(0xe304b, gp[esi]));
        v[0] = _mm_mul_ss(v[0], v[2]);
        v[2] = _mm_mul_ss(v[2], scalar(0xe3053, gp[esi]));
        v[0] = _mm_sub_ss(v[0], v[3]);
        v[3] = _mm_mul_ss(scalar(0xe305b, gp[esi] + 8), v[4]);
        v[1] = _mm_sub_ss(v[1], v[3]);
        v[3] = v[1];
        v[1] = _mm_sub_ss(_mm_mul_ss(scalar(0xe306b, gp[esi] + 4), v[4]), v[2]);
        round_top(0xe3078, 0x14);
        extend(0xe307c, gp[esp] + 0x18);
        v[4] = local(0xe3080, 0x14);
        angle_component(true);
        v[0] = _mm_mul_ss(v[0], v[4]);
        v[3] = _mm_mul_ss(v[3], v[4]);
        v[1] = _mm_mul_ss(v[1], v[4]);
        round_top(0xe3094, 0x18);
        v[2] = local(0xe3098, 0x18);
        v[5] = _mm_add_ss(_mm_mul_ss(v[2], scalar(0xe30a1, gp[esi])), v[0]);
        v[0] = _mm_add_ss(_mm_mul_ss(scalar(0xe30a9, gp[esi] + 4), v[2]), v[3]);
        write_scalar(0xe30b6, gp[esi] + 4, v[0]);
        v[0] = _mm_add_ss(_mm_mul_ss(scalar(0xe30bb, gp[esi] + 8), v[2]), v[1]);
        write_scalar(0xe30c8, gp[esi], v[5]);
        write_scalar(0xe30cc, gp[esi] + 8, v[0]);
    }

    // The second rotation keeps both sine and cosine in extended precision
    // until each final component is rounded. The third lane consumes cosine.
    void second_rotation() {
        reached(extra_angle);
        clamp_angle(0xe30db, 0x20);
        extend(0xe30ff, gp[esp] + 0x18);
        angle_component(false);
        extend(0xe3105, gp[esp] + 0x18);
        angle_component(true);
        const auto component = [&](Word offset, Word src, Word dst, Word write) {
            if (offset != 8) s.fp.push(s.fp.st(0));
            s.fp.st(0) = fp::mul(s.fp.st(0), number(src, gp[esi] + offset));
            extend(dst, gp[esp] + 0x28 + offset);
            s.fp.st(0) = fp::mul(s.fp.st(0), s.fp.st(offset != 8 ? 3 : 2));
            s.fp.st(1) = fp::add(s.fp.st(1), s.fp.st(0));
            s.fp.pop();
            this->at(write);
            store(write, gp[esi] + offset, 4, std::bit_cast<Word>(fp::spill(s.fp.st(0))));
            s.fp.pop();
        };
        component(0, 0xe310d, 0xe310f, 0xe3117);
        component(4, 0xe311b, 0xe311e, 0xe3126);
        component(8, 0xe3129, 0xe312c, 0xe3134);
        s.fp.pop();
    }

    void publish_rotations() {
        const auto copy = [&](Word offset, Word &src, Word &dest, Word &value, Word pc) {
            src = gp[esi];
            value = load(pc, src);
            dest = gp[edi] + offset;
            store(pc + 8, dest, 4, value);
            value = load(pc + 10, src + 4);
            src = load(pc + 13, src + 8);
            store(pc + 16, dest + 4, 4, value);
            store(pc + 19, dest + 8, 4, src);
        };
        copy(0x15c, gp[edx], gp[ecx], gp[eax], 0xe313b);
        copy(0x18c, gp[ecx], gp[eax], gp[edx], 0xe3153);
        copy(0x180, gp[eax], gp[edx], gp[ecx], 0xe316b);
        gp[edx] = load(0xe3181, gp[esi]);
        gp[eax] = load(0xe3183, gp[esi] + 4);
        gp[ecx] = gp[edi] + 0x150;
        store(0xe318c, gp[ecx], 4, gp[edx]);
        gp[edx] = load(0xe318e, gp[esi] + 8);
        store(0xe3191, gp[ecx] + 4, 4, gp[eax]);
        store(0xe3194, gp[ecx] + 8, 4, gp[edx]);
        store(0xe3197, gp[edi] + 0x348, 1, flags.logic(read(0xe3197, gp[edi] + 0x348, 1) | 0x20, 1));
    }

    void update() {
        gp[esp] = flags.minus(gp[esp], 0x78, 4);
        gp[eax] = flags.logic(slot(0xe2723, 0x7c) & 0xffff, 4);
        push(0xe272c, gp[ebx]);
        push(0xe272d, gp[ebp]);
        gp[ebp] = gp[eax] * 3;
        gp[eax] = load(0xe2731, 0x4ecbd0);
        gp[ecx] = load(0xe2736, gp[eax] + 0x44);
        gp[eax] = load(0xe2739, 0x4f0414);
        push(0xe273e, gp[esi]);
        gp[ebp] = flags.shift(gp[ebp], 2, 4);
        push(0xe2742, gp[edi]);
        gp[edi] = load(0xe2743, gp[ecx] + gp[ebp] + 8);
        gp[edx] = load(0xe2747, gp[edi]);
        gp[esi] = signed_short(read(0xe2749, gp[edi] + 0x12a, 2));
        gp[edx] = flags.logic(gp[edx] & 0xffffu, 4);
        gp[edx] = flags.shift(gp[edx], 4, 4);
        gp[ecx] = load(0xe2759, gp[edx] + gp[eax] + 8);
        low(gp[eax], read(0xe275d, gp[edi] + 0x3dc, 1));
        gp[esi] = flags.plus(gp[esi], gp[edi], 4);
        const auto mode = gp[eax] & 255u;
        flags.minus(mode, 3, 1);
        save(0xe2767, 0x18, gp[ecx]);
        store(0xe276b, gp[esp] + 0x11, 1, 0);
        if (!flags.zf) {
            flags.minus(mode, 6, 1);
            store(0xe2778, gp[esp] + 0x11, 1, 1);
            if (!flags.zf) {
                flags.minus(mode, 2, 1);
                if (flags.zf) timed_direction();
                else {
                    flags.minus(mode, 5, 1);
                    if (flags.zf) reached(skip_direction);
                    else update_direction();
                }
            }
        } else reached(inactive_state);
        gp[eax] = load(0xe2f06, gp[edi] + 0x390);
        flags.minus(gp[eax], 0xffffffffu, 4);
        if (!flags.zf) flags.minus(read(0xe2f15, gp[edi] + 0x3dc, 1), 6, 1);
        else {
            finish_direction(false);
            return;
        }
        if (flags.zf) {
            if (resolve_turn_targets()) {
                first_rotation();
                low(gp[eax], read(0xe30d1, gp[edi] + 0x3f8, 1));
                flags.logic(gp[eax] & 255u, 1);
                if (!flags.zf) second_rotation();
                publish_rotations();
            }
            finish_direction(true);
        } else finish_direction(false);
    }

    void finish_direction(bool has_target) {
        if (!has_target) low(gp[eax], read(0xe31aa, gp[esp] + 0x11, 1));
        gp[edi] = pop(has_target ? 0xe319e : 0xe31ae);
        gp[esi] = pop(has_target ? 0xe319f : 0xe31af);
        gp[ebp] = pop(has_target ? 0xe31a0 : 0xe31b0);
        if (has_target) low(gp[eax], 1);
        gp[ebx] = pop(has_target ? 0xe31a3 : 0xe31b1);
        gp[esp] = flags.plus(gp[esp], 0x78, 4);
        finish(has_target ? 0xe31a7 : 0xe31b5, 8);
    }

    void run() {
        static_assert(Entry == 0xe6620u || Entry == 0xe2720u);
        if constexpr (Entry == 0xe6620u) transition();
        else update();
    }
};
} // namespace halo2::native_object_motion_tail::object_state
