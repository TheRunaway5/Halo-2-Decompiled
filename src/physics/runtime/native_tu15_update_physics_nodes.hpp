#pragma once
#include "physics/runtime/native_tu15_update_service.hpp"

namespace halo2::native_update_common::actions {
// LiveSupport 1DBBD0 / 1DBFD0. The placement factory's physics_node_delivery
// describes the same graph. These two callers also expose partial writes,
// method dispatch, the ancestor bit vector and the live stack to children.
template<Word Entry, class State, class Route>
struct PhysicsNodes : Service<Entry, State, Route> {
    using Base = Service<Entry, State, Route>;
    using Base::s; using Base::f; using Base::g; using Base::flags; using Base::route;
    using Base::tag_offset; using Base::tag; using Base::call; using Base::pop; using Base::leave;
    decltype((s.xmm)) x = s.xmm;

    struct BodyRow {
        std::byte unused[0x40];
        Word body, reserved, indices, count;
        std::byte extra[16];
    };
    struct Link {
        Word name;
        std::uint16_t flags, parent, sibling, child;
    };
    struct Transform {
        float scale;
        float basis[3][3], position[3];
    };
    static_assert(sizeof(BodyRow) == 0x60 && sizeof(Link) == 12 && sizeof(Transform) == 52);
    static constexpr Word array = 0x4ecbd0, tags = 0x4f0414, one = 0x46a0d0;
    static constexpr Word rows = 0x70, count = 0x74, records = 0x3c, links = 0xcc, matrices = 0x116;
    static constexpr Word body_field = offsetof(BodyRow, body), indices = offsetof(BodyRow, indices);
    static constexpr Word index_count = offsetof(BodyRow, count), parent = offsetof(Link, parent);
    Word read(Word pc, Word at, Word width = 4) { return f.read(pc, at, width); }
    Word short_at(Word pc, Word at) { return signed_word(read(pc, at, 2)); }
    Word slot(Word offset) const { return g[esp] + offset; }
    Word local(Word pc, Word offset) { return read(pc, slot(offset)); }
    void save(Word pc, Word offset, Word value, Word width = 4) { f.store(pc, slot(offset), value, width); }
    Word arg(Word pc, Word offset) { return read(pc, g[ebp] + offset); }
    bool positive() const { return !flags.zf && flags.sf == flags.of; }
    void method(Word pc, Word address) {
        const Word target = read(pc, address);
        f.push(pc, pc + 3);
        f.enter(target, [&](State &v) { route(v, target, pc); });
        if (!admitted<Entry>(s, f.cursor)) throw moves::Resume{pc + 3};
    }
    static constexpr Word any = 0x17, index = 0x18, current = 0x1c, physics = 0x20;
    static constexpr Word row_offset = 0x24, capacity = 0x28, first = 0x2c, poses = 0x30;
    static constexpr Word render = 0x34, root = 0x38, delivered = 0x3c;
    static constexpr Word component = 8, mask = 12, height = 16;

