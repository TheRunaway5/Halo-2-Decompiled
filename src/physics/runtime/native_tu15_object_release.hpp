#pragma once

#include "physics/runtime/native_tu15_motion_call.hpp"
#include "physics/runtime/native_tu15_frame_root_flag.hpp"

namespace halo2::native_object_motion_tail::release {
// Direct descendants of BA3E0 and BA490. The low word indexes the row,
// but callbacks receive the full salted identity. All mutable lists are
// revisited in the original order, including the reloads after callbacks.
enum Path : unsigned {
    inactive, unpublish, notify_type, counted, dropped, attached_flag,
    freed_component, clear_component, notify_view, other_view, no_types, type_called, type_empty,
    empty_links, live_link, free_link, dispatch_link, detach_inactive, detach_eligible,
    detach_transfer, detach_type, detach_index, no_allocation, allocated, previous_link, first_link,
    next_link, last_link, no_descriptors, descriptor_none, descriptor_null, descriptor_other,
    descriptor_light, descriptor_effect, descriptor_resource, descriptor_object,
    no_lights, no_more_lights, other_light, owned_light,
    player_owner, scan_players, skip_players, clear_tracked, clear_prior,
    clear_reference, remove_handle, replace_handle, retire_unit, retire_vehicle,
    skip_users, user_record, retire_type12, skip_references,
    global_slot, scenario_slot, list_slot, list_unchanged, list_shared,
    list_free, list_none, clear_variable, other_variable, path_count
};
static_assert(path_count <= 64);
inline std::atomic<std::uint64_t> coverage{};
using Resolver = Word (*)(Word, SourcePhysicsContactImage);

template<Word Entry, class State, class Route> struct Release : MotionCall<State, Route> {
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
    using MotionCall<State, Route>::finish;
    Resolver branch;
    Release(State &state, Word *pc, native_object_tick_detail::Trace<State> *trace, Route route, Resolver canonical)
        : MotionCall<State, Route>(state, pc, trace, route), branch(canonical) {}

    static void low(Word &reg, Word value) { reg = (reg & ~255u) | (value & 255u); }
    Word byte(Word pc, Word at) { return read(pc, at, 1); }
    Word row_index(Word value) { return flags.logic(value & 65535u, 4) * 3; }

    // B9330: deactivate the header before notifying the type owner.
    void deactivate() {
        gp[ecx] = load(0xb9330, 0x4ecbd0);
        gp[ecx] = load(0xb9336, gp[ecx] + 0x44);
        gp[eax] = gp[ecx] + 4 * row_index(gp[edx]);
        low(gp[ecx], byte(0xb9346, gp[eax] + 2));
        flags.logic(gp[ecx] & 1, 1);
        if (!flags.zf) {
            reached(unpublish);
            low(gp[ecx], flags.logic(gp[ecx] & 0xfa, 1));
            push(0xb9351, gp[esi]);
            gp[esi] = load(0xb9352, gp[eax] + 8);
            push(0xb9355, gp[edi]);
            store(0xb9356, gp[eax] + 2, 1, gp[ecx] & 255);
            low(gp[ecx], byte(0xb9359, gp[eax] + 3));
            gp[edi] = flags.shift(1, gp[ecx] & 255, 4);
            flags.logic(gp[edi] & 0x1883, 4);
            if (!flags.zf) {
                reached(notify_type);
                push(0xb936b, gp[edx]);
                child(0xb936c, 0xb9371, 0x1cc440);
            }
            gp[edx] = flags.right(load(0xb9371, gp[esi] + 4), 14, 4, false);
            flags.logic(gp[edx] & 1, 1);
            gp[edi] = pop(0xb937a);
            gp[esi] = pop(0xb937b);
            if (!flags.zf) {
                reached(counted);
                gp[eax] = load(0xb937e, 0x4eabc4);
                const auto at = gp[eax] + 4;
                store(0xb9383, at, 2, flags.increment(read(0xb9383, at, 2), 2, true));
            }
        } else reached(inactive);
        finish(0xb9387);
    }

    void notify_attachment() {
        push(0x1611e0, gp[esi]);
        gp[esi] = slot(0x1611e1, 8);
        gp[eax] = row_index(gp[esi]);
        gp[ecx] = load(0x1611f0, 0x4ecbd0);
        gp[edx] = load(0x1611f6, gp[ecx] + 0x44);
        gp[edx] = load(0x1611f9, gp[edx] + 4 * gp[eax] + 8);
        low(gp[ecx], byte(0x1611fd, gp[edx] + 0xaa));
        gp[eax] = flags.shift(1, gp[ecx] & 255u, 4);
        flags.logic(gp[eax] & 4, 1);
        if (!flags.zf) {
            reached(dropped);
            low(gp[ecx], flags.right(byte(0x16120e, gp[edx] + 0x16c), 6, 1, false));
            flags.logic(gp[ecx] & 1, 1);
            if (!flags.zf) {
                reached(attached_flag);
                gp[eax] = gp[esi];
                child(0x16121e, 0x161223, 0x160b70);
            }
        }
        gp[esi] = pop(0x161223);
        finish(0x161224, 4);
    }

    void release_component() {
        push(0x1cc390, gp[ebx]);
        gp[eax] = flags.logic(gp[eax] & 65535, 4);
        push(0x1cc396, gp[esi]);
        gp[esi] = gp[eax] * 3;
        gp[eax] = load(0x1cc39a, 0x4ecbd0);
        gp[ecx] = load(0x1cc39f, gp[eax] + 0x44);
        gp[esi] = flags.shift(gp[esi], 2, 4);
        push(0x1cc3a5, gp[edi]);
        gp[edi] = load(0x1cc3a6, gp[ecx] + gp[esi] + 8);
        gp[ebx] = load(0x1cc3aa, gp[edi] + 0xb4);
        flags.minus(gp[ebx], ~0u, 4);
        if (!flags.zf) {
            reached(freed_component);
            child(0x1cc3b5, 0x1cc3ba, 0x1d74d0);
            store(0x1cc3ba, gp[edi] + 0xb4, 4, ~0u);
        }
        gp[edx] = load(0x1cc3c4, 0x4ecbd0);
        gp[eax] = load(0x1cc3ca, gp[edx] + 0x44);
        gp[esi] = load(0x1cc3cd, gp[eax] + gp[esi] + 8);
        flags.logic(byte(0x1cc3d1, gp[esi] + 0xc0) & 1, 1);
        if (!flags.zf) {
            reached(clear_component);
            const auto at = gp[esi] + 0xc0;
            store(0x1cc3da, at, 1, flags.logic(byte(0x1cc3da, at) & 0xfe, 1));
            gp[eax] = load(0x1cc3e1, 0x52be44);
            store(0x1cc3e6, gp[eax], 4, flags.increment(load(0x1cc3e6, gp[eax]), 4, true));
        }
        gp[edi] = pop(0x1cc3e8);
        gp[esi] = pop(0x1cc3e9);
        gp[ebx] = pop(0x1cc3ea);
        finish(0x1cc3eb);
    }

    // 1693ED: four pairs of slots. Use the required owner at 16940B
    // (the original has no direct child or dispatch at that instruction).
    void release_views() {
        push(0x1693ed, gp[ebx]);
        push(0x1693ee, gp[ebp]);
        push(0x1693ef, gp[esi]);
        push(0x1693f0, gp[edi]);
        gp[ebp] = flags.logic(0, 4);
        gp[edi] = flags.logic(0, 4);
        do {
            gp[eax] = flags.plus(load(0x1693f5, 0x4f6498), gp[edi], 4);
            gp[ebx] = flags.logic(0, 4);
            gp[esi] = gp[eax] + 0x10;
            do {
                gp[eax] = load(0x169401, gp[esi]);
                flags.minus(gp[eax], slot(0x169403, 0x14), 4);
                if (flags.zf) {
                    reached(notify_view);
                    push(0x169409, gp[ebx]);
                    push(0x16940a, gp[ebp]);
                    child(0x16940b, 0x169410, 0x16ad45);
                } else reached(other_view);
                gp[ebx] = flags.increment(gp[ebx], 4, false);
                gp[esi] = flags.plus(gp[esi], 0x1010, 4);
                flags.minus(gp[ebx], 2, 4);
            } while (less());
            gp[edi] = flags.plus(gp[edi], 0x20cc, 4);
            gp[ebp] = flags.increment(gp[ebp], 4, false);
            flags.minus(gp[edi], 0x8330, 4);
        } while (less());
        gp[edi] = pop(0x16942b);
        gp[esi] = pop(0x16942c);
        gp[ebp] = pop(0x16942d);
        gp[ebx] = pop(0x16942e);
        finish(0x16942f, 4);
    }

    void notify_types() {
        gp[ecx] = load(0x10dca0, 0x4ecbd0);
        gp[edx] = load(0x10dca6, gp[ecx] + 0x44);
        gp[eax] = row_index(gp[ebx]);
        gp[eax] = load(0x10dcb3, gp[edx] + 4 * gp[eax] + 8);
        gp[ecx] = signed_byte(byte(0x10dcb7, gp[eax] + 0xaa));
        push(0x10dcbe, gp[esi]);
        push(0x10dcbf, gp[edi]);
        gp[edi] = load(0x10dcc0, 0x474b90 + gp[ecx] * 4);
        gp[ecx] = load(0x10dcc7, gp[edi] + 0x84);
        gp[eax] = gp[edi] + 0x84;
        gp[esi] = flags.logic(0, 4);
        flags.logic(gp[ecx], 4);
        if (flags.zf) reached(no_types);
        while (!flags.zf) {
            gp[eax] = load(0x10dce0, gp[eax]);
            gp[eax] = load(0x10dce2, gp[eax] + 0x3c);
            flags.logic(gp[eax], 4);
            if (!flags.zf) {
                reached(type_called);
                push(0x10dce9, gp[ebx]);
                child(0x10dcea, 0x10dcec, gp[eax]);
            } else reached(type_empty);
            gp[esi] = flags.increment(gp[esi], 4, false);
            gp[edx] = signed_short(gp[esi] & 65535);
            const auto at = gp[edi] + 0x84 + 4 * gp[edx];
            gp[ecx] = load(0x10dcf0, at);
            flags.logic(gp[ecx], 4);
            gp[eax] = at;
        }
        gp[edi] = pop(0x10dd02);
        gp[esi] = pop(0x10dd03);
        finish(0x10dd04);
    }

    void release_links() {
        gp[ecx] = load(0xd6fa0, 0x4ecbd0);
        gp[edx] = load(0xd6fa6, gp[ecx] + 0x44);
        gp[eax] = flags.logic(gp[eax] & 65535u, 4);
        push(0xd6fae, gp[ebx]);
        gp[eax] *= 3;
        gp[ebx] = load(0xd6fb2, gp[edx] + 4 * gp[eax] + 8);
        push(0xd6fb6, gp[esi]);
        gp[esi] = load(0xd6fb7, gp[ebx] + 0xdc);
        flags.minus(gp[esi], ~0u, 4);
        if (flags.zf) reached(empty_links);
        else {
            gp[edx] = load(0xd6fc2, 0x4ecbf0);
            push(0xd6fc8, gp[edi]);
            do {
                reached(live_link);
                gp[ecx] = load(0xd6fd0, gp[edx] + 0x44);
                gp[eax] = row_index(gp[esi]);
                gp[edi] = load(0xd6fdd, gp[ecx] + 4 * gp[eax] + 8);
                gp[eax] = gp[ecx] + 4 * gp[eax];
                gp[ecx] = load(0xd6fe4, gp[eax] + 4);
                flags.minus(gp[ecx], ~0u, 4);
                if (!flags.zf) {
                    reached(dispatch_link);
                    gp[edx] = signed_short(read(0xd6fec, gp[eax] + 2, 2));
                    gp[edx] = flags.product(gp[edx], 0x38);
                    push(0xd6ff3, gp[ecx]);
                    child(0xd6ff4, 0xd6ffa, load(0xd6ff4, 0x473a14 + gp[edx]));
                    gp[edx] = load(0xd6ffa, 0x4ecbf0);
                } else reached(free_link);
                gp[eax] = gp[esi];
                child(0xd7002, 0xd7007, 0x16e8a0);
                flags.minus(gp[edi], ~0u, 4);
                gp[esi] = gp[edi];
            } while (!flags.zf);
            gp[edi] = pop(0xd700e);
        }
        gp[esi] = pop(0xd700f);
        store(0xd7010, gp[ebx] + 0xdc, 4, ~0u);
        gp[ebx] = pop(0xd701a);
        finish(0xd701b);
    }

    void detach() {
        gp[ecx] = load(0xba570, 0x4ecbd0);
        gp[edx] = load(0xba576, gp[ecx] + 0x44);
        push(0xba579, gp[ebp]);
        push(0xba57a, gp[esi]);
        gp[esi] = slot(0xba57b, 0xc);
        gp[eax] = row_index(gp[esi]);
        gp[ebp] = load(0xba589, gp[edx] + 4 * gp[eax] + 8);
        push(0xba58d, gp[edi]);
        gp[edi] = gp[edx] + 4 * gp[eax];
        gp[ecx] = gp[esi];
        child(0xba593, 0xba598, 0xbbd10);
        flags.logic(gp[eax] & 255u, 1);
        if (flags.zf) {
            reached(detach_eligible);
            gp[eax] = gp[esi];
            if (!native_frame_root_flag::transfer_port(*this, 0xba59eu, 0xba5a3u, gp[eax]))
                child(0xba59e, 0xba5a3, 0xbbd50);
            flags.logic(gp[eax] & 255u, 1);
            if (!flags.zf) {
                reached(detach_transfer);
                push(0xba5a7, 0);
                push(0xba5a9, 0);
                push(0xba5ab, 0);
                push(0xba5ad, 1);
                push(0xba5af, gp[esi]);
                child(0xba5b0, 0xba5b5, 0xc0f60);
            }
        } else reached(detach_inactive);
        store(0xba5b5, gp[edi] + 2, 1, flags.logic(byte(0xba5b5, gp[edi] + 2) | 0x10, 1));
        child(0xba5b9, 0xba5be, 0xbaba0);
        low(gp[ecx], byte(0xba5be, gp[edi] + 3));
        gp[eax] = flags.shift(1, gp[ecx] & 255u, 4);
        flags.logic(gp[eax] & 0x40, 1);
        if (!flags.zf) {
            reached(detach_type);
            push(0xba5cc, gp[esi]);
            child(0xba5cd, 0xba5d2, 0x10f300);
        }
        gp[edi] = gp[esi];
        child(0xba5d4, 0xba5d9, 0xc10c0);
        store(0xba5d9, gp[ebp] + 0xab, 1, 255);
        store(0xba5e0, gp[ebp] + 0xa8, 2, 65535);
        store(0xba5e9, gp[ebp] + 0xa4, 4, ~0u);
        low(gp[eax], byte(0xba5f3, gp[ebp] + 0xaf));
        flags.minus(gp[eax] & 255u, 255, 1);
        if (!flags.zf) {
            reached(detach_index);
            gp[ecx] = signed_byte(gp[eax] & 255u);
            push(0xba600, gp[ecx]);
            gp[eax] = gp[esi];
            child(0xba603, 0xba608, 0x15dc40);
        }
        push(0xba608, gp[esi]);
        child(0xba609, 0xba60e, 0x10e4b0);
        push(0xba60e, ~0u);
        push(0xba610, 0);
        gp[eax] = gp[esi];
        child(0xba614, 0xba619, 0xbd980);
        gp[eax] = gp[esi];
        child(0xba61b, 0xba620, 0xb1c90);
        gp[edx] = gp[esi];
        child(0xba622, 0xba627, 0x10fd90);
        gp[edi] = pop(0xba627);
        gp[esi] = pop(0xba628);
        gp[ebp] = pop(0xba629);
        finish(0xba62a, 4);
    }

    // BE330 returns a body allocation to the allocator's doubly linked
    // list. Retain both loads of the neighboring links in case they alias.
    void release_allocation() {
        push(0xbe330, gp[ebp]);
        gp[ebp] = slot(0xbe331, 8);
        gp[eax] = row_index(gp[ebp]);
        gp[ecx] = load(0xbe340, 0x4ecbd0);
        gp[edx] = load(0xbe346, gp[ecx] + 0x44);
        gp[ecx] = load(0xbe349, gp[edx] + gp[eax] * 4 + 8);
        push(0xbe34d, gp[esi]);
        gp[esi] = gp[edx] + gp[eax] * 4;
        gp[eax] = flags.logic(0, 4);
        flags.minus(gp[ecx], gp[eax], 4);
        store(0xbe355, gp[esi] + 2, 1, gp[eax]);
        if (!flags.zf) {
            reached(allocated);
            gp[edx] = load(0xbe35a, gp[ecx] - 16);
            push(0xbe35d, gp[ebx]);
            gp[ebx] = load(0xbe35e, 0x4eabbc);
            push(0xbe364, gp[edi]);
            const auto available = gp[ebx] + 0x30;
            store(0xbe365, available, 4, flags.plus(load(0xbe365, available), gp[edx], 4));
            gp[edi] = load(0xbe368, gp[ecx] - 4);
            flags.minus(gp[edi], gp[eax], 4);
            gp[edx] = load(0xbe36d, gp[ecx] - 8);
            reached(flags.zf ? first_link : previous_link);
            store(flags.zf ? 0xbe377 : 0xbe372, flags.zf ? gp[ebx] + 0x34 : gp[edi] + 8, 4, gp[edx]);
            gp[edi] = load(0xbe37a, gp[ecx] - 8);
            flags.minus(gp[edi], gp[eax], 4);
            if (!flags.zf) {
                reached(next_link);
                gp[ecx] = load(0xbe381, gp[ecx] - 4);
                store(0xbe384, gp[edi] + 12, 4, gp[ecx]);
            } else {
                reached(last_link);
                gp[edx] = load(0xbe389, gp[ecx] - 4);
                store(0xbe38c, gp[ebx] + 0x38, 4, gp[edx]);
            }
            gp[edi] = pop(0xbe38f);
            store(0xbe390, gp[esi] + 8, 4, gp[eax]);
            gp[ebx] = pop(0xbe393);
        } else reached(no_allocation);
        gp[edx] = load(0xbe394, 0x4ecbd0);
        gp[eax] = gp[ebp];
        child(0xbe39c, 0xbe3a1, 0x16e8a0);
        gp[esi] = pop(0xbe3a1);
        gp[ebp] = pop(0xbe3a2);
        finish(0xbe3a3, 4);
    }

    void release_descriptor() {
        low(gp[ecx], byte(0xc0ed0, gp[edi] - 4));
        flags.minus(gp[ecx] & 255u, 255, 1);
        if (flags.zf) { reached(descriptor_none); return; }
        gp[eax] = load(0xc0ed8, gp[edi]);
        flags.minus(gp[eax], ~0u, 4);
        if (flags.zf) { reached(descriptor_null); return; }
        gp[ecx] = signed_byte(gp[ecx] & 255u);
        flags.minus(gp[ecx], 3, 4);
        if (!flags.cf && !flags.zf) { reached(descriptor_other); return; }
        switch (branch(load(0xc0ee7, 0xc0f4c + 4 * gp[ecx]), s.image)) {
        case 0xc0eee:
            reached(descriptor_light);
            push(0xc0eee, 1);
            push(0xc0ef0, gp[eax]);
            child(0xc0ef1, 0xc0ef6, 0xc5290);
            return;
        case 0xc0ef8:
            reached(descriptor_effect);
            gp[edx] = load(0xc0ef8, 0x4f9b5c);
            child(0xc0efe, 0xc0f03, 0x16e8a0);
            return;
        case 0xc0f05:
            reached(descriptor_resource);
            child(0xc0f05, 0xc0f0a, 0x17a4a0);
            return;
        case 0xc0f0c:
            reached(descriptor_object);
            push(0xc0f0c, gp[ebx]);
            child(0xc0f0d, 0xc0f12, 0xbf0c0);
            gp[esi] = load(0xc0f12, gp[edi]);
            push(0xc0f14, 0);
            push(0xc0f16, 1);
            child(0xc0f18, 0xc0f1d, 0x17ea60);
            return;
        default: throw std::runtime_error("Required original solver dispatch target unavailable");
        }
    }

    void release_descriptors() {
        push(0xc0e90, gp[ecx]);
        gp[ecx] = load(0xc0e91, 0x4ecbd0);
        gp[edx] = load(0xc0e97, gp[ecx] + 0x44);
        gp[eax] = row_index(gp[ebx]);
        push(0xc0ea4, gp[ebp]);
        gp[ebp] = load(0xc0ea5, gp[edx] + 4 * gp[eax] + 8);
        gp[eax] = signed_short(read(0xc0ea9, gp[ebp] + 0x11c, 2));
        gp[ecx] = signed_short(read(0xc0eb0, gp[ebp] + 0x11e, 2));
        gp[eax] = flags.right(gp[eax], 3, 4, false);
        gp[ecx] = flags.plus(gp[ecx], gp[ebp], 4);
        flags.logic(gp[eax], 4);
        if (!flags.zf && !less()) {
            push(0xc0ec0, gp[esi]);
            push(0xc0ec1, gp[edi]);
            gp[edi] = gp[ecx] + 4;
            save(0xc0ec5, 12, gp[eax]);
            do {
                release_descriptor();
                gp[eax] = slot(0xc0f1d, 12);
                store(0xc0f21, gp[edi] - 4, 1, 255);
                store(0xc0f25, gp[edi], 4, ~0u);
                gp[edi] = flags.plus(gp[edi], 8, 4);
                gp[eax] = flags.increment(gp[eax], 4, true);
                save(0xc0f2f, 12, gp[eax]);
            } while (!flags.zf);
            gp[edi] = pop(0xc0f35);
            gp[esi] = pop(0xc0f36);
        } else reached(no_descriptors);
        gp[ecx] = flags.logic(load(0xc0f37, gp[ebp] + 4) & ~0x10u, 4);
        gp[eax] = gp[ecx];
        store(0xc0f3f, gp[ebp] + 4, 4, gp[ecx]);
        gp[eax] = flags.logic(gp[eax] & ~0x20u, 4);
        store(0xc0f45, gp[ebp] + 4, 4, gp[eax]);
        gp[ebp] = pop(0xc0f48);
        gp[ecx] = pop(0xc0f49);
        finish(0xc0f4a);
    }

    // C36A0, 155820 and 2118A0 enumerate a raw datum bitmap. A callback
    // can change the bitmap, high-water mark or even the active pool.
    template<bool Players, bool Script = false> bool find_active() {
        constexpr auto pool = Players ? ebp : edi;
        constexpr auto mask = Players ? edi : ebp;
        if constexpr (Script) {
            gp[eax] = flags.increment(slot(0x2118e0, 0x1c), 4, false);
            if (flags.sf) return false;
        } else {
            gp[eax] = gp[Players ? edi : esi] + 1;
            flags.logic(gp[eax], 4);
            if (less()) return false;
        }
        gp[esi] = load(Script ? 0x2118e7 : Players ? 0x155867 : 0xc36dd, gp[pool] + 0x38);
        flags.minus(gp[eax], gp[esi], 4);
        if (!less()) return false;
        gp[edx] = load(Script ? 0x2118ee : Players ? 0x15586e : 0xc36e4, gp[pool] + 0x48);
        do {
            gp[ecx] = flags.logic(gp[eax] & 31, 4);
            gp[mask] = flags.shift(1, gp[ecx], 4);
            gp[ecx] = flags.right(gp[eax], 5, 4, true);
            constexpr Word bit_test = Script ? 0x211902 : Players ? 0x155882 : 0xc3701;
            flags.logic(load(bit_test, gp[edx] + 4 * gp[ecx]) & gp[mask], 4);
            if (!flags.zf) {
                flags.minus(gp[eax], ~0u, 4);
                return !flags.zf;
            }
            gp[eax] = flags.increment(gp[eax], 4, false);
            flags.minus(gp[eax], gp[esi], 4);
        } while (less());
        return false;
    }

    void release_lights() {
        gp[ecx] = load(0xc36a0, 0x4ecbd0);
        gp[edx] = load(0xc36a6, gp[ecx] + 0x44);
        push(0xc36a9, gp[ebx]);
        gp[ebx] = slot(0xc36aa, 8);
        gp[eax] = row_index(gp[ebx]);
        gp[eax] = load(0xc36b8, gp[edx] + 4 * gp[eax] + 8);
        save(0xc36bc, 8, gp[eax]);
        gp[eax] = flags.right(load(0xc36c0, gp[eax] + 4), 6, 4, false);
        flags.logic(gp[eax] & 1, 1);
        if (!flags.zf) {
            push(0xc36ca, gp[esi]);
            push(0xc36cb, gp[edi]);
            gp[edi] = load(0xc36cc, 0x4ecbdc);
            gp[esi] = flags.logic(~0u, 4);
            push(0xc36d5, gp[ebp]);
            while (find_active<false>()) {
                gp[ecx] = load(0xc371f, gp[edi] + 0x24);
                gp[edx] = load(0xc3722, gp[edi] + 0x44);
                gp[ecx] = flags.product(gp[ecx], gp[eax]);
                gp[ecx] = flags.plus(gp[ecx], gp[edx], 4);
                gp[edx] = signed_short(read(0xc372a, gp[ecx], 2));
                gp[edx] = flags.shift(gp[edx], 16, 4);
                gp[edx] = flags.logic(gp[edx] | gp[eax], 4);
                gp[esi] = gp[eax];
                flags.minus(load(0xc3734, gp[ecx] + 0x58), gp[ebx], 4);
                if (!flags.zf) { reached(other_light); continue; }
                reached(owned_light);
                push(0xc3739, 0);
                push(0xc373b, gp[edx]);
                child(0xc373c, 0xc3741, 0xc5290);
            }
            reached(no_more_lights);
            gp[ebp] = pop(0xc370b);
            gp[edi] = pop(0xc370c);
            gp[esi] = pop(0xc370d);
        } else reached(no_lights);
        gp[eax] = slot(0xc370e, 8);
        const auto at = gp[eax] + 4;
        store(0xc3712, at, 4, flags.logic(load(0xc3712, at) & ~0x40u, 4));
        gp[ebx] = pop(0xc3716);
        finish(0xc3717, 4);
    }

    void clear_player() {
        reached(player_owner);
        gp[edx] = load(0x1558ba, 0x4f54f4);
        gp[ebx] = load(0x1558c0, gp[edx] + 0x44);
        gp[eax] = flags.logic(gp[ecx] & 65535u, 4);
        gp[eax] = flags.product(gp[eax], 0x21c);
        gp[edx] = load(0x1558d0, gp[eax] + gp[ebx] + 0x2c);
        gp[eax] = flags.plus(gp[eax], gp[ebx], 4);
        push(0x1558d6, gp[ecx]);
        gp[ebx] = flags.logic(~0u, 4);
        store(0x1558da, gp[eax] + 0x30, 4, gp[edx]);
        child(0x1558dd, 0x1558e2, 0x14f620);
        child(0x1558e2, 0x1558e7, 0x154e70);
        gp[ebx] = slot(0x1558e7, 0x14);
    }

    void release_players() {
        gp[ecx] = load(0x155820, 0x4ecbd0);
        gp[edx] = load(0x155826, gp[ecx] + 0x44);
        push(0x155829, gp[ebx]);
        gp[ebx] = slot(0x15582a, 8);
        gp[eax] = row_index(gp[ebx]);
        gp[eax] = load(0x155838, gp[edx] + 4 * gp[eax] + 8);
        low(gp[ecx], byte(0x15583c, gp[eax] + 0xaa));
        gp[edx] = flags.shift(1, gp[ecx] & 255u, 4);
        flags.logic(gp[edx] & 3, 1);
        if (!flags.zf) {
            reached(scan_players);
            push(0x15584e, gp[ebp]);
            gp[ebp] = load(0x15584f, 0x4f54f4);
            push(0x155855, gp[edi]);
            gp[edi] = flags.logic(~0u, 4);
            push(0x155859, gp[esi]);
            while (find_active<true>()) {
                gp[esi] = load(0x15589f, gp[ebp] + 0x24);
                gp[edi] = load(0x1558a2, gp[ebp] + 0x44);
                gp[esi] = flags.product(gp[esi], gp[eax]);
                gp[ecx] = signed_short(read(0x1558a8, gp[esi] + gp[edi], 2));
                gp[esi] = flags.plus(gp[esi], gp[edi], 4);
                gp[ecx] = flags.shift(gp[ecx], 16, 4);
                gp[ecx] = flags.logic(gp[ecx] | gp[eax], 4);
                gp[edi] = gp[eax];
                flags.minus(load(0x1558b5, gp[esi] + 0x2c), gp[ebx], 4);
                if (flags.zf) clear_player();
                flags.minus(load(0x1558eb, gp[esi] + 0x174), gp[ebx], 4);
                if (flags.zf) {
                    reached(clear_tracked);
                    store(0x1558f3, gp[esi] + 0x174, 4, ~0u);
                }
                flags.minus(load(0x1558fd, gp[esi] + 0x30), gp[ebx], 4);
                if (flags.zf) {
                    reached(clear_prior);
                    store(0x155906, gp[esi] + 0x30, 4, ~0u);
                }
            }
            gp[esi] = pop(0x15588c);
            gp[edi] = pop(0x15588d);
            gp[ebp] = pop(0x15588e);
        } else reached(skip_players);
        gp[edx] = gp[ebx];
        child(0x155891, 0x155896, 0x18a850);
        gp[ebx] = pop(0x155896);
        finish(0x155897, 4);
    }


    void clear_references() {
        gp[ecx] = load(0x1d229f, 0x50eeec);
        gp[esi] = gp[esp] + 0x14;
        save(0x1d22a9, 0x18, gp[ecx]);
        save(0x1d22ad, 0x20, gp[ebp]);
        save(0x1d22b1, 0x1c, gp[ebp]);
        child(0x1d22b5, 0x1d22ba, 0x6ca40);
        flags.logic(gp[eax] & 255u, 1);
        while (!flags.zf) {
            gp[eax] = slot(0x1d22c0, 0x14);
            flags.minus(load(0x1d22c4, gp[eax] + 0x40), gp[edi], 4);
            if (flags.zf) {
                reached(clear_reference);
                store(0x1d22c9, gp[eax] + 0x40, 4, gp[ebp]);
                store(0x1d22cc, gp[eax] + 0x6a, 1, 0);
                store(0x1d22d0, gp[eax] + 0x69, 1, 0);
            }
            gp[esi] = gp[esp] + 0x14;
            child(0x1d22d8, 0x1d22dd, 0x6ca40);
            flags.logic(gp[eax] & 255u, 1);
        }
    }

    void remove_handles() {
        gp[ebp] = load(0x1d22e1, 0x5020a8);
        gp[edx] = flags.logic(0, 4);
        const auto count = gp[ebp] + 0x342;
        flags.minus(read(0x1d22e9, count, 2), 0, 2);
        if (flags.zf || less()) return;
        do {
            gp[eax] = signed_short(gp[edx] & 65535u);
            const auto at = gp[ebp] + 0x344 + 4 * gp[eax];
            gp[ecx] = load(0x1d22f5, at);
            flags.minus(gp[ecx], gp[edi], 4);
            gp[eax] = at;
            if (flags.zf) {
                reached(remove_handle);
                store(0x1d2307, count, 2, flags.increment(read(0x1d2307, count, 2), 2, true));
                gp[ecx] = (gp[ecx] & 0xffff0000u) | read(0x1d230e, count, 2);
                flags.logic(gp[ecx] & 65535u, 2);
                if (!flags.zf && !less()) {
                    reached(replace_handle);
                    gp[ecx] = signed_short(gp[ecx] & 65535u);
                    gp[ecx] = load(0x1d231d, gp[ebp] + 0x344 + gp[ecx] * 4);
                    store(0x1d2324, gp[eax], 4, gp[ecx]);
                }
            }
            // The source increments even after moving the last element.
            gp[edx] = flags.increment(gp[edx], 4, false);
            flags.minus(gp[edx] & 65535u, read(0x1d2327, count, 2), 2);
        } while (less());
    }

    void release_unit() {
        reached(retire_unit);
        gp[edx] = load(0x1d2250, 0x4ecbd0);
        gp[eax] = load(0x1d2256, gp[edx] + 0x44);
        gp[esi] = load(0x1d2259, gp[eax] + gp[esi] + 8);
        gp[eax] = load(0x1d225d, gp[esi] + 0x130);
        gp[ebp] = flags.logic(~0u, 4);
        flags.minus(gp[eax], gp[ebp], 4);
        if (!flags.zf) {
            gp[edx] = gp[edi];
            child(0x1d226c, 0x1d2271, 0xb1df0);
        }
        gp[eax] = load(0x1d2271, gp[esi] + 0x12c);
        flags.minus(gp[eax], gp[ebp], 4);
        if (!flags.zf) {
            push(0x1d227b, 0);
            push(0x1d227d, gp[eax]);
            child(0x1d227e, 0x1d2283, 0x1e9cb0);
        }
        flags.minus(byte(0x1d2283, gp[esi] + 0xaa), 1, 1);
        if (flags.zf) {
            gp[esi] = load(0x1d228c, gp[esi] + 0x3a0);
            flags.minus(gp[esi], gp[ebp], 4);
            if (!flags.zf) {
                reached(retire_vehicle);
                gp[ecx] = gp[edi];
                gp[eax] = gp[esi];
                child(0x1d229a, 0x1d229f, 0x209d10);
            }
        }
        clear_references();
        remove_handles();
        push(0x1d2330, gp[edi]);
        child(0x1d2331, 0x1d2336, 0x20d5e0);
    }

    void notify_users() {
        flags.minus(read(0x1d2371, gp[esp] + 0x10, 2), 5, 2);
        if (flags.zf) {
            flags.logic(byte(0x1d2379, gp[eax] + 0xb2) & 2, 1);
            if (flags.zf) { reached(skip_users); return; }
        }
        low(gp[eax], byte(0x1d2382, gp[ebp] + 1));
        flags.logic(gp[eax] & 255u, 1);
        if (!flags.zf) {
            gp[edx] = load(0x1d2389, 0x5020c8);
            gp[eax] = ~0u;
            save(0x1d2394, 0x18, gp[edx]);
            save(0x1d2398, 0x20, gp[eax]);
            save(0x1d239c, 0x1c, gp[eax]);
            store(0x1d23a0, gp[esp] + 0x24, 1, 0);
        }
        gp[esi] = gp[esp] + 0x14;
        child(0x1d23a9, 0x1d23ae, 0x1ec970);
        flags.logic(gp[eax], 4);
        while (!flags.zf) {
            reached(user_record);
            gp[ebx] = slot(0x1d23b2, 0x28);
            push(0x1d23b6, gp[edi]);
            child(0x1d23b7, 0x1d23bc, 0x1e9a80);
            gp[esi] = gp[esp] + 0x14;
            child(0x1d23c0, 0x1d23c5, 0x1ec970);
            flags.logic(gp[eax], 4);
        }
        push(0x1d23c9, gp[edi]);
        child(0x1d23ca, 0x1d23cf, 0x29a8a0);
    }

    void release_by_type() {
        gp[edi] = slot(0x1d21f8, 0x30);
        gp[esi] = row_index(gp[edi]);
        gp[eax] = load(0x1d2206, 0x4ecbd0);
        gp[ecx] = load(0x1d220b, gp[eax] + 0x44);
        gp[esi] = flags.shift(gp[esi], 2, 4);
        gp[eax] = load(0x1d2211, gp[ecx] + gp[esi] + 8);
        gp[ecx] = (gp[ecx] & 0xffff0000u) | (signed_byte(byte(0x1d2215, gp[eax] + 0xaa)) & 65535u);
        gp[ebx] = flags.shift(1, gp[ecx] & 255u, 4);
        save(0x1d2224, 0x30, gp[eax]);
        flags.logic(gp[ebx] & 0x1003, 4);
        save(0x1d222e, 0x10, gp[ecx]);
        if (flags.zf) flags.logic(byte(0x1d2234, gp[eax] + 0xb2) & 2, 1);
        if (!flags.zf) {
            push(0x1d2241, gp[edi]);
            child(0x1d2242, 0x1d2247, 0x274b40);
            flags.logic(gp[ebx] & 3u, 1);
            if (!flags.zf) release_unit();
            else {
                flags.minus(read(0x1d2338, gp[esp] + 0x10, 2), 12, 2);
                if (flags.zf) {
                    reached(retire_type12);
                    gp[edx] = gp[edi];
                    child(0x1d2342, 0x1d2347, 0x219910);
                }
                gp[ebp] = load(0x1d2347, 0x5020a8);
            }
            push(0x1d234d, gp[edi]);
            child(0x1d234e, 0x1d2353, 0x2182f0);
            gp[eax] = slot(0x1d2353, 0x30);
        }
        flags.logic(gp[ebx] & 0x8c3, 4);
        if (!flags.zf) {
            gp[edx] = gp[edi];
            child(0x1d2361, 0x1d2366, 0x2186a0);
            gp[ebx] = gp[edi];
            child(0x1d2368, 0x1d236d, 0x278080);
            gp[eax] = slot(0x1d236d, 0x30);
        }
        notify_users();
        child(0x1d23cf, 0x1d23d4, 0x1d0640);
    }

    void release_references() {
        gp[esp] = flags.minus(gp[esp], 0x1c, 4);
        push(0x1d21e3, gp[ebp]);
        gp[ebp] = load(0x1d21e4, 0x5020a8);
        low(gp[eax], byte(0x1d21ea, gp[ebp] + 1));
        flags.logic(gp[eax] & 255u, 1);
        if (!flags.zf) {
            push(0x1d21f5, gp[ebx]);
            push(0x1d21f6, gp[esi]);
            push(0x1d21f7, gp[edi]);
            release_by_type();
            gp[edi] = pop(0x1d23d4);
            gp[esi] = pop(0x1d23d5);
            gp[ebx] = pop(0x1d23d6);
        } else reached(skip_references);
        gp[ebp] = pop(0x1d23d7);
        gp[esp] = flags.plus(gp[esp], 0x1c, 4);
        finish(0x1d23db, 4);
    }

    // 2118A0 walks both classes of script globals. Map the encoded
    // variable back into the runtime array *after* the child notification.
    void variable_type() {
        gp[edi] = load(0x21191b, gp[ebp] + 0x24);
        gp[esi] = load(0x21191e, gp[ebp] + 0x44);
        gp[edi] = flags.product(gp[edi], gp[eax]);
        gp[ecx] = signed_short(read(0x211924, gp[edi] + gp[esi], 2));
        gp[edi] = flags.plus(gp[edi], gp[esi], 4);
        gp[ecx] = flags.shift(gp[ecx], 16, 4);
        gp[ecx] = flags.logic(gp[ecx] | gp[eax], 4);
        flags.minus(gp[ecx] & 65535u, 0x41d, 2);
        save(0x211934, 0x1c, gp[eax]);
        low(gp[eax], less());
        flags.logic(gp[eax] & 255u, 1);
        if (flags.zf) gp[ecx] = flags.plus(gp[ecx], 0xfffffbe3u, 4);
        low(gp[eax], flags.minus(0, gp[eax] & 255u, 1));
        gp[eax] = flags.borrow(gp[eax], gp[eax], 4);
        gp[eax] = flags.logic(gp[eax] & 0xffff8000u, 4);
        gp[ecx] = flags.logic(gp[ecx] & 0x7fffu, 4);
        gp[ebx] = gp[eax] = flags.logic(gp[eax] | gp[ecx], 4);
        flags.logic((gp[ebx] >> 8) & 255u, 1);
        gp[esi] = signed_short(gp[ebx] & 65535u);
        if (flags.sf) {
            reached(global_slot);
            gp[edx] = flags.logic(gp[esi] & 0x7fffu, 4);
            gp[eax] = load(0x211967, 0x47fb88 + 4 * gp[edx]);
            gp[eax] = (gp[eax] & 0xffff0000u) | read(0x21196e, gp[eax], 2);
        } else {
            reached(scenario_slot);
            gp[edx] = load(0x211973, 0x4ecc20);
            gp[eax] = flags.logic(gp[esi] & 0x7fffu, 4);
            gp[ecx] = gp[eax] * 5;
            gp[eax] = load(0x211983, gp[edx] + 0x1c4);
            gp[eax] = (gp[eax] & 0xffff0000u) | read(0x211989, gp[eax] + 0x20 + gp[ecx] * 8, 2);
        }
    }

    void variable_index() {
        flags.logic(gp[esi] & 0x8000u, 4);
        const bool scenario = flags.zf;
        gp[esi] = flags.logic(gp[esi] & 0x7fffu, 4);
        if (scenario) gp[esi] = flags.plus(gp[esi], 0x41d, 4);
    }

    void release_variable_list() {
        reached(list_slot);
        gp[eax] = gp[ebx];
        child(0x2119ed, 0x2119f2, 0x2125b0);
        variable_index();
        gp[eax] = load(0x211a0e, gp[ebp] + 0x44);
        gp[esi] = load(0x211a11, gp[eax] + gp[esi] * 8 + 4);
        gp[ecx] = slot(0x211a15, 0x24);
        gp[eax] = gp[esi];
        child(0x211a1b, 0x211a20, 0x1e70b0);
        flags.logic(gp[eax] & 255u, 1);
        if (flags.zf) { reached(list_unchanged); return; }
        flags.minus(gp[esi], ~0u, 4);
        if (!flags.zf) {
            gp[edx] = load(0x211a2d, 0x5020b0);
            gp[eax] = flags.logic(gp[esi] & 65535u, 4);
            gp[ecx] = gp[eax] * 3;
            gp[eax] = load(0x211a3d, gp[edx] + 0x44);
            flags.minus(read(0x211a40, gp[eax] + gp[ecx] * 4 + 6, 2), 0, 2);
            gp[eax] += gp[ecx] * 4;
            if (!flags.zf) { reached(list_shared); return; }
            reached(list_free);
            gp[eax] = load(0x211a4f, gp[eax] + 8);
            gp[edx] = load(0x211a52, 0x5020ac);
            child(0x211a58, 0x211a5d, 0x2a00c0);
            gp[edx] = load(0x211a5d, 0x5020b0);
            gp[eax] = gp[esi];
            child(0x211a65, 0x211a6a, 0x16e8a0);
        } else reached(list_none);
        gp[eax] = gp[ebx];
        store(0x211a6c, gp[edi] + 4, 4, ~0u);
        child(0x211a73, 0x211a78, 0x212760);
    }

    void release_variable() {
        variable_type();
        flags.minus(gp[eax] & 65535u, 50, 2);
        if (!less()) {
            flags.minus(gp[eax] & 65535u, 55, 2);
            if (flags.zf || less()) {
                gp[eax] = gp[ebx];
                child(0x21199c, 0x2119a1, 0x2125b0);
                variable_index();
                gp[ecx] = load(0x2119bd, gp[ebp] + 0x44);
                gp[edx] = slot(0x2119c0, 0x24);
                flags.minus(load(0x2119c4, gp[ecx] + gp[esi] * 8 + 4), gp[edx], 4);
                if (flags.zf) {
                    reached(clear_variable);
                    gp[eax] = gp[ebx];
                    store(0x2119d0, gp[edi] + 4, 4, ~0u);
                    child(0x2119d7, 0x2119dc, 0x212760);
                } else reached(other_variable);
                return;
            }
        }
        flags.minus(gp[eax] & 65535u, 31, 2);
        if (flags.zf) release_variable_list();
    }

    void release_variables() {
        gp[eax] = slot(0x2118a0, 4);
        gp[ecx] = load(0x2118a4, 0x4ecbd0);
        gp[edx] = load(0x2118aa, gp[ecx] + 0x44);
        gp[eax] = row_index(gp[eax]);
        gp[eax] = load(0x2118b5, gp[edx] + gp[eax] * 4 + 8);
        gp[ecx] = load(0x2118b9, gp[eax] + 4);
        gp[ecx] = flags.right(gp[ecx], 28, 4, false);
        gp[esp] = flags.minus(gp[esp], 16, 4);
        flags.logic(gp[ecx] & 1u, 1);
        if (!flags.zf) {
            push(0x2118c7, gp[ebp]);
            gp[ebp] = load(0x2118c8, 0x505e58);
            push(0x2118ce, gp[ebx]);
            push(0x2118cf, gp[esi]);
            save(0x2118d0, 0x18, ~0u);
            push(0x2118d8, gp[edi]);
            while (find_active<true, true>()) release_variable();
            gp[edi] = pop(0x21190c);
            gp[esi] = pop(0x21190d);
            gp[ebx] = pop(0x21190e);
            gp[ebp] = pop(0x21190f);
        }
        gp[esp] = flags.plus(gp[esp], 16, 4);
        finish(0x211913, 4);
    }

    void run() {
        if constexpr (Entry == 0x1d21e0u) release_references();
        if constexpr (Entry == 0x2118a0u) release_variables();
        if constexpr (Entry == 0x155820u) release_players();
        if constexpr (Entry == 0xb9330u) deactivate();
        if constexpr (Entry == 0xba570u) detach();
        if constexpr (Entry == 0xbe330u) release_allocation();
        if constexpr (Entry == 0xc0e90u) release_descriptors();
        if constexpr (Entry == 0xc36a0u) release_lights();
        if constexpr (Entry == 0xd6fa0u) release_links();
        if constexpr (Entry == 0x10dca0u) notify_types();
        if constexpr (Entry == 0x1611e0u) notify_attachment();
        if constexpr (Entry == 0x1693edu) release_views();
        if constexpr (Entry == 0x1cc390u) release_component();
    }
};

constexpr Word last_pc(Word entry) {
    switch (entry) {
    case 0x1d21e0u: return 0x1d23dbu;
    case 0x2118a0u: return 0x211a78u;
    case 0x155820u: return 0x15590du;
    case 0xb9330u: return 0xb9387u;
    case 0xba570u: return 0xba62au;
    case 0xbe330u: return 0xbe3a3u;
    case 0xc0e90u: return 0xc0f4au;
    case 0xc36a0u: return 0xc3717u;
    case 0xd6fa0u: return 0xd701bu;
    case 0x10dca0u: return 0x10dd04u;
    case 0x1611e0u: return 0x161224u;
    case 0x1693edu: return 0x16942fu;
    case 0x1cc390u: return 0x1cc3ebu;
    default: return 0;
    }
}
} // namespace halo2::native_object_motion_tail::release
