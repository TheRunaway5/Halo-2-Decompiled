#pragma once

// TU1.5 BB3E0, parent an object and express its pose relative to the
// requested node. Preserve the source checks before changing either list.
#include "physics/runtime/native_tu15_update_common.hpp"
#include "physics/runtime/native_tu15_frame_wake_tree.hpp"
#include "physics/runtime/native_tu15_frame_root_flag.hpp"
#include "physics/runtime/native_tu15_node_rebuild_transfer.hpp"

namespace halo2::native_update_common::actions {
using moves::none;
using moves::add_ss;

template<class State, class Route>
struct Attach : Calls<0xbb3e0, State, Route> {
    using Base = Calls<0xbb3e0, State, Route>;
    using Base::f; using Base::s; using Base::g; using Base::flags; using Base::call;
    static constexpr Word parent = 0x78, child = 0x7c, node = 0x80, locals = 0x64;
    static constexpr Word header_flags = 0x13, rows = 0x14, parent_body = 0x18;
    static constexpr Word up = 0x1c, forward = 0x28, point = 0x34, matrix = 0x40;

    bool allowed() {
        g[ecx] = f.read(0xbb403, g[ebp] + 0x14);
        g[eax] = flags.logic(none, 4);
        flags.minus(g[ecx], g[eax], 4);
        s.set(edx, 1, 1);
        if (!flags.zf || flags.minus(f.read(0xbb40f, g[ebp] + 0xc), g[eax], 4))
            s.set(edx, flags.logic(0, 1), 1);
        s.set(ecx, f.read(0xbb416, g[ebp] + 0xaa, 1), 1);
        g[eax] = flags.shift(1, g[ecx] & 255, 4);
        if (flags.logic(g[eax] & 0x1c, 1) &&
            flags.logic(f.read(0xbb427, g[ebp] + 0x12c, 1) & 1, 1)) {
            g[ecx] = f.read(0xbb430, g[esp] + parent);
            if (flags.minus(f.read(0xbb434, g[ebp] + 0x154), g[ecx], 4))
                s.set(edx, flags.logic(0, 1), 1);
        } else g[ecx] = f.read(0xbb440, g[esp] + parent);

        // Even the rejected case walks the chain and can fault on a
        // missing ancestor. Stop before linking a child to itself.
        g[eax] = g[ecx];
        while (flags.minus(g[eax], none, 4)) {
            if (!flags.minus(g[eax], f.read(0xbb450, g[esp] + child), 4)) return false;
            g[eax] = flags.logic(g[eax] & 0xffff, 4) * 3;
            g[eax] = f.body(0xbb462, g[edi], g[eax]);
            g[eax] = f.read(0xbb466, g[eax] + 0x14);
        }
        return flags.logic(g[edx], 1) != 0;
    }

    void prepare() {
        g[ebx] = f.read(0xbb476, g[ebx] + 0x44);
        g[edx] = f.read(0xbb479, g[ebp] + 4);
        g[eax] = flags.logic(g[ecx] & 0xffff, 4);
        g[edi] = g[eax] * 3;
        s.set(eax, f.read(0xbb486, g[ebx] + g[esi] + 2, 1), 1);
        g[edi] = flags.shift(g[edi], 2, 4);
        g[ecx] = f.read(0xbb48d, g[ebx] + g[edi] + 8);
        f.store(0xbb491, g[esp] + rows, g[ebx]);
        g[ebx] += g[esi] + 2;
        s.set(eax, flags.logic(flags.right(g[eax], 2, 1, false) & 1, 1), 1);
        g[edx] = flags.right(g[edx], 7, 4, false);
        flags.logic(g[edx] & 1, 1);
        f.store(0xbb4a4, g[esp] + parent_body, g[ecx]);
        f.store(0xbb4a8, g[esp] + header_flags, g[eax], 1);
        if (!flags.zf) {
            g[eax] = flags.logic(f.read(0xbb4ae, g[ebp] + 4) & ~0x80u, 4);
            f.store(0xbb4b6, g[ebp] + 4, g[eax]);
            g[eax] = flags.right(g[eax], 8, 4, false);
            if (!flags.logic(g[eax] & 1, 1)) {
                g[eax] = flags.logic(f.read(0xbb4c0, 0x4eabc4), 4);
                if (g[eax] && flags.minus(f.read(0xbb4c9, g[eax], 1), 0, 1)) {
                    g[ecx] = f.read(0xbb4ce, g[esp] + child);
                    f.push(0xbb4d2, 0);
                    f.push(0xbb4d4, g[ecx]);
                    call(0xbb4d5, 0xba630);
                }
            }
        }
        g[edx] = f.read(0xbb4da, g[esp] + child);
        call(0xbb4de, 0xb9330);
        g[edx] = flags.right(f.read(0xbb4e3, g[ebp] + 4), 8, 4, false);
        if (flags.logic(g[edx] & 1, 1)) {
            g[eax] = f.read(0xbb4ee, g[esp] + child);
            f.push(0xbb4f2, g[eax]);
            call(0xbb4f3, 0xba7e0);
        }
        s.set(ecx, flags.right(f.read(0xbb4f8, g[ebp] + 0xc0, 1), 6, 1, false), 1);
        if (flags.logic(g[ecx] & 1, 1)) {
            g[eax] = f.read(0xbb506, g[esp] + rows);
            s.set(ecx, f.read(0xbb50a, g[eax] + g[esi] + 3, 1), 1);
            g[edx] = flags.shift(1, g[ecx] & 255, 4);
            flags.logic(g[edx], 1);
            if (!flags.sf) {
                g[eax] = f.read(0xbb519, g[esp] + child);
                call(0xbb51d, 0xba870);
            }
        }
    }

