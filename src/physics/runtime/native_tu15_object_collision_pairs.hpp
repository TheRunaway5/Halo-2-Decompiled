#pragma once
#include "physics/runtime/native_tu15_motion_call.hpp"
#include "physics/runtime/native_tu15_frame_pair_cache.hpp"

// 2F4990. LiveSupport builds a collection of candidate shape keys, filters
// them through the caller's dispatcher and submits only accepted pairs.
// The local key array, body, query and exception registration all have
// addresses visible to the children. A callback can replace the key bank.
namespace halo2::native_object_motion_tail::pairs {
enum Path : unsigned {
    timestamp, full, none, some, accepted, rejected, allocated, embedded, path_count
};
inline std::atomic<std::uint64_t> coverage{};

template<class State, class Route>
struct CollisionPairs : MotionCall<State, Route> {
    using Base = MotionCall<State, Route>;
    using Base::Base;
    using Base::gp;
    using Base::s;
    using Base::flags;
    using Base::load;
    using Base::slot;
    using Base::save;
    using Base::store;
    using Base::push;
    using Base::pop;
    using Base::child;
    using Base::reached;

    static constexpr Word stream = 0x48c974, end = 0x48c978;

    // All three samples have the same 12-byte stream stride. The last one
    // reloads the keys before advancing the stream (which may alias them).
    template<Word pc, Word name, bool initial = false, bool last = false>
    void sample() {
        if constexpr (!initial) gp[ecx] = load(pc, stream);
        flags.minus(gp[ecx], load(pc + (initial ? 8 : 6), end), 4);
        gp[eax] = (gp[eax] & 0xffffff00u) | Word(flags.cf);
        this->test8(gp[eax]);
        if constexpr (initial) push(0x2f49c4, gp[edi]);
        if (flags.zf) {
            reached(full);
            return;
        }
        reached(timestamp);
        constexpr Word site = pc + (initial ? 0x16u : 0x13u);
        store(site, gp[ecx], 4, name);
        const auto ticks = this->rdtsc(site + 6);
        gp[eax] = Word(ticks);
        gp[edx] = Word(ticks >> 32);
        save(site + 8, last ? 16 : 12, gp[eax]);
        gp[eax] = slot(site + 12, last ? 16 : 12);
        store(site + 16, gp[ecx] + 4, 4, gp[eax]);
        if constexpr (last) gp[esi] = slot(0x2f4b62, 0x90);
        gp[ecx] = flags.plus(gp[ecx], 12, 4);
        store(site + (last ? 29 : 22), stream, 4, gp[ecx]);
    }

    void relative_transform(const native_frame_pair_cache::Record *record = nullptr) {
        try {
            if (record) {
                gp[ebx] = record->first;
                gp[ecx] = record->first_motion;
                gp[esi] = record->second;
                gp[eax] = record->second_motion;
            } else {
                gp[ebx] = load(0x2f49e3, gp[ebp] + 8);
                gp[ecx] = load(0x2f49e6, gp[ebx] + 8);
                gp[esi] = load(0x2f49e9, gp[ebp] + 12);
                gp[eax] = load(0x2f49ec, gp[esi] + 8);
            }
            if (native_frame_pair_cache::relative<native_frame_pair_cache::Caller::collection>(*this)) return;
            gp[ecx] = flags.plus(gp[ecx], 0x20, 4);
            push(0x2f49f2, gp[ecx]);
            gp[eax] = flags.plus(gp[eax], 0x20, 4);
            push(0x2f49f6, gp[eax]);
            gp[ecx] = gp[esp] + 0x58;
            push(0x2f49fb, 0x2f4a00);
        } catch (...) {
            // Preserve the faulting parent prefix, including the adjusted
            // stack pointer on a failed push. A child owns its own fault.
            s.gp = gp;
            s.flags = flags;
            throw;
        }
        this->enter(0x2e4550u, [&](State &v) { this->route(v, 0x2e4550u, 0x2f49fbu); });
    }
    void shape_bounds() {
        prepare([&] {
            gp[edi] = load(0x2f4a00, gp[ebp] + 16);
            gp[ecx] = load(0x2f4a03, gp[ebx]);
            gp[edx] = load(0x2f4a05, gp[ecx]);
            gp[eax] = gp[esp] + 0x30;
        });
        if (native_frame_pair_cache::sphere_bounds(*this)) return;
        const auto target = prepare([&] {
            push(0x2f4a0b, gp[eax]);
            gp[eax] = load(0x2f4a0c, gp[edi] + 8);
            push(0x2f4a0f, gp[eax]);
            gp[eax] = gp[esp] + 0x58;
            push(0x2f4a14, gp[eax]);
            const auto address = load(0x2f4a15, gp[edx] + 0x18);
            push(0x2f4a15, 0x2f4a18);
            return address;
        });
        this->enter(target, [&](State &v) { this->route(v, target, 0x2f4a15); });
    }
    void query_bounds() {
        prepare([&] {
            gp[ecx] = load(0x2f4a18, gp[esi]);
            gp[edx] = gp[esp] + 0x9c;
            gp[eax] = flags.logic(0, 4);
            save(0x2f4a23, 0x1c, gp[ecx]);
            save(0x2f4a27, 0x90, gp[edx]);
            save(0x2f4a2e, 0x94, gp[eax]);
            save(0x2f4a35, 0x98, 0x80000080u);
            gp[edx] = gp[esp] + 0x90;
        });
        if (native_frame_pair_cache::collection_call(*this, native_frame_collection::Method::query_aabb)) return;
        const auto target = prepare([&] {
            push(0x2f4a47, gp[edx]);
            gp[edx] = gp[esp] + 0x34;
            save(0x2f4a4c, 0x3b0, gp[eax]);
            gp[eax] = load(0x2f4a53, gp[ecx]);
            push(0x2f4a55, gp[edx]);
            const auto address = load(0x2f4a56, gp[eax] + 0x30);
            push(0x2f4a56, 0x2f4a59);
            return address;
        });
        this->enter(target, [&](State &v) { this->route(v, target, 0x2f4a56); });
    }
    void candidates(const native_frame_pair_cache::Record *record = nullptr) {
        relative_transform(record);
        shape_bounds();
        query_bounds();
    }

