#pragma once
#include "physics/runtime/native_tu15_frame_geometry_read.hpp"

#include "physics/runtime/native_tu15_backwash_live.hpp"

namespace halo2::native_frame_callbacks {
struct LiveObjectFrame : LiveSupportFrame {
    // 111CD0. The manager is at a signed, object-relative offset.
    void animation_name() {
        auto& [value, manager, graph, saved, stack, frame, i, j] = gp;
        manager = read(0x111cd0, objects);
        graph = read(0x111cd6, manager + 68);
        value = index(value) * 3;
        value = read(0x111ce1, graph + 8 + value * 4);
        manager = signed_half(half(0x111ce5, value + 298));
        graph = read(0x111cec, manager + value + 104);
        manager = plus(manager, value);
        value = flags.logic(none, 4);
        if (!equal(graph, value) && !equal(read(0x111cf9, manager), value) &&
            !equal(half(0x111cfd, manager + 6), Half(value), 2))
            value = read(0x111d03, manager + 124);
        finish(0x111d06);
    }

    // 111E00. Return zero for a missing playhead or key frame. Otherwise
    // compare the requested key frame to the playhead after FISTP rounding.
    void animation_phase() {
        auto& [value, graph, row, saved, stack, frame, manager, j] = gp;
        push(0x111e00, graph);
        graph = read(0x111e01, objects);
        row = read(0x111e07, graph + 68);
        value = index(value) * 3;
        value = read(0x111e12, row + 8 + value * 4);
        push(0x111e16, manager);
        manager = signed_half(half(0x111e17, value + 298));
        graph = read(0x111e1e, manager + value + 104);
        manager = plus(manager, value);
        value = flags.logic(0, 4);
        if (!equal(graph, none)) {
            graph = read(0x111e2f, manager);
            if (!equal(graph, none) && !equal(half(0x111e3a, manager + 6), none, 2)) {
                value = read(0x111e45, definitions);
                row = read(0x111e4a, manager + 4);
                graph = tag(graph);
                graph = read(0x111e56, value + graph + 8);
                push(0x111e5a, row);
                row = graph;
                call(0x111e5d);
                graph = value;
                set_byte(0, byte(0x111e64, sp + 12));
                call(test(Byte(value), 1) ? 0x111e6c : 0x111e73);
                value = signed_half(value);
                if (equal(value, none)) {
                    value = flags.logic(0, 4);
                    manager = pop(0x111e82);
                    graph = pop(0x111e83);
                    finish(0x111e84, 4);
                    return;
                }
                compare_key_frame();
            }
        }
        manager = pop(0x111ec7);
        graph = pop(0x111ec8);
        finish(0x111ec9, 4);
    }

    void compare_key_frame() {
        const Word& manager = gp[6];
        equal(read(0x111e87, manager), none);
        x[0] = _mm_setzero_ps();
        if (!flags.zf && !equal(half(0x111e8f, manager + 6), none, 2)) {
            x[0] = scalar(0x111e96, manager + 28);
            x[0] = Math::product(x[0], scalar(0x111e9b, 0x46a17c));
        }
        x[0] = Math::product(x[0], scalar(0x111ea3, 0x46a20c));
        save_real(0x111eab, 12, x[0]);
        s.fp.push(fp::ext(fp::f(slot(0x111eb1, 12))));
        save(0x111eb5, 4, fp::integer_spill(s.fp.st(0), s.fp.status));
        s.fp.pop();
        gp[2] = slot(0x111eb9, 4);
        gp[1] = flags.logic(0, 4);
        equal(gp[0], gp[2]);
        set_byte(1, positive());
        gp[1] = increment(gp[1]);
        gp[0] = gp[1];
    }