    void link() {
        f.object_table(0xbb522);
        g[edi] = f.read(0xbb52b, g[edx] + g[edi] + 8);
        g[eax] = signed_word(f.read(0xbb52f, g[edi] + 0x116, 2));
        g[edx] = f.read(0xbb536, g[esp] + parent);
        f.store(0xbb53a, g[ebp] + 0x14, g[edx]);
        s.set(edx, f.read(0xbb53d, g[esp] + node, 2), 2);
        f.store(0xbb545, g[ebp] + 0x18, g[edx], 1);
        g[ecx] = f.read(0xbb548, g[ecx] + 0x44);
        g[esi] = f.read(0xbb54b, g[ecx] + g[esi] + 8);
        g[ecx] = f.read(0xbb54f, g[esp] + parent_body);
        g[eax] = flags.plus(g[eax], g[edi], 4);
        g[edi] = f.read(0xbb555, g[ecx] + 0x10);
        f.store(0xbb558, g[esi] + 0xc, g[edi]);
        g[esi] = f.read(0xbb55b, g[esp] + child);
        f.store(0xbb55f, g[ecx] + 0x10, g[esi]);
        f.store(0xbb562, g[ebx], flags.logic(f.read(0xbb562, g[ebx], 1) | 0x80, 1), 1);
        g[ecx] = none;
        f.store(0xbb56a, g[ebp] + 0x28, g[ecx]);
        f.store(0xbb56d, g[ebp] + 0x2c, g[ecx], 2);
        s.set(ecx, f.read(0xbb571, 0x474c24, 2), 2);
        f.store(0xbb578, g[ebp] + 0x2e, g[ecx], 2);
        g[ecx] = flags.plus(flags.product(signed_word(g[edx]), 0x34), g[eax], 4);
        g[eax] = g[esp] + matrix;
        call(0xbb588, 0x144090);
    }

    __m128 scalar(Word pc, const Fields &row, Word offset) {
        return _mm_set_ss(fp::f(f.field(pc, row, offset)));
    }

