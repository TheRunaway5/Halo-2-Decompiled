#pragma once

#include "gameplay/units/native_tu15_frame_emitters.hpp"
#include "physics/runtime/native_tu15_frame_update_sphere.hpp"

namespace halo2::native_frame_callbacks {

// These are the LiveSupport owners for contrails, sprite placement, object
// transforms and contacts. The Xbox stack is shared with their children.
// After a call, use the returned registers and rebind any referenced data.
struct LiveSupportFrame : Boundary<fp::WorldState> {
    using Math = UpdateSphere;
    static constexpr Word one = 0x46a0d0;
    static constexpr Word table = 0x4f7214;

    __m128 scalar(Word pc, Word ptr) const { return sse::scalar(read(pc, ptr)); }
    void put_real(Word pc, Word ptr, __m128 lane) const { store(pc, ptr, sse::bits(lane)); }
    void save_real(Word pc, Word offset, __m128 lane) const { save(pc, offset, sse::bits(lane)); }

    // 17EED0 uses the same definition fields, arithmetic and selected PCs
    // as combat effects. Entry admission here also covers the LiveSupport
    // observer policy. Keep the original cursor and publish interrupted GP
    // and flag state just as the local-register effect owner does.
    void emission_intervals() {
        using Port = native_effect_runtime::Call<0x17eed0, 0x17ef65, fp::WorldState, Route>;
        native_effect_combat::Emitter<0x17eed0, Port> emitter(s, nullptr, nullptr, child);
        emitter.cursor = cursor;
        emitter.load();
        try {
            emitter.intervals();
        } catch (...) {
            s.gp = emitter.gp;
            s.flags = emitter.flags;
            throw;
        }
    }

    // 17EA60. A stopped trail loses its parent and no longer emits points.
    // Active trails always emit at least one point. Both advance their age.
    void advance_trail() {
        auto& [count, pool, rows, saved, stack, frame, handle, trail] = gp;
        pool = read(0x17ea60, table);
        rows = read(0x17ea66, pool + 68);
        count = index(handle) * 9;
        push(0x17ea73, trail);
        trail = rows + count * 8;
        set_byte(0, byte(0x17ea77, sp + 8));
        if (test(Byte(count), 1)) {
            store(0x17ea7f, trail + 2, flags.logic(byte(0x17ea7f, trail + 2) & 0xfe, 1), 1);
            store(0x17ea83, trail + 8, none);
        }
        if (test(byte(0x17ea8a, trail + 2) & 1, 1)) {
            count = slot(0x17ea90, 12);
            push(0x17ea94, count);
            count = handle;
            call(0x17ea97);
            equal(Half(count), 1, 2);
            count = less() ? 1 : signed_half(count);
            push(0x17eaac, 0);
            push(0x17eaae, count);
            count = handle;
            call(0x17eab1);
        }
        x[0] = scalar(0x17eab6, trail + 44);
        x[0] = Math::sum(x[0], scalar(0x17eabb, sp + 12));
        put_real(0x17eac1, trail + 44, x[0]);
        trail = pop(0x17eac6);
        finish(0x17eac7, 8);
    }