    // Bind the definition's render model and physics model without
    // retaining the tag table or object data across any live store.
    void model() {
        g[eax] = read(0x1dbbfb, g[ebx] + 8);
        g[edx] = read(0x1dbbfe, array);
        g[eax] = flags.logic(g[eax] & 0xffff, 4);
        g[ecx] = g[eax] * 3;
        g[eax] = read(0x1dbc0c, g[edx] + 0x44);
        g[esi] = f.body(0x1dbc0f, g[eax], g[ecx]);
        g[edx] = read(0x1dbc13, g[esi]);
        g[ecx] = 8 + g[eax] + g[ecx] * 4;
        g[eax] = read(0x1dbc19, tags);
        g[edx] = tag_offset(g[edx]);
        g[edx] = tag(0x1dbc27, g[eax], g[edx]);
        g[edx] = read(0x1dbc2b, g[edx] + 0x38);
        g[edx] = tag_offset(g[edx]);
        g[edx] = tag(0x1dbc37, g[eax], g[edx]);
        {
            const Fields definition(s.memory, g[edx], 0x28);
            g[edi] = f.field(0x1dbc3b, definition, 0x24);
            g[edx] = f.field(0x1dbc3e, definition, 4);
        }
        g[edi] = flags.logic(g[edi] & 0xffff, 4);
        g[edx] = flags.logic(g[edx] & 0xffff, 4);
        g[edi] = flags.shift(g[edi], 4, 4);
        g[edi] = tag(0x1dbc50, g[eax], g[edi]);
        g[edx] = flags.shift(g[edx], 4, 4);
        g[eax] = tag(0x1dbc57, g[eax], g[edx]);
        save(0x1dbc5b, render, g[eax]);
    }
    bool begin_rows() {
        g[eax] = flags.logic(read(0x1dbbf0, g[ebx] + count), 4);
        if (!positive()) return false;
        model();
        g[eax] = flags.logic(0, 4);
        for (Word offset = 0; offset < 28; offset += 4) save(0x1dbc61 + offset, delivered + offset, 0);
        g[edx] = flags.logic(0, 4);
        save(0x1dbc7f, delivered + 28, 0);
        g[ecx] = read(0x1dbc83, g[ecx]);
        flags.minus(read(0x1dbc85, g[ecx] + 0x112, 2), none, 2);
        save(0x1dbc8d, physics, g[edi]);
        save(0x1dbc91, capacity, 0);
        save(0x1dbc95, poses, 0);
        save(0x1dbc99, any, 0, 1);
        if (!flags.zf) {
            g[eax] = short_at(0x1dbc9f, g[esi] + 0x110);
            g[eax] = flags.right(g[eax], 5, 4, false);
            save(0x1dbca9, capacity, g[eax]);
            g[eax] = short_at(0x1dbcad, g[esi] + 0x112);
            g[eax] = flags.plus(g[eax], g[esi], 4);
            save(0x1dbcb6, poses, g[eax]);
        }
        flags.minus(read(0x1dbcba, g[ebx] + count), g[edx], 4);
        save(0x1dbcbd, current, g[edx]);
        if (!positive()) return false;
        save(0x1dbcc7, row_offset, g[edx]);
        return true;
    }
    Word index_byte(Word pc, Word at) {
        return Word(std::int32_t(std::bit_cast<std::int8_t>(std::uint8_t(read(pc, at, 1)))));
    }
    Word record(Word id, Word base) {
        const auto offset = flags.shift(id * 9, 4, 4);
        return flags.plus(offset, base, 4);
    }
    bool begin_row() {
        g[eax] = read(0x1dbcd0, g[ebx] + rows);
        g[esi] = read(0x1dbcd3, g[edi] + records);
        g[ecx] = g[edx] + g[eax];
        g[eax] = read(0x1dbcd9, g[ecx] + indices);
        g[eax] = index_byte(0x1dbcdc, g[eax]);
        g[eax] = record(g[eax], g[esi]);
        save(0x1dbce7, first, g[eax]);
        g[eax] = flags.logic(read(0x1dbceb, g[ecx] + index_count), 4);
        if (!positive()) return false;
        g[eax] = read(0x1dbcf6, g[ebx] + rows);
        g[esi] = read(0x1dbcf9, g[eax] + g[edx] + index_count);
        g[ecx] = flags.logic(0, 4);
        flags.logic(g[esi], 4);
        save(0x1dbd01, index, 0);
        return positive();
    }
    bool next_record() {
        g[edx] = arg(0x1dbf5a, component);
        g[eax] = read(0x1dbf5d, g[edx] + rows);
        {
            const Fields locals(s.memory, slot(index), row_offset + 4 - index);
            g[ecx] = f.field(0x1dbf60, locals, 0);
            g[edx] = f.field(0x1dbf64, locals, row_offset - index);
        }
        g[esi] = read(0x1dbf68, g[eax] + g[edx] + index_count);
        g[ecx] = flags.increment(g[ecx], 4, false);
        flags.minus(g[ecx], g[esi], 4);
        save(0x1dbf6f, index, g[ecx]);
        return flags.sf != flags.of;
    }
    bool next_row() {
        g[eax] = local(0x1dbf7c, current);
        g[ecx] = read(0x1dbf80, g[ebx] + count);
        g[eax] = flags.increment(g[eax], 4, false);
        g[edx] = flags.plus(g[edx], sizeof(BodyRow), 4);
        flags.minus(g[eax], g[ecx], 4);
        save(0x1dbf89, current, g[eax]);
        save(0x1dbf8d, row_offset, g[edx]);
        return flags.sf != flags.of;
    }
    // A fixed motion (type 6), a previously delivered node, or a node
    // already below the row root needs no new body transform.
    bool driving_motion() {
        g[esi] = read(0x1dbd10, g[eax] + g[edx] + indices);
        g[ebx] = index_byte(0x1dbd14, g[esi] + g[ecx]);
        g[esi] = read(0x1dbd18, g[edi] + records);
        g[ebx] = record(g[ebx], g[esi]);
        if (!flags.minus(read(0x1dbd23, g[ebx], 2), none, 2)) return false;
        g[ecx] = read(0x1dbd2d, g[eax] + g[edx] + body_field);
        g[ecx] = read(0x1dbd31, g[ecx] + 0x3c);
        g[edx] = read(0x1dbd34, g[ecx]);
        method(0x1dbd36, g[edx] + 0x18);
        if (!flags.minus(g[eax], 6, 4)) return false;
        g[eax] = short_at(0x1dbd42, g[ebx]);
        g[esi] = arg(0x1dbd45, mask);
        g[ecx] = flags.logic(g[eax] & 31, 4);
        g[edx] = flags.shift(1, g[ecx], 4);
        g[ecx] = flags.right(g[eax], 5, 4, true);
        if (flags.logic(read(0x1dbd59, g[esi] + g[ecx]*4) & g[edx], 4)) return false;
        g[ecx] = g[eax];
        if (!flags.minus(g[ecx], none, 4)) return true;
        g[edx] = local(0x1dbd69, first);
        g[edx] = short_at(0x1dbd6d, g[edx]);
        save(0x1dbd70, root, g[edx]);
        g[edx] = signed_word(g[edx]);
        while (flags.minus(g[ecx], g[edx], 4)) {
            g[esi] = read(0x1dbd7b, g[edi] + links);
            g[ecx] *= 3;
            g[ecx] = short_at(0x1dbd84, g[esi] + 4*g[ecx] + parent);
            if (!flags.minus(g[ecx], none, 4)) return true;
        }
        s.set(edx, read(0x1dbd90, slot(root), 2), 2);
        return !flags.minus(read(0x1dbd95, g[ebx], 2), g[edx], 2);
    }