    void transform_position() {
        auto &x = s.xmm;
        x[0] = f.scalar(0xbb58d, g[esp] + matrix);
        flags.scalar_compare(x[0], f.scalar(0xbb593, 0x46a0d0), true);
        {
            const Fields origin(s.memory, g[ebp] + 0x64, 12);
            x[2] = scalar(0xbb59a, origin, 0);
            x[6] = scalar(0xbb59f, origin, 8);
            x[5] = scalar(0xbb5a4, origin, 4);
        }
        s.set(eax, flags.bits() | 2, 1, 8);
        flags.logic((g[eax] >> 8) & 0x44, 1);
        f.write_scalar(0xbb5ad, g[esp] + rows, x[2]);
        f.write_scalar(0xbb5b3, g[esp] + node, x[6]);
        if (flags.pf) {
            x[2] = mul_ss(x[0], x[2]);
            x[1] = x[0];
            x[0] = mul_ss(x[0], x[6]);
            x[1] = mul_ss(x[1], x[5]);
            x[6] = x[0];
            f.write_scalar(0xbb5d6, g[esp] + rows, x[2]);
            x[5] = x[1];
            f.write_scalar(0xbb5df, g[esp] + node, x[6]);
        }
        // Three matrix columns, in the original z,y,x accumulation
        // order. Rebind after each store to preserve stack aliases.
        {
            const Fields m(s.memory, g[esp] + matrix, 0x34);
            x[0] = scalar(0xbb5e8, m, 0x1c);
            x[3] = scalar(0xbb5ee, m, 0x10);
            x[1] = mul_ss(x[0], x[6]);
            x[4] = mul_ss(x[3], x[5]);
            x[1] = add_ss(x[1], x[4]);
            x[4] = scalar(0xbb606, m, 4);
            x[7] = mul_ss(x[4], x[2]);
            x[1] = add_ss(x[1], x[7]);
            x[1] = add_ss(x[1], scalar(0xbb617, m, 0x28));
        }
        f.write_scalar(0xbb61d, g[esp] + point, x[1]);
        {
            const Fields m(s.memory, g[esp] + matrix, 0x34);
            x[1] = scalar(0xbb623, m, 0x20);
            x[7] = mul_ss(x[1], x[6]);
            x[6] = mul_ss(scalar(0xbb630, m, 0x14), x[5]);
            x[7] = add_ss(x[7], x[6]);
            x[6] = mul_ss(scalar(0xbb63e, m, 8), x[2]);
            x[7] = add_ss(x[7], x[6]);
            x[7] = add_ss(x[7], scalar(0xbb64c, m, 0x2c));
            x[2] = scalar(0xbb652, m, 0x24);
        }
        f.write_scalar(0xbb658, g[esp] + point + 4, x[7]);
        {
            const Fields stack(s.memory, g[esp], node + 4);
            x[7] = mul_ss(scalar(0xbb65e, stack, 0x58), x[5]);
            x[5] = scalar(0xbb668, stack, 0x4c);
            x[5] = mul_ss(x[5], scalar(0xbb66e, stack, rows));
            x[6] = x[2];
            x[6] = mul_ss(x[6], scalar(0xbb677, stack, node));
            x[6] = add_ss(x[6], x[7]);
            x[6] = add_ss(x[6], x[5]);
            x[6] = add_ss(x[6], scalar(0xbb688, stack, 0x70));
        }
        x[5] = f.scalar(0xbb68e, g[ebp] + 0x74);
        f.write_scalar(0xbb693, g[esp] + point + 8, x[6]);
    }

