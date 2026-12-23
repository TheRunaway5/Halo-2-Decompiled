#pragma once

#include "rendering/renderer/native_tu15_render_table_access.hpp"
#include "rendering/renderer/native_tu15_transparent_storage_init_systems.hpp"

namespace halo2::native_shadow_frame_table {
using native_render_table::Word;
using native_object_update::none;
using native_object_update::widen8;
using enum native_object_tick_detail::boundary::Register;
namespace storage = native_transparent_storage_init;

// BSP +0x158 is the block of transparent planes. A node points at
// the original four-byte key and carries an inline copy of the plane.
struct Plane { Word key; Word coefficients[4]; };
struct Table {
    char name[32];
    Word bucket_count, capacity, stride, hash, compare, allocator, free_list;
    Word buckets[storage::hash_table_buckets];
};
struct Node { Word key, hash, next, coefficients[4]; };
struct Progress { Word offset, index; };
static_assert(sizeof(Plane) == 20 && sizeof(Node) == 28 && sizeof(Progress) == 8);
static_assert(offsetof(Table, bucket_count) == 0x20 && offsetof(Table, stride) == 0x28 &&
    offsetof(Table, hash) == 0x2c && offsetof(Table, free_list) == 0x38 &&
    offsetof(Table, buckets) == 0x3c && sizeof(Table) == 0x403c);
inline constexpr Word bsp = 0x4ecc18, count = 0x158, planes = 0x15c;
inline constexpr Word table = storage::global_hash_table_ptr, reset_pool = 0x140cf0;

inline bool reference() {
    static const bool enabled = [] {
        const auto *p = std::getenv("HALO2_REFERENCE_SHADOW_FRAME_TABLE");
        return p && *p;
    }();
    return enabled;
}

template<class State> struct Frame : native_render_table::Access<State> {
    using Base = native_render_table::Access<State>;
    using Base::Base;
    using Base::s;
    using Base::gp;
    using Base::flags;
    using Base::read;
    using Base::store;
    using Base::push;
    using Base::pop;
    using Base::finish;
    using Base::admitted;

    // 22690 transfers its caller's return address to the real reset owner.
    template<class Dispatch> Word reset(Dispatch dispatch) {
        if (reference() || !admitted(0x22690, 0x2269f)) return none;
        gp[edx] = read(0x22690, table);
        if (!flags.logic(gp[edx], 4)) return finish(0x2269f);
        this->at(0x2269a);
        dispatch(s, reset_pool, 0x2269a, true);
        return 0;
    }

    // 1E8A0. Hash four signed bytes. Do the complete ordinary key read
    // only when it cannot fault. The adapter route reads high byte first.
    Word hash() {
        if (reference() || !admitted(0x1e8a0, 0x1e8c9)) return none;
        gp[ecx] = read(0x1e8a0, gp[esp] + 4);
        if (const auto key = this->template fields<std::array<std::int8_t, 4>>(gp[ecx])) {
            gp[eax] = Word((*key)[3]) * 59 + Word((*key)[2]) * 53 + Word((*key)[1]) * 43;
            gp[ecx] = Word((*key)[0]);
        } else {
            gp[eax] = widen8(read(0x1e8a4, gp[ecx] + 3, 1));
            gp[edx] = widen8(read(0x1e8a8, gp[ecx] + 2, 1));
            gp[eax] = flags.product(gp[eax], 59);
            gp[edx] = flags.product(gp[edx], 53);
            gp[eax] = flags.plus(gp[eax], gp[edx], 4);
            gp[edx] = widen8(read(0x1e8b4, gp[ecx] + 1, 1));
            gp[ecx] = widen8(read(0x1e8b8, gp[ecx], 1));
            gp[edx] = flags.product(gp[edx], 43);
            gp[eax] = flags.plus(gp[eax], gp[edx], 4);
        }
        gp[edx] = gp[ecx] * 17;
        gp[eax] = flags.plus(gp[eax], gp[edx], 4);
        return finish(0x1e8c9, 4);
    }

    // REP MOVSD and MOVSB operate one element at a time. The hash table,
    // payload and stack can overlap. Observers see the pre-increment state
    // on each store, and a fault stops before advancing that element.
    template<unsigned width> void transfer(Word site) {
        while (gp[ecx]) {
            const auto value = read(site, gp[esi], width);
            store(site, gp[edi], value, width);
            const Word delta = (s.other_flags & 0x400) ? Word(0u - width) : width;
            gp[esi] += delta;
            gp[edi] += delta;
            --gp[ecx];
        }
    }
    Word bucket() const { return gp[ebx] + offsetof(Table, buckets) + gp[edx] * 4; }
    void insert() {
        gp[ecx] = gp[eax];
        gp[edx] = flags.logic(0, 4);
        s.quotient(read(0x1e1fe, gp[ebx] + offsetof(Table, bucket_count)), false);
        gp[eax] = read(0x1e201, gp[edi]);
        gp[ebp] = read(0x1e203, gp[eax] + offsetof(Node, next));
        store(0x1e206, gp[edi], gp[ebp]);
        store(0x1e208, gp[eax] + offsetof(Node, hash), gp[ecx]);
        store(0x1e20b, gp[eax] + offsetof(Node, key), gp[esi]);
        gp[ecx] = read(0x1e20d, gp[ebx] + offsetof(Table, stride));
        gp[ebp] = gp[ecx];
        gp[ecx] = flags.right(gp[ecx], 2, 4, false);
        gp[esi] = flags.plus(gp[esi], offsetof(Plane, coefficients), 4);
        gp[edi] = gp[eax] + offsetof(Node, coefficients);
        transfer<4>(0x1e21b);
        gp[ecx] = flags.logic(gp[ebp] & 3, 4);
        transfer<1>(0x1e222);
        gp[ecx] = read(0x1e224, bucket());
        store(0x1e228, gp[eax] + offsetof(Node, next), gp[ecx]);
        store(0x1e22b, bucket(), gp[eax]);
        gp[ebx] = read(0x1e22f, table);
        gp[eax] = read(0x1e235, gp[esp] + 0x18);
    }
    bool advance() {
        const Word offset = gp[esp] + 0x10;
        if (const auto progress = this->template fields<Progress>(offset)) {
            gp[ecx] = progress->index;
            gp[esi] = progress->offset;
        } else {
            gp[ecx] = read(0x1e239, offset + offsetof(Progress, index));
            gp[esi] = read(0x1e23d, offset);
        }
        gp[edx] = read(0x1e241, gp[eax] + count);
        gp[ecx] = flags.increment(gp[ecx], 4, false);
        gp[esi] = flags.plus(gp[esi], sizeof(Plane), 4);
        flags.minus(gp[ecx], gp[edx], 4);
        store(0x1e24d, gp[esp] + 0x14, gp[ecx]);
        store(0x1e251, offset, gp[esi]);
        return flags.sf != flags.of;
    }
    Word done() {
        gp[ebx] = pop(0x1e25a);
        gp[esp] = flags.plus(gp[esp], 12, 4);
        return finish(0x1e25e);
    }
    // 1E1A0. The free list and bucket heads are live. A hash callback can
    // rebind storage or switch tracing before returning to the division.
    template<class Dispatch> Word populate(Dispatch dispatch) {
        if (reference() || !admitted(0x1e1a0, 0x1e25e)) return none;
        gp[esp] = flags.minus(gp[esp], 12, 4);
        gp[eax] = read(0x1e1a3, bsp);
        push(0x1e1a8, gp[ebx]);
        gp[ebx] = read(0x1e1a9, table);
        gp[ecx] = flags.logic(0, 4);
        flags.minus(gp[ebx], gp[ecx], 4);
        store(0x1e1b3, gp[esp] + 12, gp[eax]);
        if (flags.zf) return done();
        flags.minus(read(0x1e1bd, gp[eax] + count), gp[ecx], 4);
        store(0x1e1c3, gp[esp] + 8, gp[ecx]);
        if (flags.zf || flags.sf != flags.of) return done();
        push(0x1e1cd, gp[ebp]);
        push(0x1e1ce, gp[esi]);
        store(0x1e1cf, gp[esp] + 12, gp[ecx]);
        push(0x1e1d3, gp[edi]);
        do {
            gp[esi] = read(0x1e1e0, gp[eax] + planes);
            gp[edx] = read(0x1e1e6, gp[esp] + 0x10);
            gp[ecx] = read(0x1e1ea, gp[ebx] + offsetof(Table, free_list));
            gp[edi] = gp[ebx] + offsetof(Table, free_list);
            gp[esi] = flags.plus(gp[esi], gp[edx], 4);
            if (flags.logic(gp[ecx], 4)) {
                push(0x1e1f6, gp[esi]);
                const Word target = read(0x1e1f7, gp[ebx] + offsetof(Table, hash));
                push(0x1e1f7, 0x1e1fa);
                dispatch(s, target, 0x1e1f7, false);
                if (!admitted(0x1e1a0, 0x1e25e)) return 0x1e1fa;
                insert();
            }
        } while (advance());
        gp[edi] = pop(0x1e257);
        gp[esi] = pop(0x1e258);
        gp[ebp] = pop(0x1e259);
        return done();
    }
};
} // namespace halo2::native_shadow_frame_table