    void motion_matrix() {
        g[edx] = read(0x1dbd9e, g[edi] + links);
        g[ecx] = g[eax] * 3;
        g[eax] = flags.product(g[eax], sizeof(Transform));
        g[edi] = short_at(0x1dbdaa, g[edx] + g[ecx]*4 + parent);
        g[ecx] = arg(0x1dbdaf, component);
        g[ecx] = read(0x1dbdb2, g[ecx] + 8);
        g[ecx] = flags.logic(g[ecx] & 0xffff, 4);
        g[edx] = g[ecx] * 3;
        g[ecx] = read(0x1dbdbe, array);
        g[ecx] = read(0x1dbdc4, g[ecx] + 0x44);
        g[ecx] = f.body(0x1dbdc7, g[ecx], g[edx]);
        g[edx] = short_at(0x1dbdcb, g[ecx] + matrices);
        g[edx] = flags.plus(g[edx], g[ecx], 4);
        g[ecx] = arg(0x1dbdd4, component);
        g[eax] = flags.plus(g[eax], g[edx], 4);
        g[esi] = g[eax];
        g[eax] = local(0x1dbddb, current);
        call(0x1dbddf, 0x1d8b90);
        x[0] = f.scalar(0x1dbde4, g[esi] + 0x30);
        x[0] = moves::add_ss(x[0], f.scalar(0x1dbde9, g[ebp] + height));
        g[ecx] = local(0x1dbdee, first);
        f.write_scalar(0x1dbdf2, g[esi] + 0x30, x[0]);
        s.set(eax, read(0x1dbdf7, g[ebx], 2), 2);
        flags.minus(g[eax], read(0x1dbdfa, g[ecx], 2), 2);
        if (!flags.zf) compose_shape();
    }
    void read_vector(Word pc, Word offset) {
        const Fields vector(s.memory, g[eax] + offset, 12);
        x[0] = _mm_set_ss(fp::f(f.field(pc, vector, 8)));
        x[1] = _mm_set_ss(fp::f(f.field(pc + 5, vector, 4)));
        x[2] = _mm_set_ss(fp::f(f.field(pc + 10, vector, 0)));
    }
    void write_vector(Word pc, Word offset, Word stride) {
        f.write_scalar(pc, slot(offset), x[2]);
        f.write_scalar(pc + stride, slot(offset + 4), x[1]);
        f.write_scalar(pc + stride*2, slot(offset + 8), x[0]);
    }
    // Transform returned by the shape's +34 method has four padded
    // vectors. Repack these into the game's 52-byte transform in order,
    // retaining per-vector reloads in case the source aliases the result.
    void compose_shape() {
        g[edx] = arg(0x1dbe03, component);
        g[eax] = read(0x1dbe06, g[edx] + rows);
        g[ecx] = local(0x1dbe09, row_offset);
        g[edx] = read(0x1dbe0d, g[ecx] + g[eax] + body_field);
        g[ecx] = read(0x1dbe11, g[edx] + 12);
        g[eax] = read(0x1dbe14, g[ecx]);
        g[edx] = slot(0x90);
        f.push(0x1dbe1d, g[edx]);
        g[edx] = local(0x1dbe1e, index + 4);
        f.push(0x1dbe22, g[edx]);
        method(0x1dbe23, g[eax] + 0x34);
        x[0] = f.scalar(0x1dbe26, one);
        g[eax] = flags.plus(g[eax], 16, 4);
        f.write_scalar(0x1dbe31, slot(0x5c), x[0]);
        read_vector(0x1dbe37, 0);
        write_vector(0x1dbe45, 0x60, 6);
        read_vector(0x1dbe57, 16);
        write_vector(0x1dbe66, 0x6c, 6);
        read_vector(0x1dbe78, 32);
        write_vector(0x1dbe87, 0x78, 6);
        read_vector(0x1dbe9c, 48);
        f.push(0x1dbeab, g[esi]);
        g[edx] = slot(0x60);
        g[ecx] = g[esi];
        write_vector(0x1dbeb2, 0x88, 9);
        call(0x1dbecd, 0x145560);
    }
    void mark_delivered() {
        g[ecx] = short_at(0x1dbed2, g[ebx]);
        g[edx] = arg(0x1dbed5, mask);
        g[eax] = flags.right(g[ecx], 5, 4, true);
        g[esi] = read(0x1dbedd, g[edx] + 4*g[eax]);
        g[eax] = g[edx] + 4*g[eax];
        g[ecx] = flags.logic(g[ecx] & 31, 4);
        g[edx] = flags.shift(1, g[ecx], 4);
        save(0x1dbeed, any, 1, 1);
        g[esi] = flags.logic(g[esi] | g[edx], 4);
        f.store(0x1dbef4, g[eax], g[esi]);

        g[ecx] = short_at(0x1dbef6, g[ebx]);
        g[eax] = g[ecx];
        g[ecx] = flags.logic(g[ecx] & 31, 4);
        g[eax] = flags.right(g[eax], 5, 4, true);
        g[edx] = flags.shift(1, g[ecx], 4);
        g[ecx] = local(0x1dbf08, delivered + 4*g[eax]);
        g[eax] = slot(delivered + 4*g[eax]);
        g[ecx] = flags.logic(g[ecx] | g[edx], 4);
        flags.minus(g[edi], none, 4);
        f.store(0x1dbf15, g[eax], g[ecx]);

        while (!flags.zf) {
            g[ecx] = local(0x1dbf20, physics);
            g[edx] = read(0x1dbf24, g[ecx] + links);
            g[eax] = g[edi] * 3;
            g[edx] += g[eax] * 4;
            g[ecx] = flags.logic(g[edi] & 31, 4);
            g[eax] = flags.right(g[edi], 5, 4, true);
            g[esi] = flags.shift(1, g[ecx], 4);
            g[ecx] = local(0x1dbf41, delivered + 4*g[eax]);
            g[eax] = slot(delivered + 4*g[eax]);
            g[ecx] = flags.logic(g[ecx] | g[esi], 4);
            f.store(0x1dbf4b, g[eax], g[ecx]);
            g[edi] = short_at(0x1dbf4d, g[edx] + parent);
            flags.minus(g[edi], none, 4);
        }
        g[edi] = local(0x1dbf56, physics);
    }
    void propagate() {
        s.set(eax, read(0x1dbf97, slot(any), 1), 1);
        if (!flags.logic(g[eax] & 255, 1)) return;
        g[eax] = local(0x1dbf9f, render);
        g[ecx] = flags.logic(read(0x1dbfa3, g[eax] + 0x48), 4);
        if (!positive()) return;
        {
            const Fields pose(s.memory, slot(capacity), 12);
            g[ecx] = f.field(0x1dbfaa, pose, 0);
            g[edx] = f.field(0x1dbfae, pose, 8);
        }
        f.push(0x1dbfb2, g[ecx]);
        g[ecx] = arg(0x1dbfb3, mask);
        f.push(0x1dbfb6, g[edx]);
        g[eax] = slot(delivered + 8);
        f.push(0x1dbfbb, g[eax]);
        f.push(0x1dbfbc, g[ecx]);
        f.push(0x1dbfbd, 0);
        g[ecx] = g[ebx];
        call(0x1dbfc1, 0x1dbfd0);
    }
    Word deliver() {
        f.push(0x1dbbd0, g[ebp]);
        g[ebp] = g[esp];
        g[esp] = flags.logic(g[esp] & 0xfffffff0, 4);
        g[esp] = flags.minus(g[esp], 0x184, 4);
        f.push(0x1dbbdc, g[ebx]);
        g[ebx] = arg(0x1dbbdd, component);
        g[eax] = read(0x1dbbe0, g[ebx] + 4);
        g[eax] = flags.right(g[eax], 9, 4, false);
        flags.logic(g[eax] & 1, 1);
        f.push(0x1dbbe8, g[esi]);
        f.push(0x1dbbe9, g[edi]);
        if (flags.zf && begin_rows()) {
            do {
                if (!begin_row()) continue;
                do {
                    if (!driving_motion()) continue;
                    motion_matrix();
                    mark_delivered();
                } while (next_record());
                g[ebx] = arg(0x1dbf79, component);
            } while (next_row());
            propagate();
        }
        {
            const Fields saved(s.memory, g[esp], 12);
            g[edi] = f.pop(0x1dbfc6, saved);
            g[esi] = f.pop(0x1dbfc7, saved);
            g[ebx] = f.pop(0x1dbfc8, saved);
        }
        g[esp] = g[ebp];
        return leave(0x1dbfcb, 12, ebp);
    }