    // 17F990. Resolve an authored sequence and sprite before publishing
    // either rectangle. Indices are signed, with just the original upper
    // bounds. Copy the UV rectangle in order in case it aliases a source.
    bool sprite_region() {
        auto& [sprite, bitmap, asset, span, stack, rows, uv, definition] = gp;
        sprite = read(0x17f995, definition + 140);
        if (equal(sprite, none)) return false;
        bitmap = read(0x17f9a4, definitions);
        sprite = tag(sprite);
        asset = read(0x17f9b2, bitmap + sprite + 8);
        sprite = signed_half(half(0x17f9b6, sp + 16));
        equal(sprite, read(0x17f9bb, asset + 60));
        if (!less()) return false;
        rows = read(0x17f9c4, asset + 64);
        sprite = plus(flags.product(sprite, 60), rows);
        bitmap = sprite;
        sprite = signed_half(half(0x17f9ce, sp + 20));
        equal(sprite, read(0x17f9d3, bitmap + 52));
        if (!less()) return false;
        rows = read(0x17f9dc, bitmap + 56);
        span = read(0x17f9df, asset + 68);
        sprite = flags.shift(sprite, 5, 4);
        bitmap = signed_half(half(0x17f9e5, rows + sprite));
        sprite = plus(sprite, rows);
        equal(bitmap, span);
        if (!less()) return false;
        span = read(0x17f9f3, asset + 72);
        bitmap = flags.product(bitmap, 116);
        x[3] = scalar(0x17f9f9, one);
        bitmap = plus(bitmap, span);
        asset = sprite + 8;
        span = asset;
        constexpr std::array reads{0x17fa08u, 0x17fa0cu, 0x17fa12u};
        constexpr std::array writes{0x17fa0au, 0x17fa0fu, 0x17fa15u};
        for (Word i = 0; i != 3; ++i) {
            rows = read(reads[i], span + i * 4);
            store(writes[i], uv + i * 4, rows);
        }
        span = read(0x17fa18, span + 12);
        store(0x17fa1b, uv + 12, span);
        return true;
    }
    void sprite_bounds() {
        auto& [sprite, target, left, saved, stack, frame, width, definition] = gp;
        push(0x17f990, saved);
        push(0x17f991, frame);
        push(0x17f992, width);
        width = sprite;
        if (!sprite_region()) {
            width = pop(0x17fad9);
            frame = pop(0x17fada);
            set_byte(0, flags.logic(0, 1));
            saved = pop(0x17fadd);
            finish(0x17fade, 16);
            return;
        }

        // Optional aspect correction uses both the texel scale and the
        // extent of this sprite. The source divides before multiplying.
        const auto integer = [](const __m128 prior, Word value) {
            return _mm_cvtsi32_ss(prior, fp::si(value));
        };
        if (test(byte(0x17fa1e, definition + 1) & 1, 1)) {
            width = signed_half(half(0x17fa24, target + 6));
            x[3] = scalar(0x17fa28, sprite + 12);
            x[3] = Math::difference(x[3], scalar(0x17fa2d, left));
            x[0] = scalar(0x17fa31, sprite + 20);
            x[0] = Math::difference(x[0], scalar(0x17fa36, sprite + 16));
            x[3] = Math::ratio(x[3], x[0]);
            x[0] = integer(x[0], width);
            width = signed_half(half(0x17fa43, target + 4));
            x[1] = integer(x[1], width);
            x[0] = Math::ratio(x[0], x[1]);
            x[3] = Math::product(x[3], x[0]);
        }
        width = signed_half(half(0x17fa53, target + 4));
        target = signed_half(half(0x17fa57, target + 6));
        x[1] = scalar(0x17fa5b, sp + 24);
        x[1] = Math::ratio(x[1], scalar(0x17fa61, definition + 164));
        x[2] = Math::product(integer(x[2], width), x[1]);
        x[0] = integer(x[0], target);
        target = slot(0x17fa75, 28);
        x[0] = Math::product(x[0], x[1]);
        x[1] = _mm_setzero_ps();
        x[0] = Math::product(x[0], x[3]);

        // Offset the four bounds from the registration point. Each store
        // precedes the next reads, including both final stack restores.
        x[3] = x[1];
        x[3] = Math::difference(x[3], scalar(0x17fa87, sprite + 24));
        x[3] = Math::product(x[3], x[2]);
        put_real(0x17fa90, target, x[3]);
        x[3] = scalar(0x17fa94, sprite + 12);
        x[3] = Math::difference(x[3], scalar(0x17fa99, sprite + 24));
        x[3] = Math::difference(x[3], scalar(0x17fa9e, left));
        x[3] = Math::product(x[3], x[2]);
        put_real(0x17faa6, target + 4, x[3]);
        x[1] = Math::difference(x[1], scalar(0x17faab, sprite + 28));
        x[1] = Math::product(x[1], x[0]);
        put_real(0x17fab4, target + 8, x[1]);
        x[1] = scalar(0x17fab9, sprite + 20);
        x[1] = Math::difference(x[1], scalar(0x17fabe, sprite + 28));
        x[1] = Math::difference(x[1], scalar(0x17fac3, sprite + 16));
        width = pop(0x17fac8);
        frame = pop(0x17fac9);
        x[1] = Math::product(x[1], x[0]);
        put_real(0x17face, target + 12, x[1]);
        set_byte(0, 1);
        saved = pop(0x17fad5);
        finish(0x17fad6, 16);
    }

