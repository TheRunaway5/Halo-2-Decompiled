#pragma once

#include "physics/runtime/native_tu15_backwash_live.hpp"
#include "physics/runtime/native_tu15_packed_sse.hpp"
#include "physics/runtime/native_tu15_solver_hull_basis_schedule.hpp"

namespace halo2::native_frame_callbacks {

struct LiveContactFrame : LiveSupportFrame {
    static constexpr Word buffer = 0x48c974, limit = 0x48c978;

    // 2F0F10. Test the wrapper first. Construct the narrow phase agent on
    // demand and release it as soon as the wrapper misses. Keep both
    // dispatch tables, the exception frame and all three timer records live.
    void process_wrapper_pair() {
        auto& [value, receiver, data, other, stack, frame, pair, agent] = gp;
        push(0x2f0f10, none);
        value = read(0x2f0f12, s.fs_base);
        push(0x2f0f18, 0x37e428);
        push(0x2f0f1d, value);
        store(0x2f0f1e, s.fs_base, sp);
        reserve(28);
        push(0x2f0f28, other);
        push(0x2f0f29, frame);
        push(0x2f0f2a, pair);
        pair = read(0x2f0f2b, limit);
        push(0x2f0f31, agent);
        agent = receiver;
        receiver = read(0x2f0f34, buffer);
        equal(receiver, pair);
        set_byte(0, flags.cf);
        if (test(Byte(value), 1)) stamp_query(0x2f0f43, 0x41cac8, 16);

        value = slot(0x2f0f5f, 60);
        receiver = read(0x2f0f63, value + 8);
        pair = read(0x2f0f66, value);
        save(0x2f0f68, 40, value);
        save(0x2f0f6c, 36, receiver);
        receiver = read(0x2f0f70, pair + 12);
        data = read(0x2f0f73, value + 4);
        save(0x2f0f76, 32, data);
        save(0x2f0f7a, 28, receiver);
        save(0x2f0f7e, 20, 0x41ca8c);
        store(0x2f0f86, sp + 24, 0, 1);
        frame = slot(0x2f0f8b, 68);
        other = slot(0x2f0f8f, 64);
        receiver = read(0x2f0f93, agent + 12);
        value = read(0x2f0f96, receiver);
        data = sp + 20;
        push(0x2f0f9c, data);
        push(0x2f0f9d, frame);
        push(0x2f0f9e, other);
        data = sp + 40;
        push(0x2f0fa3, data);
        save(0x2f0fa4, 68, 0);
        call(0x2f0fac, read(0x2f0fac, value + 4), 3);
        set_byte(0, byte(0x2f0faf, sp + 24));
        if (test(Byte(value), 1)) {
            receiver = read(0x2f0fbb, buffer);
            equal(receiver, read(0x2f0fc1, limit));
            if (flags.cf) stamp_query(0x2f0fc9, 0x41cac0, 60);
            data = slot(0x2f0fe5, 40);
            value = read(0x2f0fe9, data + 4);
            receiver = read(0x2f0fec, pair + 16);
            save(0x2f0fef, 32, value);
            value = read(0x2f0ff3, agent + 16);
            test(value);
            save(0x2f0ff8, 28, receiver);
            if (flags.zf) create_nested_agent();
            value = slot(0x2f103e, 72);
            receiver = read(0x2f1042, agent + 16);
            data = read(0x2f1045, receiver);
            push(0x2f1047, value);
            push(0x2f1048, frame);
            push(0x2f1049, other);
            value = sp + 40;
            push(0x2f104e, value);
            call(0x2f104f, read(0x2f104f, data + 16), 3);
        } else {
            receiver = read(0x2f1054, agent + 16);
            if (test(receiver)) {
                data = read(0x2f105b, receiver);
                call(0x2f105d, read(0x2f105d, data + 20), 3);
                store(0x2f1060, agent + 16, 0);
            }
        }
        receiver = read(0x2f1067, buffer);
        equal(receiver, read(0x2f106d, limit));
        agent = pop(0x2f1073);
        pair = pop(0x2f1074);
        frame = pop(0x2f1075);
        other = pop(0x2f1076);
        if (flags.cf) stamp_query(0x2f1079, 0x41cabc, 44);
        receiver = slot(0x2f1095, 28);
        store(0x2f1099, s.fs_base, receiver);
        release(40);
        finish(0x2f10a3, 16);
    }