    // The recursive child stores a pointer to its link before descending.
    // Sibling fields are live, so each is loaded after its child returns.
    static constexpr Word source = 0x10, parent_slot = 0x14, bit = 0x18, word = 0x1c;
    static constexpr Word link = 0x20, tree = 0x24, inverse = 0x28, relative = 0x5c;
    static constexpr Word node = 0x94, node_mask = 0x98, hierarchy = 0x9c, orientations = 0xa0, words = 0xa4;
    bool find_parent() {
        g[esp] = flags.minus(g[esp], 0x80, 4);
        g[edx] = read(0x1dbfd6, array);
        f.push(0x1dbfdc, g[ebx]);
        f.push(0x1dbfdd, g[ebp]);
        g[ebp] = g[ecx];
        g[eax] = arg(0x1dbfe0, 8);
        g[ecx] = read(0x1dbfe3, g[edx] + 0x44);
        g[eax] = Base::object_offset(g[eax]);
        g[eax] = f.body(0x1dbfee, g[ecx], g[eax]);
        g[ecx] = read(0x1dbff2, g[eax]);
        g[eax] = read(0x1dbff4, tags);
        g[ecx] = tag_offset(g[ecx]);
        g[ecx] = tag(0x1dc002, g[eax], g[ecx]);
        g[ecx] = read(0x1dc006, g[ecx] + 0x38);
        g[ecx] = tag_offset(g[ecx]);
        g[ecx] = tag(0x1dc012, g[eax], g[ecx]);
        f.push(0x1dc016, g[esi]);
        {
            const Fields definition(s.memory, g[ecx], 0x28);
            g[esi] = f.field(0x1dc017, definition, 0x24);
            g[ecx] = f.field(0x1dc01a, definition, 4);
        }
        g[esi] = tag_offset(g[esi]);
        f.push(0x1dc026, g[edi]);
        g[edi] = tag(0x1dc027, g[eax], g[esi]);
        g[esi] = local(0x1dc02b, node);
        save(0x1dc032, tree, g[edi]);
        g[edi] = read(0x1dc036, g[edi] + links);
        g[ebx] = g[esi] * 3;
        g[edi] += g[ebx] * 4;
        g[ebx] = flags.logic(0, 4);
        s.set(ebx, read(0x1dc044, g[edi] + parent, 2), 2);
        g[ecx] = tag_offset(g[ecx]);
        flags.minus(g[ebx], none, 2);
        g[eax] = tag(0x1dc055, g[eax], g[ecx]);
        save(0x1dc059, link, g[edi]);
        save(0x1dc05d, source, g[eax]);
        save(0x1dc061, parent_slot, g[ebx]);
        return !flags.zf;
    }
    bool has_matrix() {
        g[ecx] = flags.logic(g[esi] & 31, 4);
        g[edi] = flags.shift(1, g[ecx], 4);
        g[ecx] = local(0x1dc077, node_mask);
        g[eax] = flags.right(g[esi], 5, 4, true);
        g[eax] = flags.shift(g[eax], 2, 4);
        flags.logic(read(0x1dc086, g[eax] + g[ecx]) & g[edi], 4);
        save(0x1dc089, bit, g[edi]);
        save(0x1dc08d, word, g[eax]);
        return !flags.zf;
    }
    bool is_ancestor() {
        g[ecx] = local(0x1dc109, hierarchy);
        return flags.logic(read(0x1dc110, g[eax] + g[ecx]) & g[edi], 4);
    }
    // A directly delivered node derives its local pose from the inverse
    // of its parent and the live world matrix.
    void local_pose() {
        g[eax] = flags.logic(local(0x1dc093, orientations), 4);
        if (!g[eax]) return;
        g[ecx] = read(0x1dc0a2, g[edx] + 0x44);
        g[eax] = arg(0x1dc0a5, 8);
        g[edx] = signed_word(g[ebx]);
        g[eax] = flags.logic(g[eax] & 0xffff, 4);
        g[edx] = flags.product(g[edx], sizeof(Transform));
        g[eax] *= 3;
        g[eax] = f.body(0x1dc0b6, g[ecx], g[eax]);
        {
            const Fields offset(s.memory, g[eax] + matrices, 2);
            g[edi] = signed_word(f.template field<2>(0x1dc0ba, offset, 0));
            g[ecx] = signed_word(f.template field<2>(0x1dc0c1, offset, 0));
        }
        g[edx] = flags.plus(g[edx], g[eax], 4);
        g[edi] = flags.plus(g[edi], g[eax], 4);
        g[ecx] = flags.plus(g[ecx], g[edx], 4);
        g[eax] = slot(inverse);
        call(0x1dc0d2, 0x144090);
        g[edx] = signed_word(g[esi]);
        g[edx] = flags.product(g[edx], sizeof(Transform));
        g[eax] = slot(relative);
        f.push(0x1dc0e1, g[eax]);
        g[edx] = flags.plus(g[edx], g[edi], 4);
        g[ecx] = slot(inverse + 4);
        call(0x1dc0e8, 0x145560);
        g[ecx] = local(0x1dc0ed, orientations);
        g[eax] = flags.shift(g[esi], 5, 4);
        g[eax] = flags.plus(g[eax], g[ecx], 4);
        g[esi] = slot(relative);
        call(0x1dc0ff, 0x144e60);
    }
    void copy_pose() {
        x[0] = f.scalar(0x1dc1c9, one);
        g[esi] = flags.shift(g[esi], 5, 4);
        g[esi] = flags.plus(g[esi], g[eax], 4);
        g[eax] = local(0x1dc1d6, source);
        g[edx] = read(0x1dc1da, g[eax]);
        g[ecx] = g[esi];
        f.store(0x1dc1de, g[ecx], g[edx]);
        g[edx] = read(0x1dc1e0, g[eax] + 4);
        f.store(0x1dc1e3, g[ecx] + 4, g[edx]);
        g[edx] = read(0x1dc1e6, g[eax] + 8);
        f.store(0x1dc1e9, g[ecx] + 8, g[edx]);
        g[eax] = read(0x1dc1ec, g[eax] + 12);
        f.store(0x1dc1ef, g[ecx] + 12, g[eax]);
        g[edx] = read(0x1dc1f2, g[edi]);
        g[ecx] = g[esi] + 16;
        f.store(0x1dc1f7, g[ecx], g[edx]);
        g[eax] = read(0x1dc1f9, g[edi] + 4);
        f.store(0x1dc1fc, g[ecx] + 4, g[eax]);
        g[edx] = read(0x1dc1ff, g[edi] + 8);
        f.store(0x1dc202, g[ecx] + 8, g[edx]);
        f.write_scalar(0x1dc205, g[esi] + 28, x[0]);
    }
    // An undelivered ancestor takes its local orientation from the
    // render model. Compose it with the already propagated parent.
    void bind_pose() {
        g[eax] = local(0x1dc119, source);
        g[ecx] = read(0x1dc11d, g[eax] + 0x4c);
        g[eax] = arg(0x1dc120, 8);
        g[edx] = read(0x1dc123, g[edx] + 0x44);
        g[edi] = g[esi] * 3;
        g[eax] = flags.logic(g[eax] & 0xffff, 4);
        g[edi] = flags.shift(g[edi], 5, 4);
        g[edi] = flags.plus(g[edi], g[ecx], 4);
        g[ecx] = g[eax] * 3;
        g[eax] = f.body(0x1dc136, g[edx], g[ecx]);
        {
            const Fields offset(s.memory, g[eax] + matrices, 2);
            g[ecx] = signed_word(f.template field<2>(0x1dc13a, offset, 0));
            g[ebx] = signed_word(f.template field<2>(0x1dc141, offset, 0));
        }
        g[edx] = signed_word(g[esi]);
        g[edx] = flags.product(g[edx], sizeof(Transform));
        g[ecx] = flags.plus(g[ecx], g[eax], 4);
        g[edx] = flags.plus(g[edx], g[ecx], 4);
        g[ecx] = g[edi] + 0x18;
        g[ebx] = flags.plus(g[ebx], g[eax], 4);
        g[eax] = g[edx] + 4;
        save(0x1dc15a, source, g[ecx]);
        call(0x1dc15e, 0x144910);
        x[0] = _mm_setzero_ps();
        for (Word i = 0; i != 3; ++i) f.write_scalar(0x1dc166 + i*5, g[edx] + 0x28 + i*4, x[0]);
        x[0] = f.scalar(0x1dc175, one);
        f.write_scalar(0x1dc17d, g[edx], x[0]);
        g[edi] = flags.plus(g[edi], 12, 4);
        g[eax] = g[edi];
        g[ecx] = read(0x1dc186, g[eax]);
        f.store(0x1dc188, g[edx] + 0x28, g[ecx]);
        g[ecx] = read(0x1dc18b, g[eax] + 4);
        f.store(0x1dc18e, g[edx] + 0x2c, g[ecx]);
        g[ecx] = short_at(0x1dc191, slot(parent_slot));
        g[eax] = read(0x1dc196, g[eax] + 8);
        g[ecx] = flags.product(g[ecx], sizeof(Transform));
        f.push(0x1dc19c, g[edx]);
        g[ecx] = flags.plus(g[ecx], g[ebx], 4);
        f.store(0x1dc19f, g[edx] + 0x30, g[eax]);
        call(0x1dc1a2, 0x145560);
        {
            const Fields locals(s.memory, slot(word), node_mask + 4 - word);
            g[eax] = f.field(0x1dc1a7, locals, 0);
            g[ecx] = f.field(0x1dc1ab, locals, node_mask - word);
        }
        g[ebx] = read(0x1dc1b2, g[eax] + g[ecx]);
        g[edx] = local(0x1dc1b5, bit);
        g[ebx] = flags.logic(g[ebx] | g[edx], 4);
        f.store(0x1dc1bb, g[eax] + g[ecx], g[ebx]);
        g[eax] = flags.logic(local(0x1dc1be, orientations), 4);
        if (g[eax]) copy_pose();
    }
    void children() {
        g[eax] = local(0x1dc20a, link);
        g[eax] = short_at(0x1dc20e, g[eax] + offsetof(Link, child));
        if (!flags.minus(g[eax], none, 4)) return;
        {
            const Fields args(s.memory, slot(hierarchy), 12);
            g[edi] = f.field(0x1dc217, args, words - hierarchy);
            g[ebx] = f.field(0x1dc21e, args, 0);
        }
        do {
            g[edx] = local(0x1dc230, tree);
            g[edx] = read(0x1dc234, g[edx] + links);
            g[ecx] = g[eax] * 3;
            g[esi] = g[edx] + g[ecx]*4;
            {
                const Fields args(s.memory, slot(node_mask), 12);
                g[ecx] = f.field(0x1dc240, args, orientations - node_mask);
                g[edx] = f.field(0x1dc247, args, 0);
            }
            f.push(0x1dc24e, g[edi]);
            f.push(0x1dc24f, g[ecx]);
            f.push(0x1dc250, g[ebx]);
            f.push(0x1dc251, g[edx]);
            f.push(0x1dc252, g[eax]);
            g[ecx] = g[ebp];
            call(0x1dc255, 0x1dbfd0);
            g[eax] = short_at(0x1dc25a, g[esi] + offsetof(Link, sibling));
        } while (flags.minus(g[eax], none, 4));
    }
    Word visit() {
        if (find_parent()) {
            if (has_matrix()) local_pose();
            else if (is_ancestor()) bind_pose();
        }
        children();
        const Fields saved(s.memory, g[esp], 16);
        g[edi] = f.pop(0x1dc263, saved);
        g[esi] = f.pop(0x1dc264, saved);
        g[ebp] = f.pop(0x1dc265, saved);
        g[ebx] = f.pop(0x1dc266, saved);
        g[esp] = flags.plus(g[esp], 0x80, 4);
        return leave(0x1dc26d, 20);
    }
    Word run() {
        static_assert(Entry == 0x1dbbd0 || Entry == 0x1dbfd0);
        if constexpr (Entry == 0x1dbbd0) return deliver();
        return visit();
    }
};
} // namespace halo2::native_update_common::actions
