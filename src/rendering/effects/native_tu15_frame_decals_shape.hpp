#pragma once

#include "rendering/effects/native_tu15_frame_decals_boundary.hpp"

namespace halo2::native_frame_decals {

// 185C00. TU1.5 asks for the type separately at each decision. Virtual
// methods can return a different answer or install another vtable between
// queries. Preserve the stack transform for recursive wrapper/collection
// calls, the running bounds, and the final scalar return in XMM0.
template<class State> void Frame<State>::traverse() {
    auto &[result, self, table, record, stack, frame, shape, key] = gp;
    auto &x = s.xmm;
    push(0x185c00, frame);
    frame = stack;
    stack = flags.minus(flags.logic(stack & ~15u, 4), 0x1b4, 4);
    result = read(0x185c0c, frame + 16);
    x[0] = scalar(0x185c0f, frame + 12);
    store(0x185c14, stack + 12, bits(x[0]));
    x[0] = vector(0x185c1a, result);
    publish(0x185c1d, stack + 52, x[0]);
    x[0] = vector(0x185c22, result + 16);
    push(0x185c26, record);
    publish(0x185c27, stack + 72, x[0]);
    x[0] = vector(0x185c2c, result + 32);
    push(0x185c30, shape);
    shape = read(0x185c31, frame + 8);
    publish(0x185c34, stack + 92, x[0]);
    x[0] = vector(0x185c39, result + 48);
    result = read(0x185c3d, shape);
    push(0x185c3f, key);
    self = shape;
    publish(0x185c42, stack + 112, x[0]);

    const auto done = [&](Word site) {
        x[0] = scalar(site, stack + 24);
        key = pop(site + 6);
        shape = pop(site + 7);
        record = pop(site + 8);
        stack = frame;
        frame = pop(site + 11);
        finish(site + 12, 20);
    };
    const auto type_query = [&](Word site, Word &methods) {
        methods = read(site, shape);
        self = shape;
        call(site + 4, site + 7, read(site + 4, methods + 20));
    };
    const auto child_result = [&](Word site, Word &field) {
        store(site, stack + 20, bits(x[0]));
        field = read(site + 6, stack + 20);
        store(site + 10, stack + 24, field);
        done(site + 14);
    };

    // Z + (Y + X) squared distance. TU1.5 stores the complete intermediate
    // vector, overwrites its low lane with the square root and reloads the
    // vector before the final scalar spill. All three accesses are visible.
    const auto squared_length = [&](unsigned y, unsigned z, bool capsule = false) {
        x[0] = _mm_mul_ps(x[0], x[0]);
        x[y] = add(_mm_shuffle_ps(x[0], x[0], 85), x[0]);
        x[z] = _mm_shuffle_ps(x[0], x[0], 170);
        if (capsule) x[1] = scalar(0x1861a7, shape + 12);
        x[0] = add(x[z], x[y]);
    };
    const auto spill_length = [&](Word site, Word &destination, Word offset) {
        publish(site, stack + 32, x[0]);
        x[0] = _mm_move_ss(x[0], _mm_sqrt_ss(x[0]));
        store(site + 9, stack + 32, bits(x[0]));
        x[0] = vector(site + 15, stack + 32);
        destination = stack + offset;
        store(site + 24, destination, bits(x[0]));
    };

    call(0x185c47, 0x185c4a, read(0x185c47, result + 20));
    if (equal(result, 21)) {
        self = shape + 16;
        push(0x185c52, self);
        table = stack + 68;
        push(0x185c57, table);
        self = stack + 136;
        call(0x185c5f, 0x185c64);
        result = read(0x185c64, frame + 24);
        self = read(0x185c67, frame + 20);
        shape = read(0x185c6a, shape + 12);
        push(0x185c6d, result);
        result = read(0x185c6e, frame + 12);
        push(0x185c71, self);
        table = stack + 136;
        push(0x185c79, table);
        push(0x185c7a, result);
        push(0x185c7b, shape);
        call(0x185c7c, 0x185c81);
        return child_result(0x185c81, self);
    }
    type_query(0x185c9e, table);
    if (equal(result, 9)) {
        self = read(0x185cae, shape + 12);
        result = flags.logic(0, 4);
        test(self);
        if (!greater()) return done(0x186499);
        self = read(0x185cbb, frame + 24);
        key = read(0x185cbe, frame + 20);
        x[2] = scalar(0x185cc1, 0x46a11c);
        table = shape + 16;
        do {
            x[0] = vector(0x185cd0, table);
            squared_length(1, 3);
            spill_length(0x185cef, record, 20);
            x[0] = scalar(0x185d0b, table + 12);
            x[0] = add(x[0], scalar(0x185d10, stack + 20));
            if (above(x[0], scalar(0x185d16, stack + 24)))
                store(0x185d1d, stack + 24, bits(x[0]));
            x[1] = scalar(0x185d23, key);
            x[0] = mul(x[0], x[2]);
            const bool replace = above(x[1], x[0]);
            x[1] = x[0];
            if (!replace) x[1] = scalar(0x185d33, key);
            store(0x185d37, key, bits(x[1]));
            x[1] = scalar(0x185d3b, self);
            if (above(x[1], x[0])) x[0] = x[1];
            store(0x185d47, self, bits(x[0]));
            record = read(0x185d4b, shape + 12);
            result = flags.increment(result, 4, false);
            table = flags.plus(table, 16, 4);
            flags.minus(result, record, 4);
        } while (less());
        return done(0x185d5a);
    }
    type_query(0x185d69, result);
    bool collection = equal(result, 2);
    if (!collection) {
        flags.minus(result, 9, 4);
        if (greater()) {
            flags.minus(result, 11, 4);
            collection = !greater();
        }
    }
    if (collection) {
        table = read(0x185d7f, shape);
        self = shape;
        call(0x185d83, 0x185d86, read(0x185d83, table + 44));
        key = result;
        if (equal(key, none)) return done(0x186499);
        record = read(0x185d91, frame + 24);
        do {
            result = read(0x185d94, shape);
            self = stack + 192;
            push(0x185d9d, self);
            push(0x185d9e, key);
            self = shape;
            call(0x185da1, 0x185da4, read(0x185da1, result + 52));
            table = read(0x185da4, frame + 20);
            push(0x185da7, record);
            push(0x185da8, table);
            table = read(0x185da9, stack + 32);
            self = stack + 72;
            push(0x185db1, self);
            push(0x185db2, table);
            push(0x185db3, result);
            call(0x185db4, 0x185db9);
            table = read(0x185db9, shape);
            store(0x185dbb, stack + 20, bits(x[0]));
            result = read(0x185dc1, stack + 20);
            push(0x185dc5, key);
            self = shape;
            store(0x185dc8, stack + 28, result);
            call(0x185dcc, 0x185dcf, read(0x185dcc, table + 48));
            key = result;
        } while (!equal(key, none));
        return done(0x185dd6);
    }
    for (Word index = 0; index < 2; ++index) {
        const Word site = 0x185de5 + index * 67;
        type_query(site, result);
        if (equal(result, index ? 17 : 19)) {
            self = read(site + 12, frame + 24);
            table = read(site + 15, frame + 20);
            shape = read(site + 18, shape + 12);
            push(site + 21, self);
            self = read(site + 22, frame + 12);
            push(site + 25, table);
            result = stack + 72;
            push(site + 30, result);
            push(site + 31, self);
            push(site + 32, shape);
            call(site + 33, site + 38);
            return child_result(site + 38, table);
        }
    }
    type_query(0x185e6b, result);
    if (equal(result, 20)) {
        self = read(0x185e77, frame + 24);
        table = read(0x185e7a, frame + 20);
        push(0x185e7d, self);
        self = read(0x185e7e, frame + 12);
        push(0x185e81, table);
        table = read(0x185e82, shape + 12);
        result = stack + 72;
        push(0x185e89, result);
        push(0x185e8a, self);
        push(0x185e8b, table);
        call(0x185e8c, 0x185e91);
        return child_result(0x185e91, result);
    }
    type_query(0x185eae, table);
    if (equal(result, 23)) {
        result = read(0x185eba, frame + 24);
        self = read(0x185ebd, frame + 20);
        shape = read(0x185ec0, shape + 48);
        push(0x185ec3, result);
        result = read(0x185ec4, frame + 12);
        push(0x185ec7, self);
        table = stack + 72;
        push(0x185ecc, table);
        push(0x185ecd, result);
        push(0x185ece, shape);
        call(0x185ecf, 0x185ed4);
        return child_result(0x185ed4, self);
    }

    type_query(0x185ef1, table);
    result = flags.minus(result, 4, 4);
    result = byte(0x185efb, 0x1864c4 + result);
    const Word handler = read(0x185f02, 0x1864a8 + result * 4);

    // Re-read on each non-winning min comparison and preserve the
    // register copy before the read. This matters if the read faults.
    const auto minimum = [&](Word site, __m128 &previous, __m128 candidate) {
        const bool replace = above(previous, candidate);
        previous = candidate;
        if (!replace) previous = scalar(site, result);
    };
    const auto range = [&] {
        result = read(0x186073, frame + 20);
        x[1] = scalar(0x186076, result);
        minimum(0x186082, x[1], x[0]);
        store(0x186086, result, bits(x[1]));
        result = read(0x18608a, frame + 24);
        x[1] = scalar(0x18608d, result);
        if (above(x[1], x[0])) {
            x[0] = x[1];
            store(0x18609d, result, bits(x[0]));
            done(0x1860a1);
        } else {
            store(0x185f8f, result, bits(x[0]));
            done(0x185f93);
        }
    };
    const auto shortest_axis = [&](bool translated) {
        const Word start = translated ? 0x18626b : 0x186129;
        x[0] = scalar(start, shape + 20);
        const bool use_z = above(x[0], scalar(start + 5, shape + 24));
        if (translated) x[1] = vector(0x186274, shape + 32);
        const Word branch = translated ? 0x18627a : 0x186134;
        x[0] = use_z ? scalar(branch, shape + 24) : scalar(branch + 7, shape + 20);
        auto &width = x[translated ? 2 : 1];
        width = scalar(branch + 12, shape + 16);
        if (above(width, x[0])) {
            x[0] = scalar(branch + 22, shape + 20);
            x[0] = above(x[0], scalar(branch + 27, shape + 24)) ?
                scalar(branch + 33, shape + 24) : scalar(branch + 40, shape + 20);
        } else x[0] = scalar(branch + 47, shape + 16);
    };
    const auto update_range = [&](Word site, __m128 &candidate) {
        x[0] = scalar(site, result);
        minimum(site + 12, x[0], candidate);
        store(site + 16, result, bits(x[0]));
        result = read(site + 20, frame + 24);
        x[0] = scalar(site + 23, result);
        if (above(x[0], candidate)) candidate = x[0];
        store(site + 35, result, bits(candidate));
        done(site + 39);
    };

    switch (handler) {
    case 0x185f09: // Sphere
        x[0] = vector(0x185f09, stack + 112);
        result = read(0x185f0e, frame + 20);
        squared_length(1, 2);
        spill_length(0x185f2d, self, 20);
        x[0] = scalar(0x185f49, shape + 12);
        x[0] = add(x[0], scalar(0x185f4e, stack + 20));
        store(0x185f54, stack + 24, bits(x[0]));
        x[0] = scalar(0x185f5a, result);
        x[0] = above(x[0], scalar(0x185f5e, shape + 12)) ?
            scalar(0x185f64, shape + 12) : scalar(0x185f6b, result);
        store(0x185f6f, result, bits(x[0]));
        result = read(0x185f73, frame + 24);
        x[0] = scalar(0x185f76, shape + 12);
        x[0] = mul(x[0], scalar(0x185f7b, 0x46a11c));
        x[1] = scalar(0x185f83, result);
        if (above(x[1], x[0])) x[0] = x[1];
        store(0x185f8f, result, bits(x[0]));
        return done(0x185f93);
    case 0x185fa2: // Vertex array
        x[0] = _mm_setzero_ps();
        table = read(0x185fa5, shape);
        self = shape;
        store(0x185fa9, stack + 20, 0);
        key = flags.logic(0, 4);
        call(0x185fb1, 0x185fb4, read(0x185fb1, table + 60));
        test(result);
        if (greater()) {
            record = shape + 16;
            do {
                x[0] = vector(0x185fc0, record);
                squared_length(1, 2);
                x[1] = scalar(0x185fdf, stack + 20);
                spill_length(0x185fe5, result, 28);
                x[0] = scalar(0x186001, stack + 28);
                if (!above(x[1], x[0])) store(0x18600c, stack + 20, bits(x[0]));
                table = read(0x186012, shape);
                self = shape;
                key = flags.increment(key, 4, false);
                record = flags.plus(record, 16, 4);
                call(0x18601a, 0x18601d, read(0x18601a, table + 60));
                flags.minus(key, result, 4);
            } while (less());
        }
        x[0] = vector(0x186021, stack + 112);
        squared_length(1, 2);
        spill_length(0x186042, result, 28);
        x[0] = scalar(0x18605e, stack + 28);
        x[0] = add(x[0], scalar(0x186064, stack + 20));
        store(0x18606a, stack + 24, bits(x[0]));
        x[0] = _mm_setzero_ps();
        return range();
    case 0x1860b0: // Box
        x[0] = vector(0x1860b0, shape + 16);
        squared_length(1, 2);
        spill_length(0x1860d0, self, 20);
        x[0] = vector(0x1860ec, stack + 112);
        squared_length(1, 2);
        spill_length(0x18610d, table, 28);
        shortest_axis(false);
        x[1] = scalar(0x186168, stack + 28);
        x[1] = add(x[1], scalar(0x18616e, stack + 20));
        x[0] = mul(x[0], scalar(0x186174, 0x46a11c));
        store(0x18617c, stack + 24, bits(x[1]));
        return range();
    case 0x186187: // Capsule
        x[2] = vector(0x186187, shape + 32);
        x[0] = vector(0x18618b, shape + 16);
        x[0] = _mm_sub_ps(x[0], x[2]);
        squared_length(2, 3, true);
        spill_length(0x1861b3, result, 28);
        x[0] = vector(0x1861cf, stack + 112);
        result = read(0x1861d4, frame + 20);
        squared_length(2, 3);
        spill_length(0x1861f3, self, 20);
        x[0] = scalar(0x18620f, stack + 28);
        x[0] = mul(x[0], scalar(0x186215, 0x46a0cc));
        x[0] = add(x[0], scalar(0x18621d, stack + 20));
        x[0] = add(x[0], x[1]);
        x[1] = mul(x[1], scalar(0x186227, 0x46a11c));
        store(0x18622f, stack + 24, bits(x[0]));
        return update_range(0x186235, x[1]);
    case 0x18626b: // Offset box
        shortest_axis(true);
        x[0] = mul(x[0], scalar(0x1862ae, 0x46a11c));
        x[2] = x[0];
        x[0] = vector(0x1862b9, shape + 16);
        squared_length(3, 4);
        spill_length(0x1862d9, table, 20);
        x[0] = vector(0x1862f5, stack + 112);
        x[1] = add_packed(x[1], x[0]);
        x[0] = x[1];
        squared_length(1, 3);
        spill_length(0x18631c, result, 28);
        x[0] = scalar(0x186338, stack + 28);
        x[0] = add(x[0], scalar(0x18633e, stack + 20));
        result = read(0x186344, frame + 20);
        store(0x186347, stack + 24, bits(x[0]));
        return update_range(0x18634d, x[2]);
    case 0x186383: // AABB from the shape's own method
        x[1] = scalar(0x186383, 0x46a0d0);
        table = read(0x18638b, shape);
        result = stack + 32;
        push(0x186391, result);
        x[0] = _mm_setzero_ps();
        push(0x186395, 0);
        self = stack + 136;
        push(0x18639e, self);
        for (Word i = 0; i < 3; ++i) publish(0x18639f + 8 * i, stack + 140 + 16 * i, x[0]);
        self = shape;
        for (Word i = 0; i < 3; ++i) store(0x1863b9 + 9 * i, stack + 140 + 20 * i, bits(x[1]));
        publish(0x1863d4, stack + 188, x[0]);
        call(0x1863dc, 0x1863df, read(0x1863dc, table + 24));
        x[0] = vector(0x1863df, stack + 32);
        x[1] = vector(0x1863e4, stack + 48);
        x[1] = _mm_sub_ps(x[1], x[0]);
        publish(0x1863ec, stack + 32, x[1]);
        x[0] = scalar(0x1863f1, stack + 36);
        x[1] = scalar(0x1863f7, stack + 40);
        x[2] = above(x[0], x[1]) ? x[0] : x[1];
        x[3] = scalar(0x186408, stack + 32);
        if (above(x[3], x[2])) x[1] = x[3];
        else if (above(x[0], x[1])) x[1] = x[0];
        result = read(0x186420, frame + 20);
        x[0] = scalar(0x186423, result);
        minimum(0x18642f, x[0], x[1]);
        store(0x186433, result, bits(x[0]));
        result = read(0x186437, frame + 24);
        x[0] = scalar(0x18643a, result);
        if (!above(x[0], x[1])) x[0] = x[1];
        store(0x186448, result, bits(x[0]));
        x[0] = vector(0x18644c, stack + 112);
        squared_length(2, 3);
        spill_length(0x18646d, table, 28);
        x[0] = scalar(0x186489, stack + 28);
        x[0] = add(x[0], x[1]);
        store(0x186493, stack + 24, bits(x[0]));
        return done(0x186499);
    default:
        // Keep the generated selector's distinct unknown-target exceptions
        // and the required tail service for a null jump-table destination.
        return this->child(s, 0x185f02, handler);
    }
}
} // namespace halo2::native_frame_decals
