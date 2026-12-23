#pragma once

// TU1.5 LiveSupport children that are still on the hot path after the object
// table walks. Keep stack addresses, raw load/store order and child ABI at
// the boundary. Dynamic callbacks can invalidate rows, including the parent.
#include "physics/runtime/native_tu15_frame_body_query.hpp"
#include "physics/runtime/native_tu15_frame_object_body.hpp"
#include "physics/runtime/native_tu15_frame_descriptor_nodes.hpp"
#include "physics/runtime/native_tu15_frame_object_updates.hpp"
#include "physics/runtime/native_tu15_frame_component_velocities.hpp"
#include "physics/runtime/native_tu15_frame_wake_tree.hpp"
#include "physics/runtime/native_tu15_frame_root_words.hpp"
#include "physics/runtime/native_tu15_frame_object_velocity.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "physics/runtime/native_tu15_cluster_contacts.hpp"
#include "physics/runtime/native_tu15_unit_updates.hpp"
#include "physics/runtime/native_tu15_object_state_updates.hpp"
#include "physics/runtime/native_tu15_object_release.hpp"
#include "physics/runtime/native_tu15_component_transform.hpp"
#include "physics/runtime/native_tu15_sphere_cast.hpp"
#include "physics/runtime/native_tu15_object_collision_pairs.hpp"
#include "physics/runtime/native_tu15_child_agents.hpp"
#include <bit>

namespace halo2::native_object_motion_tail {
using namespace native_object_tick_detail::boundary;
using native_object_tick_detail::Trace;
using native_small_queries_detail::VerifySummary;
using Word = std::uint32_t;
using BranchTarget = Word (*)(Word, SourcePhysicsContactImage);

enum Path : unsigned {
    move_no_cluster, move_event, move_adjust, move_sleep, move_static, move_instance, move_surface,
    move_fallback, move_linked, move_offset, move_set, move_unset,
    contact_frame, contact_owner, contact_cluster, contact_scalar, contact_flag,
    parent_only, release_first, release_second, follow_parent, damp_rotation,
    expire_timer, expiry_payload, attached_effect,
    cluster_power, refresh_time, absent_offset, active_descriptor, inactive_descriptor,
    request_velocity, add_velocity,
    keep_axes, recover_axes, perpendicular_axis, no_buffer, surface_buffer,
    notify, recurse_notify, detach_child, leave_child, stop_child,
    release_root, release_child, release_linked, bracket_release,
    requested, quiet, regular, pressure, finished, exhausted, skip, retry, next,
    no_component, scale, grounded, tilt, no_contact, supported, damped, within_window, outside_window, path_count
};
static_assert(path_count <= 64u);

// All children enter through the original direct or dispatched route. The
// reference replay consumes the same entry/exit values without invoking a
// gameplay callback twice.
template<Word Entry, class State, class Route>
struct Update : MotionCall<State, Route> {
    using MotionCall<State, Route>::gp;
    using MotionCall<State, Route>::flags;
    using MotionCall<State, Route>::s;
    using MotionCall<State, Route>::read;
    using MotionCall<State, Route>::store;
    using MotionCall<State, Route>::push;
    using MotionCall<State, Route>::pop;
    using MotionCall<State, Route>::reached;
    using MotionCall<State, Route>::route;
    using MotionCall<State, Route>::child;
    using MotionCall<State, Route>::finish;
    using MotionCall<State, Route>::scalar;
    using MotionCall<State, Route>::write_scalar;
    BranchTarget branch;

    Update(State &state, Word *cursor, Trace<State> *trace, Route child, BranchTarget canonical)
        : MotionCall<State, Route>(state, cursor, trace, child), branch(canonical) {}

    // 1F67C0, instance surface request in the motion solver. Preserve the
    // null-buffer exit and the caller's extra argument across 1F5FE0.
    void instance_surface() {
        this->test32(gp[ecx]);
        if (!gp[ecx]) {
            reached(no_buffer);
            gp[eax] = 0;
            finish(0x1f67deu, 4);
            return;
        }
        reached(surface_buffer);
        push(0x1f67c4u, gp[edx]);
        gp[edx] = read(0x1f67c5u, gp[esp] + 8, 4);
        push(0x1f67c9u, gp[edx]);
        gp[edx] = read(0x1f67cau, gp[eax] + 0x30, 4);
        gp[eax] = read(0x1f67cdu, gp[eax] + 0xc, 4);
        push(0x1f67d0u, gp[edx]);
        push(0x1f67d1u, 0);
        push(0x1f67d3u, gp[eax]);
        child(0x1f67d4u, 0x1f67d9u, 0x1f5fe0u);
        finish(0x1f67d9u, 4);
    }

    // BB200 projects up perpendicular to forward with two cross products,
    // then normalizes both through 30BD0. Keep the scalar order (including
    // repeated reads) so aliasing and the FP environment match the owner.
    void orientation() {
        const Word forward = gp[esi], up = gp[edi];
        const auto zy = scalar(0xbb200u, forward + 8);
        const auto cross_x_rhs = _mm_mul_ss(zy, scalar(0xbb205u, up + 4));
        const auto z = scalar(0xbb20au, up + 8);
        const auto cross_x_lhs = _mm_mul_ss(z, scalar(0xbb20fu, forward + 4));
        const auto fz = scalar(0xbb214u, forward + 8);
        const auto cross_y_lhs = _mm_mul_ss(fz, scalar(0xbb219u, up));
        const auto ux = scalar(0xbb21du, up);
        const auto cross_z_rhs = _mm_mul_ss(ux, scalar(0xbb221u, forward + 4));
        const auto fx = scalar(0xbb226u, forward);
        const auto z_copy = scalar(0xbb22au, forward + 8);
        const auto cross_x = _mm_sub_ss(cross_x_lhs, cross_x_rhs);
        const auto uz = scalar(0xbb233u, up + 8);
        const auto cross_y = _mm_sub_ss(cross_y_lhs, _mm_mul_ss(uz, scalar(0xbb238u, forward)));
        const auto x = scalar(0xbb240u, forward);
        const auto cross_z = _mm_sub_ss(_mm_mul_ss(x, scalar(0xbb244u, up + 4)), cross_z_rhs);
        auto &v = s.xmm;
        const auto up_z_lhs = _mm_mul_ss(cross_x, scalar(0xbb250u, forward + 4));
        v[2] = cross_y;
        v[3] = _mm_sub_ss(up_z_lhs, _mm_mul_ss(fx, cross_y));
        const auto x_copy = scalar(0xbb25du, forward);
        v[5] = _mm_mul_ss(z_copy, cross_x);
        const auto z_last = scalar(0xbb265u, forward + 8);
        const auto up_y_lhs = _mm_mul_ss(x_copy, cross_z);
        v[0] = _mm_mul_ss(cross_z, scalar(0xbb26eu, forward + 4));
        push(0xbb273u, gp[ebx]);
        gp[ebx] = gp[eax];
        v[4] = _mm_sub_ss(up_y_lhs, v[5]);
        v[1] = _mm_sub_ss(_mm_mul_ss(z_last, cross_y), v[0]);
        gp[eax] = forward;
        write_scalar(0xbb284u, up, v[1]);
        write_scalar(0xbb288u, up + 4, v[4]);
        write_scalar(0xbb28du, up + 8, v[3]);

        child(0xbb292u, 0xbb297u, 0x30bd0u);
        flags.scalar_compare(v[0], scalar(0xbb297u, 0x46a0e8u), false);
        if (flags.cf || flags.zf) {
            reached(recover_axes);
            // A degenerate forward restores the object's two stored axes.
            gp[ecx] = read(0xbb2bau, 0x4ecbd0u, 4);
            gp[edx] = read(0xbb2c0u, gp[ecx] + 0x44, 4);
            gp[ebx] = flags.logic(gp[ebx] & 0xffffu, 4);
            gp[eax] = read(0xbb2ceu, gp[edx] + 12 * gp[ebx] + 8, 4);
            gp[ecx] = gp[eax] + 0x70;
            gp[edx] = read(0xbb2d5u, gp[ecx], 4);
            store(0xbb2d7u, gp[esi], 4, gp[edx]);
            gp[edx] = read(0xbb2d9u, gp[ecx] + 4, 4);
            store(0xbb2dcu, gp[esi] + 4, 4, gp[edx]);
            gp[ecx] = read(0xbb2dfu, gp[ecx] + 8, 4);
            store(0xbb2e2u, gp[esi] + 8, 4, gp[ecx]);
            gp[eax] = flags.plus(gp[eax], 0x7c, 4);
            gp[edx] = read(0xbb2e8u, gp[eax], 4);
            store(0xbb2eau, gp[edi], 4, gp[edx]);
            gp[ecx] = read(0xbb2ecu, gp[eax] + 4, 4);
            store(0xbb2efu, gp[edi] + 4, 4, gp[ecx]);
            gp[edx] = read(0xbb2f2u, gp[eax] + 8, 4);
            store(0xbb2f5u, gp[edi] + 8, 4, gp[edx]);
        } else {
            gp[eax] = gp[edi];
            child(0xbb2a2u, 0xbb2a7u, 0x30bd0u);
            flags.scalar_compare(v[0], scalar(0xbb2a7u, 0x46a0e8u), false);
            if (flags.cf || flags.zf) {
                reached(perpendicular_axis);
                gp[edx] = gp[edi];
                gp[ecx] = gp[esi];
                gp[ebx] = pop(0xbb2b4u);
                this->at(0xbb2b5u);
                this->enter(0x11fa50u, [&](State &state) { route(state, 0x11fa50u, 0xbb2b5u); });
                return;
            }
            reached(keep_axes);
        }
        gp[ebx] = pop(0xbb2f8u);
        finish(0xbb2f9u);
    }

    // BA3E0 notifies all eight listeners before visiting children. Save the
    // next link before calling out, since either route can unlink this row.
    void notify_removal() {
        reached(notify);
        gp[ecx] = read(0xba3e0u, 0x4ecbd0u, 4);
        gp[edx] = read(0xba3e6u, gp[ecx] + 0x44, 4);
        push(0xba3e9u, gp[ebx]);
        push(0xba3eau, gp[esi]);
        push(0xba3ebu, gp[edi]);
        gp[edi] = read(0xba3ecu, gp[esp] + 0x10, 4);
        gp[eax] = 3 * flags.logic(gp[edi] & 0xffffu, 4);
        gp[ebx] = read(0xba3fau, gp[edx] + 4 * gp[eax] + 8, 4);
        push(0xba3feu, gp[edi]);
        child(0xba3ffu, 0xba404u, 0xba570u);
        gp[esi] = flags.logic(0, 4);
        do {
            push(0xba406u, gp[edi]);
            child(0xba407u, 0xba40du, read(0xba407u, 0x474bc4u + gp[esi], 4));
            gp[esi] += 4;
            this->compare32(gp[esi], 32);
        } while (flags.cf);

        gp[eax] = read(0xba415u, gp[ebx] + 0x10, 4);
        gp[edi] = 0xffffffffu;
        this->compare32(gp[eax], gp[edi]);
        while (!flags.zf) {
            gp[edx] = read(0xba420u, 0x4ecbd0u, 4);
            gp[edx] = read(0xba426u, gp[edx] + 0x44, 4);
            gp[ecx] = read(0xba434u, gp[edx] + 12 * (gp[eax] & 0xffffu) + 8, 4);
            gp[edx] = read(0xba438u, 0x4f3218u, 4);
            flags.minus(read(0xba43eu, gp[edx] + 0xc, 1), 4, 1);
            gp[esi] = read(0xba442u, gp[ecx] + 0xc, 4);
            bool recurse = !flags.zf;
            if (!recurse) {
                this->compare32(read(0xba447u, gp[ecx] + 0xd4, 4), gp[edi]);
                set_low_byte(gp[edx], !flags.zf);
                this->test8(gp[edx]);
                recurse = flags.zf;
            }
            if (recurse) {
                reached(recurse_notify);
                push(0xba47bu, 0);
                push(0xba47du, gp[eax]);
                child(0xba47eu, 0xba483u, 0xba3e0u);
            } else if (read(0xba454u, gp[ecx] + 0x14, 4) != gp[edi]) {
                set_low_byte(gp[ecx], read(0xba459u, gp[ecx] + 0xaa, 1));
                gp[edx] = 1u << (gp[ecx] & 31u);
                flags.logic(gp[edx] & 3u, 1);
                if (!flags.zf) {
                    reached(stop_child);
                    child(0xba46bu, 0xba470u, 0xcea70u);
                } else {
                    reached(detach_child);
                    gp[ebx] = gp[eax];
                    child(0xba474u, 0xba479u, 0xbbac0u);
                }
            } else reached(leave_child);
            this->compare32(gp[esi], gp[edi]);
            gp[eax] = gp[esi];
        }
        gp[edi] = pop(0xba489u);
        gp[esi] = pop(0xba48au);
        gp[ebx] = pop(0xba48bu);
        finish(0xba48cu, 8);
    }

