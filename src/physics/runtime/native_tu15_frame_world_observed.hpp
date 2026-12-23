#pragma once

#include "physics/runtime/native_tu15_frame_world_queries_boundary.hpp"

#include <cmath>
#include <cstdlib>

namespace halo2::native_frame_world_observed {
using namespace native_frame_world_queries;

inline bool force_reference(Word owner) {
    static const bool all = [] {
        const auto *p = std::getenv("HALO2_REFERENCE_FRAME_WORLD_OBSERVED");
        return p && *p;
    }();
    static const bool distance = [] {
        for (const auto *name : {"HALO2_REFERENCE_WORLD_OBJECT_BITMAP_SCAN",
                                 "HALO2_REFERENCE_WORLD_OBJECT_ROW_VECTOR",
                                 "HALO2_REFERENCE_WORLD_OBJECT_DISTANCE"}) {
            const auto *p = std::getenv(name);
            if (p && *p && *p != '0') return true;
        }
        return false;
    }();
    return all || (owner == 0x22c660 && distance);
}

// Register-backed locals are live at every field access, observer and child.
// Calls only cross the existing World boundary. When a child's policy changes,
// resume in the original caller just after that call.
template<class State> struct Observed : Queries<State> {
    using Base = Queries<State>;
    using Base::s;
    using Base::gp;
    using Base::flags;
    using Base::at;
    using Base::read;
    using Base::store;
    using Base::push;
    using Base::pop;
    using Base::finish;
    using Base::call;
    using Base::equal;
    using Base::test;

    bool less() const { return flags.sf != flags.of; }
    bool positive() const { return !flags.zf && !less(); }
    bool above() const { return !flags.cf && !flags.zf; }
    Word byte(Word pc, Word address) { return this->template read<Byte>(pc, address); }
    Word half(Word pc, Word address) { return this->template read<Half>(pc, address); }
    static Word sx8(Word v) { return Word(std::int32_t(std::bit_cast<std::int8_t>(Byte(v)))); }
    static Word sx16(Word v) { return Word(std::int32_t(std::bit_cast<std::int16_t>(Half(v)))); }
    __m128 scalar(Word pc, Word address) { return sse::scalar(read(pc, address)); }
    long double extended(Word pc, Word address) { return fp::ext(fp::f(read(pc, address))); }
    void spill_top(Word pc, Word address) {
        at(pc);
        store(pc, address, fp::u(fp::spill(s.fp.st(0))));
    }
    static __m128 product(__m128 a, __m128 b) {
        return _mm_move_ss(a, sse::scalar(sse::multiply(sse::bits(a), sse::bits(b))));
    }
    static __m128 sum(__m128 a, __m128 b) {
        return _mm_move_ss(a, sse::scalar(sse::add(sse::bits(a), sse::bits(b))));
    }
    static __m128 ratio(__m128 a, __m128 b) {
        return _mm_move_ss(a, sse::scalar(sse::divide(sse::bits(a), sse::bits(b))));
    }

    // 31F4E0. Choose the signed axis for the requested side. Only the
    // initial listener vtable accepts registration and changes state.
    void bind_axis() {
        auto &[a, c, d, b, stack, frame, listener, index] = gp;
        c = read(0x31f4e0, stack + 8);
        s.fp.push(extended(0x31f4e4, 0x46a0d0));
        stack = flags.minus(stack, 16, 4);
        push(0x31f4ed, listener);
        listener = read(0x31f4ee, stack + 24);
        a = read(0x31f4f2, listener + 28);
        listener = flags.plus(listener, 16, 4);
        if (equal(a, c)) {
            s.fp.pop();
            s.fp.push(extended(0x31f4fe, 0x46a0dc));
        }
        c = read(0x31f504, listener);
        if (!equal(c, read(0x31f506, 0x48d1b0))) {
            s.fp.pop();
            listener = pop(0x31f553);
            stack = flags.plus(stack, 16, 4);
            return finish(0x31f557);
        }
        d = read(0x31f50e, stack + 32);
        spill_top(0x31f512, stack + 24);
        s.fp.pop();
        a = read(0x31f516, stack + 24);
        c = read(0x31f51a, listener + 20);
        store(0x31f51d, listener + 68, a);
        a = flags.logic(0, 4);
        store(0x31f522, stack + 4, a);
        store(0x31f526, stack + 8, a);
        store(0x31f52a, stack + 16, a);
        a = stack + 4;
        push(0x31f532, a);
        store(0x31f533, listener + 64, d);
        store(0x31f536, stack + 16, 40);
        d = read(0x31f53e, c);
        push(0x31f540, listener);
        call(0x31f541, 0x31f544, read(0x31f541, d + 8));
        c = read(0x31f544, 0x48d0a0);
        store(0x31f54a, listener, c);
        listener = pop(0x31f54c);
        stack = flags.plus(stack, 16, 4);
        finish(0x31f550);
    }

    // 230F60. The row stride, data, bitmap and bounds are live fields.
    // A selected row can alias any one of them, so refresh on the next pass.
    template<class Branch> void nearest_player(Branch branch) {
        auto &[row, c, d, origin, stack, mask, count, players] = gp;
        auto &x = s.xmm;
        x[0] = scalar(0x230f60, 0x455dc4);
        push(0x230f68, mask);
        push(0x230f69, count);
        push(0x230f6a, players);
        players = read(0x230f6b, 0x4f54f4);
        row = flags.logic(none, 4);
        for (;;) {
            row = flags.increment(row, 4, false);
            if (flags.sf) break;
            count = read(0x230f77, players + 56);
            equal(row, count);
            if (!less()) break;
            d = read(0x230f7e, players + 72);
            while (true) {
                c = flags.logic(row & 31, 4);
                mask = flags.shift(1, c, 4);
                c = flags.right(row, 5, 4, true);
                if (test(read(0x230f92, d + 4 * c) & mask)) break;
                row = flags.increment(row, 4, false);
                equal(row, count);
                if (!less()) return end_scan();
            }
            if (equal(row, none)) break;
            c = read(0x230fa7, players + 36);
            d = read(0x230faa, players + 68);
            c = flags.product(c, row);
            c = flags.plus(c, d, 4);
            if (flags.zf) break;
            s.set(1, half(0x230fb4, c + 40), 2, 0);
            if (equal(Half(c), none, 2)) continue;
            c = sx16(c);
            d = flags.logic(0, 4);
            if (!equal(c, none) && !equal(half(0x230fc8, 0x474c24), none, 2)) {
                c = flags.product(c, 0x358);
                c = flags.plus(c, 0x4f64a4, 4);
                d = c + 184;
            }
            x[2] = scalar(0x230fe4, d);
            x[3] = scalar(0x230fe8, d + 4);
            x[1] = scalar(0x230fed, d + 8);
            x[2] = _mm_sub_ss(x[2], scalar(0x230ff2, origin));
            x[3] = _mm_sub_ss(x[3], scalar(0x230ff6, origin + 4));
            x[1] = _mm_sub_ss(x[1], scalar(0x230ffb, origin + 8));
            d = read(0x231000, stack + 16);
            if (branch(read(0x231004, 0x231038 + d * 4), s.image) != 0x22c70b)
                throw std::runtime_error("Required original solver dispatch target unavailable");
            x[4] = product(x[2], x[2]);
            x[1] = product(x[1], x[1]);
            x[2] = x[3];
            x[1] = sum(x[1], x[4]);
            x[2] = product(x[2], x[3]);
            x[1] = sum(x[1], x[2]);
            flags.scalar_compare(x[1], x[0], false);
            if (!above()) x[0] = x[1];
        }
        end_scan();
    }
    void end_scan() {
        gp[7] = pop(0x230f9c);
        gp[6] = pop(0x230f9d);
        gp[5] = pop(0x230f9e);
        finish(0x230f9f, 4);
    }

    // 22D0A0. Finish both sides' effect records before unlinking a contact.
    // The removal callbacks may edit or relocate either contact list.
    void detach_contact() {
        auto &[a, c, d, contact, stack, owner, id, slot] = gp;
        stack = flags.minus(stack, 12, 4);
        push(0x22d0a3, contact);
        push(0x22d0a4, owner);
        push(0x22d0a5, id);
        id = read(0x22d0a6, stack + 28);
        a = flags.logic(id & 0xffff, 4);
        contact = a * 5;
        a = read(0x22d0b4, 0x52d68c);
        c = read(0x22d0b9, a + 68);
        contact = flags.shift(contact, 5, 4);
        a = read(0x22d0bf, contact + c + 36);
        contact = flags.plus(contact, c, 4);
        c = read(0x22d0c5, 0x52be5c);
        d = read(0x22d0cb, c + 68);
        a = flags.logic(a & 0xffff, 4);
        owner = a * 5;
        s.set(0, byte(0x22d0d6, contact + 3), 1, 0);
        owner = flags.shift(owner, 5, 4);
        owner = flags.plus(owner, d, 4);
        equal(Byte(a), 255, 1);
        push(0x22d0e0, slot);
        if (!flags.zf) {
            d = sx8(a);
            store(0x22d0e6, 0x50ec14 + d * 4, none);
        }
        a = read(0x22d0f1, contact + 48);
        c = read(0x22d0f4, 0x4f9b5c);
        d = flags.logic(none, 4);
        if (!equal(a, d)) {
            slot = read(0x22d101, c + 68);
            a = flags.logic(a & 0xffff, 4) * 3;
            const auto state = slot + a * 8 + 4;
            store(0x22d10c, state, flags.logic(byte(0x22d10c, state) | 2, 1), 1);
            a = state;
            store(0x22d115, contact + 48, d);
        }
        a = read(0x22d118, contact + 52);
        if (!equal(a, d)) {
            c = read(0x22d11f, c + 68);
            a = flags.logic(a & 0xffff, 4) * 3;
            const auto state = c + a * 8 + 4;
            store(0x22d12a, state, flags.logic(byte(0x22d12a, state) | 2, 1), 1);
            a = state;
            store(0x22d133, contact + 52, d);
        }
        slot = read(0x22d136, contact + 56);
        if (!equal(slot, d)) {
            push(0x22d13d, 1);
            call(0x22d13f, 0x22d144, 0x17a0f0);
            store(0x22d144, contact + 56, none);
        }
        slot = read(0x22d14b, contact + 60);
        if (!equal(slot, none)) {
            push(0x22d153, 1);
            call(0x22d155, 0x22d15a, 0x17a0f0);
            store(0x22d15a, contact + 60, none);
        }

        a = flags.logic(0, 4);
        if (!equal(half(0x22d163, contact + 8), a, 2)) {
            if (!equal(byte(0x22d16d, contact + 13), 255, 1)) {
                a = contact;
                call(0x22d175, 0x22d17a);
            } else {
                detach_lists();
            }
        }

        // Compact the signed-count array by moving the last member.
        a = read(0x22d25d, owner + 32);
        d = read(0x22d260, 0x52d690);
        contact = read(0x22d266, d + 68);
        a = flags.logic(a & 0xffff, 4);
        a = flags.shift(a, 6, 4);
        a = flags.plus(a, contact, 4);
        contact = sx16(half(0x22d273, a + 2));
        c = flags.logic(0, 4);
        test(contact);
        if (positive()) {
            slot = a + 4;
            do {
                if (equal(read(0x22d280, slot), id)) {
                    slot = read(0x22d296, a + contact * 4);
                    store(0x22d299, a + 4 + c * 4, slot);
                    store(0x22d29d, a + 2, flags.increment(half(0x22d29d, a + 2), 2, true), 2);
                    break;
                }
                id = sx16(half(0x22d284, a + 2));
                c = flags.increment(c, 4, false);
                slot = flags.plus(slot, 4, 4);
                equal(c, id);
                id = read(0x22d28e, stack + 32);
            } while (less());
        }
        a = read(0x22d2a1, owner + 32);
        slot = read(0x22d2a4, d + 68);
        c = flags.logic(a & 0xffff, 4);
        c = flags.shift(c, 6, 4);
        if (equal(half(0x22d2b2, c + slot + 2), 0, 2)) {
            call(0x22d2ba, 0x22d2bf, 0x16e8a0);
            store(0x22d2bf, owner + 32, none);
        }
        d = read(0x22d2c6, 0x52d68c);
        a = id;
        call(0x22d2ce, 0x22d2d3, 0x16e8a0);
        slot = pop(0x22d2d3);
        id = pop(0x22d2d4);
        owner = pop(0x22d2d5);
        contact = pop(0x22d2d6);
        stack = flags.plus(stack, 12, 4);
        finish(0x22d2da, 4);
    }

    void detach_lists() {
        auto &[a, c, d, contact, stack, owner, id, offset] = gp;
        equal(read(0x22d17f, owner + 140), a);
        store(0x22d185, stack + 20, a);
        if (positive()) {
            store(0x22d18b, stack + 16, a);
            do {
                offset = read(0x22d190, owner + 136);
                c = read(0x22d196, stack + 16);
                a = read(0x22d19a, offset + c + 8);
                offset = flags.plus(offset, c, 4);
                if (equal(a, id)) {
                    a = contact;
                    call(0x22d1a6, 0x22d1ab);
                    store(0x22d1ab, offset + 8, none);
                }
                a = read(0x22d1b2, stack + 20);
                d = read(0x22d1b6, stack + 16);
                c = read(0x22d1ba, owner + 140);
                a = flags.increment(a, 4, false);
                d = flags.plus(d, 72, 4);
                equal(a, c);
                store(0x22d1c6, stack + 20, a);
                store(0x22d1ca, stack + 16, d);
            } while (less());
        }
        a = read(0x22d1d0, owner + 128);
        offset = flags.logic(0, 4);
        equal(a, offset);
        store(0x22d1da, stack + 20, offset);
        if (!positive()) return;
        do {
            d = read(0x22d1e4, owner + 124);
            if (equal(read(0x22d1e7, offset + d + 4), id)) {
                c = 1;
                if (equal(half(0x22d1f2, contact + 8), c, 2)) {
                    s.set(0, byte(0x22d1f8, contact + 16), 1, 0);
                    if (equal(Byte(a), c, 1)) c = sx8(a);
                    a = sx8(a);
                    if (equal(c, a)) {
                        c = stack + 16;
                        push(0x22d20f, c);
                        d = stack + 28;
                        push(0x22d214, d);
                        push(0x22d215, id);
                        push(0x22d216, contact);
                        call(0x22d217, 0x22d21c, 0x22e390);
                        s.xmm[0] = scalar(0x22d21c, contact + 20);
                        c = contact;
                        call(0x22d223, 0x22d228, 0x22fe30);
                        a = read(0x22d228, stack + 16);
                        c = read(0x22d22c, stack + 24);
                        push(0x22d230, a);
                        push(0x22d231, c);
                        push(0x22d232, id);
                        call(0x22d233, 0x22d238, 0x22fea0);
                    }
                }
                store(0x22d238, contact + 8,
                      flags.increment(half(0x22d238, contact + 8), 2, true), 2);
                d = read(0x22d23c, owner + 124);
                store(0x22d23f, offset + d + 4, none);
            }
            a = read(0x22d247, stack + 20);
            c = read(0x22d24b, owner + 128);
            a = flags.increment(a, 4, false);
            offset = flags.plus(offset, 12, 4);
            equal(a, c);
            store(0x22d257, stack + 20, a);
        } while (less());
    }

    // 1E0A60. Collect at most three distinct material references on this
    // side, then compare the resulting normal to the other contacts.
    void contact_plane() {
        auto &[a, c, d, count, stack, frame, item, used] = gp;
        auto &x = s.xmm;
        push(0x1e0a60, frame);
        frame = stack;
        stack = flags.logic(stack & ~15u, 4);
        stack = flags.minus(stack, 52, 4);
        a = read(0x1e0a69, 0x474d04);
        c = read(0x1e0a6e, a);
        d = read(0x1e0a70, a + 4);
        a = read(0x1e0a73, a + 8);
        push(0x1e0a76, count);
        store(0x1e0a77, stack + 28, a);
        a = read(0x1e0a7b, frame + 16);
        count = read(0x1e0a7e, a + 140);
        push(0x1e0a84, item);
        push(0x1e0a85, used);
        used = flags.logic(0, 4);
        test(count);
        store(0x1e0a8a, stack + 20, used);
        store(0x1e0a8e, stack + 12, used);
        store(0x1e0a92, stack + 28, c);
        store(0x1e0a96, stack + 32, d);
        store(0x1e0a9a, stack + 24, count);
        const bool empty = !positive();
        if (!empty) collect_normals();
        if (empty || flags.zf) {
            used = read(0x1e0b50, frame + 8);
            item = read(0x1e0b53, used + 64);
            push(0x1e0b56, 0);
            call(0x1e0b58, 0x1e0b5d, 0x1d7660);
            x[0] = _mm_setzero_ps();
            fp::vw(s.memory, s.observe, at(0x1e0b60), used + 48, x[0]);
            store(0x1e0b64, used + 68, 0, 1);
            return end_plane(0x1e0b68);
        }
        normalize_plane();
        count_opposing();
        accumulate_vectors();
        write_plane();
    }

    void end_plane(Word site) {
        gp[7] = pop(site);
        gp[6] = pop(site + 1);
        gp[3] = pop(site + 2);
        gp[4] = gp[5];
        gp[5] = pop(site + 5);
        finish(site + 6, 12);
    }

    bool new_reference() {
        auto &[a, c, d, count, stack, frame, id, used] = gp;
        c = sx8(byte(0x1e0ac0, a + 69));
        if (!equal(c, read(0x1e0ac4, frame + 12)) || !test(byte(0x1e0ac9, a + 68) & 32, 1))
            return false;
        equal(used, 3);
        if (!less()) return false;
        c = read(0x1e0ad4, 0x4ecc10);
        c = read(0x1e0ada, c + 44);
        d = read(0x1e0add, a + 12);
        d = c + d * 8;
        c = flags.logic(0, 4);
        test(used);
        if (!positive()) return true;
        id = sx16(half(0x1e0ae9, d + 6));
        do {
            if (equal(id, read(0x1e0af0, stack + 52 + 4 * c))) return false;
            c = flags.increment(c, 4, false);
            equal(c, used);
        } while (less());
        return true;
    }

    void collect_normals() {
        auto &[a, c, d, count, stack, frame, id, used] = gp;
        auto &x = s.xmm;
        a = read(0x1e0aa4, a + 136);
        x[3] = scalar(0x1e0aaa, stack + 36);
        x[2] = scalar(0x1e0ab0, stack + 32);
        x[4] = scalar(0x1e0ab6, stack + 28);
        store(0x1e0abc, stack + 16, count);
        do {
            if (new_reference()) {
                x[0] = scalar(0x1e0afb, a + 40);
                d = sx16(half(0x1e0b00, d + 6));
                x[4] = x[0] = sum(x[0], x[4]);
                x[0] = scalar(0x1e0b0b, a + 44);
                x[2] = x[0] = sum(x[0], x[2]);
                x[0] = scalar(0x1e0b17, a + 48);
                x[0] = sum(x[0], x[3]);
                store(0x1e0b20, stack + 52 + used * 4, d);
                x[3] = x[0];
                used = flags.increment(used, 4, false);
            }
            c = read(0x1e0b28, stack + 16);
            a = flags.plus(a, 72, 4);
            c = flags.increment(c, 4, true);
            store(0x1e0b30, stack + 16, c);
        } while (!flags.zf);
        test(used);
        store(0x1e0b38, stack + 20, used);
        store(0x1e0b3c, stack + 36, sse::bits(x[3]));
        store(0x1e0b42, stack + 32, sse::bits(x[2]));
        store(0x1e0b48, stack + 28, sse::bits(x[4]));
    }

    // Extended precision lengths are tested against epsilon before spill
    // rounding, but the reciprocal uses the value actually in the stack slot.
    void square(Word pc, Word address) {
        s.fp.st(0) = fp::mul(s.fp.st(0), extended(pc, address));
    }
    void add_pop() {
        s.fp.st(1) = fp::add(s.fp.st(1), s.fp.st(0));
        s.fp.pop();
    }
    bool tiny_length(Word slot, Word store_pc, Word epsilon_pc) {
        add_pop();
        s.fp.st(0) = fp::root(s.fp.st(0));
        spill_top(store_pc, slot);
        s.fp.st(0) = std::fabs(s.fp.st(0));
        s.fp.push(extended(epsilon_pc, 0x46a0ec));
        s.compare_and_pop(s.fp.st(1));
        s.fp.pop();
        return above();
    }
    void normalize_plane() {
        auto &[a, c, d, count, stack, frame, item, used] = gp;
        auto &x = s.xmm;
        s.fp.push(extended(0x1e0b71, stack + 36));
        square(0x1e0b75, stack + 36);
        s.fp.push(extended(0x1e0b79, stack + 32));
        square(0x1e0b7d, stack + 32);
        add_pop();
        s.fp.push(extended(0x1e0b83, stack + 28));
        square(0x1e0b87, stack + 28);
        if (tiny_length(stack + 16, 0x1e0b8f, 0x1e0b95)) {
            a = read(0x1e0bc3, 0x474d10);
            c = read(0x1e0bc8, a);
            d = read(0x1e0bca, a + 4);
            a = read(0x1e0bcd, a + 8);
            store(0x1e0bd0, stack + 28, c);
            x[0] = scalar(0x1e0bd4, stack + 28);
            store(0x1e0bda, stack + 32, d);
            x[2] = scalar(0x1e0bde, stack + 32);
            store(0x1e0be4, stack + 36, a);
            x[1] = scalar(0x1e0be8, stack + 36);
        } else {
            x[1] = scalar(0x1e0ba1, 0x46a0d0);
            x[1] = ratio(x[1], scalar(0x1e0ba9, stack + 16));
            x[0] = x[1];
            x[2] = product(x[2], x[1]);
            x[3] = product(x[3], x[1]);
            x[0] = product(x[0], x[4]);
            x[1] = x[3];
        }
    }

    // TU1.5 evaluates the second vector of each group and the tail in
    // (z + x) + y order. Other vectors use (z + y) + x. Keep the order
    // and the original moment of the second read of the side index.
    struct DotSites { Word flags, z, second, third, increment; };
    void opposing(Word side, Word center, bool x_second, DotSites sites) {
        if (!flags.zf || test(byte(sites.flags, side) & 32, 1)) return;
        auto &x = s.xmm;
        x[4] = scalar(sites.z, center + 4);
        x[5] = scalar(sites.second, x_second ? center - 4 : center);
        x[5] = product(x[5], x[x_second ? 0 : 2]);
        x[4] = product(x[4], x[1]);
        x[4] = sum(x[4], x[5]);
        x[5] = scalar(sites.third, x_second ? center : center - 4);
        x[5] = product(x[5], x[x_second ? 2 : 0]);
        x[4] = sum(x[4], x[5]);
        flags.scalar_compare(x[4], x[3], false);
        if (above()) {
            const Word slot = gp[4] + 12;
            store(sites.increment, slot, flags.increment(read(sites.increment, slot), 4, false));
        }
    }
    void count_opposing() {
        auto &[a, c, d, count, stack, frame, scanned, side] = gp;
        s.xmm[3] = scalar(0x1e0bee, 0x46a130);
        scanned = flags.logic(0, 4);
        equal(count, 4);
        if (!less()) {
            c = read(0x1e0c01, frame + 16);
            a = read(0x1e0c04, c + 136);
            c = count - 4;
            d = a + 68;
            c = flags.right(c, 2, 4, false);
            a = flags.plus(a, 116, 4);
            c = flags.increment(c, 4, false);
            scanned = c * 4;
            do {
                count = sx8(byte(0x1e0c20, d + 1));
                side = read(0x1e0c24, frame + 12);
                equal(count, side);
                opposing(d, a - 72, false, {0x1e0c2b, 0x1e0c30, 0x1e0c35, 0x1e0c46, 0x1e0c58});
                count = sx8(byte(0x1e0c5c, a + 25));
                equal(count, side);
                opposing(a + 24, a, true, {0x1e0c64, 0x1e0c6a, 0x1e0c6f, 0x1e0c80, 0x1e0c91});
                count = sx8(byte(0x1e0c95, a + 97));
                equal(count, side);
                opposing(a + 96, a + 72, false, {0x1e0c9d, 0x1e0ca3, 0x1e0ca8, 0x1e0cb9, 0x1e0ccb});
                count = sx8(byte(0x1e0ccf, a + 169));
                equal(count, side);
                opposing(a + 168, a + 144, false, {0x1e0cda, 0x1e0ce3, 0x1e0ceb, 0x1e0cff, 0x1e0d14});
                d = flags.plus(d, 288, 4);
                a = flags.plus(a, 288, 4);
                c = flags.increment(c, 4, true);
            } while (!flags.zf);
            count = read(0x1e0d2a, stack + 24);
            side = read(0x1e0d2e, stack + 20);
        }
        equal(scanned, count);
        if (!less()) return;
        a = read(0x1e0d36, frame + 16);
        a = read(0x1e0d39, a + 136);
        d = scanned * 9;
        count = flags.minus(count, scanned, 4);
        a += 44 + d * 8;
        c = count;
        do {
            d = sx8(byte(0x1e0d50, a + 25));
            equal(d, read(0x1e0d54, frame + 12));
            opposing(a + 24, a, true, {0x1e0d59, 0x1e0d5f, 0x1e0d64, 0x1e0d75, 0x1e0d86});
            a = flags.plus(a, 72, 4);
            c = flags.increment(c, 4, true);
        } while (!flags.zf);
    }

    void accumulate_vectors() {
        auto &[a, c, d, vector, stack, frame, index, used] = gp;
        auto &x = s.xmm;
        a = read(0x1e0d90, 0x474d04);
        c = read(0x1e0d95, a);
        d = read(0x1e0d97, a + 4);
        a = read(0x1e0d9a, a + 8);
        x[0] = _mm_setzero_ps();
        index = flags.logic(0, 4);
        test(used);
        store(0x1e0da4, stack + 16, sse::bits(x[0]));
        store(0x1e0daa, stack + 28, c);
        store(0x1e0dae, stack + 32, d);
        store(0x1e0db2, stack + 36, a);
        if (!positive()) return;
        do {
            a = read(0x1e0dc0, stack + 52 + index * 4);
            vector = stack + 40;
            call(0x1e0dc8, 0x1e0dcd, 0x184c50);
            if (!test(Byte(a), 1)) {
                c = read(0x1e0dd1, 0x474d04);
                d = read(0x1e0dd7, c);
                a = read(0x1e0dd9, c + 4);
                c = read(0x1e0ddc, c + 8);
                store(0x1e0ddf, stack + 40, d);
                store(0x1e0de3, stack + 44, a);
                store(0x1e0de7, stack + 48, c);
            }
            s.fp.push(extended(0x1e0deb, stack + 48));
            x[0] = scalar(0x1e0def, stack + 40);
            square(0x1e0df5, stack + 48);
            x[0] = sum(x[0], scalar(0x1e0df9, stack + 28));
            s.fp.push(extended(0x1e0dff, stack + 44));
            store(0x1e0e03, stack + 28, sse::bits(x[0]));
            square(0x1e0e09, stack + 44);
            x[0] = scalar(0x1e0e0d, stack + 44);
            x[0] = sum(x[0], scalar(0x1e0e13, stack + 32));
            store(0x1e0e19, stack + 32, sse::bits(x[0]));
            add_pop();
            x[0] = scalar(0x1e0e21, stack + 48);
            s.fp.push(extended(0x1e0e27, stack + 40));
            x[0] = sum(x[0], scalar(0x1e0e2b, stack + 36));
            square(0x1e0e31, stack + 40);
            index = flags.increment(index, 4, false);
            equal(index, used);
            store(0x1e0e38, stack + 36, sse::bits(x[0]));
            add_pop();
            s.fp.st(0) = fp::root(s.fp.st(0));
            s.fp.st(0) = fp::add(s.fp.st(0), extended(0x1e0e42, stack + 16));
            spill_top(0x1e0e46, stack + 16);
            s.fp.pop();
        } while (less());
    }

    // Check the current property list each time, including after the
    // output write. The list and contact storage can alias.
    bool has_property(Word body, Word first_pc, Word entry_pc) {
        auto &[index, count, entry, vector, stack, frame, item, used] = gp;
        test(count);
        if (!positive()) return false;
        entry = read(first_pc, body + 48);
        do {
            if (equal(read(entry_pc, entry), 0x2003)) return true;
            index = flags.increment(index, 4, false);
            entry = flags.plus(entry, 8, 4);
            equal(index, count);
        } while (less());
        return false;
    }
    void write_plane() {
        auto &[a, c, d, b, stack, frame, item, used] = gp;
        auto &x = s.xmm;
        s.fp.push(extended(0x1e0e50, stack + 36));
        x[3] = scalar(0x1e0e54, stack + 36);
        square(0x1e0e5a, stack + 36);
        x[2] = scalar(0x1e0e5e, stack + 32);
        s.fp.push(extended(0x1e0e64, stack + 32));
        square(0x1e0e68, stack + 32);
        add_pop();
        s.fp.push(extended(0x1e0e6e, stack + 28));
        square(0x1e0e72, stack + 28);
        if (tiny_length(stack + 20, 0x1e0e7a, 0x1e0e80)) {
            x[4] = scalar(0x1e0eb0, stack + 28);
        } else {
            x[0] = scalar(0x1e0e8c, 0x46a0d0);
            x[0] = ratio(x[0], scalar(0x1e0e94, stack + 20));
            x[1] = x[0];
            x[4] = x[1] = product(x[1], scalar(0x1e0e9d, stack + 28));
            x[2] = product(x[2], x[0]);
            x[3] = product(x[3], x[0]);
        }
        c = read(0x1e0eb6, frame + 16);
        d = read(0x1e0eb9, c + 4);
        x[0] = scalar(0x1e0ebc, 0x46a0d0);
        d = flags.right(d, 18, 4, false);
        if (!test(d & 1, 1)) x[0] = scalar(0x1e0ecc, 0x46a104);
        x[0] = product(x[0], scalar(0x1e0ed4, stack + 16));
        a = read(0x1e0eda, frame + 8);
        d = read(0x1e0edd, stack + 12);
        test(d);
        x[1] = _mm_cvtsi32_ss(x[1], std::bit_cast<std::int32_t>(used));
        x[0] = ratio(x[0], x[1]);
        item = a + 48;
        x[1] = product(x[0], x[4]);
        store(0x1e0ef5, item, sse::bits(x[1]));
        x[2] = product(x[2], x[0]);
        x[3] = product(x[3], x[0]);
        x[0] = _mm_setzero_ps();
        store(0x1e0f04, item + 4, sse::bits(x[2]));
        store(0x1e0f09, item + 8, sse::bits(x[3]));
        store(0x1e0f0e, item + 12, sse::bits(x[0]));

        if (flags.zf) {
            store(0x1e0f19, a + 68, 1, 1);
            c = read(0x1e0f1d, c + 4);
            c = flags.right(c, 18, 4, false);
            if (!test(c & 1, 1)) return install_plane();
            item = read(0x1e0f28, a + 64);
            c = read(0x1e0f2b, item + 52);
            used = flags.logic(0, 4);
            a = flags.logic(0, 4);
            if (has_property(item, 0x1e0f3a, 0x1e0f40)) {
                push(0x1e0f55, 0x2003);
                d = stack + 28;
                push(0x1e0f5e, d);
                c = item;
                call(0x1e0ff3, 0x1e0ff8);
            }
        } else {
            item = read(0x1e0fc0, a + 64);
            store(0x1e0fc3, a + 68, 2, 1);
            c = read(0x1e0fc7, item + 52);
            used = flags.logic(0, 4);
            a = flags.logic(0, 4);
            if (has_property(item, 0x1e0fd2, 0x1e0fd5)) {
                push(0x1e0fe7, 0x2003);
                c = stack + 28;
                push(0x1e0ff0, c);
                c = item;
                call(0x1e0ff3, 0x1e0ff8);
            }
        }
        push(0x1e0ff8, used);
        c = item;
        push(0x1e0ffb, 0x2003);
        call(0x1e1000, 0x1e1005);
        end_plane(0x1e1005);
    }

    void install_plane() {
        auto &[a, c, d, b, stack, frame, plane, body] = gp;
        body = read(0x1e0f64, a + 64);
        c = read(0x1e0f67, body + 52);
        a = flags.logic(0, 4);
        if (has_property(body, 0x1e0f70, 0x1e0f73)) {
            push(0x1e0f99, 0x2003);
            a = stack + 28;
            push(0x1e0fa2, a);
            c = body;
            call(0x1e0fa5, 0x1e0faa);
        } else if (std::bit_cast<std::int32_t>(c) > 0) {
            // A nonempty list without the key uses its own add site.
            // An empty list joins the add following property removal.
            push(0x1e0f83, plane);
            c = body;
            push(0x1e0f86, 0x2003);
            call(0x1e0f8b, 0x1e0f90);
            return end_plane(0x1e0f90);
        }
        push(0x1e0faa, plane);
        c = body;
        push(0x1e0fad, 0x2003);
        call(0x1e0fb2, 0x1e0fb7);
        end_plane(0x1e0fb7);
    }
};

template<Word canonical, Word first, Word last, class State, class Method>
Word run(State &s, typename Queries<State>::Child child, Method method) {
    Observed<State> frame{{s, child, first, last, first - canonical}};
    if (force_reference(canonical) || !frame.admit()) return none;
    try {
        method(frame);
        return 0;
    } catch (Resume resume) {
        return resume.pc;
    }
}
} // namespace halo2::native_frame_world_observed