    // 116AB0. Opposite phase requirements for the two transitions.
    void allow_transition() {
        auto& [value, manager, name, allowed, stack, frame, i, j] = gp;
        equal(value, none);
        push(0x116ab3, allowed);
        set_byte(3, 1);
        if (!flags.zf) {
            name = read(0x116ab8, objects);
            name = read(0x116abe, name + 68);
            manager = index(value) * 3;
            name = read(0x116acc, name + 8 + manager * 4);
            manager = signed_half(half(0x116ad0, name + 298));
            manager = plus(manager, name);
            name = read(0x116ad9, manager + 124);
            if (!equal(read(0x116adc, manager), none) && !equal(half(0x116ae1, manager + 6), none, 2) &&
                !test(byte(0x116ae8, manager + 17) & 10, 1)) {
                if (equal(name, 0x0700005c)) {
                    push(0x116af6, 1);
                    call(0x116af8);
                    if (!equal(value, 2)) set_byte(3, flags.logic(0, 1));
                } else if (equal(name, 0x0700005d)) {
                    push(0x116b0a, 1);
                    call(0x116b0c);
                    if (!equal(value, 1)) set_byte(3, flags.logic(0, 1));
                }
            }
        }
        set_byte(0, Byte(allowed));
        allowed = pop(0x116b1a);
        finish(0x116b1b);
    }

    // 130EB0. Reserve the cache entry and queue the aligned read.
    void queue_cache_read() {
        auto& [value, cache, data, entry, stack, request, slot_row, target] = gp;
        test(Byte(value), 1);
        push(0x130eb2, entry);
        push(0x130eb3, request);
        request = slot(0x130eb4, 12);
        if (flags.zf) {
            set_byte(0, byte(0x130eba, sp + 16));
            test(Byte(value), 1);
        }
        if (flags.zf) set_byte(1, flags.logic(0, 1));
        else set_byte(1, 1);
        value = read(0x130ec8, request + 4);
        data = flags.logic(0, 4);
        test(Byte(cache), 1);
        data = 1u + Word(flags.zf) * 4;
        push(0x130ed9, data);
        push(0x130eda, value);
        value = read(0x130edb, 0x4f2d6c);
        push(0x130ee0, value);
        call(0x130ee1);
        entry = value;
        if (equal(entry, none)) {
            request = pop(0x130f7c);
            set_byte(0, flags.logic(0, 1));
            entry = pop(0x130f7f);
            finish(0x130f80, 12);
            return;
        }
        cache = read(0x130ef1, 0x4f2d6c);
        data = read(0x130ef7, cache + 100);
        data = read(0x130efa, data + 68);
        cache = read(0x130efd, cache + 52);
        value = index(value) * 3;
        push(0x130f08, slot_row);
        push(0x130f09, target);
        target = read(0x130f0a, data + 8 + value * 8);
        value = read(0x130f0e, 0x4f2d64);
        data = read(0x130f13, 0x4f2d5c);
        target = plus(flags.shift(target, Byte(cache), 4), value);
        value = entry;
        call(0x130f1f);
        cache = read(0x130f24, data + 68);
        value = index(value) * 3;
        slot_row = cache + value * 4;
        store(0x130f32, slot_row + 8, request);
        store(0x130f35, request + 32, entry);
        data = read(0x130f38, slot_row + 8);
        store(0x130f3b, data + 30, 0, 1);
        value = read(0x130f3f, request + 4);
        if (test(value & 511)) value = increment(flags.logic(value | 511, 4));
        data = read(0x130f4f, request + 24);
        entry = slot(0x130f52, 28);
        cache = read(0x130f56, request);
        if (native_frame_geometry::try_submit(s, {request, slot_row, cache, value, target, entry}, data)) {
            if (!admitted()) throw native_frame_world_queries::Resume{0x130f6d};
        } else {
            push(0x130f59, entry);
            push(0x130f5a, 4);
            save(0x130f5c, 32, data);
            data = slot_row + 2;
            push(0x130f63, data);
            push(0x130f64, 0);
            push(0x130f66, target);
            push(0x130f67, value);
            call(0x130f68);
        }
        target = pop(0x130f6d);
        store(0x130f6e, slot_row + 4, value);
        store(0x130f71, slot_row + 3, Byte(entry), 1);
        slot_row = pop(0x130f74);
        request = pop(0x130f75);
        set_byte(0, 1);
        entry = pop(0x130f78);
        finish(0x130f79, 12);
    }