    // BA490 releases the whole hierarchy in postorder. The root-only
    // disconnect is selected by the incoming byte, not by traversal depth.
    void release() {
        push(0xba490u, gp[ebx]);
        push(0xba491u, gp[ebp]);
        gp[ebp] = read(0xba492u, gp[esp] + 0xc, 4);
        push(0xba496u, gp[esi]);
        push(0xba49eu, gp[edi]);
        gp[edi] = (gp[ebp] & 0xffffu) * 12;
        gp[eax] = read(0xba4a2u, 0x4ecbd0u, 4);
        gp[ecx] = read(0xba4a7u, gp[eax] + 0x44, 4);
        set_low_byte(gp[eax], read(0xba4aau, gp[esp] + 0x18, 1));
        this->test8(gp[eax]);
        gp[esi] = read(0xba4b3u, gp[ecx] + gp[edi] + 8, 4);
        if (!flags.zf) {
            reached(release_root);
            this->compare32(read(0xba4b9u, gp[esi] + 0x14, 4), 0xffffffffu);
            if (!flags.zf) {
                gp[eax] = gp[ebp];
                child(0xba4c1u, 0xba4c6u, 0xbb8c0u);
            }
            gp[edx] = gp[ebp];
            child(0xba4c8u, 0xba4cdu, 0xb9330u);
            gp[edx] = read(0xba4cdu, gp[esi] + 4, 4) >> 8;
            flags.logic(gp[edx] & 1u, 1);
            if (!flags.zf) {
                reached(release_linked);
                push(0xba4d8u, gp[ebp]);
                child(0xba4d9u, 0xba4deu, 0xba7e0u);
            }
        } else reached(release_child);

        gp[eax] = gp[ebp];
        child(0xba4e0u, 0xba4e5u, 0xd6fa0u);
        gp[ebx] = gp[ebp];
        child(0xba4e7u, 0xba4ecu, 0xc0e90u);
        gp[ecx] = read(0xba4ecu, gp[esi] + 0x10, 4);
        while (gp[ecx] != 0xffffffffu) {
            gp[edx] = read(0xba4f4u, 0x4ecbd0u, 4);
            gp[edx] = read(0xba4fau, gp[edx] + 0x44, 4);
            gp[eax] = 3 * flags.logic(gp[ecx] & 0xffffu, 4);
            gp[eax] = read(0xba507u, gp[edx] + 4 * gp[eax] + 8, 4);
            gp[esi] = read(0xba50bu, gp[eax] + 0xc, 4);
            push(0xba50eu, 0);
            push(0xba510u, gp[ecx]);
            child(0xba511u, 0xba516u, 0xba490u);
            gp[ecx] = gp[esi];
        }

        // Reacquire the object's row after its children have been released.
        gp[ecx] = read(0xba51du, 0x4ecbd0u, 4);
        gp[edx] = read(0xba523u, gp[ecx] + 0x44, 4);
        gp[eax] = read(0xba526u, gp[edx] + gp[edi] + 8, 4);
        set_low_byte(gp[ebx], flags.logic((read(0xba52au, gp[eax] + 0xc0, 1) >> 6) & 1u, 1));
        if (!flags.zf) {
            reached(bracket_release);
            child(0xba538u, 0xba53du, 0x1496f0u);
        }
        gp[eax] = gp[ebp];
        child(0xba53fu, 0xba544u, 0x1cc390u);
        this->test8(gp[ebx]);
        if (!flags.zf) {
            child(0xba548u, 0xba54du, 0x282c10u);
            child(0xba54du, 0xba552u, 0x1496f0u);
        }
        gp[ebx] = gp[ebp];
        child(0xba554u, 0xba559u, 0x10dca0u);
        push(0xba559u, gp[ebp]);
        child(0xba55au, 0xba55fu, 0xbe330u);
        gp[edi] = pop(0xba55fu);
        gp[esi] = pop(0xba560u);
        gp[ebp] = pop(0xba561u);
        gp[ebx] = pop(0xba562u);
        finish(0xba563u, 8);
    }

    // C13B0, B9180's cleanup tail. The allocator and the object count
    // independently select the pressure level. The common quiet case
    // resets the pending bytes without ever touching the callback table.
    bool start_cleanup() {
        if (low_byte(gp[eax])) {
            reached(requested);
            set_low_byte(gp[ecx], read(0xc13cau, gp[esi] + 2, 1));
            gp[eax] = gp[ebp] = !low_byte(gp[ecx]);
            push(0xc13dfu, gp[edi]);
            store(0xc13e0u, gp[esp] + 0x13, 1, 0);
        } else {
            gp[edx] = read(0xc13eeu, 0x4eabbcu, 4);
            gp[eax] = read(0xc13f4u, gp[edx] + 0x38, 4);
            if (gp[eax]) {
                gp[ecx] = read(0xc13ffu, gp[edx] + 0x38, 4);
                gp[eax] = read(0xc1402u, gp[ecx], 4);
                gp[eax] += gp[ecx] - read(0xc1404u, gp[edx] + 0x28, 4);
            }
            gp[ecx] = read(0xc1409u, gp[edx] + 0x2c, 4) - gp[eax];
            bool urgent = std::int32_t(gp[ecx]) <= 0xcccc;
            if (!urgent) {
                gp[eax] = read(0xc1416u, 0x4ecbd0u, 4);
                gp[ecx] = read(0xc141bu, gp[eax] + 0x3c, 4);
                gp[edx] = 0x800u - gp[ecx];
                urgent = std::int32_t(gp[edx]) <= 0x66;
            }
            if (urgent) {
                reached(pressure);
                push(0xc1449u, gp[edi]);
                gp[ebp] = 3;
                store(0xc144fu, gp[esp] + 0x13, 1, 0);
            } else {
                if (std::int16_t(read(0xc142au, gp[esi] + 4, 2)) < 0x32) {
                    reached(quiet);
                    return false;
                }
                reached(regular);
                push(0xc1435u, gp[edi]);
                gp[ebp] = 2;
                store(0xc143bu, gp[esp] + 0x13, 1, 0);
            }
        }
        set_low_byte(gp[ebx], flags.logic(0, 1));
        gp[edi] = 0x44a660u;
        return true;
    }

    bool applicable() {
        gp[eax] = read(0xc1481u, gp[edi] - 8, 4);
        gp[ecx] = gp[ebp];
        gp[edx] = 1u << (gp[ecx] & 31u);
        if (!(gp[edx] & gp[eax])) return false;
        set_low_byte(gp[eax], read(0xc1491u, gp[edi] - 4, 1));
        if (low_byte(gp[eax]))
            set_low_byte(gp[eax], read(0xc1498u, gp[esp] + 0x13, 1));
        else return true;
        return low_byte(gp[eax]) != 0;
    }

    bool clean_one() {
        // Initialize a callback's buffers only on its first visit. A
        // successful retry retains BL and rechecks the owner's gate.
        this->test8(gp[ebx]);
        if (flags.zf) {
            gp[eax] = read(0xc14a4u, gp[edi], 4);
            this->test32(gp[eax]);
            if (!flags.zf) {
                push(0xc14aau, 0x2800u);
                gp[ecx] = gp[esp] + 0x218;
                push(0xc14b6u, gp[ecx]);
                push(0xc14b7u, gp[ebp]);
                child(0xc14b8u, 0xc14bau, gp[eax]);
            }
            set_low_byte(gp[ebx], 1);
        }
        push(0xc14bcu, 0x200u);
        gp[edx] = gp[esp] + 0x18;
        push(0xc14c5u, gp[edx]);
        gp[eax] = gp[esp] + 0x1a;
        push(0xc14cau, gp[eax]);
        push(0xc14cbu, 0x2800u);
        gp[ecx] = gp[esp] + 0x224;
        push(0xc14d7u, gp[ecx]);
        push(0xc14d8u, gp[ebp]);
        store(0xc14d9u, gp[esp] + 0x2a, 1, 0);
        child(0xc14deu, 0xc14e1u, read(0xc14deu, gp[edi] + 4, 4));
        set_low_byte(gp[edx], read(0xc14e1u, gp[esp] + 0x12, 1));
        set_low_byte(gp[eax], !low_byte(gp[edx]));
        return low_byte(gp[edx]) != 0;
    }

    void cleanup() {
        gp[eax] = 0x2a04;
        child(0xc13b5u, 0xc13bau, 0x32a660u);
        push(0xc13bau, gp[ebx]);
        push(0xc13bbu, gp[ebp]);
        push(0xc13bcu, gp[esi]);
        gp[esi] = read(0xc13bdu, 0x4eabc4u, 4);
        set_low_byte(gp[eax], read(0xc13c3u, gp[esi] + 1, 1));
        if (!start_cleanup()) {
            store(0xc1527u, gp[esi] + 1, 1, 0);
            store(0xc152bu, gp[esi] + 2, 1, 0);
            gp[esi] = pop(0xc152fu);
            gp[ebp] = pop(0xc1530u);
            gp[ebx] = pop(0xc1531u);
            gp[esp] = flags.plus(gp[esp], 0x2a04, 4);
            finish(0xc1538u);
            return;
        }
        for (;;) {
            gp[eax] = read(0xc1463u, gp[edi] + 4, 4);
            if (!gp[eax]) break;
            this->test32(gp[eax]);
            gp[esi] = gp[esp] + 0x13;
            gp[eax] = gp[ebp];
            child(0xc1474u, 0xc1479u, 0xc11f0u);
            if (!low_byte(gp[eax])) {
                reached(finished);
                gp[eax] = read(0xc150fu, 0x4eabc4u, 4);
                gp[edi] = pop(0xc1514u);
                gp[esi] = pop(0xc1515u);
                gp[ebp] = pop(0xc1516u);
                store(0xc1517u, gp[eax] + 1, 1, 0);
                store(0xc151bu, gp[eax] + 2, 1, 0);
                gp[ebx] = pop(0xc151fu);
                gp[esp] = flags.plus(gp[esp], 0x2a04, 4);
                finish(0xc1526u);
                return;
            }
            const bool active = applicable();
            if (active && clean_one()) reached(retry);
            else {
                reached(active ? next : skip);
                gp[edi] += 16;
                set_low_byte(gp[ebx], 0);
            }
            gp[esi] = read(0xc145du, 0x4eabc4u, 4);
        }
        reached(exhausted);
        gp[edi] = pop(0xc14fcu);
        store(0xc14fdu, gp[esi] + 1, 1, 0);
        store(0xc1501u, gp[esi] + 2, 1, 0);
        gp[esi] = pop(0xc1505u);
        gp[ebp] = pop(0xc1506u);
        gp[ebx] = pop(0xc1507u);
        gp[esp] = flags.plus(gp[esp], 0x2a04, 4);
        finish(0xc150eu);
    }

    void write_velocity(Word first, Word second, Word third) {
        write_scalar(first, gp[esi], s.xmm[2]);
        write_scalar(second, gp[esi] + 4, s.xmm[3]);
        write_scalar(third, gp[esi] + 8, s.xmm[4]);
    }