    void create_nested_agent() {
        auto& [value, receiver, data, other, stack, frame, handler, agent] = gp;
        data = read(0x2f0ffe, agent + 8);
        value = read(0x2f1001, frame);
        save(0x2f1004, 68, data);
        data = read(0x2f1008, receiver);
        save(0x2f100a, 60, value);
        call(0x2f100e, read(0x2f100e, data + 20), 3);
        receiver = read(0x2f1011, other);
        handler = value;
        value = read(0x2f1015, receiver);
        call(0x2f1017, read(0x2f1017, value + 20), 3);
        data = slot(0x2f101a, 68);
        receiver = slot(0x2f101e, 60);
        push(0x2f1022, data);
        handler = plus(flags.shift(handler, 5, 4), value);
        handler = read(0x2f1028, receiver + 396 + handler * 4);
        push(0x2f102f, frame);
        value = sp + 36;
        push(0x2f1034, other);
        push(0x2f1035, value);
        call(0x2f1036, handler, 2);
        release(16);
        store(0x2f103b, agent + 16, value);
    }

    // 30BA80. First-hit collector used by the wrapper.
    void mark_hit() {
        store(0x30ba80, gp[1] + 4, 1, 1);
        finish(0x30ba84, 8);
    }

    // 2F8410. Use the cached simplex on the agent. A solver failure
    // reports the pair immediately. On success check both convex radii
    // using the x87 comparison bits, including unordered inputs.
    void query_cached_pair() {
        auto& [value, receiver, data, shape, stack, frame, first, second] = gp;
        push(0x2f8410, frame);
        frame = sp;
        sp = flags.logic(sp & ~15u, 4);
        reserve(468);
        value = read(0x2f841c, limit);
        push(0x2f8421, shape);
        save(0x2f8422, 16, receiver);
        receiver = read(0x2f8426, buffer);
        equal(receiver, value);
        push(0x2f842e, first);
        push(0x2f842f, second);
        if (flags.cf) stamp_query(0x2f8432, 0x41cd2c, 20);
        second = read(0x2f844e, frame + 12);
        first = read(0x2f8451, frame + 8);
        data = read(0x2f8454, second + 8);
        receiver = read(0x2f8457, second);
        value = read(0x2f8459, first + 8);
        shape = read(0x2f845c, first);
        data = plus(data, 32);
        push(0x2f8461, data);
        value = plus(value, 32);
        save(0x2f8465, 24, receiver);
        push(0x2f8469, value);
        receiver = sp + 56;
        call(0x2f846e);
        data = slot(0x2f8473, 24);
        receiver = sp + 32;
        push(0x2f847b, receiver);
        receiver = slot(0x2f847c, 24);
        data = plus(data, 12);
        push(0x2f8483, data);
        value = sp + 56;
        push(0x2f8488, value);
        push(0x2f8489, receiver);
        push(0x2f848a, shape);
        receiver = sp + 132;
        store(0x2f8492, sp + 144, 1, 1);
        call(0x2f849a);
        receiver = read(0x2f849f, limit);
        save(0x2f84a5, 28, value);
        value = read(0x2f84a9, buffer);
        equal(value, receiver);
        if (flags.cf) {
            receiver = value;
            stamp_query(0x2f84b4, 0x41c394, 24, 2);
        }
        value = slot(0x2f84d0, 28);
        Word restore = 0x2f8510;
        if (test(value)) {
            receiver = read(0x2f8506, frame + 20);
            value = read(0x2f8509, receiver);
            push(0x2f850b, second);
            push(0x2f850c, first);
            call(0x2f850d, read(0x2f850d, value + 4), 3);
        } else {
            s.fp.push(fp::ext(fp::f(slot(0x2f84d8, 44))));
            value = slot(0x2f84dc, 20);
            s.fp.st(0) = fp::sub(s.fp.st(0), fp::ext(fp::f(read(0x2f84e0, shape + 12))));
            s.fp.st(0) = fp::sub(s.fp.st(0), fp::ext(fp::f(read(0x2f84e3, value + 12))));
            s.fp.comparison(fp::ext(fp::f(read(0x2f84e6, 0x46a0e8))), 1);
            set_half(0, s.fp.word());
            test((value >> 8) & 5, 1);
            if (!flags.pf) {
                receiver = read(0x2f84f3, frame + 20);
                data = read(0x2f84f6, receiver);
                push(0x2f84f8, second);
                push(0x2f84f9, first);
                call(0x2f84fa, read(0x2f84fa, data + 4), 3);
                restore = 0x2f84fd;
            }
        }
        second = pop(restore);
        first = pop(restore + 1);
        shape = pop(restore + 2);
        sp = frame;
        frame = pop(restore + 5);
        finish(restore + 6, 16);
    }