    // 1F34D0. A pair of body collidables can start a component contact.
    void body_pair_added() {
        auto& [value, receiver, data, first, stack, manager, handle, second] = gp;
        value = slot(0x1f34d0, 4);
        data = read(0x1f34d4, value + 24);
        push(0x1f34d7, first);
        push(0x1f34d8, manager);
        manager = read(0x1f34d9, receiver + 8);
        receiver = 1;
        equal(data, receiver);
        push(0x1f34e3, second);
        first = flags.zf ? read(0x1f34e6, value + 32) : flags.logic(0, 4);
        value = slot(0x1f34ed, 20);
        second = equal(read(0x1f34f1, value + 24), receiver) ?
            read(0x1f34f6, value + 32) : flags.logic(0, 4);
        if (test(first) && test(second)) {
            push(0x1f3505, handle);
            receiver = first;
            call(0x1f3508);
            handle = value;
            if (!equal(handle, none)) {
                push(0x1f3514, manager);
                receiver = first;
                call(0x1f3517);
                receiver = read(0x1f351c, components);
                data = read(0x1f3522, receiver + 68);
                push(0x1f3525, value);
                value = plus(flags.shift(index(handle) * 5, 5, 4), data);
                push(0x1f3535, value);
                value = second;
                receiver = handle;
                call(0x1f353a);
            }
            handle = pop(0x1f353f);
        }
        second = pop(0x1f3540);
        manager = pop(0x1f3541);
        first = pop(0x1f3542);
        finish(0x1f3543, 12);
    }

    // Both sides resolve an object definition, its model and its physics
    // model through the same three salted tag references. The last result
    // replaces the base register, leaving the tag offset visible.
    void physics_model(Word& offset, Word& base, Word pc, Word stride) {
        offset = tag(offset);
        offset = read(pc, base + offset + 8);
        offset = read(pc + 4, offset + 56);
        offset = tag(offset);
        offset = read(pc + stride, base + offset + 8);
        offset = read(pc + stride + 4, offset + 36);
        offset = tag(offset);
        base = read(pc + stride * 2, base + offset + 8);
    }