    // FA430, the vehicle child of component tick 1D6FB0. Scale the three
    // velocity components first. For types 0/1 the signed contact mask is
    // indexed modulo 32. Damping affects only the tangential part.
    void vehicle_response() {
        auto &v = s.xmm;
        push(0xfa430u, gp[ebx]);
        push(0xfa431u, gp[edi]);
        push(0xfa432u, 2);
        gp[ebx] = gp[eax];
        native_frame_body_query::call<0xfa436u>(*this, route, gp[ebx], 2u);
        v[5] = _mm_setzero_ps();
        gp[edi] = gp[eax];
        v[0] = scalar(0xfa440u, gp[edi] + 0x25c);
        flags.scalar_compare(v[0], v[5], true);
        const auto status = (flags.bits() | 2u) & 0xffu;
        gp[eax] = (gp[eax] & 0xffff00ffu) | (status << 8);
        flags.logic(status & 0x44u, 1);
        if (flags.pf) {
            reached(scale);
            gp[eax] = read(0xfa455u, gp[edi], 4);
            gp[ecx] = read(0xfa457u, 0x4f0414u, 4);
            v[2] = scalar(0xfa45du, gp[esi]);
            v[3] = scalar(0xfa461u, gp[esi] + 4);
            v[4] = scalar(0xfa466u, gp[esi] + 8);
            gp[eax] = read(0xfa473u, gp[ecx] + 16 * (gp[eax] & 0xffffu) + 8, 4);
            v[0] = scalar(0xfa477u, gp[eax] + 0x2e0);
            for (unsigned i = 2; i < 5; ++i) v[i] = _mm_mul_ss(v[i], v[0]);
            write_velocity(0xfa48bu, 0xfa48fu, 0xfa494u);
            gp[ecx] = native_object_tick_detail::sx16(read(0xfa499u, gp[eax] + 0x1f0, 2));
            this->test32(gp[ecx]);
            if (!flags.sf) {
                this->compare32(gp[ecx], 1);
                if (gp[ecx] <= 1) {
                    reached(grounded);
                    ground_response();
                } else {
                    this->compare32(gp[ecx], 5);
                    if (flags.zf) {
                        gp[eax] = gp[ebx];
                        child(0xfa4b8u, 0xfa4bdu, 0xd3750u);
                        flags.scalar_compare(v[0], v[5], false);
                        if (!flags.cf && !flags.zf) {
                            reached(tilt);
                            v[0] = scalar(0xfa4c6u, gp[edi] + 0x1b0);
                            flags.scalar_compare(v[0], v[5], false);
                            v[5] = flags.cf ? _mm_sub_ss(v[5], scalar(0xfa4d8u, gp[edi] + 0x1b0)) : v[0];
                            v[0] = _mm_sub_ss(scalar(0xfa4e0u, 0x46a0d0u), v[5]);
                            gp[edi] = pop(0xfa4ecu);
                            for (unsigned i = 2; i < 5; ++i) v[i] = _mm_mul_ss(v[i], v[0]);
                            write_velocity(0xfa4f9u, 0xfa4fdu, 0xfa502u);
                            gp[ebx] = pop(0xfa507u);
                            finish(0xfa508u);
                            return;
                        }
                    }
                }
            }
        } else reached(no_component);
        gp[edi] = pop(0xfa5cbu);
        gp[ebx] = pop(0xfa5ccu);
        finish(0xfa5cdu);
    }

    void ground_response() {
        gp[eax] = read(0xfa509u, gp[eax] + 0x2f0, 4);
        this->test32(gp[eax]);
        if (std::int32_t(gp[eax]) <= 0) return;
        gp[edx] = native_object_tick_detail::sx16(read(0xfa51fu, gp[edi] + 0x38e, 2));
        push(0xfa526u, gp[ebp]);
        // A complete group of 32 tests repeats. Count zero bits in the
        // repeated word and the low remainder, even for counts above 32.
        const Word count = gp[eax];
        const Word last = (1u << (count & 31u)) - 1;
        gp[ebx] = (count >> 5) * std::popcount(~gp[edx]) + std::popcount(~gp[edx] & last);
        gp[ecx] = count;
        gp[ebp] = pop(0xfa538u);
        gp[eax] = count >> 1;
        this->compare32(gp[ebx], gp[eax]);
        if (gp[ebx] <= gp[eax]) {
            reached(no_contact);
            return;
        }
        auto &v = s.xmm;
        v[0] = scalar(0xfa543u, gp[edi] + 0x84);
        v[1] = scalar(0xfa54bu, gp[edi] + 0x80);
        v[1] = _mm_mul_ss(v[1], v[3]);
        v[0] = _mm_add_ss(_mm_mul_ss(v[0], v[4]), v[1]);
        v[1] = _mm_mul_ss(v[2], scalar(0xfa562u, gp[edi] + 0x7c));
        v[0] = _mm_add_ss(v[0], v[1]);
        flags.scalar_compare(v[5], v[0], false);
        if (flags.cf || flags.zf) {
            reached(supported);
            return;
        }
        reached(damped);
        v[1] = scalar(0xfa570u, gp[edi] + 0x7c);
        v[5] = scalar(0xfa575u, gp[edi] + 0x80);
        v[6] = scalar(0xfa57du, gp[edi] + 0x84);
        constexpr unsigned normal[] = {1, 5, 6};
        for (auto i : normal) v[i] = _mm_mul_ss(v[i], v[0]);
        v[0] = scalar(0xfa591u, 0x46a330u);
        for (unsigned i = 0; i < 3; ++i) {
            const auto along = v[normal[i]];
            const auto tangent = _mm_sub_ss(v[2 + i], along);
            v[2 + i] = _mm_add_ss(_mm_mul_ss(tangent, v[0]), along);
        }
        write_velocity(0xfa5bdu, 0xfa5c1u, 0xfa5c6u);
    }

    // 11E410. A live cluster receives the unit power value. Read the
    // sleep flag again after the callback, which can change the object.
    void cluster_tick() {
        const Word handle = read(0x11e410u, gp[esp] + 4, 4);
        gp[ecx] = read(0x11e414u, 0x4ecbd0u, 4);
        gp[edx] = read(0x11e41au, gp[ecx] + 0x44, 4);
        gp[eax] = 3 * flags.logic(handle & 0xffffu, 4);
        push(0x11e425u, gp[esi]);
        gp[esi] = read(0x11e426u, gp[edx] + 4 * gp[eax] + 8, 4);
        gp[ecx] = flags.logic(0, 4);
        gp[ecx] = read(0x11e42cu, gp[esi] + 0xc0, 2);
        set_low_byte(gp[eax], flags.logic(0, 1));
        gp[ecx] = flags.right(gp[ecx], 12, 4, false);
        if (flags.logic(gp[ecx] & 1u, 1)) {
            gp[ecx] = read(0x11e43du, gp[esi] + 0xb4, 4);
            this->compare32(gp[ecx], ~0u);
            if (!flags.zf) {
                reached(cluster_power);
                gp[eax] = read(0x11e448u, 0x52be5cu, 4);
                gp[ecx] = flags.logic(gp[ecx] & 0xffffu, 4);
                gp[edx] = gp[ecx] * 5;
                gp[ecx] = read(0x11e456u, gp[eax] + 0x44, 4);
                gp[edx] = flags.shift(gp[edx], 5, 4);
                push(0x11e45cu, 0x3f800000u);
                gp[edx] = flags.plus(gp[edx], gp[ecx], 4);
                push(0x11e463u, gp[edx]);
                child(0x11e464u, 0x11e469u, 0x1da750u);
                set_low_byte(gp[eax], 1);
            }
        }
        if (!flags.logic(read(0x11e46bu, gp[esi] + 0xc1, 1) & 1u, 1)) {
            reached(refresh_time);
            gp[ecx] = read(0x11e474u, 0x51df54u, 4);
            gp[edx] = read(0x11e47au, gp[ecx] + 8, 4);
            store(0x11e47du, gp[esi] + 0xbc, 4, gp[edx]);
            set_low_byte(gp[eax], 1);
        }
        gp[esi] = pop(0x11e485u);
        finish(0x11e486u, 4);
    }

    // 10F3A0. The optional signed offset names a component within the
    // object. 1D39C0 updates it before the descriptor is inspected.
    bool component_active() {
        flags.minus(read(0x10f3e4u, gp[esi] + 0x68, 4), ~0u, 4);
        if (flags.zf) return false;
        gp[eax] = read(0x10f3eau, gp[esi], 4);
        this->compare32(gp[eax], ~0u);
        if (flags.zf) return false;
        flags.minus(read(0x10f3f1u, gp[esi] + 6, 2), ~0u, 2);
        if (flags.zf) return false;
        gp[ecx] = read(0x10f3f8u, 0x4f0414u, 4);
        gp[edx] = read(0x10f3feu, gp[esi] + 4, 4);
        gp[eax] = flags.logic(gp[eax] & 0xffffu, 4);
        gp[eax] = flags.shift(gp[eax], 4, 4);
        gp[eax] = read(0x10f409u, gp[ecx] + gp[eax] + 8, 4);
        if (!native_frame_descriptor_nodes::lookup(*this, gp[eax], gp[edx], 0x10f415u)) {
            push(0x10f40du, gp[edx]);
            gp[edx] = gp[eax];
            child(0x10f410u, 0x10f415u, 0x1e3150u);
        }
        flags.minus(read(0x10f415u, gp[eax] + 0x14, 2), 1, 2);
        return !flags.zf && flags.sf == flags.of;
    }
    void component_tick() {
        gp[ecx] = read(0x10f3a0u, 0x4ecbd0u, 4);
        gp[edx] = read(0x10f3a6u, gp[ecx] + 0x44, 4);
        push(0x10f3a9u, gp[ebx]);
        push(0x10f3aau, gp[edi]);
        gp[edi] = read(0x10f3abu, gp[esp] + 12, 4);
        const Word index = flags.logic(gp[edi] & 0xffffu, 4);
        gp[eax] = read(0x10f3b9u, gp[edx] + 12 * index + 8, 4);
        set_low_byte(gp[ebx], flags.logic(0, 1));
        flags.minus(read(0x10f3bfu, gp[eax] + 0x12a, 2), ~0u, 2);
        if (flags.zf) {
            reached(absent_offset);
            gp[edi] = pop(0x10f42bu);
            set_low_byte(gp[eax], gp[ebx]);
            gp[ebx] = pop(0x10f42eu);
            finish(0x10f42fu, 4);
            return;
        }
        push(0x10f3c9u, gp[esi]);
        gp[esi] = native_object_tick_detail::sx16(read(0x10f3cau, gp[eax] + 0x12a, 2));
        push(0x10f3d1u, 0);
        push(0x10f3d3u, 0);
        push(0x10f3d5u, 0);
        push(0x10f3d7u, gp[edi]);
        gp[esi] = flags.plus(gp[esi], gp[eax], 4);
        push(0x10f3dau, 0xc1630u);
        child(0x10f3dfu, 0x10f3e4u, 0x1d39c0u);
        if (component_active()) {
            reached(active_descriptor);
            gp[eax] = gp[edi];
            if (!native_frame_wake_tree::transfer_port(*this, 0x10f41eu, 0x10f423u, gp[eax]))
                child(0x10f41eu, 0x10f423u, 0xbda50u);
            gp[esi] = pop(0x10f423u);
            gp[edi] = pop(0x10f424u);
            set_low_byte(gp[eax], 1);
            gp[ebx] = pop(0x10f427u);
            finish(0x10f428u, 4);
        } else {
            reached(inactive_descriptor);
            gp[esi] = pop(0x10f432u);
            gp[edi] = pop(0x10f433u);
            set_low_byte(gp[eax], gp[ebx]);
            gp[ebx] = pop(0x10f436u);
            finish(0x10f437u, 4);
        }
    }