    // Body links point to enclosing collidables. The caller preloads
    // the first link and the source carries both registers to the end.
    void follow_body(Word& body, Word& link, Word pc) {
        while (test(link)) {
            body = link;
            link = read(pc, body + 12);
        }
    }

    // 2F7820. Initialize the agent, resolve root bodies and cache both
    // shape types. Its caller uses these fields to install listeners.
    void initialize_agent() {
        auto& [value, receiver, data, saved, stack, frame, agent, other] = gp;
        push(0x2f7820, none);
        push(0x2f7822, 0x37e908);
        value = read(0x2f7827, s.fs_base);
        push(0x2f782d, value);
        store(0x2f782e, s.fs_base, sp);
        push(0x2f7835, receiver);
        value = slot(0x2f7836, 28);
        push(0x2f783a, agent);
        agent = receiver;
        push(0x2f783d, other);
        save(0x2f783e, 8, agent);
        store(0x2f7842, agent + 8, value);
        data = slot(0x2f7845, 28);
        store(0x2f7849, agent, 0x41cca4);
        receiver = read(0x2f784f, data + 12);
        test(receiver);
        save(0x2f7854, 20, 0);
        value = data;
        follow_body(value, receiver, 0x2f7862);
        other = slot(0x2f7869, 32);
        store(0x2f786d, agent + 12, value);
        receiver = read(0x2f7870, other + 12);
        value = other;
        follow_body(value, receiver, 0x2f7882);
        store(0x2f7889, agent + 16, value);
        receiver = read(0x2f788c, data);
        data = read(0x2f788e, receiver);
        call(0x2f7890, read(0x2f7890, data + 20), 3);
        store(0x2f7893, agent + 28, value);
        receiver = read(0x2f7896, other);
        value = read(0x2f7898, receiver);
        call(0x2f789a, read(0x2f789a, value + 20), 3);
        receiver = slot(0x2f789d, 12);
        store(0x2f78a1, agent + 32, value);
        other = pop(0x2f78a4);
        value = agent;
        agent = pop(0x2f78a7);
        store(0x2f78a8, s.fs_base, receiver);
        release(16);
        finish(0x2f78b2, 12);
    }