    // 1D9FB0. Resolve the source body's filter and the target's type,
    // occupancy and signed category, then apply the authored exclusions.
    void accepts_contact() {
        auto& [value, target, data, mask, stack, pool, filter, rows] = gp;
        push(0x1d9fb0, target);
        push(0x1d9fb1, filter);
        filter = value;
        set_byte(0, flags.logic(0, 1));
        if (!equal(data, none)) {
            value = read(0x1d9fbf, components);
            target = flags.shift(index(target) * 5, 5, 4);
            push(0x1d9fd0, mask);
            mask = read(0x1d9fd1, value + 68);
            target = read(0x1d9fd4, mask + target + 8);
            target = index(target);
            value = target * 3;
            push(0x1d9fe1, pool);
            pool = read(0x1d9fe2, objects);
            push(0x1d9fe8, rows);
            rows = read(0x1d9fe9, pool + 68);
            target = read(0x1d9fec, rows + 8 + value * 4);
            value = read(0x1d9ff0, target);
            target = read(0x1d9ff2, definitions);
            physics_model(value, target, 0x1da000, 15);
            value = filter * 3;
            filter = read(0x1da025, target + 68);
            filter = signed_half(half(0x1da028, filter + value * 4 + 8));
            value = read(0x1da02d, target + 44);
            filter = flags.product(filter, 104);
            data = index(data);
            target = flags.shift(data * 5, 5, 4);
            data = read(0x1da03f, mask + target + 8);
            target = plus(target, mask);
            data = flags.shift(index(data) * 3, 2, 4);
            filter = plus(filter, value);
            value = read(0x1da053, rows + data + 8);
            save(0x1da057, 16, value);
            value = signed_byte(byte(0x1da05b, target + 28));
            target = byte(0x1da05f, rows + data + 3);
            mask = flags.shift(1, Byte(target), 4);
            bool occupied = false;
            if (test(Byte(mask) & 3, 1)) {
                data = read(0x1da070, rows + data + 8);
                occupied = !equal(read(0x1da074, data + 316), none);
            }
            set_byte(2, occupied ? 1 : flags.logic(0, 1));
            bool alternate = false;
            if (test(Byte(mask) & 1, 1)) {
                rows = slot(0x1da088, 16);
                set_byte(3, byte(0x1da08c, rows + 266));
                set_byte(3, flags.right(Byte(mask), 2, 1, false));
                alternate = test(Byte(mask) & 1, 1);
            }
            set_byte(3, alternate ? 1 : flags.logic(0, 1));
            if (passes_filter()) {
                rows = pop(0x1da0dd);
                pool = pop(0x1da0de);
                mask = pop(0x1da0df);
                set_byte(0, 1);
                filter = pop(0x1da0e2);
                target = pop(0x1da0e3);
                finish(0x1da0e4);
                return;
            }
            rows = pop(0x1da0e5);
            pool = pop(0x1da0e6);
            set_byte(0, flags.logic(0, 1));
            mask = pop(0x1da0e9);
        }
        filter = pop(0x1da0ea);
        target = pop(0x1da0eb);
        finish(0x1da0ec);
    }

    bool passes_filter() {
        auto& [value, type, data, mask, stack, frame, filter, bound] = gp;
        if (test(value)) {
            bound = signed_byte(byte(0x1da0a4, filter + 4));
            equal(bound, value);
            if (positive()) return false;
            bound = signed_byte(byte(0x1da0ac, filter + 5));
            equal(bound, value);
            if (less() && !flags.zf) return false;
        }
        test(Byte(data), 1);
        value = read(0x1da0b8, filter);
        if (test(Byte(value) & (flags.zf ? 16 : 8), 1)) return false;
        if (test(Byte(mask), 1) && test(value & 0x08000000)) return false;
        type = plus(type, 5);
        data = flags.shift(1, Byte(type), 4);
        return !test(value & data);
    }

    // 1DA0F0. Contact records are keyed by the other object's handle,
    // body, property and filter indices. Existing records only count the
    // additional overlap. New records may also establish an object link.
    void add_contact() {
        auto& [value, component, data, filter, stack, object, other, body] = gp;
        push(0x1da0f0, component);
        push(0x1da0f1, filter);
        filter = slot(0x1da0f2, 20);
        push(0x1da0f6, object);
        push(0x1da0f7, other);
        push(0x1da0f8, body);
        body = value;
        find_properties();
        if (!equal(other, none) && !equal(other, component)) {
            value = filter;
            data = other;
            call(0x1da162);
            if (test(Byte(value), 1)) {
                resolve_contacts();
                if (!find_existing()) append_contact();
                const Word count = flags.increment(byte(0x1da307, value + 2), 1, false);
                store(0x1da307, value + 2, count, 1);
            }
        }
        body = pop(0x1da30a);
        other = pop(0x1da30b);
        object = pop(0x1da30c);
        filter = pop(0x1da30d);
        component = pop(0x1da30e);
        finish(0x1da30f, 12);
    }