    // Locals have not been handed to the child yet. A fault during
    // a load, PUSH or slot lookup must expose this exact caller prefix.
    // Keep both child entries outside this handler. A stopped virtual
    // owns its partial state even if it already moved ESP.
    template<class Prepare>
    auto prepare(Prepare &&op) {
        try {
            return op();
        } catch (...) {
            s.gp = gp;
            s.flags = flags;
            throw;
        }
    }

    bool filter() {
        prepare([&] {
            gp[eax] = load(0x2f4ac5, gp[esi]);
            gp[ecx] = load(0x2f4ac7, gp[edi] + 4);
            gp[edx] = load(0x2f4aca, gp[ecx]);
        });
        if (!native_frame_pair_cache::collection_call(*this, native_frame_collection::Method::filter)) {
            const auto target = prepare([&] {
                push(0x2f4acc, gp[eax]);
                push(0x2f4acd, slot(0x2f4acd, 0x10));
                gp[eax] = load(0x2f4ad1, gp[ebp] + 12);
                push(0x2f4ad4, gp[eax]);
                push(0x2f4ad5, gp[ebx]);
                push(0x2f4ad6, gp[edi]);
                gp[eax] = gp[esp] + 0x2b;
                push(0x2f4adb, gp[eax]);
                const auto address = load(0x2f4adc, gp[edx]);
                push(0x2f4adc, 0x2f4ade);
                return address;
            });
            this->enter(target, [&](State &v) { this->route(v, target, 0x2f4adc); });
        }
        flags.minus(this->read(0x2f4ade, gp[eax], 1), 0, 1);
        return !flags.zf;
    }

    template<Word site> void shape_type() {
        const Word target = load(site, gp[edx] + 0x14);
        if (!native_frame_pair_cache::shape_type<site>(*this, target))
            child(site, site + 3, target);
    }
    void fetch_shape() {
        prepare([&] {
            gp[ecx] = slot(0x2f4ae3, 12);
            gp[edx] = load(0x2f4ae7, gp[ecx]);
            gp[eax] = gp[esp] + 0x2a0;
        });
        if (!native_frame_pair_cache::collection_call(*this, native_frame_collection::Method::shape)) {
            const auto target = prepare([&] {
                push(0x2f4af0, gp[eax]);
                gp[eax] = load(0x2f4af1, gp[esi]);
                push(0x2f4af3, gp[eax]);
                const auto address = load(0x2f4af4, gp[edx] + 0x34);
                push(0x2f4af4, 0x2f4af7);
                return address;
            });
            this->enter(target, [&](State &v) { this->route(v, target, 0x2f4af4); });
        }
    }
    void submit() {
        fetch_shape();
        gp[ecx] = load(0x2f4af7, gp[esi]);
        save(0x2f4af9, 0x24, gp[ecx]);
        save(0x2f4afd, 0x20, gp[eax]);
        gp[edx] = load(0x2f4b01, gp[eax]);
        gp[ecx] = gp[eax];
        shape_type<0x2f4b05>();

        gp[ecx] = slot(0x2f4b08, 0x18);
        gp[edx] = load(0x2f4b0c, gp[edi]);
        gp[ecx] = flags.shift(gp[ecx], 5, 4);
        gp[ecx] = flags.plus(gp[ecx], gp[eax], 4);
        gp[eax] = load(0x2f4b13, gp[edx] + 0x218c + gp[ecx] * 4);
        gp[ecx] = load(0x2f4b1a, gp[ebp] + 20);
        push(0x2f4b1d, gp[ecx]);
        push(0x2f4b1e, gp[edi]);
        gp[edx] = gp[esp] + 0x28;
        push(0x2f4b23, gp[edx]);
        push(0x2f4b24, gp[ebx]);
        child(0x2f4b25, 0x2f4b27, gp[eax]);
        gp[esp] = flags.plus(gp[esp], 16, 4);
    }