    // 1CDB60. Refresh child activity once per frame. A stale record
    // resets both bytes. A current record retains all existing flags.
    void mark_component_activity() {
        auto& [object, component, offset, saved, stack, stamp, i, clock] = gp;
        if (!equal(object, none)) {
            object = index(object);
            component = object * 5;
            object = read(0x1cdb6d, components);
            offset = read(0x1cdb72, object + 68);
            component = flags.shift(component, 5, 4);
            object = read(0x1cdb78, component + offset + 116);
            component = plus(component, offset);
            push(0x1cdb7e, i);
            i = flags.logic(0, 4);
            test(object);
            if (positive()) {
                push(0x1cdb85, stamp);
                push(0x1cdb86, clock);
                clock = read(0x1cdb87, 0x51df54);
                offset = flags.logic(0, 4);
                do {
                    object = read(0x1cdb90, component + 112);
                    object = read(0x1cdb93, object + offset + 64);
                    object = read(0x1cdb97, object + 68);
                    if (test(object)) {
                        stamp = read(0x1cdb9e, object + 168);
                        if (!equal(stamp, read(0x1cdba4, clock + 8)))
                            store(0x1cdba9, object + 172, 0, 2);
                        const Word bits = byte(0x1cdbb2, object + 172) | 1;
                        store(0x1cdbb2, object + 172, flags.logic(bits, 1), 1);
                        stamp = read(0x1cdbb9, clock + 8);
                        store(0x1cdbbc, object + 168, stamp);
                    }
                    object = read(0x1cdbc2, component + 116);
                    i = increment(i);
                    offset = plus(offset, 96);
                    equal(i, object);
                } while (less());
                clock = pop(0x1cdbcd);
                stamp = pop(0x1cdbce);
            }
            i = pop(0x1cdbcf);
        }
        finish(0x1cdbd0);
    }

    // 10E180 walks every object-type handler until the null terminator.
    // A handler may replace the list. Re-read its next slot on each return.
    void notify_object_types() {
        auto& [slot_address, handler, offset, handle, stack, argument, i, type] = gp;
        handler = read(0x10e180, objects);
        offset = read(0x10e186, handler + 68);
        slot_address = index(handle) * 3;
        slot_address = read(0x10e193, offset + slot_address * 4 + 8);
        handler = signed_byte(byte(0x10e197, slot_address + 170));
        push(0x10e19e, argument);
        argument = slot(0x10e19f, 8);
        push(0x10e1a3, i);
        push(0x10e1a4, type);
        type = read(0x10e1a5, 0x474b90 + handler * 4);
        handler = read(0x10e1ac, type + 132);
        slot_address = type + 132;
        i = flags.logic(0, 4);
        while (test(handler)) {
            slot_address = read(0x10e1c0, slot_address);
            slot_address = read(0x10e1c2, slot_address + 112);
            if (test(slot_address)) {
                push(0x10e1c9, argument);
                push(0x10e1ca, handle);
                call(0x10e1cb, slot_address, 2);
            }
            i = increment(i);
            offset = signed_half(i);
            handler = read(0x10e1d1, type + 132 + offset * 4);
            slot_address = type + 132 + offset * 4;
        }
        type = pop(0x10e1e3);
        i = pop(0x10e1e4);
        argument = pop(0x10e1e5);
        finish(0x10e1e6, 4);
    }

    // C15D0. The high bytes of the object pointer survive the AL result.
    void has_object_link() {
        auto& [value, result, rows, saved, stack, frame, i, owner] = gp;
        result = read(0xc15d0, objects);
        rows = read(0xc15d6, result + 68);
        value = index(value) * 3;
        value = read(0xc15e1, rows + value * 4 + 8);
        result = flags.logic(0, 4);
        set_byte(1, !equal(half(0xc15e7, value + 298), none, 2));
        set_byte(0, result);
        finish(0xc15f4);
    }