    void find_properties() {
        auto& [count, component, position, filter, stack, rows, other, body] = gp;
        count = read(0x1da0fb, body + 52);
        position = flags.logic(0, 4);
        test(count);
        bool found = false;
        if (positive()) {
            rows = read(0x1da104, body + 48);
            other = rows;
            do {
                if (equal(read(0x1da110, other), 0x2001)) {
                    other = read(0x1da1c1, rows + 4 + position * 8);
                    found = true;
                    break;
                }
                position = increment(position);
                other = plus(other, 8);
                equal(position, count);
            } while (less());
        }
        if (!found) other = flags.logic(0, 4);
        position = flags.logic(0, 4);
        test(count);
        if (positive()) {
            rows = read(0x1da12c, body + 48);
            body = rows;
            do {
                if (equal(read(0x1da131, body), 0x2002)) {
                    count = read(0x1da1ca, rows + 4 + position * 8);
                    save(0x1da1ce, 16, count);
                    return;
                }
                position = increment(position);
                body = plus(body, 8);
                equal(position, count);
            } while (less());
        }
        save(0x1da145, 16, 0);
    }

    void resolve_contacts() {
        auto& [value, receiver, data, filter, stack, object, owner, list] = gp;
        data = read(0x1da16f, components);
        owner = index(owner);
        value = owner;
        owner = slot(0x1da17d, 24);
        receiver = value * 5;
        value = read(0x1da184, data + 68);
        receiver = flags.shift(receiver, 5, 4);
        object = read(0x1da18a, receiver + value + 8);
        value = read(0x1da18e, owner + 148);
        if (!test(value)) {
            receiver = read(0x1da198, 0x48c938);
            data = read(0x1da19e, receiver);
            push(0x1da1a0, 18);
            push(0x1da1a2, 12);
            call(0x1da1a4, read(0x1da1a4, data + 16), 3);
            if (test(value)) {
                store(0x1da1ab, value, 0);
                store(0x1da1b1, value + 4, 0);
                store(0x1da1b8, value + 8, 0x80000000);
            } else value = flags.logic(0, 4);
            store(0x1da1d9, owner + 148, value);
        }
        list = read(0x1da1df, owner + 148);
    }

    bool find_existing() {
        auto& [record, position, count, filter, stack, object, owner, list] = gp;
        count = read(0x1da1e5, list + 4);
        position = flags.logic(0, 4);
        test(count);
        if (!positive()) return false;
        record = read(0x1da1ee, list);
        do {
            if (equal(read(0x1da1f0, record + 4), object)) {
                owner = signed_byte(byte(0x1da1f5, record + 3));
                if (equal(owner, slot(0x1da1f9, 28))) {
                    owner = signed_byte(byte(0x1da1ff, record + 1));
                    if (equal(owner, slot(0x1da203, 16))) {
                        owner = signed_byte(byte(0x1da209, record));
                        if (equal(owner, slot(0x1da20c, 32))) return true;
                    }
                }
                filter = slot(0x1da216, 32);
                owner = slot(0x1da21a, 24);
            }
            position = increment(position);
            record = plus(record, 8);
            equal(position, read(0x1da222, list + 4));
        } while (less());
        return false;
    }