    void transform_axes() {
        auto &x = s.xmm;
        {
            const Fields axis(s.memory, g[ebp] + 0x70, 12);
            x[6] = scalar(0xbb699, axis, 8);
            x[7] = mul_ss(x[0], x[6]);
            x[6] = mul_ss(x[3], x[5]);
            x[5] = scalar(0xbb6ac, axis, 0);
            x[7] = add_ss(x[7], x[6]);
            x[6] = mul_ss(x[4], x[5]);
            x[5] = scalar(0xbb6bc, axis, 8);
            x[7] = add_ss(x[7], x[6]);
        }
        f.write_scalar(0xbb6c5, g[esp] + forward, x[7]);
        x[7] = f.scalar(0xbb6cb, g[esp] + 0x54);
        x[6] = mul_ss(x[1], x[5]);
        {
            const Fields axis(s.memory, g[ebp] + 0x70, 8);
            x[5] = scalar(0xbb6d8, axis, 4);
            x[7] = mul_ss(x[7], x[5]);
            x[5] = scalar(0xbb6e1, axis, 0);
        }
        x[6] = add_ss(x[6], x[7]);
        x[7] = mul_ss(f.scalar(0xbb6ea, g[esp] + 0x48), x[5]);
        x[5] = f.scalar(0xbb6f4, g[ebp] + 0x78);
        x[6] = add_ss(x[6], x[7]);
        x[7] = f.scalar(0xbb6fd, g[esp] + 0x58);
        f.write_scalar(0xbb703, g[esp] + forward + 4, x[6]);
        x[6] = mul_ss(x[2], x[5]);
        {
            const Fields axis(s.memory, g[ebp] + 0x70, 8);
            x[5] = scalar(0xbb710, axis, 4);
            x[7] = mul_ss(x[7], x[5]);
            x[5] = scalar(0xbb719, axis, 0);
        }
        x[6] = add_ss(x[6], x[7]);
        x[7] = mul_ss(f.scalar(0xbb722, g[esp] + 0x4c), x[5]);
        {
            const Fields axis(s.memory, g[ebp] + 0x7c, 12);
            x[5] = scalar(0xbb72c, axis, 0);
            x[6] = add_ss(x[6], x[7]);
            x[7] = scalar(0xbb735, axis, 8);
        }
        f.write_scalar(0xbb73d, g[esp] + forward + 8, x[6]);
        x[6] = f.scalar(0xbb743, g[ebp] + 0x80);
        x[0] = mul_ss(x[0], x[7]);
        x[3] = mul_ss(x[3], x[6]);
        x[0] = add_ss(x[0], x[3]);
        x[4] = mul_ss(x[4], x[5]);
        x[0] = add_ss(x[0], x[4]);
        f.write_scalar(0xbb75f, g[esp] + up, x[0]);
        {
            const Fields stack(s.memory, g[esp], child + 4);
            x[1] = mul_ss(x[1], x[7]);
            x[0] = scalar(0xbb769, stack, 0x54);
            g[eax] = f.field(0xbb76f, stack, child);
            x[0] = mul_ss(x[0], x[6]);
            x[1] = add_ss(x[1], x[0]);
            x[0] = mul_ss(scalar(0xbb77b, stack, 0x48), x[5]);
            x[1] = add_ss(x[1], x[0]);
            x[0] = mul_ss(scalar(0xbb789, stack, 0x58), x[6]);
            x[2] = mul_ss(x[2], x[7]);
            x[2] = add_ss(x[2], x[0]);
            x[0] = mul_ss(scalar(0xbb79b, stack, 0x4c), x[5]);
            x[2] = add_ss(x[2], x[0]);
        }
        g[edi] = g[esp] + up;
        g[esi] = g[esp] + forward;
        f.write_scalar(0xbb7b1, g[esp] + up + 4, x[1]);
        f.write_scalar(0xbb7b7, g[esp] + up + 8, x[2]);
        call(0xbb7bd, 0xbb200);
    }

    void publish() {
        f.push(0xbb7c2, 0);
        f.push(0xbb7c4, 0);
        f.push(0xbb7c6, 1);
        f.push(0xbb7c8, 1);
        f.push(0xbb7ca, 0);
        g[edx] = g[edi];
        f.push(0xbb7ce, g[edx]);
        g[eax] = g[esi];
        g[esi] = f.read(0xbb7d1, g[esp] + 0x94);
        f.push(0xbb7d8, g[eax]);
        g[ecx] = g[esp] + 0x50;
        f.push(0xbb7dd, g[ecx]);
        f.push(0xbb7de, g[esi]);
        call(0xbb7df, 0xb9460);
        f.push(0xbb7e4, g[esi]);
        s.set(edx, 1, 1);
        call(0xbb7e7, 0xbbbc0);
        g[eax] = f.read(0xbb7ec, g[esp] + parent);
        if (!native_frame_root_flag::transfer_port(f, 0xbb7f0u, 0xbb7f5u, g[eax]))
            call(0xbb7f0, 0xbbd50);
        if (flags.logic(g[eax], 1)) {
            f.push(0xbb7f9, 0);
            f.push(0xbb7fb, 0);
            f.push(0xbb7fd, 1);
            f.push(0xbb7ff, 0);
            f.push(0xbb801, g[esi]);
            call(0xbb802, 0xc0f60);
        }
        rebuild_nodes();
        s.set(edx, flags.logic(f.read(0xbb80d, g[ebx], 1) | 0x20, 1), 1);
        g[ecx] = g[esi];
        f.store(0xbb814, g[ebx], g[edx], 1);
        call(0xbb816, 0xbcfb0);
    }