    // FDDE0. Preserve the original velocity for FDEB0. The optional
    // contribution from 10EAB0 is added to the post-callback velocity.
    void velocity_tick() {
        gp[esp] = flags.minus(gp[esp], 24, 4);
        gp[ecx] = read(0xfdde3u, 0x4ecbd0u, 4);
        gp[edx] = read(0xfdde9u, gp[ecx] + 0x44, 4);
        push(0xfddecu, gp[ebx]);
        push(0xfddedu, gp[esi]);
        push(0xfddeeu, gp[edi]);
        gp[edi] = read(0xfddefu, gp[esp] + 40, 4);
        const Word index = flags.logic(gp[edi] & 0xffffu, 4);
        gp[eax] = read(0xfddfdu, gp[edx] + 12 * index + 8, 4);
        gp[esi] = gp[eax] + 0x88;
        gp[ecx] = gp[esi];
        gp[edx] = read(0xfde09u, gp[ecx], 4);
        store(0xfde0bu, gp[esp] + 12, 4, gp[edx]);
        gp[edx] = read(0xfde0fu, gp[ecx] + 4, 4);
        gp[ecx] = read(0xfde12u, gp[ecx] + 8, 4);
        store(0xfde15u, gp[esp] + 20, 4, gp[ecx]);
        flags.logic(read(0xfde19u, gp[eax] + 0xc1, 1) & 1u, 1);
        store(0xfde20u, gp[esp] + 16, 4, gp[edx]);
        bool request = flags.zf;
        if (!request) {
            gp[edx] = flags.right(read(0xfde26u, gp[eax] + 0x12c, 4), 14, 4, false);
            request = flags.logic(gp[edx] & 1u, 1) != 0;
        }
        bool add = false;
        if (request) {
            reached(request_velocity);
            gp[eax] = flags.right(read(0xfde34u, gp[eax] + 0x12c, 4), 15, 4, false);
            set_low_byte(gp[eax], flags.logic(gp[eax] & 1u, 1));
            store(0xfde3fu, gp[esp] + 40, 1, low_byte(gp[eax]));
            gp[ecx] = read(0xfde43u, gp[esp] + 40, 4);
            push(0xfde47u, gp[ecx]);
            gp[edx] = gp[esp] + 28;
            push(0xfde4cu, gp[edx]);
            push(0xfde4du, gp[edi]);
            gp[ebx] = gp[esp] + 24;
            child(0xfde52u, 0xfde57u, 0x10eab0u);
            this->test8(gp[eax]);
            add = !flags.zf;
        }
        set_low_byte(gp[ebx], add ? 1 : flags.logic(0, 1));
        gp[eax] = gp[esp] + 12;
        push(0xfde65u, gp[eax]);
        push(0xfde66u, gp[edi]);
        child(0xfde67u, 0xfde6cu, 0xfdeb0u);
        this->test8(gp[ebx]);
        set_low_byte(gp[eax], 1);
        if (!flags.zf) {
            reached(add_velocity);
            for (Word i = 0; i < 3; ++i) {
                constexpr Word load_pc[]{0xfde72u, 0xfde80u, 0xfde90u};
                const Word pc = load_pc[i];
                s.xmm[0] = scalar(pc, gp[esi] + 4 * i);
                s.xmm[0] = _mm_add_ss(s.xmm[0], scalar(pc + (i ? 5 : 4), gp[esp] + 24 + 4 * i));
                write_scalar(pc + (i ? 11 : 10), gp[esi] + 4 * i, s.xmm[0]);
            }
        }
        gp[edi] = pop(0xfdea0u);
        gp[esi] = pop(0xfdea1u);
        gp[ebx] = pop(0xfdea2u);
        gp[esp] = flags.plus(gp[esp], 24, 4);
        finish(0xfdea6u, 4);
    }

    static void set_word(Word& reg, Word value) {
        reg = (reg & 0xffff0000u) | (value & 0xffffu);
    }

    // FAA30. The two attachment cases release with the same scaled
    // vector, but the slot updates and memory read order differ.
    void release_attachment(bool first) {
        auto &v = s.xmm;
        const Word slot = gp[ebp] + 0x12c;
        if (first) {
            store(0xfaaf0u, slot, 1, flags.logic(read(0xfaaf0u, slot, 1) & 0xdfu, 1));
            gp[eax] = read(0xfaaf7u, 0x51df54u, 4);
            v[0] = scalar(0xfaafcu, gp[eax] + 4);
            gp[eax] = read(0xfab01u, 0x474d1cu, 4);
            gp[ecx] = read(0xfab06u, 0x52be68u, 4);
            v[0] = _mm_mul_ss(v[0], scalar(0xfab0cu, gp[ecx]));
            v[1] = _mm_mul_ss(scalar(0xfab10u, gp[eax]), v[0]);
            write_scalar(0xfab18u, gp[esp] + 0x14, v[1]);
            v[1] = _mm_mul_ss(scalar(0xfab1eu, gp[eax] + 4), v[0]);
            push(0xfab27u, 0);
            gp[edx] = gp[esp] + 0x18;
            write_scalar(0xfab2du, gp[esp] + 0x1c, v[1]);
            v[1] = scalar(0xfab33u, gp[eax] + 8);
            push(0xfab38u, gp[edx]);
        } else {
            gp[edx] = read(0xfab96u, 0x51df54u, 4);
            gp[eax] = read(0xfab9cu, 0x52be68u, 4);
            v[0] = scalar(0xfaba1u, gp[edx] + 4);
            v[0] = _mm_mul_ss(v[0], scalar(0xfaba6u, gp[eax]));
            gp[eax] = read(0xfabaau, 0x474d1cu, 4);
            v[1] = _mm_mul_ss(scalar(0xfabafu, gp[eax]), v[0]);
            write_scalar(0xfabb7u, gp[esp] + 0x14, v[1]);
            v[1] = _mm_mul_ss(scalar(0xfabbdu, gp[eax] + 4), v[0]);
            write_scalar(0xfabc6u, gp[esp] + 0x18, v[1]);
            v[1] = scalar(0xfabccu, gp[eax] + 8);
            store(0xfabd1u, slot, 1, flags.logic(read(0xfabd1u, slot, 1) & 0xbfu, 1));
            push(0xfabd8u, 0);
            gp[ecx] = gp[esp] + 0x18;
            push(0xfabdeu, gp[ecx]);
        }
        v[1] = _mm_mul_ss(v[1], v[0]);
        gp[eax] = gp[ebx];
        write_scalar(0xfabe5u, gp[esp] + 0x24, v[1]);
        child(0xfabebu, 0xfabf0u, 0xfc540u);
    }

    bool follow_attachment() {
        gp[eax] = flags.right(read(0xfaa92u, gp[esi] + 0xbc, 4), 2, 4, false);
        if (flags.logic(gp[eax] & 1u, 1)) return false;
        set_word(gp[eax], read(0xfaaa3u, gp[ebp] + 0x12c, 2));
        set_low_byte(gp[ecx], flags.right(low_byte(gp[eax]), 5, 1, false));
        if (flags.logic(gp[ecx] & 1u, 1)) {
            set_word(gp[edx], read(0xfaab8u, gp[ebp] + 0x130, 2));
            flags.minus(gp[edx] & 0xffffu, read(0xfaabfu, 0x474c24u, 2), 2);
            if (flags.zf) {
                if (!flags.logic(read(0xfaac8u, gp[ebp] + 0x136, 1) & 8u, 1)) return false;
                gp[eax] = read(0xfaad5u, gp[ebp] + 0x137, 1);
                gp[ecx] = native_object_tick_detail::sx16(read(0xfaadcu, gp[ebp] + 0x132, 2));
                child(0xfaae3u, 0xfaae8u, 0x186e70u);
                this->test8(gp[eax]);
                if (flags.zf) {
                    reached(release_first);
                    release_attachment(true);
                }
                return true;
            }
        }
        set_low_byte(gp[eax], flags.right(low_byte(gp[eax]), 6, 1, false));
        if (!flags.logic(gp[eax] & 1u, 1)) return false;
        gp[edi] = read(0xfab49u, gp[ebp] + 0x13c, 4);
        push(0xfab4fu, ~0u);
        gp[eax] = gp[edi];
        if (!native_frame_object_body::transfer_port(*this, 0xfab53u, 0xfab58u))
            child(0xfab53u, 0xfab58u, 0xbcdf0u);
        this->test32(gp[eax]);
        if (flags.zf) {
            reached(release_second);
            release_attachment(false);
        } else {
            reached(follow_parent);
            set_word(gp[ecx], read(0xfab5cu, gp[ebp] + 0x13b, 1));
            gp[eax] = gp[ebp] + 0x140;
            store(0xfab6au, gp[esp] + 0x24, 4, gp[eax]);
            gp[eax] = gp[edi];
            push(0xfab70u, gp[ecx]);
            child(0xfab71u, 0xfab76u, 0xbac00u);
            push(0xfab76u, gp[eax]);
            gp[eax] = read(0xfab77u, gp[esp] + 0x28, 4);
            gp[edx] = gp[esp] + 0x2c;
            child(0xfab7fu, 0xfab84u, 0x145070u);
            push(0xfab84u, 0);
            gp[edi] = gp[ebp] + 0x158;
            push(0xfab8cu, gp[ebx]);
            gp[eax] = gp[edx];
            child(0xfab8fu, 0xfab94u, 0xfcb00u);
        }
        return true;
    }

    void update_attached_motion() {
        if (follow_attachment()) store(0xfabf0u, gp[esp] + 0x13, 1, 1);
        const auto bits = read(0xfabf5u, gp[ebp] + 0x12c, 1);
        set_low_byte(gp[edx], flags.right(bits, 4, 1, false));
        if (flags.logic(gp[edx] & 1u, 1)) {
            reached(damp_rotation);
            auto &v = s.xmm;
            v[1] = scalar(0xfac03u, gp[ebp] + 0x94);
            v[0] = scalar(0xfac0bu, 0x46a194u);
            v[1] = _mm_mul_ss(v[1], v[0]);
            write_scalar(0xfac17u, gp[ebp] + 0x94, v[1]);
            v[1] = _mm_mul_ss(scalar(0xfac1fu, gp[ebp] + 0x98), v[0]);
            write_scalar(0xfac2bu, gp[ebp] + 0x98, v[1]);
            v[1] = _mm_mul_ss(scalar(0xfac33u, gp[ebp] + 0x9c), v[0]);
            gp[eax] = gp[ebx];
            write_scalar(0xfac41u, gp[ebp] + 0x9c, v[1]);
            child(0xfac49u, 0xfac4eu, 0xfc9e0u);
            store(0xfac4eu, gp[esp] + 0x13, 1, 1);
        }
        flags.logic(read(0xfac53u, gp[ebp] + 0xc1, 1) & 1u, 1);
    }

    void expiry_record() {
        reached(expiry_payload);
        gp[esi] = gp[esp] + 0x28;
        gp[eax] = gp[ebx];
        store(0xfacbbu, gp[esp] + 0xb0, 2, 0xffffu);
        child(0xfacc5u, 0xfaccau, 0xbbe00u);
        push(0xfaccau, gp[edi]);
        gp[edx] = gp[esp] + 0x38;
        child(0xfaccfu, 0xfacd4u, 0xd8bb0u);
        gp[eax] = read(0xfacd4u, gp[esp] + 0x18, 4);
        gp[ecx] = read(0xfacd8u, gp[esp] + 0x1c, 4);
        gp[edx] = read(0xfacdcu, gp[esp] + 0x14, 4);
        s.xmm[0] = scalar(0xface0u, 0x46a0d0u);
        store(0xface8u, gp[esp] + 0x40, 4, gp[eax]);
        store(0xfacecu, gp[esp] + 0x44, 4, gp[ecx]);
        gp[eax] = gp[esp] + 0x50;
        gp[ecx] = gp[ebx];
        store(0xfacf6u, gp[esp] + 0xb8, 1, 4);
        store(0xfacfeu, gp[esp] + 0x3c, 4, gp[edx]);
        write_scalar(0xfad02u, gp[esp] + 0x88, s.xmm[0]);
        if (!native_frame_root_words::transfer_port(*this, 0xfad0bu, 0xfad10u, gp[ecx], gp[eax]))
            child(0xfad0bu, 0xfad10u, 0xbc330u);
        gp[edx] = read(0xfad10u, gp[esp] + 0x30, 4);
        gp[eax] = read(0xfad14u, gp[esp] + 0x28, 4);
        gp[ecx] = read(0xfad18u, gp[esp] + 0x2c, 4);
        store(0xfad1cu, gp[esp] + 0x6c, 4, gp[edx]);
        store(0xfad20u, gp[esp] + 0x60, 4, gp[edx]);
        push(0xfad24u, ~0u);
        gp[edx] = gp[esp] + 0x38;
        push(0xfad2au, gp[edx]);
        store(0xfad2bu, gp[esp] + 0x6c, 4, gp[eax]);
        store(0xfad2fu, gp[esp] + 0x70, 4, gp[ecx]);
        store(0xfad33u, gp[esp] + 0x60, 4, gp[eax]);
        store(0xfad37u, gp[esp] + 0x64, 4, gp[ecx]);
        child(0xfad3bu, 0xfad40u, 0xd91d0u);
        gp[esi] = read(0xfad40u, gp[esp] + 0x20, 4);
    }

