#pragma once

#include "physics/runtime/native_tu15_frame_world_factory.hpp"
#include "physics/runtime/native_tu15_array_allocator_abi.hpp"
#include "physics/runtime/native_tu15_pool_allocator_abi.hpp"

namespace halo2::native_frame_world_heap {
using namespace native_frame_world_queries;

// Phantom enters the World through a canonical policy constructor. Its
// nested allocation must keep canonical dispatch and store sites, even
// while the final live instruction cursor records the selected TU1.5 PC.
template<class State> struct Heap : native_frame_world_factory::Factory<State> {
    using Base = native_frame_world_factory::Factory<State>;
    using Base::s;
    using Base::gp;
    using Base::flags;
    using Base::read;
    using Base::store;
    using Base::push;
    using Base::pop;
    using Base::finish;
    using Base::call;
    using Base::test;
    using Base::less;
    using Base::greater;
    using Base::signed_byte;

    void allocate() {
        auto &[result, target, methods, saved, stack, frame, kind, size] = gp;
        result = read(0x149da0, 0x486064);
        result = flags.increment(result, 4, true);
        if (flags.zf) {
            target = read(0x149de7, 0x486068);
            result = read(0x149ded, target);
            const auto owner = read(0x149def, result + 16);
            return this->child(s, 0x148a5f, owner);
        }
        target = read(0x149da8, 0x48606c);
        result = read(0x149dae, target);
        push(0x149db0, kind);
        kind = read(0x149db1, stack + 12);
        push(0x149db5, size);
        size = read(0x149db6, stack + 12);
        push(0x149dba, kind);
        push(0x149dbb, size);
        call(0x149dbc, 0x149dbf, read(0x149dbc, result + 16));
        if (!test(result)) {
            target = read(0x149dc3, 0x486070);
            methods = read(0x149dc9, target);
            push(0x149dcb, kind);
            push(0x149dcc, size);
            call(0x149dcd, 0x149dd0, read(0x149dcd, methods + 16));
            if (!test(result)) {
                call(0x149dd4, 0x149dd9, 0x149930);
                methods = read(0x149dd9, result);
                push(0x149ddb, kind);
                push(0x149ddc, size);
                target = result;
                call(0x149ddf, 0x149de2, read(0x149ddf, methods + 16));
            }
        }
        size = pop(0x149de2);
        kind = pop(0x149de3);
        finish(0x149de4, 8);
    }

    // 233250. Match a request to its small or large class. Increment
    // in-use before any allocation attempt, even for an exhausted pool.
    void reserve() {
        auto &[value, pool, index, start, stack, saved, size, batch] = gp;
        push(0x233250, size);
        size = read(0x233251, stack + 8);
        flags.minus(size, 8192, 4);
        if (greater()) {
            value = flags.logic(0, 4);
            size = pop(0x23340e);
            return finish(0x23340f, 8);
        }
        flags.minus(size, 512, 4);
        if (!greater()) index = signed_byte(0x233269, pool + 0xac + size);
        else {
            value = flags.right(size - 1, 10, 4, true);
            index = read(0x233279, pool + 0x2b0 + value * 4);
        }
        const Word slot = pool + index * 4;
        value = read(0x233280, slot + 36);
        push(0x233284, start);
        start = read(0x233285, slot + 0x2e8);
        start = flags.increment(start, 4, false);
        test(value);
        store(0x23328f, slot + 0x2e8, start);
        if (!flags.zf) {
            size = read(0x233298, value);
            store(0x23329a, slot + 36, size);
            size = read(0x23329e, slot + 0xf0388);
            size = flags.increment(size, 4, true);
            start = pop(0x2332a6);
            store(0x2332a7, slot + 0xf0388, size);
            size = pop(0x2332ae);
            return finish(0x2332af, 8);
        }
        push(0x2332b2, saved);
        flags.minus(size, 512, 4);
        size = read(0x2332b9, slot + 104);
        push(0x2332bd, batch);
        const bool available = greater() ? reserve_large(slot) : reserve_small(slot);
        if (!available) {
            batch = pop(0x233401);
            start = flags.logic(0, 4);
            saved = pop(0x233404);
            value = start;
            start = pop(0x233407);
            size = pop(0x233408);
            return finish(0x233409, 8);
        }
        value = read(0x233369, stack + 20);
        store(0x23336d, slot + 0x2e8, value);
        value = read(0x233374, slot + 0xf0344);
        batch = pop(0x23337b);
        value = flags.increment(value, 4, false);
        saved = pop(0x23337d);
        store(0x23337e, slot + 0xf0344, value);
        value = start;
        start = pop(0x233387);
        size = pop(0x233388);
        finish(0x233389, 8);
    }

    void chain(Word site, Word slot) {
        const auto increment = [&](Word pc, Word offset, bool decrement) {
            store(pc, slot + offset, flags.increment(read(pc, slot + offset), 4, decrement));
        };
        increment(site, 0xf0344, false);
        increment(site + 7, 0xf0388, false);
        increment(site + 14, 0x2e8, true);
        gp[5] = read(site + 21, slot + 36);
        store(site + 25, gp[0], gp[5]);
        store(site + 27, slot + 36, gp[0]);
    }

    bool reserve_small(Word slot) {
        auto &[next, pool, index, start, stack, saved, size, batch] = gp;
        next = read(0x2332c4, pool + 32);
        start = read(0x2332c7, pool + 28);
        next = flags.plus(next, size, 4);
        flags.minus(next, start, 4);
        batch = size;
        if (!flags.cf && !flags.zf) {
            start = read(0x2332d2, pool + 0xf0340);
            flags.minus(start, 118, 4);
            if (!less()) return false;
            next = flags.shift(start, 13, 4);
            next += pool + 0x4340;
            store(0x2332ed, pool + 24, next);
            store(0x2332f0, pool + 32, next);
            next = flags.plus(next, 0x1fc0, 4);
            store(0x2332f8, pool + 28, next);
            next = read(0x2332fb, pool + 0x2d0);
            start = flags.increment(start, 4, false);
            next = flags.increment(next, 4, false);
            store(0x233303, pool + 0xf0340, start);
            store(0x233309, pool + 0x2d0, next);
        }
        flags.minus(size, 256, 4);
        start = read(0x233315, pool + 32);
        next = start + size;
        store(0x23331b, pool + 32, next);
        saved = read(0x23331e, slot + 0x2e8);
        store(0x233325, stack + 20, saved);
        while (less()) {
            saved = next + size;
            flags.minus(saved, read(0x233333, pool + 28), 4);
            if (!flags.cf) break;
            chain(0x233338, slot);
            next = read(0x233357, pool + 32);
            next = flags.plus(next, size, 4);
            batch = flags.plus(batch, size, 4);
            flags.minus(batch, 256, 4);
            store(0x233364, pool + 32, next);
        }
        return true;
    }

    bool reserve_large(Word slot) {
        auto &[next, pool, index, start, stack, saved, size, batch] = gp;
        next = read(0x23338c, pool + 0xf0340);
        flags.minus(next, 118, 4);
        if (!less()) return false;
        saved = read(0x233397, pool + 0x2d0);
        batch = flags.shift(next, 13, 4);
        next = flags.increment(next, 4, false);
        saved = flags.increment(saved, 4, false);
        flags.minus(size, 8192, 4);
        store(0x2333aa, pool + 0xf0340, next);
        store(0x2333b0, pool + 0x2d0, saved);
        next = read(0x2333b6, slot + 0x2e8);
        start = pool + 0x4340 + batch;
        store(0x2333c4, stack + 20, next);
        next = start + size;
        if (less()) {
            batch = flags.minus(next, start, 4);
            do {
                chain(0x2333d1, slot);
                batch = flags.plus(batch, size, 4);
                next = flags.plus(next, size, 4);
                flags.minus(batch, 8192, 4);
            } while (less());
        }
        return true;
    }
};

template<Word canonical, Word first, Word last, class State, class Method>
Word run(State &s, typename Queries<State>::Child child, Method method, std::span<const Word> sites) {
    if (s.selected_observation_pcs || native_frame_world_factory::reference_mode() ||
        native_partition_temporary_detail::reference_mode() || native_tu15_leaves::reference_mode())
        return none;
    if constexpr (canonical == 0x148a10) {
        if (native_array_allocator_detail::reference_mode()) return none;
    } else {
        static_assert(canonical == 0x22e950);
        if (native_pool_allocator_detail::reference_mode()) return none;
    }
    Heap<State> frame{{{s, child, first, last, first - canonical}}};
    frame.remap_sites = sites;
    if (!frame.admit() || !frame.remapped) return none;
    try {
        method(frame);
        return 0;
    } catch (Resume resume) {
        return resume.pc;
    }
}
} // namespace halo2::native_frame_world_heap
