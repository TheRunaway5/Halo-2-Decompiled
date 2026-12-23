#pragma once

#include "physics/runtime/native_tu15_frame_world_queries_boundary.hpp"
#include "physics/runtime/native_tu15_packed_sse.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_map_body_queries {
using namespace native_frame_world_queries;
namespace packed = native_packed_sse;

template<class State>
struct PairQuery : Queries<State> {
    using Base = Queries<State>;
    using Base::s;
    using Base::gp;
    using Base::flags;
    using Base::read;
    using Base::store;
    using Base::at;
    using Base::push;
    using Base::pop;
    using Base::call;
    using Base::finish;

    void allocate_reversed() {
        auto& [result, receiver, second, unused, sp, frame, pair, previous] = gp;
        // Install the original FS exception chain before asking the allocator
        // for a 20-byte reversed pair. Failed allocations retain that chain.
        push(0x2f1cc0, none);
        push(0x2f1cc2, 0x37e4cb);
        result = read(0x2f1cc7, s.fs_base);
        push(0x2f1ccd, result);
        store(0x2f1cce, s.fs_base, sp);
        push(0x2f1cd5, receiver);
        receiver = read(0x2f1cd6, 0x48c938);
        result = read(0x2f1cdc, receiver);
        push(0x2f1cde, pair);
        push(0x2f1cdf, 26);
        push(0x2f1ce1, 20);
        call(0x2f1ce3, 0x2f1ce6, read(0x2f1ce3, result + 16));
        pair = result;
        store(0x2f1ce8, pair + 4, 20, 2);
        store(0x2f1cee, sp + 4, pair);
        receiver = read(0x2f1cf2, sp + 36);
        second = read(0x2f1cf6, sp + 32);
        result = read(0x2f1cfa, sp + 24);
        push(0x2f1cfe, receiver);
        receiver = read(0x2f1cff, sp + 32);
        push(0x2f1d03, second);
        push(0x2f1d04, result);
        push(0x2f1d05, receiver);
        receiver = pair;
        store(0x2f1d08, sp + 32, 0);
        call(0x2f1d10, 0x2f1d15);
        receiver = read(0x2f1d15, sp + 8);
        store(0x2f1d19, pair, 0x41caf0);
        result = pair;
        pair = pop(0x2f1d21);
        store(0x2f1d22, s.fs_base, receiver);
        sp = flags.plus(sp, 16, 4);
        finish(0x2f1d2c);
    }

    void align(Word pc, Word bytes) {
        push(pc, gp[5]);
        gp[5] = gp[4];
        gp[4] = flags.logic(gp[4] & ~15u, 4);
        gp[4] = flags.minus(gp[4], bytes, 4);
    }
    __m128 vector(Word pc, Word address) const {
        at(pc);
        return fp::v(s.memory, address);
    }
    void write_vector(Word pc, Word address, __m128 value) {
        fp::vw(s.memory, s.observe, at(pc), address, value);
    }

    void transformed() {
        auto& [data, receiver, methods, pair, sp, frame, request, shape] = gp;
        auto& x = s.xmm;
        align(0x2f6f40, 0x74);
        push(0x2f6f49, pair);
        push(0x2f6f4a, request);
        request = read(0x2f6f4b, frame + 8);
        data = read(0x2f6f4e, request + 8);
        x[0] = vector(0x2f6f51, data);
        push(0x2f6f54, shape);
        shape = read(0x2f6f55, request);
        pair = receiver;
        receiver = read(0x2f6f59, request + 8);
        write_vector(0x2f6f5c, sp + 32, x[0]);
        x[0] = vector(0x2f6f61, data + 16);
        data = shape + 16;
        receiver = flags.plus(receiver, 32, 4);
        push(0x2f6f6b, data);
        push(0x2f6f6c, receiver);
        receiver = sp + 72;
        write_vector(0x2f6f71, sp + 56, x[0]);
        call(0x2f6f76, 0x2f6f7b);
        receiver = read(0x2f6f7b, pair + 12);
        store(0x2f6f7e, sp + 28, request);
        methods = sp + 32;
        store(0x2f6f86, sp + 24, methods);
        data = read(0x2f6f8a, request + 4);
        shape = read(0x2f6f8d, shape + 12);
        store(0x2f6f90, sp + 20, data);
        data = read(0x2f6f94, frame + 20);
        push(0x2f6f97, data);
        data = read(0x2f6f98, frame + 16);
        push(0x2f6f9b, data);
        data = read(0x2f6f9c, frame + 12);
        push(0x2f6f9f, data);
        data = sp + 28;
        store(0x2f6fa4, sp + 28, shape);
        methods = read(0x2f6fa8, receiver);
        push(0x2f6faa, data);
        call(0x2f6fab, 0x2f6fae, read(0x2f6fab, methods + 4));
        shape = pop(0x2f6fae);
        request = pop(0x2f6faf);
        pair = pop(0x2f6fb0);
        sp = frame;
        frame = pop(0x2f6fb3);
        finish(0x2f6fb4, 16);
    }