    void expire() {
        reached(expire_timer);
        gp[ecx] = gp[esp] + 0x14;
        gp[eax] = gp[ebx];
        child(0xfaca1u, 0xfaca6u, 0xbe1c0u);
        gp[edi] = read(0xfaca6u, gp[esi] + 0x110, 4);
        this->compare32(gp[edi], ~0u);
        if (!flags.zf) expiry_record();
        gp[eax] = read(0xfad44u, gp[esi] + 0x128, 4);
        s.xmm[0] = _mm_setzero_ps();
        push(0xfad4du, 0);
        push(0xfad4fu, 0);
        push(0xfad51u, 0);
        gp[edx] = gp[ebx];
        push(0xfad55u, gp[eax]);
        gp[ebx] = gp[esp] + 0x24;
        child(0xfad5au, 0xfad5fu, 0x179610u);
        gp[ecx] = read(0xfad5fu, gp[esp] + 0xc0, 4);
        push(0xfad66u, gp[ecx]);
        child(0xfad67u, 0xfad6cu, 0xba570u);
        gp[esi] = read(0xfad6cu, gp[esp] + 0x20, 4);
        gp[ebx] = read(0xfad70u, gp[esp] + 0xc0, 4);
    }
    void attachment_tick() {
        gp[esp] = flags.minus(gp[esp], 0xac, 4);
        gp[ecx] = read(0xfaa36u, 0x4ecbd0u, 4);
        gp[edx] = read(0xfaa3cu, gp[ecx] + 0x44, 4);
        gp[ecx] = read(0xfaa3fu, 0x4f0414u, 4);
        push(0xfaa45u, gp[ebx]);
        gp[ebx] = read(0xfaa46u, gp[esp] + 0xb4, 4);
        gp[eax] = flags.logic(gp[ebx] & 0xffffu, 4) * 3;
        push(0xfaa57u, gp[ebp]);
        gp[ebp] = read(0xfaa58u, gp[edx] + 4 * gp[eax] + 8, 4);
        gp[eax] = read(0xfaa5cu, gp[ebp], 4);
        gp[edx] = read(0xfaa5fu, gp[ebp] + 4, 4);
        gp[eax] = flags.logic(gp[eax] & 0xffffu, 4);
        gp[eax] = flags.shift(gp[eax], 4, 4);
        push(0xfaa6au, gp[esi]);
        gp[esi] = read(0xfaa6bu, gp[ecx] + gp[eax] + 8, 4);
        gp[edx] = flags.right(gp[edx], 8, 4, false);
        flags.logic(gp[edx] & 1u, 1);
        store(0xfaa75u, gp[esp] + 0x1c, 4, gp[esi]);
        store(0xfaa79u, gp[esp] + 0xf, 1, 0);
        if (flags.zf) {
            reached(parent_only);
            gp[eax] = read(0xfad85u, gp[ebp] + 0x14, 4);
        } else {
            flags.logic(read(0xfaa84u, gp[ebp] + 0xc1, 1) & 1u, 1);
            push(0xfaa8bu, gp[edi]);
            if (!flags.zf) update_attached_motion();
            if (flags.zf) {
                gp[eax] = gp[ebx];
                if (!native_frame_wake_tree::transfer_port(*this, 0xfac5eu, 0xfac63u, gp[eax]))
                    child(0xfac5eu, 0xfac63u, 0xbda50u);
                store(0xfac63u, gp[esp] + 0x13, 1, 1);
            }
            gp[eax] = flags.logic(0, 4);
            gp[eax] = read(0xfac6au, gp[ebp] + 0x12e, 2);
            flags.logic(gp[eax], 2);
            if (!flags.zf && flags.sf == flags.of) {
                gp[ecx] = read(0xfac7au, 0x4f3218u, 4);
                gp[eax] = flags.increment(gp[eax], 4, true);
                store(0xfac81u, gp[ebp] + 0x12e, 2, gp[eax] & 0xffffu);
                flags.minus(read(0xfac88u, gp[ecx] + 12, 1), 4, 1);
                if (!flags.zf && !flags.logic(gp[eax] & 0xffffu, 2)) expire();
                store(0xfad77u, gp[esp] + 0x13, 1, 1);
            }
            gp[eax] = read(0xfad7cu, gp[ebp] + 0xc8, 4);
            gp[edi] = pop(0xfad82u);
        }
        this->compare32(gp[eax], ~0u);
        if (!flags.zf) {
            gp[ecx] = read(0xfad8du, gp[esi] + 0x104, 4);
            this->test32(gp[ecx]);
            gp[eax] = gp[esi] + 0x104;
            if (!flags.zf && flags.sf == flags.of) {
                reached(attached_effect);
                push(0xfad9du, gp[eax]);
                child(0xfad9eu, 0xfada3u, 0x171980u);
            }
        }
        push(0xfada3u, gp[ebx]);
        child(0xfada4u, 0xfada9u, 0xfadc0u);
        set_low_byte(gp[eax], read(0xfada9u, gp[esp] + 0xf, 1));
        gp[esi] = pop(0xfadadu);
        gp[ebp] = pop(0xfadaeu);
        gp[ebx] = pop(0xfadafu);
        gp[esp] = flags.plus(gp[esp], 0xac, 4);
        finish(0xfadb6u, 4);
    }

    // DF5F0. Select the contact position from the object frame or the
    // BC190 result, then pass all ten arguments to 1EEB50. E65A0 consumes
    // no stacked arguments. Keep the original scratch slots observable.
    void select_contact() {
        gp[eax] = read(0xdf641u, gp[esp] + 0x10, 4);
        gp[ecx] = flags.right(read(0xdf645u, gp[eax] + 0xbc, 4), 11, 4, false);
        set_low_byte(gp[ecx], flags.logic(gp[ecx] & 1u, 1));
        store(0xdf651u, gp[esp] + 0x58, 1, low_byte(gp[ecx]));
        if (!flags.zf) {
            reached(contact_frame);
            gp[edx] = read(0xdf657u, gp[esp] + 0x24, 4);
            gp[eax] = read(0xdf65bu, gp[esp] + 0x28, 4);
            gp[ecx] = read(0xdf65fu, gp[esp] + 0x2c, 4);
        } else {
            gp[edx] = read(0xdf665u, 0x4ecbd0u, 4);
            gp[eax] = read(0xdf66bu, gp[edx] + 0x44, 4);
            gp[ecx] = read(0xdf66eu, gp[eax] + gp[edi] + 8, 4);
            gp[ecx] = flags.plus(gp[ecx], 0x168, 4);
            gp[edx] = read(0xdf678u, gp[ecx], 4);
            gp[eax] = read(0xdf67au, gp[ecx] + 4, 4);
            gp[ecx] = read(0xdf67du, gp[ecx] + 8, 4);
        }
        auto &v = s.xmm;
        v[1] = scalar(0xdf680u, 0x46a284u);
        store(0xdf688u, gp[esp] + 0x14, 4, gp[edx]);
        gp[edx] = native_object_tick_detail::sx8(read(0xdf68cu, gp[esi] + 0x39c, 1));
        store(0xdf693u, gp[esp] + 0x18, 4, gp[eax]);
        gp[eax] = read(0xdf697u, 0x51df54u, 4);
        v[0] = _mm_cvtsi32_ss(v[0], std::int32_t(gp[edx]));
        v[0] = _mm_mul_ss(v[0], scalar(0xdf6a0u, gp[eax] + 4));
        flags.scalar_compare(v[1], v[0], false);
        store(0xdf6a8u, gp[esp] + 0x1c, 4, gp[ecx]);
        set_low_byte(gp[edx], flags.cf || flags.zf ? flags.logic(0, 1) : 1);
    }

    bool output_bit(Word& reg, Word input, unsigned shift, Word site) {
        const Word bit = flags.right(low_byte(input), shift, 1, false) & 1u;
        set_low_byte(reg, flags.logic(bit, 1));
        store(site, gp[esp] + 0x58, 1, bit);
        return bit != 0;
    }
    void contact_query() {
        set_word(gp[ebx], read(0xdf6b4u, gp[ebx], 2));
        const bool enabled = output_bit(gp[ecx], gp[ebx], 2, 0xdf6bfu) &&
                             output_bit(gp[ebx], gp[ebx], 4, 0xdf6cbu);
        set_low_byte(gp[ecx], enabled ? 1 : flags.logic(0, 1));
        set_word(gp[eax], read(0xdf6d7u, gp[esi] + 0xc0, 2));
        if (output_bit(gp[ebx], gp[eax], 2, 0xdf6e6u) ||
            output_bit(gp[ebx], gp[eax], 1, 0xdf6f3u)) {
            reached(contact_owner);
            gp[edi] = read(0xdf703u, gp[esi] + 0xb8, 4);
            store(0xdf709u, gp[esp] + 0x58, 4, gp[edi]);
        } else store(0xdf6f9u, gp[esp] + 0x58, 4, ~0u);
        set_low_byte(gp[ebx], gp[eax] >> 8);
        gp[eax] = gp[esi] + 0x1b0;
        push(0xdf715u, gp[eax]);
        gp[eax] = gp[esp] + 0x18;
        push(0xdf71au, gp[eax]);
        gp[eax] = gp[esp] + 0x50;
        push(0xdf71fu, gp[eax]);
        gp[eax] = read(0xdf720u, gp[esp] + 0x6c, 4);
        push(0xdf724u, gp[eax]);
        push(0xdf725u, gp[edx]);
        push(0xdf726u, gp[ecx]);
        gp[eax] = gp[ebp];
        set_low_byte(gp[ebx], flags.logic(gp[ebx] & 1u, 1));
        gp[edi] = gp[esi] + 0x3dc;
        child(0xdf732u, 0xdf737u, 0xe65a0u);
        gp[ecx] = read(0xdf737u, gp[esp] + 0x70, 4);
        gp[edx] = read(0xdf73bu, gp[esi] + 0xb4, 4);
        gp[ebp] = read(0xdf741u, gp[esp] + 0x74, 4);
        push(0xdf745u, gp[eax]);
        gp[eax] = read(0xdf746u, gp[esp] + 0x2c, 4);
        push(0xdf74au, gp[ecx]);
        gp[eax] = flags.plus(gp[eax], 0x264, 4);
        push(0xdf750u, gp[edx]);
        push(0xdf751u, gp[eax]);
        gp[ecx] = gp[edi];
        gp[eax] = gp[ebp];
        child(0xdf756u, 0xdf75bu, 0x1eeb50u);
    }

    void contact_direction() {
        reached(contact_cluster);
        gp[esi] = read(0xdf799u, gp[esi] + 0xb4, 4);
        gp[edx] = read(0xdf79fu, 0x52be5cu, 4);
        gp[esi] = flags.logic(gp[esi] & 0xffffu, 4);
        gp[ecx] = 5 * gp[esi];
        gp[esi] = read(0xdf7aeu, gp[edx] + 0x44, 4);
        gp[ecx] = flags.shift(gp[ecx], 5, 4);
        set_low_byte(gp[eax], read(0xdf7b4u, gp[ecx] + gp[esi] + 0x18, 1));
        gp[ecx] = flags.plus(gp[ecx], gp[esi], 4);
        this->test8(gp[eax]);
        bool valid = false;
        if (flags.sf == flags.of) {
            gp[esi] = read(0xdf7beu, gp[ecx] + 0x74, 4);
            gp[edx] = native_object_tick_detail::sx8(low_byte(gp[eax]));
            this->compare32(gp[edx], gp[esi]);
            valid = flags.sf != flags.of;
        }
        if (valid) set_word(gp[eax], gp[edx]);
        else gp[eax] = flags.logic(~0u, 4);
        gp[eax] = native_object_tick_detail::sx16(gp[eax]);
        gp[edi] = gp[esp] + 0x14;
        child(0xdf7d8u, 0xdf7ddu, 0x1d8b20u);
        gp[ecx] = read(0xdf7ddu, gp[esp] + 0x14, 4);
        gp[edx] = read(0xdf7e1u, gp[esp] + 0x18, 4);
        gp[eax] = gp[ebp] + 0x4c;
        gp[edi] = pop(0xdf7e8u);
        store(0xdf7e9u, gp[eax], 4, gp[ecx]);
        gp[ecx] = read(0xdf7ebu, gp[esp] + 0x18, 4);
        gp[esi] = pop(0xdf7efu);
        store(0xdf7f0u, gp[ebp] + 0x14, 1, 1);
        store(0xdf7f4u, gp[eax] + 4, 4, gp[edx]);
        gp[ebp] = pop(0xdf7f7u);
        store(0xdf7f8u, gp[eax] + 8, 4, gp[ecx]);
        gp[ebx] = pop(0xdf7fbu);
        gp[esp] = flags.plus(gp[esp], 0x44, 4);
        finish(0xdf7ffu, 12);
    }