    void append_contact() {
        auto& [value, rows, count, filter, stack, object, owner, list] = gp;
        value = read(0x1da227, owner + 8);
        rows = read(0x1da22a, objects);
        rows = read(0x1da230, rows + 68);
        value = index(value) * 3;
        value = read(0x1da23b, rows + 8 + value * 4);
        rows = read(0x1da23f, value);
        value = read(0x1da241, definitions);
        physics_model(rows, value, 0x1da24f, 16);
        owner = read(0x1da273, value + 68);
        rows = filter * 3;
        owner = signed_half(half(0x1da279, owner + rows * 4 + 8));
        rows = read(0x1da27e, value + 44);
        owner = flags.product(owner, 104);
        value = read(0x1da284, list + 8);
        value = flags.logic(value & 0x7fffffff, 4);
        owner = plus(owner, rows);
        if (equal(count, value)) {
            push(0x1da292, 8);
            push(0x1da294, list);
            call(0x1da295);
            release(8);
        }
        rows = read(0x1da29d, list + 4);
        count = read(0x1da2a0, list);
        value = count + rows * 8;
        set_byte(2, byte(0x1da2a5, sp + 16));
        rows = increment(rows);
        store(0x1da2aa, list + 4, rows);
        set_byte(1, byte(0x1da2ad, sp + 28));
        store(0x1da2b1, value + 3, Byte(rows), 1);
        store(0x1da2b4, value, Byte(filter), 1);
        store(0x1da2b6, value + 1, Byte(count), 1);
        store(0x1da2b9, value + 2, 0, 1);
        store(0x1da2bd, value + 4, object);
        if (!test(read(0x1da2c0, owner) & 0x01000000)) return;
        count = read(0x1da2c8, objects);
        count = read(0x1da2ce, count + 68);
        object = index(object);
        rows = object * 3;
        owner = count + rows * 4;
        set_byte(1, byte(0x1da2df, owner + 3));
        count = flags.shift(1, Byte(rows), 4);
        if (!test(Byte(count) & 1, 1)) return;
        owner = read(0x1da2ee, owner + 8);
        if (!equal(read(0x1da2f1, owner + 996), none)) return;
        rows = slot(0x1da2fa, 24);
        count = read(0x1da2fe, rows + 8);
        store(0x1da301, owner + 996, count);
    }

    void empty_callback() { finish(0x8eb50, 16); }

    void shape_type_code() {
        gp[0] = 22;
        finish(0x308545);
    }

    // 102560. Deactivate competing attachments, attach the object and
    // set its lifetime step according to the live tick rate.
    void attach_object() {
        auto& [value, rows, data, object, stack, parent, handle, pool] = gp;
        push(0x102560, object);
        push(0x102561, parent);
        parent = slot(0x102562, 12);
        push(0x102566, handle);
        handle = value;
        value = index(value);
        push(0x10256e, pool);
        pool = read(0x10256f, objects);
        rows = read(0x102575, pool + 68);
        value *= 3;
        object = read(0x10257b, rows + value * 4 + 8);
        data = read(0x10257f, object);
        value = read(0x102581, definitions);
        data = tag(data);
        equal(parent, none);
        value = read(0x102592, value + data + 8);
        save(0x102596, 20, value);
        if (!flags.zf) {
            data = read(0x1025a0, value + 188);
            data = flags.right(data, 3, 4, false);
            if (test(Byte(data) & 1, 1)) clear_competing();
        }
        data = slot(0x102630, 32);
        value = slot(0x102634, 28);
        push(0x102638, 0);
        push(0x10263a, data);
        push(0x10263b, handle);
        data = flags.logic(0, 4);
        rows = flags.logic(0, 4);
        call(0x102640);
        value = read(0x102645, 0x474d04);
        push(0x10264a, value);
        call(0x10264b);
        store(0x102650, object + 300, flags.logic(read(0x102650, object + 300) | 8, 4));
        push(0x102657, handle);
        set_byte(2, 1);
        call(0x10265a);
        if (!equal(parent, none)) link_parent();
        data = read(0x1026b8, object + 300);
        x[1] = _mm_setzero_ps();
        value = slot(0x1026c1, 20);
        data = flags.right(data, 10, 4, false);
        if (test(Byte(data) & 1, 1)) x[1] = scalar(0x1026cd, value + 336);
        else {
            rows = read(0x1026d7, value + 188);
            rows = flags.right(rows, 2, 4, false);
            if (test(Byte(rows) & 1, 1)) x[1] = scalar(0x1026e5, value + 216);
        }
        data = read(0x1026ed, 0x51df54);
        value = signed_half(half(0x1026f3, data + 2));
        x[0] = _mm_cvtsi32_ss(x[0], std::bit_cast<std::int32_t>(value));
        x[0] = Math::product(x[0], x[1]);
        x[1] = scalar(0x1026ff, one);
        flags.scalar_compare(x[0], x[1], false);
        if (!flags.cf) {
            x[1] = Math::ratio(x[1], x[0]);
            put_real(0x102710, object + 348, x[1]);
        }
        rows = slot(0x102718, 24);
        pool = slot(0x10271c, 32);
        push(0x102720, rows);
        rows = slot(0x102721, 32);
        data = parent;
        value = handle;
        call(0x102729);
        pool = pop(0x10272e);
        handle = pop(0x10272f);
        parent = pop(0x102730);
        object = pop(0x102731);
        finish(0x102732, 16);
    }