    void rebuild_nodes() {
        if (native_node_rebuild_transfer::submit(f, native_node_rebuild_transfer::Caller::attach, g[esi])) {
            if (!admitted<0xbb3e0>(s, f.cursor)) throw moves::Resume{0xbb80d};
            return;
        }
        f.push(0xbb807, g[esi]);
        call(0xbb808, 0xbf050);
    }

    void refresh_cluster() {
        g[edi] = g[eax];
        g[eax] = flags.logic(g[eax] & 0xffff, 4);
        g[edx] = g[eax] * 3;
        g[eax] = f.read(0xbb825, moves::object::globals::object_headers);
        g[ecx] = f.read(0xbb82a, g[eax] + 0x44);
        {
            const Fields header(s.memory, g[ecx] + 4*g[edx], 6);
            s.set(eax, f.template field<1>(0xbb82d, header, 2), 1);
            flags.logic(g[eax] & 1, 1);
            g[ebx] = header.base;
            if (!flags.zf || !flags.minus(f.template field<2>(0xbb838, header, 4), none, 2)) return;
            g[eax] = signed_word(f.template field<2>(0xbb83f, header, 4));
        }
        g[ecx] = flags.logic(g[eax] & 31, 4);
        g[edx] = flags.shift(1, g[ecx], 4);
        g[ecx] = f.read(0xbb84f, 0x4f3218);
        g[eax] = flags.right(g[eax], 5, 4, true);
        if (flags.logic(f.read(0xbb858, g[ecx] + 0x11b8 + 4*g[eax]) & g[edx], 4)) call(0xbb861, 0xb92c0);
    }

    void update_links() {
        s.set(eax, f.read(0xbb866, g[esp] + header_flags, 1), 1);
        if (flags.logic(g[eax], 1) && !flags.logic(f.read(0xbb86e, g[ebx] + 2, 1) & 4, 1)) {
            g[eax] = g[edi];
            if (!native_frame_wake_tree::transfer_port(f, 0xbb876u, 0xbb87bu, g[eax]))
                call(0xbb876, 0xbda50);
        }
        g[eax] = f.read(0xbb87b, g[esp] + parent);
        call(0xbb87f, 0xb9390);
        g[eax] = g[esi];
        call(0xbb886, 0xb9390);
        if (flags.minus(f.read(0xbb88b, g[ebp] + 0xb4), none, 4)) return;
        call(0xbb894, 0x1496f0);
        f.push(0xbb899, g[esi]);
        f.push(0xbb89a, g[esi]);
        call(0xbb89b, 0x1cc290);
        call(0xbb8a0, 0x282c10);
        call(0xbb8a5, 0x1496f0);
    }

    Word run() {
        g[eax] = f.read(0xbb3e0, g[esp] + 8);
        g[esp] = flags.minus(g[esp], locals, 4);
        f.push(0xbb3e7, g[ebx]);
        g[ebx] = f.read(0xbb3e8, moves::object::globals::object_headers);
        f.push(0xbb3ee, g[ebp]);
        g[eax] = flags.logic(g[eax] & 0xffff, 4);
        f.push(0xbb3f4, g[esi]);
        g[esi] = g[eax] * 3;
        f.push(0xbb3f8, g[edi]);
        g[edi] = f.read(0xbb3f9, g[ebx] + 0x44);
        g[esi] = flags.shift(g[esi], 2, 4);
        g[ebp] = f.read(0xbb3ff, g[edi] + g[esi] + 8);
        const bool valid = allowed();
        f.reached(unsigned(valid));
        if (valid) {
            prepare();
            link();
            transform_position();
            transform_axes();
            publish();
            refresh_cluster();
            update_links();
        }
        const Fields stack(s.memory, g[esp], locals + 20);
        g[edi] = f.pop(0xbb8aa, stack);
        g[esi] = f.pop(0xbb8ab, stack);
        g[ebp] = f.pop(0xbb8ac, stack);
        g[ebx] = f.pop(0xbb8ad, stack);
        return f.finish(0xbb8b1, locals, 12, stack);
    }
};

template<class State, class Reference, class Route>
Word attach(State &s, Reference reference, Route route) {
    return execute<0xbb3e0>(s, reference, [&](moves::Frame<State> &frame) {
        return Attach<State, Route>{{frame, route}}.run();
    });
}
} // namespace halo2::native_update_common::actions
