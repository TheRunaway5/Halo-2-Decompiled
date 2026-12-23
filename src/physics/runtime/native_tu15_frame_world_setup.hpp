#pragma once

#include "physics/runtime/native_tu15_frame_world_factory.hpp"
#include <cmath>

namespace halo2::native_frame_world_setup {
using namespace native_frame_world_queries;

inline bool reference_mode() {
    static const bool enabled = [] {
        const auto *p = std::getenv("HALO2_REFERENCE_FRAME_WORLD_SETUP");
        return p && *p;
    }();
    return enabled;
}

template<class State> struct Setup : native_frame_world_factory::Factory<State> {
    using Base = native_frame_world_factory::Factory<State>;
    using Base::s;
    using Base::gp;
    using Base::flags;
    using Base::at;
    using Base::read;
    using Base::store;
    using Base::byte;
    using Base::half;
    using Base::signed_byte;
    using Base::signed_half;
    using Base::push;
    using Base::pop;
    using Base::finish;
    using Base::call;
    using Base::equal;
    using Base::test;
    using Base::greater;
    using Base::less;
    using Base::low;
    using Base::scalar;

    // 20D940. The first item acquires a 64-byte record through the
    // world's datum allocator. Re-read the handle, table and count after
    // the corresponding writes to preserve alias and observer behavior.
    void append_reference() {
        auto &record = gp[0], &item = gp[1], &table = gp[2], &object = gp[6], &rows = gp[7];
        table = read(0x20d940, 0x52d690);
        push(0x20d946, object);
        object = record;
        if (equal(read(0x20d949, object + 32), 0xffffffffu)) {
            push(0x20d94f, rows);
            call(0x20d950, 0x20d955);
            rows = read(0x20d955, table + 0x44);
            item = flags.logic(record & 0xffff, 4);
            item = flags.shift(item, 6, 4);
            store(0x20d963, rows + item + 2, 0, 2);
            store(0x20d96a, object + 32, record);
            rows = pop(0x20d96d);
        }
        record = read(0x20d96e, object + 32);
        object = read(0x20d971, table + 0x44);
        item = read(0x20d974, gp[4] + 8);
        record = flags.logic(record & 0xffff, 4);
        record = flags.shift(record, 6, 4);
        table = signed_half(0x20d980, record + object + 2);
        record = flags.plus(record, object, 4);
        store(0x20d987, record + 4 + table * 4, item);
        const auto updated = flags.increment(half(0x20d98b, record + 2), 2, false);
        store(0x20d98b, record + 2, updated, 2);
        object = pop(0x20d98f);
        finish(0x20d990, 4);
    }

    void scratch() {
        gp[0] = read(0x2e1040, gp[4] + 4);
        gp[2] = read(0x2e1044, gp[4] + 8);
        store(0x2e1048, gp[1] + 8, gp[0]);
        store(0x2e104b, gp[1] + 12, gp[2]);
        finish(0x2e104e, 8);
    }

    // 232DE0. Size-class comparisons in the source supply flags at both
    // class stores. Retain the last comparison, even on an exact fit.
    void primary_pool() {
        auto &[value, bytes, table, unused, stack, zero, pool, dest] = gp;
        store(0x232de0, pool + 4, 1);
        store(0x232de7, pool + 20, none);
        push(0x232dee, zero);
        zero = flags.logic(0, 4);
        store(0x232df1, pool + 8, zero);
        store(0x232df4, pool + 12, zero);
        store(0x232df7, pool + 16, zero);
        store(0x232dfa, pool, 0x4638b8);
        value = flags.logic(0, 4);
        for (Word i = 0; i < 17; ++i)
            store(0x232e02 + i * 6, pool + 0x2e8 + i * 4, value);
        push(0x232e68, dest);
        store(0x232e69, pool + 24, zero);
        store(0x232e6c, pool + 28, zero);
        store(0x232e6f, pool + 32, zero);
        store(0x232e72, pool + 0xf0340, zero);
        const Word step = s.other_flags & 1024u ? -4u : 4u;
        for (Word bank = 0; bank < 2; ++bank) {
            dest = pool + 0xf0344 + bank * 68;
            for (bytes = 17; bytes; --bytes) {
                store(0x232e83 + 13 * bank, dest, value);
                dest += step;
            }
        }
        value = pool + 100;
        bytes = 17;
        do {
            store(0x232ea0, value, zero);
            value = flags.minus(value, 4, 4);
            bytes = flags.increment(bytes, 4, true);
        } while (!flags.zf);
        static constexpr Word limits[]{8, 16, 32, 48, 64, 96, 128, 160, 192, 256, 320, 512, 1024, 2048, 4096};
        const auto select = [&] {
            for (Word i = 0; i < std::size(limits); ++i) {
                if (bytes > limits[i]) continue;
                flags.minus(bytes, limits[i], 4);
                return i + 1;
            }
            // This loop's largest request is 8192. The last branch
            // produces class 16 by decrementing the masked -1 result.
            flags.minus(bytes, 8192, 4);
            value = flags.increment(0, 4, true);
            value = flags.logic(value & 17, 4);
            return flags.increment(value, 4, true);
        };
        bytes = flags.logic(0, 4);
        do {
            value = select();
            store(0x232fa4, pool + 0xac + bytes, value, 1);
            store(0x232fab, pool + 0x68 + 4 * value, bytes);
            bytes = flags.increment(bytes, 4, false);
            flags.minus(bytes, 512, 4);
        } while (!greater());
        table = pool + 0x2b0;
        bytes = 1024;
        do {
            value = select();
            store(0x2330bb, table, value);
            store(0x2330bd, pool + 0x68 + 4 * value, bytes);
            bytes = flags.plus(bytes, 1024, 4);
            table = flags.plus(table, 4, 4);
            flags.minus(bytes, 0x2400, 4);
        } while (less());
        bytes = flags.logic((pool + 0x33f) & ~15u, 4);
        push(0x2330df, 0x4000);
        push(0x2330e4, bytes);
        bytes = pool;
        for (Word i = 0; i < 4; ++i)
            store(0x2330e7 + 6 * i, pool + 0x2d0 + 4 * i, zero);
        store(0x2330ff, pool + 0x2e0, 0x2000);
        store(0x233109, pool + 0x2e4, 0x40);
        call(0x233113, 0x233118);
        dest = pop(0x233118);
        value = pool;
        zero = pop(0x23311b);
        finish(0x23311c);
    }

    static __m128 multiply(__m128 a, __m128 b) {
        return sse::scalar(sse::multiply(sse::bits(a), sse::bits(b)));
    }
    static __m128 add(__m128 a, __m128 b) {
        return sse::scalar(sse::add(sse::bits(a), sse::bits(b)));
    }
    void normalize();
    void constraint_record();
    void constraint_points();
    template<bool second> void transform_point();
    void release_record();
    void faster();
    void release_endpoints();
    void release_buffers();
    void release_wrapper();
    void release_optional();
    void release_agents();
    void release_agent();
    template<Word entry> void destroy();
    void merge_islands();
    void remove_constraint();
    void allocated();
    void forward_bounds() {
        gp[1] = read(0x2e9600, gp[1] + 12);
        gp[0] = read(0x2e9603, gp[1]);
        const auto target = read(0x2e9605, gp[0] + 24);
        this->child(s, 0x302075, target);
    }
    using Base::vector;
    using Base::store_vector;
    template<Word entry> void compact();
    void add_listener();
    void listeners();
    void add_pair();
    void remove_pair();
    void removed();
    void grow(Word site, Word header, Word width);
    template<bool removal> void remember_island();
    void radius_shape();
    void new_agent();
    void agent();
    void zero_aabb();
    void copy_aabb();
    void phantom();
    void field() {
        gp[0] = read(0x3161e0, gp[1] + 56);
        finish(0x3161e3);
    }
    void tail(Word site) {
        at(site);
        this->child(s, site - this->delta, 0);
    }
};

template<Word canonical, Word first, Word last, class State, class Method>
Word run(State &s, typename Queries<State>::Child child, Method method) {
    Setup<State> frame{{{s, child, first, last, first - canonical}}};
    if (reference_mode() || !frame.admit()) return none;
    try {
        method(frame);
        return 0;
    } catch (Resume resume) {
        return resume.pc;
    }
}
} // namespace halo2::native_frame_world_setup

#include "physics/runtime/native_tu15_frame_world_setup_constraints.hpp"
#include "physics/runtime/native_tu15_frame_world_setup_listeners.hpp"
#include "physics/runtime/native_tu15_frame_world_setup_phantoms.hpp"
#include "physics/runtime/native_tu15_frame_world_setup_release.hpp"