    void contact_tick() {
        gp[esp] = flags.minus(gp[esp], 0x44, 4);
        push(0xdf5f3u, gp[ebx]);
        push(0xdf5f4u, gp[ebp]);
        gp[ebp] = read(0xdf5f5u, gp[esp] + 0x50, 4);
        push(0xdf5f9u, gp[esi]);
        push(0xdf5fau, gp[edi]);
        gp[edi] = 3 * flags.logic(gp[ebp] & 0xffffu, 4);
        gp[eax] = read(0xdf605u, 0x4ecbd0u, 4);
        gp[ecx] = read(0xdf60au, gp[eax] + 0x44, 4);
        gp[eax] = read(0xdf60du, 0x4f0414u, 4);
        gp[edi] = flags.shift(gp[edi], 2, 4);
        gp[esi] = read(0xdf615u, gp[ecx] + gp[edi] + 8, 4);
        gp[edx] = read(0xdf619u, gp[esi], 4);
        gp[ebx] = native_object_tick_detail::sx16(read(0xdf61bu, gp[esi] + 0x33e, 2));
        gp[edx] = flags.logic(gp[edx] & 0xffffu, 4);
        gp[edx] = flags.shift(gp[edx], 4, 4);
        gp[ecx] = read(0xdf62bu, gp[edx] + gp[eax] + 8, 4);
        gp[edx] = gp[esp] + 0x20;
        push(0xdf633u, gp[edx]);
        gp[eax] = gp[ebp];
        store(0xdf636u, gp[esp] + 0x14, 4, gp[ecx]);
        gp[ebx] = flags.plus(gp[ebx], gp[esi], 4);
        if (!native_frame_object_updates::transfer(*this, native_frame_object_updates::Frame{0xdf63cu, gp[eax], gp[edx], true}))
            child(0xdf63cu, 0xdf641u, 0xbc190u);
        select_contact();
        contact_query();
        gp[ecx] = flags.increment(read(0xdf75bu, gp[edi], 1), 4, true);
        // The jump table lives in the authenticated image and is still
        // observed memory. Resolve the value read, including invalid slots.
        switch (branch(read(0xdf75fu, 0xdf804u + 4 * gp[ecx], 4), s.image)) {
        case 0xdf766u:
            reached(contact_scalar);
            gp[edi] = pop(0xdf766u);
            store(0xdf767u, gp[ebp] + 0x14, 1, 1);
            gp[edx] = read(0xdf76bu, gp[esi] + 0x408, 4);
            gp[esi] = pop(0xdf771u);
            store(0xdf772u, gp[ebp] + 0x44, 4, gp[edx]);
            gp[ebp] = pop(0xdf775u);
            gp[ebx] = pop(0xdf776u);
            gp[esp] = flags.plus(gp[esp], 0x44, 4);
            finish(0xdf77au, 12);
            return;
        case 0xdf77du:
            reached(contact_flag);
            set_low_byte(gp[eax], read(0xdf77du, gp[esi] + 0x34b, 1));
            this->test8(gp[eax]);
            set_low_byte(gp[eax], !flags.zf);
            store(0xdf788u, gp[ebp] + 0x48, 1, low_byte(gp[eax]));
            [[fallthrough]];
        case 0xdf78bu:
            gp[edi] = pop(0xdf78bu);
            gp[esi] = pop(0xdf78cu);
            store(0xdf78du, gp[ebp] + 0x14, 1, 1);
            gp[ebp] = pop(0xdf791u);
            gp[ebx] = pop(0xdf792u);
            gp[esp] = flags.plus(gp[esp], 0x44, 4);
            finish(0xdf796u, 12);
            return;
        case 0xdf799u: contact_direction(); return;
        default: throw std::runtime_error("Required original solver dispatch target unavailable");
        }
    }

    // DFEE0. One movement callback for an object backed by a physics
    // cluster. Even the early exits clear bit 7. None of the indices
    // obtained before a callback are reused in place of a subsequent load.
    void mark_motion(Word pc, Word offset, Word mask, bool clear = false) {
        const Word at = gp[ebp] + offset;
        const Word before = read(pc, at, 1);
        store(pc, at, 1, flags.logic(clear ? before & mask : before | mask, 1));
    }

    void movement_event() {
        if (flags.logic(read(0xdff57u, gp[edi] + 0xc1, 1) & 1u, 1)) return;
        gp[edi] = gp[esi];
        child(0xdff62u, 0xdff67u, 0x1f47e0u);
        this->test8(gp[eax]);
        if (flags.zf) return;
        mark_motion(0xdff6bu, 0x349, 0x80);
        gp[ecx] = read(0xdff72u, 0x4f3218u, 4);
        set_low_byte(gp[eax], read(0xdff78u, gp[ecx] + 12, 1));
        gp[ebx] = 4;
        flags.minus(low_byte(gp[eax]), 4, 1);
        if (flags.zf) return;
        reached(move_event);
        gp[edx] = read(0xdff84u, 0x4ecc1cu, 4);
        gp[eax] = read(0xdff8au, gp[edx] + 0x144, 4);
        store(0xdff90u, gp[esp] + 0xbc, 2, 0xffffu);
        gp[ecx] = read(0xdff9au, gp[eax] + 0x28, 4);
        push(0xdff9du, gp[ecx]);
        gp[edx] = gp[esp] + 0x44;
        child(0xdffa2u, 0xdffa7u, 0xd8bb0u);
        gp[eax] = read(0xdffa7u, gp[esp] + 0x44, 4);
        gp[edx] = gp[esp] + 0x48;
        push(0xdffafu, gp[edx]);
        gp[eax] = flags.logic(gp[eax] | gp[ebx], 4);
        push(0xdffb2u, gp[esi]);
        store(0xdffb3u, gp[esp] + 0xcc, 1, 1);
        store(0xdffbbu, gp[esp] + 0x4c, 4, gp[eax]);
        child(0xdffbfu, 0xdffc4u, 0xd8c20u);
        push(0xdffc4u, 0);
        push(0xdffc6u, ~0u);
        push(0xdffc8u, ~0u);
        push(0xdffcau, ~0u);
        push(0xdffccu, gp[esi]);
        gp[eax] = gp[esp] + 0x54;
        push(0xdffd1u, gp[eax]);
        child(0xdffd2u, 0xdffd7u, 0xda0d0u);
    }

    void adjust_motion() {
        gp[ecx] = gp[esp] + 0x14;
        push(0xdffdbu, gp[ecx]);
        gp[edi] = gp[esi];
        child(0xdffdeu, 0xdffe3u, 0xdfe30u);
        this->test8(gp[eax]);
        if (flags.zf) return;
        push(0xdffebu, 0);
        gp[ecx] = gp[esp] + 0x20;
        gp[eax] = gp[esi];
        if (!native_frame_object_velocity::transfer_port(*this, 0xdfff3u, 0xdfff8u))
            child(0xdfff3u, 0xdfff8u, 0xbc200u);
        auto &v = s.xmm;
        v[0] = scalar(0xdfff8u, gp[esp] + 0x24);
        v[0] = _mm_sub_ss(v[0], scalar(0xdfffeu, gp[esp] + 0x14));
        push(0xe0004u, 0);
        gp[edi] = flags.logic(0, 4);
        gp[ecx] = gp[esp] + 0x20;
        gp[eax] = gp[esi];
        write_scalar(0xe000eu, gp[esp] + 0x28, v[0]);
        if (!native_frame_object_updates::transfer(*this, native_frame_object_updates::Velocity{gp[eax], gp[ecx], gp[edi], 0xe0019u, true}))
            child(0xe0014u, 0xe0019u, 0xb9770u);
        push(0xe0019u, 1);
        push(0xe001bu, gp[edi]);
        gp[ebx] = gp[esp] + 0x24;
        gp[eax] = gp[esi];
        if (!native_frame_component_velocities::transfer_port(*this, 0xe0022u, 0xe0027u, gp[eax]))
            child(0xe0022u, 0xe0027u, 0x1cd6a0u);
        // The magnitude is accumulated X, Z, Y, not source vector order.
        v[0] = scalar(0xe0027u, gp[esp] + 0x1c);
        v[1] = _mm_mul_ss(v[0], v[0]);
        v[0] = scalar(0xe0034u, gp[esp] + 0x24);
        v[2] = _mm_mul_ss(v[0], v[0]);
        v[0] = scalar(0xe0041u, gp[esp] + 0x20);
        v[1] = _mm_add_ss(v[1], v[2]);
        v[2] = _mm_mul_ss(v[0], v[0]);
        v[1] = _mm_add_ss(v[1], v[2]);
        flags.scalar_compare(v[1], scalar(0xe0056u, 0x46a0ecu), false);
        if (flags.cf || flags.zf) return;
        reached(move_adjust);
        push(0xe005fu, gp[esi]);
        set_low_byte(gp[edx], flags.logic(0, 1));
        child(0xe0062u, 0xe0067u, 0xbbbc0u);
        gp[eax] = gp[esi];
        child(0xe0069u, 0xe006eu, 0xb9390u);
        gp[eax] = gp[esi];
        if (!native_frame_wake_tree::transfer_port(*this, 0xe0070u, 0xe0075u, gp[eax]))
            child(0xe0070u, 0xe0075u, 0xbda50u);
    }

    bool needs_contact() {
        auto &v = s.xmm;
        v[0] = scalar(0xe0075u, gp[esp] + 0x18);
        v[0] = _mm_add_ss(v[0], scalar(0xe007bu, gp[ebp] + 0x2c4));
        v[1] = _mm_setzero_ps();
        flags.scalar_compare(v[1], v[0], false);
        if (flags.cf || flags.zf) {
            v[1] = scalar(0xe008bu, 0x46a0d0u);
            flags.scalar_compare(v[0], v[1], false);
        }
        if (!flags.cf && !flags.zf) v[0] = v[1];
        write_scalar(0xe009bu, gp[ebp] + 0x2c4, v[0]);
        mark_motion(0xe00a3u, 0x349, 0xf7, true);
        gp[edi] = gp[esi];
        child(0xe00acu, 0xe00b1u, 0xe6bd0u);
        gp[esi] = read(0xe00b1u, gp[esp] + 0x10, 4);
        set_low_byte(gp[ebx], gp[eax]);
        store(0xe00b7u, gp[esp] + 0x18, 1, low_byte(gp[ebx]));
        if (!native_frame_object_updates::transfer(*this, native_frame_object_updates::Island{0xe00bbu, gp[esi]}))
            child(0xe00bbu, 0xe00c0u, 0x1d9ec0u);
        this->test8(gp[eax]);
        if (flags.zf) {
            this->test8(gp[ebx]);
            if (flags.zf) {
                set_low_byte(gp[edx], flags.right(read(0xe00c8u, gp[ebp] + 0xc0, 1), 6, 1, false));
                if (flags.logic(gp[edx] & 1u, 1)) {
                    reached(move_sleep);
                    return false;
                }
            }
        }
        gp[edi] = read(0xe00dau, gp[esp] + 0xcc, 4);
        mark_motion(0xe00e1u, 0x349, 0xef, true);
        gp[esi] = gp[ebp] + 0x368;
        gp[eax] = gp[edi];
        child(0xe00f0u, 0xe00f5u, 0xbbe00u);
        set_word(gp[eax], read(0xe00f5u, gp[ebp] + 0xc0, 2));
        gp[esi] = flags.logic(~0u, 4);
        if (!flags.logic((gp[eax] >> 8) & 1u, 1))
            for (Word k = 0; k < 5; ++k)
                store(0xe0104u + 6 * k, gp[ebp] + 0x354 + 4 * k, 4, gp[esi]);
        this->compare32(read(0xe0122u, gp[ebp] + 0x14, 4), gp[esi]);
        if (flags.zf) {
            set_low_byte(gp[eax], flags.right(low_byte(gp[eax]), 6, 1, false));
            if (flags.logic(gp[eax] & 1u, 1)) return true;
        }
        flags.minus(read(0xe012eu, gp[ebp] + 0x3dc, 1), 3, 1);
        if (!flags.zf) return false;
        this->compare32(read(0xe013bu, gp[ebp] + 0x404, 4), gp[esi]);
        return !flags.zf;
    }