    void clear_competing() {
        auto& [value, rows, count, object, stack, parent, handle, pool] = gp;
        value = index(parent) * 3;
        rows = read(0x1025bc, rows + value * 4 + 8);
        value = read(0x1025c0, rows + 16);
        count = flags.logic(0, 4);
        while (!equal(value, none)) {
            rows = read(0x1025d0, pool + 68);
            value = index(value) * 3;
            value = read(0x1025db, rows + value * 4 + 8);
            rows = read(0x1025df, value);
            if (equal(rows, read(0x1025e1, object))) {
                rows = read(0x1025e5, value + 300);
                rows = flags.right(rows, 6, 4, false);
                if (!test(Byte(rows) & 1, 1)) {
                    x[0] = _mm_setzero_ps();
                    put_real(0x1025f6, value + 352, x[0]);
                    put_real(0x1025fe, value + 344, x[0]);
                    count = increment(count);
                }
            }
            rows = slot(0x102607, 20);
            set_half(1, half(0x10260b, rows + 230));
            if (test(Half(rows), 2)) {
                equal(Half(count), Half(rows), 2);
                if (!less()) {
                    store(0x102626, object + 300, flags.logic(read(0x102626, object + 300) | 128, 4));
                    return;
                }
            }
            value = read(0x10261c, value + 12);
        }
    }

    void link_parent() {
        auto& [value, rows, data, object, stack, parent, handle, row] = gp;
        value = slot(0x102664, 24);
        push(0x102668, value);
        push(0x102669, handle);
        push(0x10266a, parent);
        call(0x10266b);
        data = read(0x102670, objects);
        value = index(parent);
        rows = value * 3;
        value = read(0x102680, data + 68);
        row = value + rows * 4;
        set_byte(1, byte(0x102686, row + 3));
        data = flags.shift(1, Byte(rows), 4);
        if (!test(Byte(data) & 3, 1)) return;
        row = read(0x102695, row + 8);
        value = read(0x102698, row + 300);
        if (equal(value, none)) return;
        rows = read(0x1026a3, 0x5020a8);
        set_byte(2, byte(0x1026a9, rows + 1));
        if (!test(Byte(data), 1)) return;
        push(0x1026b0, value);
        rows = handle;
        call(0x1026b3);
    }

    // D3C10. Resolve the cluster sample and clamp all three channels.
    // The auxiliary scalar aliases the first argument, including the
    // low-byte reset on entry and the failed-sample return.
    void sample_lighting() {
        auto& [value, lookup, data, sample, stack, output, source, saved] = gp;
        reserve(24);
        value = read(0xd3c13, source + 8);
        push(0xd3c16, sample);
        set_byte(3, flags.logic(0, 1));
        equal(value, none);
        push(0xd3c1c, output);
        output = slot(0xd3c1d, 36);
        store(0xd3c21, sp + 36, Byte(sample), 1);
        if (flags.zf) {
            value = sp + 8;
            push(0xd3c2f, value);
            data = source;
            save(0xd3c32, 12, 0);
            call(0xd3c3a);
            if (test(Byte(value), 1)) {
                evaluate_lighting();
                if (flags.zf) {
                    publish_lighting();
                    output = pop(0xd3d64);
                    sample = pop(0xd3d65);
                    release(24);
                    finish(0xd3d69, 8);
                } else {
                    set_byte(0, byte(0xd3d6c, sp + 36));
                    output = pop(0xd3d70);
                    sample = pop(0xd3d71);
                    release(24);
                    finish(0xd3d75, 8);
                }
                return;
            }
        }
        output = pop(0xd3d78);
        set_byte(0, Byte(sample));
        sample = pop(0xd3d7b);
        release(24);
        finish(0xd3d7f, 8);
    }