    // 2F78C0. Allocate and initialize the pair. Either or both shapes
    // can own a listener. Reload both body links for each notification.
    void allocate_agent() {
        auto& [value, receiver, data, shape, stack, agent, first, second] = gp;
        push(0x2f78c0, none);
        push(0x2f78c2, 0x37e92b);
        value = read(0x2f78c7, s.fs_base);
        push(0x2f78cd, value);
        store(0x2f78ce, s.fs_base, sp);
        push(0x2f78d5, receiver);
        receiver = read(0x2f78d6, 0x48c938);
        value = read(0x2f78dc, receiver);
        push(0x2f78de, shape);
        push(0x2f78df, agent);
        push(0x2f78e0, first);
        push(0x2f78e1, second);
        push(0x2f78e2, 26);
        push(0x2f78e4, 36);
        call(0x2f78e6, read(0x2f78e6, value + 16), 3);
        store(0x2f78e9, value + 4, 36, 2);
        save(0x2f78ef, 16, value);
        receiver = slot(0x2f78f3, 48);
        second = slot(0x2f78f7, 40);
        first = slot(0x2f78fb, 36);
        push(0x2f78ff, receiver);
        push(0x2f7900, second);
        push(0x2f7901, first);
        receiver = value;
        save(0x2f7904, 40, 0);
        call(0x2f790c);
        agent = value;
        equal(read(0x2f7913, agent + 28), 22);
        save(0x2f7917, 28, none);
        if (flags.zf) {
            value = read(0x2f7921, second + 12);
            test(value);
            shape = read(0x2f7926, first);
            data = second;
            follow_body(data, value, 0x2f7932);
            receiver = read(0x2f7939, first + 12);
            value = first;
            follow_body(value, receiver, 0x2f7944);
            push(0x2f794b, slot(0x2f794b, 44));
            receiver = read(0x2f794f, shape);
            push(0x2f7951, data);
            push(0x2f7952, value);
            value = receiver;
            receiver = shape;
            call(0x2f7957, read(0x2f7957, value + 40), 3);
            store(0x2f795a, agent + 20, shape);
        }
        if (equal(read(0x2f795d, agent + 32), 22)) {
            value = read(0x2f7963, first + 12);
            test(value);
            shape = read(0x2f7968, second);
            data = first;
            follow_body(data, value, 0x2f7972);
            value = second;
            second = read(0x2f797b, second + 12);
            if (test(second)) {
                receiver = second;
                follow_body(value, receiver, 0x2f7986);
            }
            receiver = slot(0x2f798d, 44);
            first = read(0x2f7991, shape);
            push(0x2f7993, receiver);
            push(0x2f7994, data);
            push(0x2f7995, value);
            receiver = shape;
            call(0x2f7998, read(0x2f7998, first + 40), 3);
            store(0x2f799b, agent + 24, shape);
        }
        receiver = slot(0x2f799e, 20);
        second = pop(0x2f79a2);
        first = pop(0x2f79a3);
        value = agent;
        agent = pop(0x2f79a6);
        shape = pop(0x2f79a7);
        store(0x2f79a8, s.fs_base, receiver);
        release(16);
        finish(0x2f79b2);
    }

    // 2F0DF0. Resolve the wrapper's coarse agent from the shape table.
    void initialize_wrapper() {
        auto& [value, receiver, data, manager, stack, input, agent, handler] = gp;
        push(0x2f0df0, none);
        push(0x2f0df2, 0x37e408);
        value = read(0x2f0df7, s.fs_base);
        push(0x2f0dfd, value);
        store(0x2f0dfe, s.fs_base, sp);
        reserve(20);
        push(0x2f0e08, manager);
        manager = slot(0x2f0e09, 52);
        push(0x2f0e0d, input);
        push(0x2f0e0e, agent);
        agent = receiver;
        push(0x2f0e11, handler);
        save(0x2f0e12, 16, agent);
        store(0x2f0e16, agent + 8, manager);
        value = slot(0x2f0e19, 52);
        input = slot(0x2f0e1d, 60);
        store(0x2f0e21, agent, 0x41ca9c);
        receiver = read(0x2f0e27, value + 8);
        data = read(0x2f0e2a, value);
        save(0x2f0e2c, 32, value);
        save(0x2f0e30, 28, receiver);
        receiver = read(0x2f0e34, data + 12);
        value = read(0x2f0e37, value + 4);
        data = read(0x2f0e3a, input);
        save(0x2f0e3d, 24, value);
        save(0x2f0e41, 20, receiver);
        value = read(0x2f0e45, receiver);
        save(0x2f0e47, 44, 0);
        save(0x2f0e4f, 64, data);
        call(0x2f0e53, read(0x2f0e53, value + 20), 3);
        receiver = slot(0x2f0e56, 56);
        receiver = read(0x2f0e5a, receiver);
        data = read(0x2f0e5c, receiver);
        handler = value;
        call(0x2f0e60, read(0x2f0e60, data + 20), 3);
        receiver = slot(0x2f0e63, 56);
        push(0x2f0e67, manager);
        handler = plus(flags.shift(handler, 5, 4), value);
        value = slot(0x2f0e6d, 68);
        handler = read(0x2f0e71, value + 396 + handler * 4);
        push(0x2f0e78, input);
        push(0x2f0e79, receiver);
        data = sp + 32;
        push(0x2f0e7e, data);
        call(0x2f0e7f, handler, 2);
        receiver = slot(0x2f0e81, 52);
        release(16);
        store(0x2f0e88, agent + 12, value);
        handler = pop(0x2f0e8b);
        store(0x2f0e8c, agent + 16, 0);
        value = agent;
        agent = pop(0x2f0e95);
        input = pop(0x2f0e96);
        manager = pop(0x2f0e97);
        store(0x2f0e98, s.fs_base, receiver);
        release(32);
        finish(0x2f0ea2, 16);
    }