    // Store selected indices in source order. A flagged instance writes
    // only its instance id. A failed model query retries the object in
    // the contact row instead of publishing an empty contact.
    void clear_contact_tail() {
        store(0xe0387u, gp[ebp] + 0x364, 4, gp[eax]);
        store(0xe038du, gp[ebp] + 0x358, 4, gp[eax]);
    }
    void instance_contact() {
        reached(move_instance);
        gp[ecx] = read(0xe01ecu, 0x4ecc18u, 4);
        gp[ebx] = read(0xe01f2u, gp[ecx] + 0x144, 4);
        gp[ecx] = read(0xe01f8u, gp[ecx] + 0x13c, 4);
        gp[esi] = flags.product(gp[edx], 0x58);
        gp[esi] = native_object_tick_detail::sx16(read(0xe0203u, gp[ebx] + gp[esi] + 0x34, 2));
        gp[esi] = flags.product(gp[esi], 0xc8);
        gp[ecx] = read(0xe020eu, gp[ecx] + gp[esi] + 0xb4, 4);
        gp[ecx] = read(0xe0215u, gp[ecx] + 12, 4);
        gp[ecx] = read(0xe0218u, gp[ecx] + 0x2c, 4);
        flags.logic(read(0xe021bu, gp[ecx] + 8 * gp[eax] + 4, 1) & 1u, 1);
        store(0xe0220u, gp[ebp] + 0x35c, 4, gp[edx]);
        if (!flags.zf) return;
        store(0xe022cu, gp[ebp] + 0x354, 4, gp[eax]);
        gp[eax] = flags.logic(~0u, 4);
        store(0xe0235u, gp[ebp] + 0x360, 4, gp[eax]);
        clear_contact_tail();
    }
    void linked_contact() {
        gp[eax] = read(0xe0347u, gp[esi] + 0x18, 4);
        this->compare32(gp[eax], ~0u);
        if (flags.zf) return;
        gp[ecx] = read(0xe034fu, 0x4ecbd0u, 4);
        gp[edx] = read(0xe0355u, gp[ecx] + 0x44, 4);
        gp[eax] = 3 * flags.logic(gp[eax] & 0xffffu, 4);
        gp[eax] = read(0xe0360u, gp[edx] + 4 * gp[eax] + 8, 4);
        gp[ecx] = flags.right(read(0xe0364u, gp[eax] + 4, 4), 22, 4, false);
        if (!flags.logic(gp[ecx] & 1u, 1)) return;
        reached(move_linked);
        gp[eax] = flags.logic(~0u, 4);
        store(0xe0372u, gp[ebp] + 0x35c, 4, gp[eax]);
        gp[edx] = read(0xe0378u, gp[esi] + 0x18, 4);
        store(0xe037bu, gp[ebp] + 0x360, 4, gp[edx]);
        store(0xe0381u, gp[ebp] + 0x354, 4, gp[eax]);
        clear_contact_tail();
    }

    bool resolve_surface() {
        gp[edx] = read(0xe0279u, gp[esi], 4);
        gp[ecx] = read(0xe027bu, 0x4f0414u, 4);
        gp[edx] = flags.logic(gp[edx] & 0xffffu, 4);
        gp[edx] = flags.shift(gp[edx], 4, 4);
        gp[edx] = read(0xe028au, gp[ecx] + gp[edx] + 8, 4);
        gp[edx] = read(0xe028eu, gp[edx] + 0x38, 4);
        gp[edx] = flags.logic(gp[edx] & 0xffffu, 4);
        gp[edx] = flags.shift(gp[edx], 4, 4);
        gp[edx] = read(0xe029au, gp[ecx] + gp[edx] + 8, 4);
        gp[esi] = read(0xe029eu, gp[edx] + 0x74, 4);
        gp[ecx] = flags.logic(gp[eax] & 31u, 4);
        gp[ecx] = flags.shift(gp[ecx], 4, 4);
        gp[edx] = read(0xe02a9u, gp[esi] + gp[ecx] + 12, 4);
        gp[eax] = flags.right(gp[eax], 5, 4, true);
        gp[ecx] = flags.plus(gp[ecx], gp[esi], 4);
        gp[ecx] = native_object_tick_detail::sx8(read(0xe02b2u, gp[ecx] + 4, 1));
        gp[eax] = flags.logic(gp[eax] & 0xffu, 4);
        gp[eax] = native_object_tick_detail::sx8(read(0xe02bbu, gp[edx] + 8 * gp[eax] + 5, 1));
        gp[eax] = flags.logic(gp[eax] & 0xffu, 4);
        gp[ecx] = flags.shift(gp[ecx], 8, 4);
        gp[eax] = flags.logic(gp[eax] | gp[ecx], 4);
        gp[eax] = flags.shift(gp[eax], 16, 4);
        push(0xe02cdu, gp[ebx]);
        gp[esi] = gp[esp] + 0x30;
        gp[edi] = gp[eax];
        child(0xe02d4u, 0xe02d9u, 0x1f7e00u);
        this->test8(gp[eax]);
        if (flags.zf) return false;
        push(0xe02ddu, gp[edi]);
        gp[edx] = gp[esi];
        push(0xe02e0u, gp[edx]);
        child(0xe02e1u, 0xe02e6u, 0x1f8040u);
        gp[ecx] = read(0xe02e6u, gp[esp] + 0x14, 4);
        gp[edx] = read(0xe02eau, gp[ecx] + 12, 4);
        gp[eax] = read(0xe02edu, gp[eax] + 0x2c, 4);
        if (flags.logic(read(0xe02f0u, gp[eax] + 8 * gp[edx] + 4, 1) & 1u, 1)) return false;
        reached(move_surface);
        gp[ecx] = read(0xe02f7u, gp[esp] + 0x14, 4);
        gp[eax] = flags.logic(~0u, 4);
        store(0xe02feu, gp[ebp] + 0x35c, 4, gp[eax]);
        store(0xe0304u, gp[ebp] + 0x360, 4, gp[ebx]);
        gp[edx] = read(0xe030au, gp[ecx] + 12, 4);
        store(0xe030du, gp[ebp] + 0x364, 4, gp[edi]);
        gp[edi] = read(0xe0313u, gp[esp] + 0x24, 4);
        store(0xe0317u, gp[ebp] + 0x354, 4, gp[edx]);
        store(0xe038du, gp[ebp] + 0x358, 4, gp[eax]);
        return true;
    }
    void model_contact() {
        gp[ecx] = read(0xe0240u, 0x52be70u, 4);
        gp[ebx] = read(0xe0246u, gp[ecx] + 4 * gp[edx], 4);
        this->compare32(gp[ebx], ~0u);
        if (!flags.zf) {
            gp[ecx] = flags.logic(gp[ebx] & 0xffffu, 4);
            gp[edx] = gp[ecx] * 3;
            gp[ecx] = read(0xe025du, 0x4ecbd0u, 4);
            gp[ecx] = read(0xe0263u, gp[ecx] + 0x44, 4);
            gp[esi] = read(0xe0266u, gp[ecx] + 4 * gp[edx] + 8, 4);
            gp[edx] = flags.right(read(0xe026au, gp[esi] + 4, 4), 22, 4, false);
            if (flags.logic(gp[edx] & 1u, 1)) {
                if (resolve_surface()) return;
                reached(move_fallback);
                gp[edi] = read(0xe033fu, gp[esp] + 0x24, 4);
            }
            gp[esi] = read(0xe0343u, gp[esp] + 0x14, 4);
        }
        linked_contact();
    }

    void update_contact() {
        gp[eax] = read(0xe0147u, gp[esp] + 0x18, 4);
        push(0xe014bu, gp[eax]);
        gp[ecx] = gp[esp] + 0x44;
        push(0xe0150u, gp[ecx]);
        push(0xe0151u, gp[edi]);
        child(0xe0152u, 0xe0157u, 0xdf5f0u);
        gp[ebx] = gp[ebp] + 0x3dc;
        gp[eax] = gp[esp] + 0x40;
        gp[ecx] = gp[esp] + 0x1c;
        child(0xe0165u, 0xe016au, 0x1edd10u);
        flags.logic(read(0xe016au, gp[ebp] + 0xc1, 1) & 1u, 1);
        gp[edi] = read(0xe0171u, gp[esp] + 0x24, 4);
        if (!flags.zf) return;
        this->compare32(gp[edi], gp[esi]);
        if (flags.zf) return;
        this->test32(gp[edi]);
        if (flags.sf != flags.of) {
            gp[eax] = flags.logic(0, 4);
            this->compare32(gp[eax], gp[edi]);
            if (!flags.zf) return;
        } else {
            gp[edx] = read(0xe018bu, gp[esp] + 0x10, 4);
            gp[eax] = read(0xe018fu, gp[edx] + 0x8c, 4);
            this->compare32(gp[edi], gp[eax]);
            if (!flags.zf && flags.sf == flags.of) {
                this->compare32(gp[eax], gp[edi]);
                if (!flags.zf) return;
            }
        }
        gp[ecx] = read(0xe01a1u, gp[esp] + 0x10, 4);
        gp[edx] = read(0xe01a5u, gp[ecx] + 0x88, 4);
        gp[eax] = gp[edi] * 9;
        gp[ecx] = read(0xe01aeu, gp[edx] + 8 * gp[eax] + 4, 4);
        gp[esi] = gp[edx] + 8 * gp[eax];
        gp[ebx] = flags.logic(~0u, 4);
        this->compare32(gp[ecx], gp[ebx]);
        store(0xe01bau, gp[esp] + 0x14, 4, gp[esi]);
        if (flags.zf) return linked_contact();

        // Low 16 bits select the owner. The next 13 select a surface,
        // followed by a 3-bit type. Preserve the flags at the child ABI.
        const Word key = gp[ecx];
        gp[eax] = flags.right(key, 16, 4, false);
        gp[ecx] = flags.right(key, 29, 4, false);
        gp[edx] = flags.logic(key & 0xffffu, 4);
        gp[eax] = flags.logic(gp[eax] & 0x1fffu, 4);
        gp[ecx] = flags.increment(gp[ecx], 4, true);
        if (flags.zf) {
            reached(move_static);
            store(0xe031fu, gp[ebp] + 0x35c, 4, gp[ebx]);
            store(0xe0325u, gp[ebp] + 0x354, 4, gp[edx]);
            store(0xe032bu, gp[ebp] + 0x360, 4, gp[ebx]);
            store(0xe0331u, gp[ebp] + 0x364, 4, gp[ebx]);
            store(0xe0337u, gp[ebp] + 0x358, 4, gp[ebx]);
            return;
        }
        gp[ecx] = flags.minus(gp[ecx], 3, 4);
        if (flags.zf) return model_contact();
        gp[ecx] = flags.increment(gp[ecx], 4, true);
        if (flags.zf) instance_contact();
        else linked_contact();
    }

    void publish_contact() {
        flags.minus(read(0xe0393u, gp[ebp] + 0x3dc, 1), 1, 1);
        if (flags.zf && flags.logic(read(0xe039cu, gp[esp] + 0x20, 1) & 2u, 1)) {
            reached(move_offset);
            gp[esi] = read(0xe03a3u, gp[esp] + 0x10, 4);
            s.xmm[2] = scalar(0xe03a7u, gp[ebp] + 0x45c);
            gp[edx] = gp[esi];
            child(0xe03b1u, 0xe03b6u, 0x1d80a0u);
            this->test8(gp[eax]);
            if (!flags.zf) {
                s.xmm[0] = _mm_add_ss(scalar(0xe03bau, gp[esi] + 0x14), s.xmm[2]);
                s.xmm[2] = s.xmm[0];
            }
            gp[eax] = read(0xe03c6u, gp[esp] + 0xcc, 4);
            child(0xe03cdu, 0xe03d2u, 0xe6880u);
        } else gp[esi] = read(0xe03d4u, gp[esp] + 0x10, 4);

        this->compare32(gp[edi], ~0u);
        if (!flags.zf) {
            gp[ecx] = read(0xe03ddu, gp[esi] + 0x88, 4);
            gp[eax] = gp[edi] * 9;
            gp[ecx] += gp[eax] * 8;
            gp[edx] = gp[ecx] + 0x1c;
            gp[edi] = read(0xe03ecu, gp[edx], 4);
            gp[esi] = gp[ebp] + 0x380;
            gp[eax] = gp[esi];
            store(0xe03f6u, gp[eax], 4, gp[edi]);
            gp[edi] = read(0xe03f8u, gp[edx] + 4, 4);
            store(0xe03fbu, gp[eax] + 4, 4, gp[edi]);
            gp[edx] = read(0xe03feu, gp[edx] + 8, 4);
            store(0xe0401u, gp[eax] + 8, 4, gp[edx]);
            gp[ecx] = flags.plus(gp[ecx], 0x28, 4);
            gp[edi] = read(0xe0407u, gp[ecx], 4);
            gp[eax] = gp[ebp] + 0x374;
            gp[edx] = gp[eax];
            store(0xe0411u, gp[edx], 4, gp[edi]);
            gp[edi] = read(0xe0413u, gp[ecx] + 4, 4);
            store(0xe0416u, gp[edx] + 4, 4, gp[edi]);
            gp[ecx] = read(0xe0419u, gp[ecx] + 8, 4);
            store(0xe041cu, gp[edx] + 8, 4, gp[ecx]);
            gp[ecx] = read(0xe041fu, 0x474d10u, 4);
            child(0xe0425u, 0xe042au, 0x122b60u);
            mark_motion(0xe042au, 0x349, 0x10);
            gp[edx] = read(0xe0431u, gp[esi], 4);
            gp[eax] = read(0xe0433u, gp[esi] + 4, 4);
            gp[ecx] = read(0xe0436u, gp[esi] + 8, 4);
            store(0xe0439u, gp[ebp] + 0x368, 4, gp[edx]);
            store(0xe043fu, gp[ebp] + 0x36c, 4, gp[eax]);
            store(0xe0445u, gp[ebp] + 0x370, 4, gp[ecx]);
        }
        gp[edx] = read(0xe044bu, gp[esp] + 0x10, 4);
        gp[eax] = read(0xe044fu, gp[edx] + 0x70, 4);
        gp[ebx] = read(0xe0452u, gp[esp] + 0x28, 4);
        gp[eax] = flags.plus(gp[eax], 12, 4);
        push(0xe0459u, gp[eax]);
        gp[eax] = read(0xe045au, gp[esp] + 0xd0, 4);
        child(0xe0461u, 0xe0466u, 0xe54f0u);
        set_low_byte(gp[ecx], read(0xe0466u, gp[esp] + 0x20, 1));
        gp[eax] = 1;
        flags.logic(gp[ecx] & 1u, 1);
    }