    void visit() {
        gp[ecx] = load(0x2f4a88, gp[ebx]);
        gp[edx] = load(0x2f4a8a, gp[ecx]);
        shape_type<0x2f4a8c>();
        gp[ecx] = load(0x2f4a8f, gp[ebp] + 12);
        gp[esi] = slot(0x2f4a92, 0x90);
        gp[edx] = slot(0x2f4a99, 0x1c);
        save(0x2f4a9d, 0x18, gp[eax]);
        gp[eax] = slot(0x2f4aa1, 0x94);
        save(0x2f4aa8, 0x2c, gp[ecx]);
        gp[ecx] = load(0x2f4aac, gp[ecx] + 8);
        gp[eax] = gp[esi] + 4 * gp[eax];
        flags.minus(gp[esi], gp[eax], 4);
        save(0x2f4ab4, 0x28, gp[ecx]);
        gp[ecx] = load(0x2f4ab8, gp[edx] + 12);
        save(0x2f4abb, 0x10, gp[eax]);
        save(0x2f4abf, 12, gp[ecx]);
        if (flags.zf) {
            reached(none);
            return;
        }
        reached(some);
        do {
            if (filter()) {
                reached(accepted);
                submit();
            } else reached(rejected);
            gp[eax] = slot(0x2f4b2a, 16);
            gp[esi] = flags.plus(gp[esi], 4, 4);
            flags.minus(gp[esi], gp[eax], 4);
        } while (!flags.zf);
        gp[esi] = slot(0x2f4b35, 0x90);
    }

    void run() {
        push(0x2f4990, gp[ebp]);
        gp[ebp] = gp[esp];
        gp[esp] = flags.logic(gp[esp] & 0xfffffff0u, 4);
        push(0x2f4996, 0xffffffffu);
        push(0x2f4998, 0x37e68b);
        gp[eax] = load(0x2f499d, s.fs_base);
        push(0x2f49a3, gp[eax]);
        store(0x2f49a4, s.fs_base, 4, gp[esp]);
        gp[esp] = flags.minus(gp[esp], 0x398, 4);
        // The first stream pointer is loaded before saving EBX and ESI.
        gp[ecx] = load(0x2f49b1, stream);
        push(0x2f49b7, gp[ebx]);
        push(0x2f49b8, gp[esi]);
        sample<0x2f49b1, 0x41cb88, true>();
        after_open(nullptr);
    }

    void after_open(const native_frame_pair_cache::Record *record) {
        candidates(record);
        sample<0x2f4a59, 0x41cb78>();
        visit();
        sample<0x2f4b3c, 0x41cabc, false, true>();
        gp[eax] = slot(0x2f4b72, 0x98);
        this->test32(gp[eax]);
        save(0x2f4b7b, 0x3ac, 0xffffffffu);
        if (flags.sf) reached(embedded);
        else {
            reached(allocated);
            gp[ecx] = load(0x2f4b88, 0x48c938);
            gp[edx] = load(0x2f4b8e, gp[ecx]);
            gp[eax] = flags.logic(gp[eax] & 0x7fffffffu, 4);
            push(0x2f4b95, 0x12);
            gp[eax] = flags.shift(gp[eax], 2, 4);
            push(0x2f4b9a, gp[eax]);
            push(0x2f4b9b, gp[esi]);
            child(0x2f4b9c, 0x2f4b9f, load(0x2f4b9c, gp[edx] + 0x14));
        }
        gp[ecx] = slot(0x2f4b9f, 0x3a4);
        gp[edi] = pop(0x2f4ba6);
        gp[esi] = pop(0x2f4ba7);
        store(0x2f4ba8, s.fs_base, 4, gp[ecx]);
        gp[ebx] = pop(0x2f4baf);
        gp[esp] = gp[ebp];
        gp[ebp] = pop(0x2f4bb2);
        this->finish(0x2f4bb3);
    }
};
} // namespace halo2::native_object_motion_tail::pairs