    void object_type_code() {
        gp[0] = 17;
        finish(0xad1d5);
    }

    // 13BD3F clears the halfword even when no owner is registered. The
    // initial read in the AND can fault before the zero is written.
    void refresh_game_value() {
        auto& owner = gp[0];
        owner = read(0x13bd3f, 0x51df94);
        (void)half(0x13bd44, gp[1]);
        store(0x13bd44, gp[1], flags.logic(0, 2), 2);
        if (test(owner)) {
            owner = read(0x13bd4c, owner + 1020);
            if (!equal(owner, none)) {
                push(0x13bd57, gp[1]);
                call(0x13bd58);
            }
        }
        finish(0x13bd5d);
    }

    // 315CE0 / 316C90. Select an active record and retain its reference in
    // the owner's array, including any growth and count aliases.
    void queue_body() {
        auto& [body, owner, record, scratch, stack, frame, i, saved] = gp;
        body = owner;
        owner = read(0x315ce2, body + 8);
        if (test(owner)) {
            record = read(0x315ce9, body + 68);
            push(0x315cec, scratch);
            set_byte(3, byte(0x315ced, record + 41));
            if (test(Byte(scratch), 1) && !equal(read(0x315cf4, record + 36), none)) {
                push(0x315cfa, body);
                call(0x315cfb);
            }
            scratch = pop(0x315d00);
        }
        finish(0x315d01);
    }
    void append_body() {
        auto& [body, count, items, scratch, stack, frame, array, saved] = gp;
        body = read(0x316c90, count + 272);
        push(0x316c96, array);
        array = count + 264;
        count = read(0x316c9d, array + 4);
        body = flags.logic(body & 0x7fffffff, 4);
        if (equal(count, body)) {
            push(0x316ca9, 4);
            push(0x316cab, array);
            call(0x316cac);
            release(8);
        }
        count = read(0x316cb4, array + 4);
        items = read(0x316cb7, array);
        body = slot(0x316cb9, 8);
        store(0x316cbd, items + count * 4, body);
        store(0x316cc0, array + 4, increment(read(0x316cc0, array + 4)));
        store(0x316cc3, body + 6, flags.increment(half(0x316cc3, body + 6), 2, false), 2);
        array = pop(0x316cc7);
        finish(0x316cc8, 4);
    }

    // 2F6FC0. Transform the query into the shape's local frame and dispatch
    // the exact pair of virtual shape types. The vector stores retire as
    // two ordered eight-byte writes each, just as they do in LiveSupport.
    void dispatch_shape_pair() {
        auto& [value, receiver, data, saved, stack, frame, query, shape] = gp;
        push(0x2f6fc0, frame);
        frame = sp;
        sp = flags.logic(sp & ~15u, 4);
        reserve(120);
        push(0x2f6fc9, query);
        query = read(0x2f6fca, frame + 8);
        value = read(0x2f6fcd, query + 8);
        at(0x2f6fd0);
        x[0] = fp::v(s.memory, value);
        receiver = read(0x2f6fd3, query + 8);
        push(0x2f6fd6, shape);
        shape = read(0x2f6fd7, query);
        fp::vw(s.memory, s.observe, at(0x2f6fd9), sp + 32, x[0]);
        at(0x2f6fde);
        x[0] = fp::v(s.memory, value + 16);
        value = shape + 16;
        receiver = plus(receiver, 32);
        push(0x2f6fe8, value);
        push(0x2f6fe9, receiver);
        receiver = sp + 72;
        fp::vw(s.memory, s.observe, at(0x2f6fee), sp + 56, x[0]);
        call(0x2f6ff3);
        save(0x2f6ff8, 28, query);
        data = sp + 32;
        save(0x2f7000, 24, data);
        receiver = read(0x2f7004, shape + 12);
        value = read(0x2f7007, query + 4);
        save(0x2f700a, 20, value);
        save(0x2f700e, 16, receiver);
        data = read(0x2f7012, receiver);
        call(0x2f7014, read(0x2f7014, data + 20), 3);
        shape = read(0x2f7017, frame + 12);
        receiver = read(0x2f701a, shape);
        query = value;
        value = read(0x2f701e, receiver);
        call(0x2f7020, read(0x2f7020, value + 20), 3);
        data = read(0x2f7023, frame + 20);
        query = plus(flags.shift(query, 5, 4), value);
        value = read(0x2f702b, frame + 16);
        receiver = read(0x2f702e, value);
        push(0x2f7030, data);
        push(0x2f7031, value);
        value = sp + 24;
        push(0x2f7036, shape);
        push(0x2f7037, value);
        call(0x2f7038, read(0x2f7038, receiver + 4492 + query * 4), 7);
        release(16);
        shape = pop(0x2f7042);
        query = pop(0x2f7043);
        sp = frame;
        frame = pop(0x2f7046);
        finish(0x2f7047);
    }