    void evaluate_lighting() {
        auto& [value, lookup, data, sample, stack, output, source, variant] = gp;
        lookup = read(0xd3c47, 0x4ecc14);
        value = read(0xd3c4d, lookup + 132);
        lookup = read(0xd3c53, source + 4);
        equal(lookup, none);
        x[0] = _mm_setzero_ps();
        push(0xd3c5c, variant);
        save_real(0xd3c5d, 16, x[0]);
        save_real(0xd3c63, 20, x[0]);
        if (!flags.zf) data = read(0xd3c6b, value + 76);
        else {
            lookup = read(0xd3c70, source);
            data = read(0xd3c72, value + 44);
        }
        variant = signed_byte(byte(0xd3c75, data + lookup * 4 + 2));
        sample = signed_half(half(0xd3c7a, data + lookup * 4));
        value = data + lookup * 4;
        value = read(0xd3c81, 0x474c74);
        lookup = read(0xd3c86, value);
        data = read(0xd3c88, value + 4);
        value = read(0xd3c8b, value + 8);
        save(0xd3c8e, 24, lookup);
        save(0xd3c92, 28, data);
        lookup = sp + 16;
        push(0xd3c9a, lookup);
        lookup = read(0xd3c9b, source + 48);
        save(0xd3c9e, 36, value);
        value = read(0xd3ca2, source + 52);
        data = sp + 24;
        push(0xd3ca9, data);
        data = read(0xd3caa, source + 40);
        push(0xd3cad, value);
        value = slot(0xd3cae, 24);
        push(0xd3cb2, lookup);
        push(0xd3cb3, data);
        push(0xd3cb4, value);
        call(0xd3cb5);
        lookup = slot(0xd3cba, 16);
        data = slot(0xd3cbe, 20);
        push(0xd3cc2, lookup);
        push(0xd3cc3, data);
        push(0xd3cc4, variant);
        push(0xd3cc5, sample);
        push(0xd3cc6, 0);
        sample = sp + 44;
        call(0xd3ccc);
        test(value);
        variant = pop(0xd3cd3);
    }

    void publish_lighting() {
        auto& [value, auxiliary, data, sample, stack, output, source, variant] = gp;
        x[0] = scalar(0xd3cda, sp + 36);
        auxiliary = slot(0xd3ce0, 40);
        x[2] = scalar(0xd3ce4, sp + 20);
        x[1] = scalar(0xd3cea, one);
        put_real(0xd3cf2, auxiliary, x[0]);
        x[0] = _mm_setzero_ps();
        for (Word channel = 0; channel < 3; ++channel) {
            const Word offset = 20 + 4 * channel;
            const Word clamp = 0xd3d00 + 30 * channel;
            if (channel) x[2] = scalar(clamp - 11, sp + offset);
            flags.scalar_compare(x[0], x[2], false);
            if (!channel) set_byte(0, 1);
            if (!flags.cf && !flags.zf) save_real(clamp, offset, x[0]);
            else {
                flags.scalar_compare(x[2], x[1], false);
                if (!flags.cf && !flags.zf) save_real(clamp + 13, offset, x[1]);
            }
        }
        data = slot(0xd3d4f, 20);
        auxiliary = slot(0xd3d53, 24);
        store(0xd3d57, output, data);
        data = slot(0xd3d5a, 28);
        store(0xd3d5e, output + 4, auxiliary);
        store(0xd3d61, output + 8, data);
    }
};
} // namespace halo2::native_frame_callbacks