    void timestamp(Word pc) {
        at(pc);
        if (!s.services.timestamp_counter)
            throw std::runtime_error("Required original contact RDTSC owner unavailable");
        const auto time = s.services.timestamp_counter();
        gp[0] = Word(time);
        gp[2] = Word(time >> 32);
        if (!this->admit()) throw Resume{pc + 2};
    }
    long double number(Word pc, Word address) const {
        return fp::ext(fp::f(read(pc, address)));
    }
    void discard(Word pc) {
        at(pc);
        (void)s.fp.st(0);
        s.fp.pop();
    }
    void test_status(Word mask) {
        gp[0] = (gp[0] & 0xffff0000u) | s.fp.word();
        flags.logic((gp[0] >> 8) & mask, 1);
    }

    // Reject before normalizing. Keep the original order of the scalar
    // sums and both x87 comparisons, including the unordered result.
    bool within_range() {
        auto& [data, right, second, unused, sp, frame, first, buffer] = gp;
        auto& x = s.xmm;
        x[1] = vector(0x2f9b80, data + 80);
        x[0] = vector(0x2f9b84, right + 80);
        right = flags.plus(right, 80, 4);
        x[1] = packed::subtract(x[1], x[0]);
        x[0] = packed::multiply(x[1], x[1]);
        x[2] = packed::broadcast<1>(x[0]);
        x[3] = x[0];
        data = sp + 8;
        x[2] = _mm_add_ss(x[2], x[0]);
        x[3] = packed::broadcast<2>(x[0]);
        x[3] = _mm_add_ss(x[3], x[2]);
        store(0x2f9bae, data, fp::u(_mm_cvtss_f32(x[3])));
        data = read(0x2f9bb2, frame + 16);
        auto& f = s.fp;
        f.push(number(0x2f9bb5, data + 8));
        f.st(0) = fp::add(f.st(0), number(0x2f9bb8, second + 12));
        f.st(0) = fp::add(f.st(0), number(0x2f9bbb, first + 12));
        at(0x2f9bbe);
        f.push(f.st(0));
        at(0x2f9bc0);
        f.st(0) = fp::mul(f.st(0), f.st(1));
        f.push(number(0x2f9bc2, sp + 8));
        at(0x2f9bc6);
        f.comparison(f.st(1), 2);
        test_status(5);
        discard(0x2f9bca);
        return !flags.pf;
    }