    // 2F8520. The profiling buffer is live, including at the second stamp.
    // A timestamp provider may install tracing, so the write immediately
    // after either RDTSC has its own continuation in the source owner.
    void stamp_query(Word pc, Word kind, Word offset = 12, unsigned destination = 0) {
        auto& buffer = gp[1];
        store(pc, buffer, kind);
        at(pc + 6);
        if (!s.services.timestamp_counter)
            throw std::runtime_error("Required original contact RDTSC owner unavailable");
        const auto stamp = s.services.timestamp_counter();
        gp[0] = Word(stamp);
        gp[2] = Word(stamp >> 32);
        if (!admitted()) throw native_frame_world_queries::Resume{pc + 8};
        save(pc + 8, offset, gp[0]);
        gp[destination] = slot(pc + 12, offset);
        store(pc + 16, buffer + 4, gp[destination]);
        buffer = plus(buffer, 12);
        store(pc + 22, 0x48c974, buffer);
    }
    void query_convex_pair() {
        auto& [value, receiver, data, body, stack, frame, second, first] = gp;
        push(0x2f8520, frame);
        frame = sp;
        sp = flags.logic(sp & ~15u, 4);
        reserve(468);
        receiver = read(0x2f852c, 0x48c974);
        equal(receiver, read(0x2f8532, 0x48c978));
        push(0x2f8538, body);
        push(0x2f8539, second);
        push(0x2f853a, first);
        if (flags.cf) stamp_query(0x2f853d, 0x41cd2c);

        value = read(0x2f8559, frame + 12);
        body = read(0x2f855c, frame + 8);
        receiver = read(0x2f855f, value + 8);
        data = read(0x2f8562, body + 8);
        first = read(0x2f8565, body);
        second = read(0x2f8567, value);
        receiver = plus(receiver, 32);
        push(0x2f856c, receiver);
        data = plus(data, 32);
        push(0x2f8570, data);
        receiver = sp + 56;
        call(0x2f8575);
        value = read(0x2f857a, second);
        receiver = second;
        call(0x2f857e, read(0x2f857e, value + 20), 3);
        if (equal(value, 5)) {
            receiver = sp + 48;
            push(0x2f858a, receiver);
            push(0x2f858b, second);
            push(0x2f858c, first);
            receiver = sp + 28;
            call(0x2f8591);
        } else {
            data = sp + 48;
            push(0x2f859c, data);
            push(0x2f859d, second);
            push(0x2f859e, first);
            receiver = sp + 28;
            call(0x2f85a3);
        }
        value = sp + 32;
        push(0x2f85ac, value);
        receiver = sp + 20;
        push(0x2f85b1, receiver);
        data = sp + 56;
        push(0x2f85b6, data);
        push(0x2f85b7, second);
        push(0x2f85b8, first);
        receiver = sp + 132;
        store(0x2f85c0, sp + 144, 1, 1);
        call(0x2f85c8);
        receiver = read(0x2f85cd, 0x48c974);
        save(0x2f85d3, 28, value);
        equal(receiver, read(0x2f85d7, 0x48c978));
        if (flags.cf) stamp_query(0x2f85df, 0x41c394);

        // A nonzero result immediately reports a hit. Otherwise compare
        // the separation after subtracting each radius at x87 precision.
        value = slot(0x2f85fb, 28);
        bool notify = test(value);
        if (!notify) {
            s.fp.push(fp::ext(fp::f(slot(0x2f8603, 44))));
            s.fp.st(0) = fp::sub(s.fp.st(0), fp::ext(fp::f(read(0x2f8607, first + 12))));
            s.fp.st(0) = fp::sub(s.fp.st(0), fp::ext(fp::f(read(0x2f860a, second + 12))));
            s.fp.comparison(fp::ext(fp::f(read(0x2f860d, 0x46a0e8))), 1);
            set_half(0, s.fp.word());
            test((value >> 8) & 5, 1);
            notify = !flags.pf;
        }
        if (notify) {
            value = read(0x2f861a, frame + 12);
            receiver = read(0x2f861d, frame + 20);
            data = read(0x2f8620, receiver);
            push(0x2f8622, value);
            push(0x2f8623, body);
            call(0x2f8624, read(0x2f8624, data + 4), 3);
        }
        first = pop(0x2f8627);
        second = pop(0x2f8628);
        body = pop(0x2f8629);
        sp = frame;
        frame = pop(0x2f862c);
        finish(0x2f862d);
    }

