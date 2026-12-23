#pragma once
#include "physics/runtime/native_tu15_frame_collection.hpp"
#include <cstdint>
#include <type_traits>

namespace halo2::physics_world_runtime_detail { struct WorldState; }

namespace halo2::native_frame_pair_cache {
using Word = std::uint32_t;
using State = physics_world_runtime_detail::WorldState;

// 2F8950 has already fetched the first shape. Its relative transform and
// output cache occupy disjoint fields of the same aligned pair frame.
struct Query {
    Word first, second, top;
    Word saved_bp, saved_si, saved_di;
    Word transform() const { return top + 0x20; }
    Word cache() const { return top + 0x14; }
};
struct Reply {
    Word first_table, encoding;
};
// 2F88D0 uses a rigid relative transform before the separation query
// and rotates the returned contact normal into world space afterwards.
// 2F4990 needs the inverse operand order and a different output slot.
enum class Caller { pair, collection };
struct Relative {
    Word top, first, second, first_shape, saved_bp, saved_si, saved_di;
    Caller caller;
    bool collection() const { return caller == Caller::collection; }
    Word destination() const { return top + (collection() ? 0x50u : 0x20u); }
};
struct Normal {
    Word top, rotation, saved_bp;
};
// 2F4A15 supplies its relative transform and destination in the pair
// frame. The margin is read from the current query after the first push.
struct Sphere {
    Word top, shape, table, query, saved_bp;
    Word matrix() const { return top + 0x50u; }
    Word output() const { return top + 0x30u; }
};
// The simplex solver leaves its feature counts and closest-point
// candidates inside the pair frame. The output and separation inputs
// occupy other, fixed slots of this same frame.
struct Contact {
    Word top, saved_bp, saved_si;
};
struct Features {
    Word first, second, distance;
    bool from_second() const { return first != 1 && second == 1; }
    Word ret() const { return first == 1 ? 0x30d38eu : from_second() ? 0x30d3c7u : 0x30d3e0u; }
};
// The indirect agent at 2F222A has four arguments. Only the two bodies
// are consumed before callbacks can replace a field in the caller.
struct Agent {
    Word top, body, other, dispatcher, fourth;
};
// 304C50 builds the collection view from this same agent packet. Its
// first two 2F4990 arguments and both motion fields are known before a
// callback only on the profiler's full-buffer branch.
struct RecordCounts {
    std::uint64_t calls{}, faults{};
};
struct Record {
    Word first, first_motion, second, second_motion, frame, stack;
    RecordCounts *counts{};
};
using AgentEntry = bool (*)(State &, const native_frame_tick::Owner &,
                            const native_frame_collection::Registers &,
                            const native_frame_collection::Flags &, const Agent &);
bool enter_agent(State &, const native_frame_tick::Owner &, const native_frame_collection::Registers &,
                 const native_frame_collection::Flags &, const Agent &);

struct Provider {
    inline static thread_local const Provider *current{};
    const void *context;
    bool (*seed)(const void *, State &, Word *, Query, Reply &);
    bool (*relative)(const void *, State &, Word *, Relative){};
    bool (*normal)(const void *, State &, Word *, Normal){};
    bool (*shape_type)(const void *, State &, Word *, Word, Word){};
    bool (*contact)(const void *, State &, Word *, Contact, Features &){};
    bool (*collection)(const void *, State &, Word *, const native_frame_collection::Registers &,
                       const native_frame_collection::Flags &, native_frame_collection::Method){};
    bool (*agent)(const void *, State &, Word *, const native_frame_collection::Registers &,
                  const native_frame_collection::Flags &, const Agent &){};
    bool (*sphere)(const void *, State &, Word *, Sphere){};
    bool (*record)(const void *, State &, Word *, const native_frame_collection::Registers &,
                   const Agent &, Record &){};
};

template<class Port>
bool sphere_bounds(Port &pair) {
    if constexpr (std::is_convertible_v<decltype(&pair.s), State *>) {
        const auto *p = Provider::current;
        auto &g = pair.gp;
        const Sphere q{g[4], g[1], g[2], g[7], g[5]};
        if (!p || !p->sphere || pair.trace || g[0] != q.output() ||
            !p->sphere(p->context, pair.s, pair.cursor, q)) return false;
        g[0] = q.matrix();
        g[1] = q.output();
        pair.flags.minus((q.top - 20u) & ~15u, 16u, 4);
        pair.publish(0x2e8dcbu);
        return true;
    }
    return false;
}

template<class Port>
bool agent_call(Port &caller, Word target, const Agent &args) {
    if constexpr (std::is_convertible_v<decltype(&caller.s), State *>) {
        const auto *p = Provider::current;
        if (target != 0x2f88d0u || !p || !p->agent || caller.trace ||
            !p->agent(p->context, caller.s, caller.cursor, caller.gp, caller.flags, args)) return false;
        caller.gp = caller.s.gp;
        caller.flags = caller.s.flags;
        return true;
    }
    return false;
}

template<class Port>
bool collection_call(Port &pair, native_frame_collection::Method method) {
    if constexpr (std::is_convertible_v<decltype(&pair.s), State *>) {
        const auto *p = Provider::current;
        if (!p || !p->collection || pair.trace ||
            !p->collection(p->context, pair.s, pair.cursor, pair.gp, pair.flags, method)) return false;
        pair.gp = pair.s.gp;
        pair.flags = pair.s.flags;
        return true;
    }
    return false;
}

template<Caller caller = Caller::pair, class Port>
bool relative(Port &pair) {
    if constexpr (std::is_convertible_v<decltype(&pair.s), State *>) {
        const auto *p = Provider::current;
        auto &g = pair.gp;
        constexpr bool collection = caller == Caller::collection;
        const Relative q{g[4], g[0] + 0x20u, g[collection ? 1 : 2] + 0x20u,
                         collection ? 0u : g[1], g[5], g[6], g[7], caller};
        if (!p || !p->relative || pair.trace || !p->relative(p->context, pair.s, pair.cursor, q)) return false;
        g[0] = q.second + 0x40u;
        g[1] = q.destination();
        g[2] = q.first;
        // ADD on the last source column, followed by DEC on the loop counter.
        pair.flags.plus(q.second + 0x30u, 0x10u, 4);
        pair.flags.increment(1u, 4, true);
        pair.publish(0x2e4645u);
        return true;
    }
    return false;
}

template<class Port>
bool contact(Port &pair) {
    if constexpr (std::is_convertible_v<decltype(&pair.s), State *>) {
        const auto *p = Provider::current;
        auto &g = pair.gp;
        const Contact q{g[4], g[5], g[6]};
        Features features;
        if (!p || !p->contact || pair.trace ||
            !p->contact(p->context, pair.s, pair.cursor, q, features)) return false;
        g[0] = q.top + 0x60u;
        g[1] = q.top + 0xf0u;
        g[2] = features.from_second() ? features.distance : q.top + 0xe0u;
        pair.flags.minus(features.first == 1 ? features.first : features.second, 1, 4);
        pair.publish(features.ret());
        return true;
    }
    return false;
}

template<class Port>
bool normal(Port &pair) {
    if constexpr (std::is_convertible_v<decltype(&pair.s), State *>) {
        const auto *p = Provider::current;
        auto &g = pair.gp;
        const Normal q{g[4], g[0] + 0x20u, g[5]};
        if (!p || !p->normal || pair.trace || !p->normal(p->context, pair.s, pair.cursor, q)) return false;
        g[0] = q.rotation;
        g[1] = q.top + 0xa0u;
        g[2] = q.top + 0x60u;
        pair.flags.logic((q.top - 16u) & ~15u, 4);
        pair.publish(0x2e47a4u);
        return true;
    }
    return false;
}

// Each type routine is a TU1.5 MOV EAX,imm32 followed by RET. Preserve
// the caller's actual slot selection, including after a mutating child.
// Keep the CALL store for later stack aliases, without reloading it on RET.
template<Word site, class Port>
bool shape_type(Port &pair, Word target) {
    static_assert(site == 0x2f8932u || site == 0x2f4a8cu || site == 0x2f4b05u ||
                  site == 0x2f2184u || site == 0x2f2205u || site == 0x185256u || site == 0x185365u ||
                  site == 0x3159c0u);
    if constexpr (std::is_convertible_v<decltype(&pair.s), State *>) {
        const auto *p = Provider::current;
        if (!p || !p->shape_type || pair.trace) return false;
        Word value;
        if constexpr (site == 0x3159c0u) {
            // 315990 sees both World and LiveSupport shape callbacks.
            switch (target) {
            case 0xadb50u: value = 20; break;
            case 0xa9520u: value = 23; break;
            case 0xad710u: value = 10; break;
            case 0x31cae0u: value = 9; break;
            default: return false;
            }
        } else {
            switch (target) {
            case 0x2e8cf0u: value = 4; break;
            case 0xa9520u: value = 23; break;
            case 0xab4b0u: value = 24; break;
            default: return false;
            }
        }
        constexpr auto resume = site + (site == 0x2f2205u ? 5u : 3u);
        if (!p->shape_type(p->context, pair.s, pair.cursor, pair.gp[4], resume)) return false;
        if constexpr (site == 0x3159c0u) {
            // Only the two World leaves cross State::required. Its ABI
            // round trip refreshes the saved x87 TOP and sticky flags.
            if (target == 0xadb50u || target == 0xa9520u) pair.s.fp.status = pair.s.fp.word();
        }
        pair.gp[0] = value;
        pair.publish(target + 5u);
        return true;
    }
    return false;
}

template<class Port>
bool seed(Port &pair) {
    if constexpr (std::is_convertible_v<decltype(&pair.s), State *>) {
        auto &g = pair.gp;
        Reply result;
        const auto *p = Provider::current;
        if (!p || pair.trace || !p->seed(p->context, pair.s, pair.cursor,
                                          {g[0], g[3], g[4], g[5], g[6], g[7]}, result)) return false;
        // 1CB030 ends in OR EAX,-1. In the reversed pair AD740's
        // subsequent MOV EAX,1 preserves those flags.
        pair.flags.logic(~0u, 4);
        g[0] = result.encoding;
        g[1] = g[3];
        g[2] = result.first_table;
        pair.publish(0x30914a);
        return true;
    }
    return false;
}
} // namespace halo2::native_frame_pair_cache
