#pragma once

namespace halo2::native_frame_map_support {

// The sphere query uses different interval tests from the AABB and ray
// traversals. Keep the live selector tables and preserve the first/second
// child order in overlapping nodes. Instruction sites below are the TU1.5
// boundaries for memory, growth, diagnostics and recursive calls.
template<class State> struct Sphere {
    using FrameType = Frame<State>;
    FrameType &io;
    decltype(FrameType::flags) flags = io.flags;
    Word &value = io.gp[0], &index = io.gp[1], &limit = io.gp[2], &node = io.gp[3];
    Word &stack = io.gp[4], &query = io.gp[5], &bounds = io.gp[6], &extent = io.gp[7];

    void close() {
        extent = io.pop(0x30a7d6);
        bounds = io.pop(0x30a7d7);
        query = io.pop(0x30a7d8);
        node = io.pop(0x30a7d9);
        stack = flags.plus(stack, 44, 4);
        io.finish(0x30a7dd, 8);
    }

    void diagnostic() {
        index = io.read(0x30a7a0, 0x48c99c);
        io.push(0x30a7a6, value);
        value = io.read(0x30a7a7, index);
        io.push(0x30a7a9, 0x41c4d4);
        io.call(0x30a7ae, 0x30a7b1, io.read(0x30a7ae, value + 4));
        io.push(0x30a7b1, value);
        io.call(0x30a7b2, 0x30a7b7);
        index = io.read(0x30a7b7, 0x48c99c);
        limit = io.read(0x30a7bd, index);
        stack = flags.plus(stack, 12, 4);
        io.call(0x30a7c2, 0x30a7c5, io.read(0x30a7c2, limit + 4));
        index = value;
        io.call(0x30a7c7, 0x30a7cc);
        io.store(0x30a7cc, 0, 0);
        close();
    }

    // A terminal node carries a short key or a big-endian key of up to
    // four bytes. Grow through the original owner exactly at capacity.
    void leaf(Word target) {
        if (target == 0x30a82e) value = flags.plus(value, Word(-48), 4);
        else {
            value = io.byte(target, node + 1);
            if (target == 0x30a7e6) {
                index = io.byte(0x30a7ea, node + 2);
                value = flags.shift(value, 8, 4);
                value = flags.plus(value, index, 4);
            } else if (target != 0x30a7e0) {
                limit = io.byte(target + 4, node + 2);
                index = io.byte(target + 8, node + 3);
                value = flags.shift(value, 8, 4);
                value = flags.plus(value, limit, 4);
                if (target == 0x30a80d) limit = io.byte(0x30a81e, node + 4);
                value = flags.shift(value, 8, 4);
                value = flags.plus(value, index, 4);
                if (target == 0x30a80d) {
                    value = flags.shift(value, 8, 4);
                    value = flags.plus(value, limit, 4);
                }
            }
        }
        bounds = io.read(0x30a831, bounds + 28);
        query = io.read(0x30a834, query);
        index = io.read(0x30a837, query + 4);
        bounds = flags.plus(bounds, value, 4);
        value = io.read(0x30a83c, query + 8);
        value = flags.logic(value & 0x7fffffffu, 4);
        if (io.equal(index, value)) {
            io.push(0x30a848, 4);
            io.push(0x30a84a, query);
            io.call(0x30a84b, 0x30a850, 0x2e3250);
            stack = flags.plus(stack, 8, 4);
        }
        index = io.read(0x30a853, query + 4);
        limit = io.read(0x30a856, query);
        io.store(0x30a859, limit + index * 4, bounds);
        value = io.read(0x30a85c, query + 4);
        extent = io.pop(0x30a85f);
        value = flags.increment(value, 4, false);
        bounds = io.pop(0x30a861);
        io.store(0x30a862, query + 4, value);
        query = io.pop(0x30a865);
        node = io.pop(0x30a866);
        stack = flags.plus(stack, 44, 4);
        io.finish(0x30a86a, 8);
    }

    // An oblique split projects the center onto two or three axes.
    // Scale the two thresholds and the radius in the original integer
    // domain, including 32-bit wrap and signed right shifts.
    void sum_two(Word pc, Word first, Word second) {
        extent = io.read(pc, bounds + first);
        const Word next = pc + (first ? 3 : 2);
        value = io.read(next, bounds + second);
        limit = io.byte(next + 3, node + 1);
        index = io.byte(next + 7, node + 2);
        value = flags.plus(value, extent, 4);
        extent = io.read(next + 13, bounds + 12);
        radius_two();
    }
    void difference_two(Word pc, Word first, Word second) {
        value = io.read(pc, bounds + first);
        query = io.read(second == 4 ? 0x30a3e5 : 0x30a376, bounds + second);
        limit = io.byte(0x30a379, node + 1);
        index = io.byte(0x30a37d, node + 2);
        extent = io.read(0x30a381, bounds + 12);
        value = flags.minus(value, query, 4);
        query = extent;
        limit = flags.shift(limit, 1, 4);
        index = flags.shift(index, 1, 4);
        value = flags.plus(value, 255, 4);
        query = flags.right(query, 1, 4, true);
        extent += 1u + query;
    }
    void radius_two() {
        query = extent;
        limit = flags.shift(limit, 1, 4);
        index = flags.shift(index, 1, 4);
        query = flags.right(query, 1, 4, true);
        extent += 1u + query;
    }
    void three(Word pc) {
        if (pc == 0x30a3ea) {
            value = io.read(pc, bounds + 8);
            query = io.read(0x30a3ed, bounds + 4);
            extent = io.read(0x30a3f0, bounds);
            limit = io.byte(0x30a3f2, node + 1);
            index = io.byte(0x30a3f6, node + 2);
            value = flags.plus(value, query, 4);
            value = flags.plus(value, extent, 4);
            extent = io.read(0x30a3fe, bounds + 12);
        } else {
            if (pc == 0x30a43b) {
                value = io.read(pc, bounds);
                extent = io.read(0x30a43d, bounds + 8);
                query = io.read(0x30a440, bounds + 4);
                value = flags.minus(value, extent, 4);
                value = flags.minus(value, query, 4);
                value = flags.plus(value, 510, 4);
            } else {
                value = io.read(pc, bounds + (pc == 0x30a40c ? 4 : 8));
                extent = io.read(pc + 3, bounds + (pc == 0x30a40c ? 8 : 4));
                value = flags.minus(value, extent, 4);
                extent = io.read(0x30a414, bounds);
                value += 255u + extent;
            }
            limit = io.byte(0x30a41d, node + 1);
            index = io.byte(0x30a421, node + 2);
            extent = io.read(0x30a425, bounds + 12);
        }
        limit *= 3;
        index *= 3;
        extent = flags.shift(extent, 2, 4);
    }

    void split(Word target) {
        switch (target) {
        case 0x30a34f: sum_two(target, 4, 8); break;
        case 0x30a373: difference_two(target, 4, 8); break;
        case 0x30a39c: sum_two(target, 0, 8); break;
        case 0x30a3bf: difference_two(target, 0, 8); break;
        case 0x30a3c3: sum_two(target, 0, 4); break;
        case 0x30a3e3: difference_two(target, 0, 4); break;
        case 0x30a44e:
            limit = io.byte(0x30a44e, node + 1);
            index = io.byte(0x30a452, node + 2);
            value = io.read(0x30a456, bounds + value * 4 - 0x40);
            extent = io.read(0x30a45a, bounds + 12);
            break;
        default: three(target); break;
        }
        query = extent + value;
        node = flags.plus(node, 4, 4);
        flags.minus(query, index, 4);
        if (!io.less()) {
            index = io.byte(0x30a46b, node - 1);
            extent = flags.plus(extent, limit, 4);
            node = flags.plus(node, index, 4);
            flags.minus(value, extent, 4);
            if (!io.greater()) {
                query = io.read(0x30a47b, stack + 16);
                limit = flags.minus(node, index, 4);
                io.push(0x30a483, limit);
                io.push(0x30a484, bounds);
                index = query;
                io.call(0x30a487, 0x30a48c);
                return;
            }
        }
        query = io.read(0x30a790, stack + 16);
    }

    void short_split() {
        index = io.byte(0x30a491, node + 1);
        limit = io.read(0x30a495, bounds + 12);
        value = io.read(0x30a498, bounds + value * 4 - 0x80);
        extent = limit + value;
        node = flags.plus(node, 3, 4);
        flags.minus(extent, index, 4);
        if (io.less()) return;
        extent = io.byte(0x30a4aa, node - 1);
        index += 1u + limit;
        node = flags.plus(node, extent, 4);
        flags.minus(value, index, 4);
        if (io.greater()) return;
        limit = flags.minus(node, extent, 4);
        io.push(0x30a4c0, limit);
        io.push(0x30a4c1, bounds);
        index = query;
        io.call(0x30a4c4, 0x30a4c9);
    }

    void wide_split() {
        index = io.byte(0x30a4ce, node + 1);
        extent = io.byte(0x30a4d2, node + 4);
        value = io.read(0x30a4d6, bounds + value * 4 - 0x8c);
        limit = io.byte(0x30a4dd, node + 2);
        io.store(0x30a4e1, stack + 64, index);
        index = io.byte(0x30a4e5, node + 3);
        index = flags.shift(index, 8, 4);
        io.store(0x30a4ec, stack + 68, value);
        value = io.read(0x30a4f0, bounds + 12);
        index = flags.plus(index, extent, 4);
        extent = io.read(0x30a4f5, stack + 68);
        extent = flags.plus(extent, value, 4);
        node = flags.plus(node, 7, 4);
        flags.minus(extent, limit, 4);
        if (io.less()) {
            node = flags.plus(node, index, 4);
            return;
        }
        limit = io.byte(0x30a509, node - 2);
        extent = io.byte(0x30a50d, node - 1);
        limit = flags.shift(limit, 8, 4);
        limit = flags.plus(limit, extent, 4);
        extent = io.read(0x30a516, stack + 64);
        value = flags.plus(value, extent, 4);
        extent = io.read(0x30a51c, stack + 68);
        node = flags.plus(node, limit, 4);
        flags.minus(extent, value, 4);
        if (io.greater()) return;
        index = flags.minus(index, limit, 4);
        index = flags.plus(index, node, 4);
        io.push(0x30a52e, index);
        io.push(0x30a52f, bounds);
        index = query;
        io.call(0x30a532, 0x30a537);
    }

    bool clip() {
        value = io.read(0x30a53c, bounds + value * 4 - 0x98);
        index = io.read(0x30a543, bounds + 12);
        extent = io.byte(0x30a546, node + 1);
        limit = index + value;
        flags.minus(limit, extent, 4);
        if (io.less()) return false;
        limit = io.byte(0x30a555, node + 2);
        limit = flags.plus(limit, index, 4);
        flags.minus(value, limit, 4);
        if (io.greater()) return false;
        node = flags.plus(node, 3, 4);
        return true;
    }

    bool wide_clip() {
        extent = io.byte(0x30a56b, node + 1);
        limit = io.byte(0x30a56f, node + 2);
        value = io.read(0x30a573, query + value * 4 - 0x94);
        index = io.read(0x30a57a, query + 28);
        extent = flags.shift(extent, 8, 4);
        limit = flags.plus(limit, extent, 4);
        extent = io.byte(0x30a582, node + 3);
        limit = flags.shift(limit, 8, 4);
        limit = flags.plus(limit, extent, 4);
        extent = index + value;
        flags.minus(extent, limit, 4);
        if (io.less()) return false;
        limit = io.byte(0x30a596, node + 4);
        extent = io.byte(0x30a59a, node + 5);
        limit = flags.shift(limit, 8, 4);
        limit = flags.plus(limit, extent, 4);
        extent = io.byte(0x30a5a3, node + 6);
        limit = flags.shift(limit, 8, 4);
        limit = flags.plus(limit, index, 4);
        extent = flags.plus(extent, limit, 4);
        flags.minus(value, extent, 4);
        if (io.greater()) return false;
        node = flags.plus(node, 7, 4);
        return true;
    }

    void jump(Word target) {
        if (target == 0x30a5be) {
            value = io.byte(target, node + 1);
            node += 2 + value;
        } else if (target == 0x30a5cb) {
            index = io.byte(target, node + 1);
            limit = io.byte(0x30a5cf, node + 2);
            index = flags.shift(index, 8, 4);
            limit = flags.plus(limit, node, 4);
            node = 3 + limit + index;
        } else {
            value = io.byte(target, node + 1);
            index = io.byte(0x30a5e5, node + 2);
            limit = io.byte(0x30a5e9, node + 3);
            value = flags.shift(value, 8, 4);
            value = flags.plus(value, index, 4);
            value = flags.shift(value, 8, 4);
            limit = flags.plus(limit, node, 4);
            node = 4 + limit + value;
        }
    }

    // Recompute fine bounds from the original quantized sphere and preserve
    // each local write. A preceding node may already own this same storage.
    void scale() {
        limit = io.read(0x30a600, bounds + 32);
        query = io.read(0x30a603, query + 16);
        limit = flags.minus(limit, value, 4);
        io.store(0x30a608, stack + 52, limit);
        extent = io.byte(0x30a60c, node + 1);
        extent = flags.plus(extent, io.read(0x30a610, bounds + 16), 4);
        index = value;
        extent = flags.shift(extent, Byte(index), 4);
        index = limit;
        query = flags.right(query, Byte(index), 4, true);
        io.store(0x30a61b, stack + 36, extent);
        query = flags.minus(query, extent, 4);
        io.store(0x30a621, stack + 20, query);
        extent = io.byte(0x30a625, node + 2);
        extent = flags.plus(extent, io.read(0x30a629, bounds + 20), 4);
        index = value;
        extent = flags.shift(extent, Byte(index), 4);
        index = io.read(0x30a630, stack + 16);
        query = io.read(0x30a634, index + 20);
        index = limit;
        query = flags.right(query, Byte(index), 4, true);
        io.store(0x30a63b, stack + 40, extent);
        query = flags.minus(query, extent, 4);
        io.store(0x30a641, stack + 24, query);
        extent = io.byte(0x30a645, node + 3);
        index = io.read(0x30a649, bounds + 24);
        query = io.read(0x30a64c, stack + 16);
        extent = flags.plus(extent, index, 4);
        index = value;
        value = io.read(0x30a654, query + 24);
        extent = flags.shift(extent, Byte(index), 4);
        index = limit;
        value = flags.right(value, Byte(index), 4, true);
        io.store(0x30a65d, stack + 44, extent);
        value = flags.minus(value, extent, 4);
        io.store(0x30a663, stack + 28, value);
        value = io.read(0x30a667, query + 28);
        value = flags.right(value, Byte(index), 4, true);
        value = flags.increment(value, 4, false);
        io.store(0x30a66d, stack + 32, value);
        index = io.read(0x30a671, bounds + 28);
        io.store(0x30a674, stack + 48, index);
        limit = io.read(0x30a678, bounds + 36);
        io.store(0x30a67b, stack + 56, limit);
        bounds = stack + 20;
        node = flags.plus(node, 4, 4);
    }

    // The four REP copies can overlap. Preserve DF, transfer order and the
    // callback after every committed word, including the final iteration.
    void local_copy(Word pc, Word destination) {
        if (io.equal(bounds, destination)) return;
        index = 10;
        extent = destination;
        io.at(pc);
        auto &s = io.s;
        while (index) {
            const auto word = physics_step_detail::r(s.memory, bounds, 4);
            physics_step_detail::w(s.memory, s.observe, pc, extent, 4, word);
            const auto step = (s.other_flags & 1024) ? Word(-4) : 4u;
            bounds += step;
            extent += step;
            --index;
            if (s.services.instruction) s.services.instruction(pc);
        }
        if (!io.admit()) throw Resume{pc + 2};
        bounds = destination;
    }

    void key_offset(Word target) {
        value = io.byte(target, node + 1);
        if (target == 0x30a68b) {
            index = stack + 20;
            local_copy(0x30a6a0, index);
            io.store(0x30a6a6, stack + 48, flags.plus(io.read(0x30a6a6, stack + 48), value, 4));
            node = flags.plus(node, 2, 4);
        } else {
            limit = io.byte(target + 4, node + 2);
            if (target == 0x30a6b2) {
                value = flags.shift(value, 8, 4);
                index = stack + 20;
                value = flags.plus(value, limit, 4);
                local_copy(0x30a6d0, index);
                io.store(0x30a6d6, stack + 48, flags.plus(io.read(0x30a6d6, stack + 48), value, 4));
                node = flags.plus(node, 3, 4);
            } else {
                index = io.byte(0x30a6ea, node + 3);
                value = flags.shift(value, 8, 4);
                value = flags.plus(value, limit, 4);
                limit = io.byte(0x30a6f3, node + 4);
                value = flags.shift(value, 8, 4);
                value = flags.plus(value, index, 4);
                value = flags.shift(value, 8, 4);
                index = stack + 20;
                value = flags.plus(value, limit, 4);
                local_copy(0x30a712, index);
                io.store(0x30a718, stack + 48, value);
                node = flags.plus(node, 5, 4);
            }
        }
    }

    void property(Word target) {
        if (target == 0x30a721) {
            index = io.byte(target, node + 1);
            node = flags.plus(node, 2, 4);
            io.store(0x30a728, stack + value * 4 - 0x148, index);
        } else {
            limit = io.byte(target, node + 1);
            index = io.byte(target + 4, node + 2);
            limit = flags.shift(limit, 8, 4);
            limit = flags.plus(limit, index, 4);
            if (target == 0x30a731) {
                io.store(0x30a73e, stack + value * 4 - 0x158, limit);
                node = flags.plus(node, 3, 4);
            } else {
                index = io.byte(0x30a757, node + 3);
                limit = flags.shift(limit, 8, 4);
                limit = flags.plus(limit, index, 4);
                index = io.byte(0x30a760, node + 4);
                limit = flags.shift(limit, 8, 4);
                limit = flags.plus(limit, index, 4);
                io.store(0x30a769, stack + value * 4 - 0x168, limit);
                node = flags.plus(node, 5, 4);
            }
        }
        value = io.read(0x30a773, stack + 56);
        limit = stack + 20;
        local_copy(0x30a786, limit);
        io.store(0x30a78a, stack + 56, value);
    }
};

template<class State> template<class Branch>
void Frame<State>::traverse(Branch branch) {
    Sphere<State> visit{*this};
    auto &[opcode, selector, limit, node, stack, query, bounds, extent] = gp;
    stack = flags.minus(stack, 44, 4);
    push(0x30a323, node);
    node = read(0x30a324, stack + 56);
    opcode = byte(0x30a328, node);
    flags.minus(opcode, 0x6b, 4);
    push(0x30a32e, query);
    push(0x30a32f, bounds);
    query = selector;
    push(0x30a332, extent);
    store(0x30a333, stack + 16, query);
    if (!flags.cf && !flags.zf) return visit.diagnostic();
    bounds = read(0x30a33d, stack + 64);
    do {
        selector = byte(0x30a341, 0x30a8f0 + opcode);
        const auto target = branch(read(0x30a348, 0x30a870 + 4 * selector), s.image);
        switch (target) {
        case 0x30a34f: case 0x30a373: case 0x30a39c: case 0x30a3bf:
        case 0x30a3c3: case 0x30a3e3: case 0x30a3ea: case 0x30a40c:
        case 0x30a433: case 0x30a43b: case 0x30a44e: visit.split(target); break;
        case 0x30a491: visit.short_split(); break;
        case 0x30a4ce: visit.wide_split(); break;
        case 0x30a53c: if (!visit.clip()) return visit.close(); break;
        case 0x30a56b: if (!visit.wide_clip()) return visit.close(); break;
        case 0x30a5be: case 0x30a5cb: case 0x30a5e1: visit.jump(target); break;
        case 0x30a600: visit.scale(); break;
        case 0x30a68b: case 0x30a6b2: case 0x30a6e2: visit.key_offset(target); break;
        case 0x30a721: case 0x30a731: case 0x30a74a: visit.property(target); break;
        case 0x30a7a0: return visit.diagnostic();
        case 0x30a7d6: return visit.close();
        case 0x30a7e0: case 0x30a7e6: case 0x30a7f5: case 0x30a80d:
        case 0x30a82e: return visit.leaf(target);
        default: throw std::runtime_error("Required original solver dispatch target unavailable");
        }
        opcode = byte(0x30a794, node);
        flags.minus(opcode, 0x6b, 4);
    } while (flags.cf || flags.zf);
    visit.diagnostic();
}
} // namespace halo2::native_frame_map_support