    // BFC70. Build a root frame from forward, up, position, optional
    // reflection and scale. Every child observes the original 13-word
    // transform slots. Use scalar SSE to retain TU1.5 rounding and NaNs.
    void build_root_axes() {
        auto& [up, forward, origin, flags_byte, stack, output, parent, lane] = gp;
        reserve(156);
        origin = slot(0xbfc76, 160);
        x[2] = scalar(0xbfc7d, up + 4);
        x[3] = scalar(0xbfc82, forward + 4);
        x[3] = Math::product(x[3], scalar(0xbfc87, up + 8));
        x[2] = Math::product(x[2], scalar(0xbfc8c, forward + 8));
        x[4] = scalar(0xbfc91, up);
        x[4] = Math::product(x[4], scalar(0xbfc95, forward + 8));
        x[0] = _mm_setzero_ps();
        x[5] = scalar(0xbfc9d, forward);
        x[5] = Math::product(x[5], scalar(0xbfca1, up + 4));
        x[1] = scalar(0xbfca6, one);
        push(0xbfcae, output);
        output = slot(0xbfcaf, 180);
        push(0xbfcb6, parent);
        parent = slot(0xbfcb7, 180);
        push(0xbfcbe, lane);
        lane = read(0xbfcbf, origin);
        save(0xbfcc1, 104, lane);
        lane = read(0xbfcc5, origin + 4);
        origin = read(0xbfcc8, origin + 8);
        save(0xbfccb, 112, origin);
        origin = forward;
        save(0xbfcd1, 108, lane);

        lane = read(0xbfcd5, origin);
        x[2] = Math::difference(x[2], x[3]);
        x[3] = scalar(0xbfcdb, forward);
        x[3] = Math::product(x[3], scalar(0xbfcdf, up + 8));
        save(0xbfce4, 120, lane);
        lane = read(0xbfce8, origin + 4);
        origin = read(0xbfceb, origin + 8);
        x[3] = Math::difference(x[3], x[4]);
        x[4] = scalar(0xbfcf2, forward + 4);
        x[4] = Math::product(x[4], scalar(0xbfcf7, up));
        forward = read(0xbfcfb, up);
        save(0xbfcfd, 128, origin);
        origin = read(0xbfd04, up + 4);
        up = read(0xbfd07, up + 8);
        save(0xbfd0a, 152, up);
        set_byte(0, byte(0xbfd11, sp + 180));
        test(Byte(up), 1);
        x[4] = Math::difference(x[4], x[5]);

        // Translation and orientation matrices. These stores are
        // interleaved with input reads because pointers may alias them.
        constexpr std::array<unsigned, 10> identity{1,1,0,0,0,1,0,0,0,1};
        for (Word i = 0; i < identity.size(); ++i)
            save_real(0xbfd1e + i * 6, 64 + i * 4, x[identity[i]]);
        save_real(0xbfd5a, 116, x[1]);
        save(0xbfd60, 124, lane);
        for (Word i = 0; i < 3; ++i)
            save_real(0xbfd64 + i * 9, 132 + i * 4, x[i + 2]);
        save(0xbfd7f, 144, forward);
        save(0xbfd86, 148, origin);
        for (Word i = 0; i < 3; ++i)
            save_real(0xbfd8d + i * 9, 156 + i * 4, x[0]);
        if (!flags.zf) {
            x[5] = Math::difference(x[0], x[2]);
            x[2] = Math::difference(x[0], x[3]);
            save_real(0xbfdb8, 136, x[2]);
            x[2] = Math::difference(x[0], x[4]);
            save_real(0xbfdc8, 132, x[5]);
            save_real(0xbfdd1, 140, x[2]);
        }
    }

