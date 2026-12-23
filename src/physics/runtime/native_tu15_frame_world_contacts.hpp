#pragma once

#include "physics/runtime/native_tu15_frame_constraint_listeners.hpp"
#include "physics/runtime/native_tu15_frame_contact_key.hpp"
#include <cstdlib>

namespace halo2::native_frame_world_contacts {
using namespace native_frame_world_queries;

inline bool reference_mode() {
    static const bool value = [] {
        const auto *p = std::getenv("HALO2_REFERENCE_FRAME_WORLD_CONTACTS");
        return p && *p;
    }();
    return value;
}

template<class State> struct Contacts : native_frame_constraints::Listeners<State> {
    using Base = native_frame_constraints::Listeners<State>;
    using Base::s;
    using Base::gp;
    using Base::flags;
    using Base::read;
    using Base::store;
    using Base::push;
    using Base::pop;
    using Base::finish;
    using Base::call;
    using Base::equal;
    using Base::test;

    Word byte(Word site, Word address) { return this->template read<Byte>(site, address); }
    using Base::half;
    Word signed_half(Word site, Word address) {
        return Word(std::int32_t(std::bit_cast<std::int16_t>(Half(half(site, address)))));
    }
    Word signed_byte(Word site, Word address) {
        return Word(std::int32_t(std::bit_cast<std::int8_t>(Byte(byte(site, address)))));
    }
    bool less() const { return flags.sf != flags.of; }
    void low(unsigned reg, Word value) { s.set(reg, value, 1, 0); }
    bool above(__m128 left, __m128 right) {
        flags.scalar_compare(left, right, false);
        return !flags.cf && !flags.zf;
    }
    bool unordered_or_different(__m128 left, __m128 right) {
        flags.scalar_compare(left, right, true);
        s.set(0, flags.bits() | 2u, 1, 8);
        flags.logic((gp[0] >> 8) & 0x44, 1);
        return flags.pf;
    }
    __m128 scalar(Word site, Word address) {
        return sse::scalar(read(site, address));
    }
    static void divide(__m128 &left, __m128 right) {
        left = _mm_move_ss(left, sse::scalar(sse::divide(sse::bits(left), sse::bits(right))));
    }

    // 184D30. Reject a very small operand, then test the ratio against both
    // live bounds. Preserve the incoming high lanes, AH and unordered flags.
    void ratio_allowed() {
        auto &x = s.xmm;
        x[2] = scalar(0x184d30, 0x46a180);
        if (!above(x[2], x[0]) && !above(x[2], x[1])) {
            divide(x[0], x[1]);
            x[1] = scalar(0x184d46, 0x55d700);
            if (!above(x[1], x[0])) {
                x[1] = scalar(0x184d53, 0x4500b4);
                if (!above(x[0], x[1])) x[1] = x[0];
            }
            if (unordered_or_different(x[1], x[0])) {
                low(0, 1);
                return finish(0x184d6e);
            }
        }
        low(0, flags.logic(0, 1));
        finish(0x184d71);
    }

    // 184D80. The default pair is published before deciding whether a
    // correction applies. Both output pointers may refer to the same field.
    void ratio_scale() {
        auto &x = s.xmm;
        auto &body = gp[0];
        body = read(0x184d80, body + 60);
        x[3] = scalar(0x184d83, body + 44);
        x[1] = _mm_setzero_ps();
        x[2] = scalar(0x184d8b, 0x46a0d0);
        if (unordered_or_different(x[3], x[1])) {
            x[0] = x[2];
            divide(x[0], x[3]);
        } else x[0] = x[1];
        body = read(0x184da8, gp[4] + 4);
        body = read(0x184dac, body + 60);
        x[3] = scalar(0x184daf, body + 44);
        if (unordered_or_different(x[3], x[1])) {
            x[1] = x[2];
            divide(x[1], x[3]);
        }
        x[3] = scalar(0x184dc4, 0x46a180);
        const bool small = above(x[3], x[0]);
        store(0x184dcf, gp[2], sse::bits(x[2]));
        store(0x184dd3, gp[1], sse::bits(x[2]));
        if (!small && !above(x[3], x[1])) {
            divide(x[0], x[1]);
            if (above(x[0], x[3])) {
                x[1] = scalar(0x184de7, 0x55d700);
                if (above(x[1], x[0])) {
                    divide(x[0], x[1]);
                    store(0x184df8, gp[2], sse::bits(x[0]));
                    store(0x184dfc, gp[1], sse::bits(x[2]));
                    return finish(0x184e00);
                }
                x[1] = scalar(0x184e01, 0x4500b4);
                if (above(x[0], x[1])) {
                    divide(x[1], x[0]);
                    store(0x184e12, gp[2], sse::bits(x[1]));
                    store(0x184e16, gp[1], sse::bits(x[2]));
                }
            }
        }
        finish(0x184e1a);
    }

    // 31F460. Match the body to the first contact before assigning its
    // coefficients. The method can change the published contact descriptor.
    void contact_material() {
        auto &[a, owner, b, saved, stack, frame, contact, item] = gp;
        owner = read(0x31f460, 0x48d1b0);
        stack = flags.minus(stack, 20, 4);
        push(0x31f469, contact);
        contact = read(0x31f46a, stack + 28);
        a = read(0x31f46e, contact + 16);
        contact = flags.plus(contact, 16, 4);
        if (equal(a, owner)) {
            owner = read(0x31f478, stack + 32);
            if (equal(owner, read(0x31f47c, contact + 12))) {
                a = read(0x31f481, stack + 44);
                b = read(0x31f485, stack + 40);
                store(0x31f489, stack + 4, a);
            } else {
                owner = read(0x31f48f, stack + 40);
                b = read(0x31f493, stack + 44);
                store(0x31f497, stack + 4, owner);
            }
            owner = read(0x31f49b, stack + 4);
            a = b;
            store(0x31f4a1, contact + 64, a);
            a = flags.logic(0, 4);
            store(0x31f4a6, stack + 8, a);
            store(0x31f4aa, stack + 12, a);
            store(0x31f4ae, stack + 20, a);
            store(0x31f4b2, contact + 68, owner);
            owner = read(0x31f4b5, contact + 20);
            a = stack + 8;
            push(0x31f4bc, a);
            store(0x31f4bd, stack + 32, b);
            store(0x31f4c1, stack + 20, 0x88);
            b = read(0x31f4c9, owner);
            push(0x31f4cb, contact);
            call(0x31f4cc, 0x31f4cf, read(0x31f4cc, b + 8));
            owner = read(0x31f4cf, 0x48cf90);
            store(0x31f4d5, contact, owner);
        }
        contact = pop(0x31f4d7);
        stack = flags.plus(stack, 20, 4);
        finish(0x31f4db);
    }

    void sort_pairs();
    void checked_match_key();
    void match_contact();
    bool within_limits();
    void unsubscribe();
    void queue_release();
    void allocate_contact();
    void bind_contact();
    void initialize_constraint();
    void allocate_pairs();
    void release_pairs();
    void queue_merge();
    void queue_pair();
    void reconcile_island();
    void publish_pairs();
    void add_pair();
    bool link_entities();
    void create_agent();
};

template<Word canonical, Word first, Word last, class State, class Method>
Word run(State &s, typename Queries<State>::Child child, Method method) {
    Contacts<State> frame{{{s, child, first, last, first - canonical}}};
    if (reference_mode() || !frame.admit()) return none;
    try {
        method(frame);
        return 0;
    } catch (Resume resume) {
        return resume.pc;
    }
}

// 22DEF0. Sign extend both hierarchy indices and the contact material.
// The nodes and groups are unsigned and the candidate material is a full
// word. A spatial match still goes through the final contact predicate.
template<class State> void Contacts<State>::checked_match_key() {
    auto &[result, first, second, contact, stack, saved, candidate, link] = gp;
    push(0x22def0, first);
    first = signed_half(0x22def1, candidate + 58);
    second = signed_half(0x22def5, contact + 156);
    push(0x22defc, saved);
    push(0x22defd, link);
    push(0x22defe, first);
    push(0x22deff, second);
    first = flags.logic(0, 4);
    first = byte(0x22df02, candidate + 56);
    second = flags.logic(0, 4);
    second = byte(0x22df07, contact + 14);
    result = read(0x22df0a, candidate + 4);
    saved = read(0x22df0d, candidate + 16);
    link = read(0x22df10, contact + 40);
    store(0x22df13, stack + 16, result);
    push(0x22df17, first);
    first = read(0x22df18, candidate + 52);
    push(0x22df1b, second);
    second = signed_byte(0x22df1c, contact + 13);
    push(0x22df20, first);
    push(0x22df21, second);
    first = flags.logic(0, 4);
    first = half(0x22df24, candidate + 24);
    second = flags.logic(0, 4);
    second = half(0x22df2a, candidate + 12);
    push(0x22df2e, first);
    first = flags.logic(0, 4);
    first = half(0x22df31, contact + 46);
    push(0x22df35, second);
    second = flags.logic(0, 4);
    second = half(0x22df38, contact + 44);
    push(0x22df3c, first);
    first = saved;
    push(0x22df3f, second);
    second = read(0x22df40, contact + 36);
    push(0x22df43, result);
    call(0x22df44, 0x22df49, 0x22e040);
}

template<class State> void Contacts<State>::match_contact() {
    if (!native_frame_contact_key::apply(*this)) checked_match_key();
    auto &[result, first, second, contact, stack, saved, candidate, link] = gp;
    bool found = false;
    if (test(Byte(result), 1)) {
        low(0, byte(0x22df51, stack + 16));
        if (!test(Byte(result), 1) || within_limits()) {
            result = read(0x22dfde, stack + 8);
            push(0x22dfe2, saved);
            call(0x22dfe3, 0x22dfe8);
            found = test(Byte(result), 1);
        }
    }
    const Word end = found ? 0x22dfec : 0x22dff4;
    link = pop(end);
    low(0, found ? 1 : flags.logic(0, 1));
    saved = pop(end + 3);
    first = pop(end + 4);
    finish(end + 5, 4);
}

template<class State> bool Contacts<State>::within_limits() {
    const auto contact = gp[3], candidate = gp[6];
    auto &x = s.xmm;
    const auto product = [](__m128 left, Word right) {
        return sse::scalar(sse::multiply(sse::bits(left), right));
    };
    const auto sum = [](__m128 left, __m128 right) {
        return sse::scalar(sse::add(sse::bits(left), sse::bits(right)));
    };
    const auto difference = [&](unsigned component, Word pc, Word offset) {
        x[component] = scalar(pc, candidate + 28 + offset);
        x[component] = sse::scalar(sse::subtract(sse::bits(x[component]),
                                                read(pc + 5, contact + 104 + offset)));
    };
    difference(1, 0x22df5d, 4);
    difference(0, 0x22df67, 0);
    difference(2, 0x22df71, 8);
    x[3] = product(x[1], sse::bits(x[1]));
    x[0] = product(x[0], sse::bits(x[0]));
    x[1] = product(x[2], sse::bits(x[2]));
    x[0] = sum(x[0], x[3]);
    x[0] = sum(x[0], x[1]);
    x[1] = scalar(0x22df95, 0x46a130);
    if (above(x[1], x[0])) return true;
    x[1] = scalar(0x22dfa2, 0x4500b4);
    if (!above(x[1], x[0])) return false;
    x[0] = scalar(0x22dfaf, contact + 100);
    x[0] = product(x[0], read(0x22dfb4, candidate + 48));
    x[1] = scalar(0x22dfb9, contact + 96);
    x[1] = product(x[1], read(0x22dfbe, candidate + 44));
    x[0] = sum(x[0], x[1]);
    x[1] = scalar(0x22dfc7, candidate + 40);
    x[1] = product(x[1], read(0x22dfcc, contact + 92));
    x[0] = sum(x[0], x[1]);
    return above(x[0], scalar(0x22dfd5, 0x56b170));
}

// 37CB20. Partition on the middle pair's two unsigned handle identifiers.
// The left half recurses through the real World entry. The right half
// advances the caller's lower bound in place, including for equal pivots.
template<class State> void Contacts<State>::sort_pairs() {
    auto &[right, current, primary, secondary, stack, frame, pairs, left] = gp;
    push(0x37cb20, frame);
    frame = stack;
    stack = flags.logic(stack & ~15u, 4);
    stack = flags.minus(stack, 20, 4);
    right = read(0x37cb29, frame + 16);
    push(0x37cb2c, secondary);
    push(0x37cb2d, pairs);
    pairs = read(0x37cb2e, frame + 8);
    push(0x37cb31, left);
    for (;;) {
        left = read(0x37cb32, frame + 12);
        current = flags.right(left + right, 1, 4, true);
        primary = read(0x37cb3a, pairs + current * 8);
        secondary = read(0x37cb3d, pairs + current * 8 + 4);
        store(0x37cb41, stack + 16, primary);
        store(0x37cb45, stack + 20, secondary);
        for (;;) {
            current = read(0x37cb50, stack + 16);
            primary = read(0x37cb54, current + 4);
            for (;;) {
                current = read(0x37cb57, pairs + left * 8);
                current = read(0x37cb5a, current + 4);
                flags.minus(current, primary, 4);
                if (flags.zf) {
                    current = read(0x37cb63, pairs + left * 8 + 4);
                    current = read(0x37cb67, current + 4);
                    flags.minus(current, read(0x37cb6a, secondary + 4), 4);
                    low(1, flags.cf);
                    if (!test(Byte(current), 1)) break;
                } else if (!flags.cf) break;
                left = flags.increment(left, 4, false);
            }
            for (;;) {
                current = read(0x37cb77, pairs + right * 8);
                current = read(0x37cb7a, current + 4);
                flags.minus(primary, current, 4);
                if (flags.zf) {
                    current = read(0x37cb83, pairs + right * 8 + 4);
                    secondary = read(0x37cb87, secondary + 4);
                    flags.minus(secondary, read(0x37cb8a, current + 4), 4);
                    low(1, flags.cf);
                    if (!test(Byte(current), 1)) break;
                } else if (!flags.cf) break;
                secondary = read(0x37cb94, stack + 20);
                right = flags.increment(right, 4, true);
            }
            flags.minus(right, left, 4);
            if (less()) break;
            if (!flags.zf) {
                secondary = read(0x37cba1, pairs + left * 8);
                current = read(0x37cba4, pairs + right * 8);
                primary = read(0x37cba7, pairs + right * 8 + 4);
                store(0x37cbab, pairs + right * 8, secondary);
                secondary = read(0x37cbae, pairs + left * 8 + 4);
                store(0x37cbb2, pairs + right * 8 + 4, secondary);
                store(0x37cbb6, pairs + left * 8, current);
                store(0x37cbb9, pairs + left * 8 + 4, primary);
            }
            right = flags.increment(right, 4, true);
            left = flags.increment(left, 4, false);
            flags.minus(left, right, 4);
            if (!flags.zf && !less()) break;
            secondary = read(0x37cb4b, stack + 20);
        }
        current = read(0x37cbc3, frame + 12);
        flags.minus(current, right, 4);
        if (less()) {
            primary = read(0x37cbca, frame + 20);
            push(0x37cbcd, primary);
            push(0x37cbce, right);
            push(0x37cbcf, current);
            push(0x37cbd0, pairs);
            call(0x37cbd1, 0x37cbd6);
            stack = flags.plus(stack, 16, 4);
        }
        right = read(0x37cbd9, frame + 16);
        flags.minus(left, right, 4);
        if (!less()) break;
        store(0x37cbe0, frame + 12, left);
    }
    left = pop(0x37cbe8);
    pairs = pop(0x37cbe9);
    secondary = pop(0x37cbea);
    stack = frame;
    frame = pop(0x37cbed);
    finish(0x37cbee);
}

} // namespace halo2::native_frame_world_contacts

#include "physics/runtime/native_tu15_frame_world_contacts_constraints.hpp"
#include "physics/runtime/native_tu15_frame_world_contacts_pairs.hpp"
#include "physics/runtime/native_tu15_frame_world_contacts_island.hpp"