    // 313790 uses the solver's existing hull basis kernel and schedule.
    // Supply LiveSupport typed reads and ABI calls with its own x87 model.
    // The two reciprocal estimates are real, potentially throwing services.
    struct HullIo {
        LiveContactFrame& frame;
        static __m128 sub(__m128 a, __m128 b) { return native_packed_sse::subtract(a, b); }
        static __m128 mul(__m128 a, __m128 b) { return native_packed_sse::multiply(a, b); }
        static __m128 add_scalar(__m128 a, __m128 b) { return Math::sum(a, b); }
        static __m128 sub_scalar(__m128 a, __m128 b) { return Math::difference(a, b); }
        static __m128 mul_scalar(__m128 a, __m128 b) { return Math::product(a, b); }
        void push(Word pc, Word value) const { frame.push(pc, value); }
        void pop(Word pc, unsigned reg) const { frame.gp[reg] = frame.pop(pc); }
        void ret(Word pc) const { frame.finish(pc); }
        void load_gp(Word pc, unsigned reg, Word ptr) const { frame.gp[reg] = frame.read(pc, ptr); }
        void load_scalar(Word pc, unsigned reg, Word ptr) const { frame.x[reg] = frame.scalar(pc, ptr); }
        void load_vector(Word pc, unsigned reg, Word ptr) const {
            frame.at(pc);
            frame.x[reg] = fp::v(frame.s.memory, ptr);
        }
        void store(Word pc, Word ptr, Word value) const { frame.store(pc, ptr, value); }
        void vector_store(Word pc, Word ptr, __m128 row) const {
            fp::vw(frame.s.memory, frame.s.observe, frame.at(pc), ptr, row);
        }
        void load_float(Word pc, Word ptr) const { frame.s.fp.push(fp::ext(fp::f(frame.read(pc, ptr)))); }
        void save_float(Word pc, Word ptr, bool drop_after) const {
            frame.store(pc, ptr, fp::u(fp::spill(frame.s.fp.st(0))));
            if (drop_after) drop();
        }
        void absolute() const { auto& v = frame.s.fp.st(0); v = std::fabs(v); }
        void negate() const { auto& v = frame.s.fp.st(0); v = -v; }
        void drop() const { frame.s.fp.pop(); }
        void compare_stack() const { frame.s.fp.comparison(frame.s.fp.st(1), 1); }
        void compare_float(Word pc, Word ptr) const {
            frame.s.fp.comparison(fp::ext(fp::f(frame.read(pc, ptr))), 1);
        }
        void status_to_ax() const { frame.set_half(0, frame.s.fp.word()); }
        void estimate(Word pc, unsigned reg) const {
            frame.at(pc);
            const auto& estimate = frame.s.services.reciprocal_sqrt;
            if (!estimate)
                throw std::runtime_error("Required original contact RSQRTSS owner unavailable");
            const Word result = estimate(sse::bits(frame.x[0]));
            frame.x[reg] = _mm_move_ss(frame.x[reg], sse::scalar(result));
            if (!frame.admitted()) throw native_frame_world_queries::Resume{pc + 4};
        }
        void child(Word pc, Word target, Word after) const { frame.call(pc, target, after - pc); }
    };
    void hull_basis() {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
        HullIo io{*this};
        native_solver_hull_basis_detail::Schedule<fp::WorldState, HullIo> view{s, io};
        native_tu15_solver_hull_basis_kernel(view);
#else
        // This architecture cannot pass Boundary::admitted().
        throw std::logic_error("Unsupported native hull basis backend");
#endif
    }
};
} // namespace halo2::native_frame_callbacks