    bool scale_differs() {
        flags.scalar_compare(x[2], x[1], true);
        const auto high = Byte(flags.bits() | 2);
        s.set(0, high, 1, 8);
        test(high & 0x44, 1);
        return flags.pf;
    }

    void apply_root_scale() {
        x[2] = scalar(0xbfdda, sp + 176);
        if (!scale_differs()) return;
        gp[1] = sp + 116;
        push(0xbfdf0, gp[1]);
        gp[2] = sp + 16;
        constexpr std::array<unsigned, 13> scaled{2,1,0,0,0,1,0,0,0,1,0,0,0};
        for (Word i = 0; i < scaled.size(); ++i)
            save_real(0xbfdf5 + i * 6, 16 + i * 4, x[scaled[i]]);
        call(0xbfe43);
        x[0] = _mm_setzero_ps();
        x[1] = scalar(0xbfe4b, one);
    }

    void prepare_parent() {
        auto& source = gp[6];
        x[2] = scalar(0xbfe5b, source);
        if (!scale_differs() && !test(Byte(gp[3]), 1)) return;
        gp[1] = 13;
        gp[7] = sp + 12;
        while (gp[1]) {
            const Word value = read(0xbfe79, source);
            store(0xbfe79, gp[7], value);
            const Word step = (s.other_flags & 0x400) ? 0u - 4 : 4;
            source += step;
            gp[7] += step;
            --gp[1];
        }
        x[2] = scalar(0xbfe7b, sp + 12);
        if (scale_differs()) {
            for (Word i = 0; i != 3; ++i) {
                x[3] = scalar(0xbfe8a + i * 16, sp + 104 + i * 4);
                x[3] = Math::product(x[3], x[2]);
                save_real(0xbfe94 + i * 16, 104 + i * 4, x[3]);
            }
            save_real(0xbfeba, 12, x[1]);
        }
        if (test(Byte(gp[3]), 1)) {
            x[1] = x[0];
            x[1] = Math::difference(x[1], scalar(0xbfec7, sp + 28));
            save_real(0xbfecd, 28, x[1]);
            x[1] = x[0];
            x[1] = Math::difference(x[1], scalar(0xbfed6, sp + 32));
            x[0] = Math::difference(x[0], scalar(0xbfedc, sp + 36));
            save_real(0xbfee2, 32, x[1]);
            save_real(0xbfee8, 36, x[0]);
        }
        source = sp + 12;
    }

    void root_transform() {
        build_root_axes();
        apply_root_scale();
        if (test(gp[6])) {
            prepare_parent();
            push(0xbfef2, gp[5]);
            gp[2] = sp + 68;
            gp[1] = gp[6];
            call(0xbfef9);
            gp[1] = gp[5];
        } else gp[1] = sp + 64;
        gp[2] = sp + 116;
        push(0xbff0a, gp[5]);
        call(0xbff0b);
        gp[7] = pop(0xbff10);
        gp[6] = pop(0xbff11);
        gp[5] = pop(0xbff12);
        release(156);
        finish(0xbff19, 20);
    }
};
} // namespace halo2::native_frame_callbacks