    void movement_tick() {
        gp[eax] = read(0xdfee0u, 0x4ecbd0u, 4);
        gp[esp] = flags.minus(gp[esp], 0xb8, 4);
        push(0xdfeebu, gp[ebp]);
        push(0xdfeecu, gp[esi]);
        gp[esi] = read(0xdfeedu, gp[esp] + 0xc4, 4);
        push(0xdfef4u, gp[edi]);
        gp[edi] = read(0xdfef5u, gp[eax] + 0x44, 4);
        gp[ecx] = 3 * flags.logic(gp[esi] & 0xffffu, 4);
        gp[ebp] = read(0xdff02u, gp[edi] + 4 * gp[ecx] + 8, 4);
        gp[eax] = read(0xdff06u, gp[ebp] + 0xb4, 4);
        this->compare32(gp[eax], ~0u);
        if (!flags.zf) {
            gp[edx] = read(0xdff15u, 0x52be5cu, 4);
            gp[eax] = 5 * flags.logic(gp[eax] & 0xffffu, 4);
            push(0xdff23u, gp[ebx]);
            gp[ebx] = read(0xdff24u, gp[edx] + 0x44, 4);
            gp[eax] = flags.shift(gp[eax], 5, 4);
            gp[eax] = flags.plus(gp[eax], gp[ebx], 4);
            gp[ecx] = gp[esi];
            store(0xdff2eu, gp[esp] + 0x10, 4, gp[eax]);
            child(0xdff32u, 0xdff37u, 0xbcfb0u);
            gp[eax] = 3 * flags.logic(gp[eax] & 0xffffu, 4);
            gp[edi] = read(0xdff3fu, gp[edi] + gp[eax] * 4 + 8, 4);
            gp[eax] = gp[esi];
            child(0xdff45u, 0xdff4au, 0xdfd20u);
            gp[ebx] = gp[esi];
            write_scalar(0xdff4cu, gp[esp] + 0x18, s.xmm[0]);
            child(0xdff52u, 0xdff57u, 0xe5610u);
            movement_event();
            adjust_motion();
            if (needs_contact()) {
                update_contact();
                publish_contact();
                if (!flags.zf) {
                    reached(move_set);
                    const Word at = gp[ebp] + 0x348;
                    store(0xe0473u, at, 2, flags.logic(read(0xe0473u, at, 2) | 1u, 2));
                    mark_motion(0xe047au, 0x348, 0x7f, true);
                    gp[ebx] = pop(0xe0481u);
                    gp[edi] = pop(0xe0482u);
                    gp[esi] = pop(0xe0483u);
                    gp[ebp] = pop(0xe0484u);
                    gp[esp] = flags.plus(gp[esp], 0xb8, 4);
                    finish(0xe048bu, 4);
                    return;
                }
                reached(move_unset);
                mark_motion(0xe048eu, 0x348, 0xfe, true);
            }
            gp[ebx] = pop(0xe0495u);
        } else reached(move_no_cluster);
        mark_motion(0xe0496u, 0x348, 0x7f, true);
        gp[edi] = pop(0xe049du);
        gp[esi] = pop(0xe049eu);
        gp[ebp] = pop(0xe049fu);
        gp[esp] = flags.plus(gp[esp], 0xb8, 4);
        finish(0xe04a6u, 4);
    }

    // 1D80A0 compares the elapsed game ticks with the signed source rate
    // times the live window length. Preserve both m32 spills and x87 status.
    void recent_contact() {
        gp[esp] = flags.minus(gp[esp], 8, 4);
        gp[ecx] = read(0x1d80a3u, 0x51df54u, 4);
        gp[eax] = read(0x1d80a9u, gp[ecx] + 8, 4);
        gp[ecx] = (read(0x1d80acu, gp[ecx] + 2, 2) ^ 0x8000u) - 0x8000u;
        s.xmm[0] = _mm_cvtsi32_ss(s.xmm[0], std::bit_cast<std::int32_t>(gp[ecx]));
        s.xmm[0] = _mm_mul_ss(s.xmm[0], scalar(0x1d80b4u, 0x46a238u));
        write_scalar(0x1d80bcu, gp[esp], s.xmm[0]);
        s.fp.push(physics_step_detail::ext(std::bit_cast<float>(read(0x1d80c1u, gp[esp], 4))));
        this->at(0x1d80c4u);
        store(0x1d80c4u, gp[esp] + 4, 4, physics_contact_runtime_detail::integer_spill(s.fp.st(0), s.fp.status));
        s.fp.pop();
        gp[ecx] = read(0x1d80c8u, gp[edx] + 0x10, 4);
        gp[edx] = read(0x1d80cbu, gp[esp] + 4, 4);
        gp[eax] = flags.minus(gp[eax], gp[ecx], 4);
        flags.minus(gp[eax], gp[edx], 4);
        gp[ecx] = flags.sf != flags.of;
        reached(gp[ecx] ? within_window : outside_window);
        set_low_byte(gp[eax], gp[ecx]);
        gp[esp] = flags.plus(gp[esp], 8, 4);
        finish(0x1d80ddu);
    }

    void run() {
        if constexpr (Entry == 0xbb200u) orientation();
        else if constexpr (Entry == 0x1d80a0u) recent_contact();
        else if constexpr (Entry == 0x1f67c0u) instance_surface();
        else if constexpr (Entry == 0xba3e0u) notify_removal();
        else if constexpr (Entry == 0xba490u) release();
        else if constexpr (Entry == 0xc13b0u) cleanup();
        else if constexpr (Entry == 0xfa430u) vehicle_response();
        else if constexpr (Entry == 0x11e410u) cluster_tick();
        else if constexpr (Entry == 0x10f3a0u) component_tick();
        else if constexpr (Entry == 0xfdde0u) velocity_tick();
        else if constexpr (Entry == 0xfaa30u) attachment_tick();
        else if constexpr (Entry == 0xdf5f0u) contact_tick();
        else if constexpr (Entry == 0xdfee0u) movement_tick();
        else static_assert(Entry == 0, "Unknown TU1.5 object update");
    }
};

constexpr Word last_pc(Word entry) {
    if (transform::last_pc(entry)) return transform::last_pc(entry);
    switch (entry) {
    case 0x306bc0u: return 0x306d6au;
    case 0x2f4990u: return 0x2f4bb3u;
    case 0x2f20f0u: return 0x2f2281u;
    case 0xc6e90u: return 0xc757au;
    case 0xd3260u: return 0xd32f9u;
    case 0xe6620u: return 0xe684bu;
    case 0xe2720u: return 0xe31b5u;
    case 0x117340u: return 0x11755eu;
    case 0xc7580u: return 0xc7810u;
    case 0x1d80a0u: return 0x1d80ddu;
    case 0x1e1980u: return 0x1e27eau;
    case 0xdfee0u: return 0xe04a6u;
    case 0xdf5f0u: return 0xdf7ffu;
    case 0xfaa30u: return 0xfadb6u;
    case 0x11e410u: return 0x11e486u;
    case 0x10f3a0u: return 0x10f437u;
    case 0xfdde0u: return 0xfdea6u;
    case 0xbb200u: return 0xbb2f9u;
    case 0x1f67c0u: return 0x1f67deu;
    case 0xba3e0u: return 0xba48cu;
    case 0xba490u: return 0xba563u;
    case 0xc13b0u: return 0xc1538u;
    case 0xfa430u: return 0xfa5cdu;
    default: return release::last_pc(entry);
    }
}

inline std::atomic<std::uint64_t> coverage{};
template<Word Entry, class State, class Reference, class Route>
bool bridge(State &state, Reference reference, Route route, BranchTarget canonical = nullptr) {
    static_assert(last_pc(Entry) >= Entry);
    static const bool disabled = native_small_queries_detail::flag("HALO2_REFERENCE_OBJECT_MOTION_TAIL");
    static const bool verify = native_small_queries_detail::flag("HALO2_VERIFY_OBJECT_MOTION_TAIL");
    Word *cursor;
    if (state.active_mmx || !native_object_tick_detail::admitted(state, Entry, last_pc(Entry), cursor, disabled))
        return false;
    constexpr bool unit_entry = Entry == 0x117340u || Entry == 0xc7580u || Entry == 0xc6e90u || Entry == 0xd3260u;
    constexpr bool state_entry = Entry == 0xe6620u || Entry == 0xe2720u;
    constexpr bool release_entry = release::last_pc(Entry) != 0;
    constexpr bool transform_entry = transform::last_pc(Entry) != 0;
    const auto make = [&](State &v, Word *pc, Trace<State> *trace) {
        // The map and live versions of 2F20F0 share the arithmetic and
        // exception frame. LiveSupport calls 2E8FC0 directly at 2F2161.
        // The per-site route supplied by the binder preserves that edge.
        if constexpr (transform_entry) return transform::Component<Entry, State, Route>(v, pc, trace, route);
        else if constexpr (Entry == 0x306bc0u) return sphere_cast::Cast<State, Route>(v, pc, trace, route);
        else if constexpr (Entry == 0x2f20f0u) return native_child_agents_detail::Adapter<State, Route, true>(v, pc, trace, route);
        else if constexpr (Entry == 0x2f4990u) return pairs::CollisionPairs<State, Route>(v, pc, trace, route);
        else if constexpr (release_entry) return release::Release<Entry, State, Route>(v, pc, trace, route, canonical);
        else if constexpr (state_entry) return object_state::ObjectUpdate<Entry, State, Route>(v, pc, trace, route);
        else if constexpr (unit_entry) return unit::UnitUpdate<Entry, State, Route>(v, pc, trace, route);
        else if constexpr (Entry == 0x1e1980u) return contact::ClusterContacts<State, Route>(v, pc, trace, route);
        else return Update<Entry, State, Route>(v, pc, trace, route, canonical);
    };
    auto &paths = transform_entry ? transform::coverage : Entry == 0x306bc0u ? sphere_cast::coverage :
                  Entry == 0x2f4990u ? pairs::coverage :
                  Entry == 0x2f20f0u ? native_child_agents_detail::coverage() :
                  release_entry ? release::coverage : state_entry ? object_state::coverage : unit_entry ? unit::coverage :
                  Entry == 0x1e1980u ? contact::coverage : coverage;
    if (verify) {
        static VerifySummary totals("TU1.5 object motion and cleanup");
        native_object_tick_detail::execute(state, cursor, true, paths, totals.calls, totals, reference, make);
        totals.hit = paths.load();
    } else {
        auto update = make(state, cursor, nullptr);
        update.load();
        update.run();
        if (native_census_detail::enabled()) paths.fetch_or(update.hit, std::memory_order_relaxed);
    }
    return true;
}
} // namespace halo2::native_object_motion_tail