    void closest_point() {
        auto& [data, right, second, unused, sp, frame, first, buffer] = gp;
        auto& x = s.xmm;
        auto& f = s.fp;
        f.push(number(0x2f9bd5, sp + 8));
        f.comparison(number(0x2f9bd9, 0x46a0e8), 1);
        test_status(0x41);
        if (flags.zf) {
            f.push(number(0x2f9be6, sp + 8));
            at(0x2f9bea);
            f.st(0) = fp::root(f.st(0));
            f.st(0) = fp::divide(number(0x2f9bec, 0x46a0d0), f.st(0));
            store(0x2f9bf2, sp + 12, fp::u(fp::spill(f.st(0))));
            f.st(0) = fp::mul(f.st(0), number(0x2f9bf6, sp + 8));
            x[0] = _mm_set_ss(fp::f(read(0x2f9bfa, sp + 12)));
            x[2] = packed::broadcast<0>(x[0]);
            x[0] = packed::multiply(x[2], x[1]);
        } else {
            f.push(number(0x2f9c0f, 0x46a0e8));
            x[0] = vector(0x2f9c15, 0x46e400);
        }
        write_vector(0x2f9c1c, sp + 32, x[0]);
        f.push(number(0x2f9c21, first + 12));
        f.push(number(0x2f9c24, second + 12));
        second = read(0x2f9c27, second + 12);
        at(0x2f9c2a);
        f.st(0) = fp::add(f.st(0), f.st(1));
        store(0x2f9c2c, sp + 12, second);
        x[1] = _mm_set_ss(fp::f(read(0x2f9c30, sp + 12)));
        x[2] = packed::broadcast<0>(x[1]);
        at(0x2f9c3d);
        f.st(0) = fp::sub(f.st(2), f.st(0));
        x[2] = packed::multiply(x[2], x[0]);
        x[0] = vector(0x2f9c42, right);
        right = read(0x2f9c45, frame + 20);
        data = read(0x2f9c48, right);
        x[0] = packed::add(x[0], x[2]);
        write_vector(0x2f9c4d, sp + 16, x[0]);
        store(0x2f9c52, sp + 28, fp::u(fp::spill(f.st(0))));
        f.pop();
        second = sp + 16;
        discard(0x2f9c5a);
        push(0x2f9c5c, second);
        discard(0x2f9c5d);
        call(0x2f9c5f, 0x2f9c62, read(0x2f9c5f, data + 4));
        buffer = read(0x2f9c62, 0x48c974);
    }

    void sphere_pair() {
        auto& [data, right, second, unused, sp, frame, first, buffer] = gp;
        align(0x2f9b30, 56);
        data = read(0x2f9b39, 0x48c978);
        push(0x2f9b3e, first);
        push(0x2f9b3f, buffer);
        buffer = read(0x2f9b40, 0x48c974);
        flags.minus(buffer, data, 4);
        if (flags.cf) {
            right = buffer;
            store(0x2f9b4c, right, 0x41cda0);
            timestamp(0x2f9b52);
            store(0x2f9b54, sp + 8, data);
            data = read(0x2f9b58, sp + 8);
            buffer = right + 12;
            store(0x2f9b5f, right + 4, data);
            store(0x2f9b62, 0x48c974, buffer);
        }
        right = read(0x2f9b68, frame + 12);
        data = read(0x2f9b6b, frame + 8);
        first = read(0x2f9b6e, data);
        second = read(0x2f9b70, right);
        store(0x2f9b72, sp + 48, data);
        data = read(0x2f9b76, data + 8);
        store(0x2f9b79, sp + 52, right);
        right = read(0x2f9b7d, right + 8);
        if (within_range()) closest_point();
        flags.minus(buffer, read(0x2f9c68, 0x48c978), 4);
        if (flags.cf) {
            store(0x2f9c70, buffer, 0x41c394);
            timestamp(0x2f9c76);
            store(0x2f9c78, sp + 12, data);
            data = read(0x2f9c7c, sp + 12);
            store(0x2f9c80, buffer + 4, data);
            buffer = flags.plus(buffer, 12, 4);
            store(0x2f9c86, 0x48c974, buffer);
        }
        buffer = pop(0x2f9c8c);
        first = pop(0x2f9c8d);
        sp = frame;
        frame = pop(0x2f9c90);
        finish(0x2f9c91);
    }
};

template<Word Entry, Word End, class State>
Word bridge(State& state, typename Queries<State>::Child route) {
    static const bool reference_mode = native_small_queries_detail::flag("HALO2_REFERENCE_MAP_BODY_QUERIES");
    PairQuery<State> frame{{state, route, Entry, End, 0}};
    if (reference_mode || !frame.admit()) return none;
    try {
        if constexpr (Entry == 0x2f1cc0) frame.allocate_reversed();
        else if constexpr (Entry == 0x2f6f40) frame.transformed();
        else if constexpr (Entry == 0x2f9b30) frame.sphere_pair();
        else static_assert(Entry == 0, "Unexpected TU1.5 pair query");
        return 0;
    } catch (Resume resume) { return resume.pc; }
}
} // namespace halo2::native_map_body_queries
