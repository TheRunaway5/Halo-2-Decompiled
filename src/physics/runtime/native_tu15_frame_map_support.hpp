#pragma once

#include "physics/runtime/native_tu15_frame_constraint_listeners.hpp"
#include <cstdlib>

namespace halo2::native_frame_map_support {
using namespace native_frame_world_queries;

inline bool reference_mode() {
    static const bool value = [] {
        const auto *p = std::getenv("HALO2_REFERENCE_FRAME_MAP_SUPPORT");
        return p && *p;
    }();
    return value;
}

template<class State> struct Frame : native_frame_constraints::Listeners<State> {
    using Base = native_frame_constraints::Listeners<State>;
    using Base::gp;
    using Base::s;
    using Base::flags;
    using Base::read;
    using Base::store;
    using Base::push;
    using Base::pop;
    using Base::finish;
    using Base::call;
    using Base::test;
    using Base::equal;

    Word byte(Word site, Word address) { return this->template read<Byte>(site, address); }
    using Base::half;
    Word signed_half(Word site, Word address) {
        return Word(std::int32_t(std::bit_cast<std::int16_t>(Half(half(site, address)))));
    }
    bool less() const { return flags.sf != flags.of; }
    bool greater() const { return !flags.zf && !less(); }

    // Each call reads and publishes the live monitor cursor anew. A real
    // timestamp provider can change tracing or throw between the two stores.
    void monitor(bool opening) {
        auto &buffer = gp[1];
        buffer = read(opening ? 0x2f5e6c : 0x2f5f32, 0x48c974);
        flags.minus(buffer, read(opening ? 0x2f5e72 : 0x2f5f38, 0x48c978), 4);
        if (opening) {
            push(0x2f5e78, gp[3]);
            push(0x2f5e79, gp[6]);
            push(0x2f5e7a, gp[7]);
        }
        if (!flags.cf) return;
        store(opening ? 0x2f5e7d : 0x2f5f40, buffer, opening ? 0x41cc0c : 0x41c394);
        this->at(opening ? 0x2f5e83 : 0x2f5f46);
        if (!s.services.timestamp_counter)
            throw std::runtime_error("Required original contact RDTSC owner unavailable");
        const auto stamp = s.services.timestamp_counter();
        gp[0] = Word(stamp);
        gp[2] = Word(stamp >> 32u);
        if (!this->admit()) throw Resume{opening ? 0x2f5e85u : 0x2f5f48u};
        store(opening ? 0x2f5e85 : 0x2f5f48, gp[4] + 24, gp[0]);
        auto &low = gp[opening ? 0 : 2];
        low = read(opening ? 0x2f5e89 : 0x2f5f4c, gp[4] + 24);
        store(opening ? 0x2f5e8d : 0x2f5f50, buffer + 4, low);
        buffer = flags.plus(buffer, 12, 4);
        store(opening ? 0x2f5e93 : 0x2f5f56, 0x48c974, buffer);
    }

    // 2F5E60. Apply the live collection filter before asking for each
    // shape. Children can rebind the vtables and the collision dispatcher.
    void collection() {
        auto &[value, method, argument, input, stack, frame, shapes, key] = gp;
        push(0x2f5e60, frame);
        frame = stack;
        stack = flags.logic(stack & ~15u, 4);
        stack = flags.minus(stack, 0x124, 4);
        monitor(true);
        value = read(0x2f5e99, frame + 8);
        method = read(0x2f5e9c, value + 8);
        argument = read(0x2f5e9f, frame + 12);
        shapes = read(0x2f5ea2, value);
        store(0x2f5ea4, stack + 40, method);
        method = read(0x2f5ea8, argument);
        store(0x2f5eaa, stack + 44, value);
        value = read(0x2f5eae, method);
        call(0x2f5eb0, 0x2f5eb3, read(0x2f5eb0, value + 20));
        argument = read(0x2f5eb3, shapes);
        method = shapes;
        store(0x2f5eb7, stack + 24, value);
        call(0x2f5ebb, 0x2f5ebe, read(0x2f5ebb, argument + 44));
        key = value;
        if (!equal(key, none)) {
            input = read(0x2f5ec5, frame + 16);
            do {
                argument = read(0x2f5ec8, frame + 8);
                method = read(0x2f5ecb, input + 4);
                value = read(0x2f5ece, method);
                push(0x2f5ed0, key);
                push(0x2f5ed1, shapes);
                push(0x2f5ed2, argument);
                argument = read(0x2f5ed3, frame + 12);
                push(0x2f5ed6, argument);
                push(0x2f5ed7, input);
                argument = stack + 0x33;
                push(0x2f5edc, argument);
                call(0x2f5edd, 0x2f5edf, read(0x2f5edd, value));
                if (!equal(byte(0x2f5edf, value), 0, 1)) {
                    value = read(0x2f5ee4, shapes);
                    method = stack + 48;
                    push(0x2f5eea, method);
                    push(0x2f5eeb, key);
                    method = shapes;
                    call(0x2f5eee, 0x2f5ef1, read(0x2f5eee, value + 52));
                    store(0x2f5ef1, stack + 32, value);
                    store(0x2f5ef5, stack + 36, key);
                    argument = read(0x2f5ef9, value);
                    method = value;
                    call(0x2f5efd, 0x2f5f00, read(0x2f5efd, argument + 20));
                    argument = read(0x2f5f00, frame + 20);
                    method = read(0x2f5f03, stack + 24);
                    push(0x2f5f07, argument);
                    argument = read(0x2f5f08, frame + 12);
                    push(0x2f5f0b, input);
                    push(0x2f5f0c, argument);
                    value = flags.shift(value, 5, 4);
                    argument = stack + 44;
                    value = flags.plus(value, method, 4);
                    method = read(0x2f5f16, input);
                    push(0x2f5f18, argument);
                    call(0x2f5f19, 0x2f5f20, read(0x2f5f19, method + value * 4 + 0x218c));
                    stack = flags.plus(stack, 16, 4);
                }
                value = read(0x2f5f23, shapes);
                push(0x2f5f25, key);
                method = shapes;
                call(0x2f5f28, 0x2f5f2b, read(0x2f5f28, value + 48));
                key = value;
            } while (!equal(key, none));
        }
        monitor(false);
        key = pop(0x2f5f5c);
        shapes = pop(0x2f5f5d);
        input = pop(0x2f5f5e);
        stack = frame;
        frame = pop(0x2f5f61);
        finish(0x2f5f62);
    }

    // 2F2930 and 2F6390. The collector is embedded in the live exception
    // frame. Preserve both the previous FS link and the unwinding state.
    template<Word entry> void closest() {
        static_assert(entry == 0x2f2930 || entry == 0x2f6390);
        auto &[result, collector, third, saved, stack, frame, first, second] = gp;
        push(entry, none);
        push(entry + 2, entry == 0x2f2930 ? 0x37e548 : 0x37e7c8);
        result = read(entry + 7, s.fs_base);
        push(entry + 13, result);
        store(entry + 14, s.fs_base, stack);
        stack = flags.minus(stack, 12, 4);
        result = read(entry + 24, stack + 40);
        store(entry + 28, stack + 4, 0x7f7fffff);
        store(entry + 36, stack, 0x41ca30);
        store(entry + 43, stack + 8, result);
        third = read(entry + 47, stack + 36);
        result = read(entry + 51, stack + 28);
        collector = stack;
        push(entry + 58, collector);
        collector = read(entry + 59, stack + 36);
        push(entry + 63, third);
        push(entry + 64, result);
        push(entry + 65, collector);
        store(entry + 66, stack + 36, 0);
        call(entry + 74, entry + 79);
        collector = read(entry + 79, stack + 28);
        store(entry + 83, s.fs_base, collector);
        stack = flags.plus(stack, 40, 4);
        finish(entry + 93);
    }

    // A destination can overlap the source. TU1.5 writes the diagonal and
    // padding before reading the off-diagonal entries in pair order.
    void transpose() {
        auto &source = gp[0];
        const auto &destination = gp[1];
        auto &value = gp[2];
        source = read(0x2e4820, gp[4] + 4);
        const auto copy = [&](Word pc, Word write, Word from, Word to) {
            value = read(pc, source + from);
            store(write, destination + to, value);
        };
        copy(0x2e4824, 0x2e4826, 0, 0);
        copy(0x2e4828, 0x2e482b, 20, 20);
        copy(0x2e482e, 0x2e4831, 40, 40);
        value = flags.logic(0, 4);
        store(0x2e4836, destination + 12, value);
        store(0x2e4839, destination + 28, value);
        store(0x2e483c, destination + 44, value);
        copy(0x2e483f, 0x2e4842, 16, 4);
        copy(0x2e4845, 0x2e4848, 4, 16);
        copy(0x2e484b, 0x2e484e, 32, 8);
        copy(0x2e4851, 0x2e4854, 8, 32);
        copy(0x2e4857, 0x2e485a, 36, 24);
        source = read(0x2e485d, source + 24);
        store(0x2e4860, destination + 36, source);
        finish(0x2e4863, 4);
    }

    // Initialize the transform shape in the original store order. An
    // observed write or an alias can change the child before the retain.
    void transform_shape() {
        auto &[shape, child, data, saved, stack, frame, first, second] = gp;
        push(0x2e88b0, frame);
        frame = stack;
        shape = child;
        child = read(0x2e88b5, frame + 8);
        store(0x2e88b8, shape + 12, child);
        store(0x2e88bb, shape + 6, 1, 2);
        store(0x2e88c1, shape + 8, 0);
        store(0x2e88c8, shape, 0x461488);
        s.xmm[0] = _mm_setzero_ps();
        const auto clear = [&](Word pc, Word offset) {
            physics_step_detail::vw(s.memory, s.observe, this->at(pc), shape + offset, s.xmm[0]);
        };
        clear(0x2e88d1, 16);
        clear(0x2e88d5, 32);
        clear(0x2e88d9, 48);
        child = 0x3f800000;
        store(0x2e88e2, shape + 16, child);
        store(0x2e88e5, shape + 36, child);
        store(0x2e88e8, shape + 56, child);
        clear(0x2e88eb, 64);
        child = read(0x2e88ef, shape + 12);
        stack = flags.logic(stack & ~15u, 4);
        store(0x2e88f5, child + 6, flags.increment(half(0x2e88f5, child + 6), 2, false), 2);
        stack = frame;
        frame = pop(0x2e88fb);
        finish(0x2e88fc, 4);
    }

    void sphere() {
        auto &[code, query, center, saved, stack, frame, first, second] = gp;
        push(0x2e9610, frame);
        frame = stack;
        stack = flags.logic(stack & ~15u, 4);
        stack = flags.minus(stack, 32, 4);
        code = read(0x2e9619, frame + 12);
        center = read(0x2e961c, frame + 8);
        push(0x2e961f, code);
        code = read(0x2e9620, query + 16);
        push(0x2e9623, center);
        push(0x2e9624, code);
        query = stack + 12;
        call(0x2e9629, 0x2e962e);
        stack = frame;
        frame = pop(0x2e9630);
        finish(0x2e9631, 8);
    }

    // First round to a stored float, then apply the current x87 FISTP
    // rounding. The result and temporary words can be read by observers.
    void scale_and_spill(Word pc) {
        auto &fp = s.fp;
        const auto stack = gp[4];
        fp.st(0) = physics_step_detail::mul(fp.st(0), extended(pc, gp[0] + 12));
        store(pc + 3, stack + 52, std::bit_cast<Word>(physics_step_detail::spill(fp.st(0))));
        fp.pop();
        fp.push(extended(pc + 7, stack + 52));
        store(pc + 11, stack + 60, physics_contact_runtime_detail::integer_spill(fp.st(0)));
        fp.pop();
    }
    long double extended(Word pc, Word address) {
        return physics_step_detail::ext(std::bit_cast<float>(read(pc, address)));
    }

    // The three center coordinates round down by one after conversion.
    // The radius has no translation and retains the unadjusted integer.
    void quantize() {
        auto &[code, query, center, saved, stack, frame, node, fixed] = gp;
        auto &fp = s.fp;
        stack = flags.minus(stack, 40, 4);
        center = read(0x30a963, stack + 52);
        code = read(0x30a967, stack + 44);
        store(0x30a96b, query, center);
        center = read(0x30a96d, stack + 48);
        for (Word i = 0; i < 3; ++i) {
            const Word offset = 4 * i;
            fp.push(extended(i ? 0x30a991 + 29 * (i - 1) : 0x30a971, center + offset));
            if (!i) push(0x30a973, node);
            const auto translation = extended(i ? 0x30a994 + 29 * (i - 1) : 0x30a974, code + offset);
            fp.st(0) = physics_step_detail::sub(fp.st(0), translation);
            if (!i) {
                push(0x30a976, fixed);
                node = code + 48;
            }
            const Word scale = i ? 0x30a997 + 29 * (i - 1) : 0x30a97a;
            scale_and_spill(scale);
            fixed = read(scale + 15, stack + 60);
            fixed = flags.increment(fixed, 4, true);
            store(scale + 20, query + 16 + offset, fixed);
        }
        fp.push(extended(0x30a9cb, center + 12));
        scale_and_spill(0x30a9ce);
        center = signed_half(0x30a9dd, query + 18);
        code = read(0x30a9e1, stack + 60);
        store(0x30a9e5, query + 28, code);
        code = flags.right(code, 16, 4, true);
        store(0x30a9eb, stack + 8, center);
        center = signed_half(0x30a9ef, query + 22);
        code = flags.increment(code, 4, false);
        store(0x30a9f4, stack + 20, code);
        code = flags.logic(0, 4);
        store(0x30a9fa, stack + 12, center);
        center = signed_half(0x30a9fe, query + 26);
        store(0x30aa02, stack + 24, code);
        store(0x30aa06, stack + 28, code);
        store(0x30aa0a, stack + 32, code);
        store(0x30aa0e, stack + 36, code);
        store(0x30aa12, stack + 44, code);
        push(0x30aa16, node);
        code = stack + 12;
        push(0x30aa1b, code);
        store(0x30aa1c, stack + 24, center);
        store(0x30aa20, stack + 48, 16);
        call(0x30aa28, 0x30aa2d);
        fixed = pop(0x30aa2d);
        node = pop(0x30aa2e);
        stack = flags.plus(stack, 40, 4);
        finish(0x30aa32, 12);
    }

    __m128 vector(Word site, Word address) {
        this->at(site);
        return fp::v(s.memory, address);
    }
    void publish(Word site, Word address, __m128 row) {
        fp::vw(s.memory, s.observe, this->at(site), address, row);
    }
    void object_shape();
    void transform_agent();
    void retire_render_row();
    void seed_block();
    void attach_effect();
    bool resolve_effect();
    void allocate_effect();

    template<class Branch> void traverse(Branch branch);
};

template<Word first, Word last, class State, class Method>
Word run(State &s, typename Queries<State>::Child child, Method method) {
    Frame<State> frame{{{s, child, first, last, 0}}};
    if (reference_mode() || !frame.admit()) return none;
    try {
        method(frame);
        return 0;
    } catch (Resume resume) {
        return resume.pc;
    }
}
} // namespace halo2::native_frame_map_support

#include "physics/runtime/native_tu15_frame_map_support_sphere.hpp"
#include "physics/runtime/native_tu15_frame_map_support_shapes.hpp"
#include "physics/runtime/native_tu15_frame_map_support_weather.hpp"
