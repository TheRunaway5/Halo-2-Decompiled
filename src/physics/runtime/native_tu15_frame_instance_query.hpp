#pragma once
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include "physics/runtime/native_tu15_frame_tick.hpp"
#include <span>
#include <type_traits>

namespace halo2::native_frame_instance_query {
using State = physics_world_runtime_detail::WorldState;
using Word = std::uint32_t;
using FP = SourcePhysicsFactoryFloatingPoint;
using Registers = std::array<Word, 8>;
inline constexpr Word target = 0x2e9640u;
// T is this iteration's 1F6D10 stack after the private frame and saves.
// 1F6F00..1F6F1E publish *all* argument, resume and return words.
struct Request {
    Word top, table, shape, transform, extents, tolerance, hits, resume;
};
struct Transfer;
using Entry = void (*)(State &, Transfer &);
struct Transfer {
    Request args;
    Word &cursor;
    FP controls{};
    Entry enter{};
    bool valid = true;
    unsigned reads = 0;
    Word code{};
    unsigned long long *refused{}, *retarget{};
    template <unsigned Offset> Word input() {
        ++reads;
        static_assert(Offset == 8 || Offset == 12 || Offset == 16 || Offset == 20);
        if constexpr (Offset == 20)
            return args.hits;
        if constexpr (Offset == 16)
            return args.tolerance;
        if constexpr (Offset == 12)
            return args.extents;
        return args.transform;
    }
    // This operation is all or nothing. A declined store runs normally
    // exactly once and can replace any pending input, even the vtable slot.
    bool put(State &s, Word pc, Word at, Word value) {
        if (!valid)
            return false;
        cursor = pc;
        if (s.memory.try_callback_free_write(at, std::as_bytes(std::span(&value, 1))))
            return true;
        if (refused)
            ++*refused;
        refused = nullptr;
        valid = false;
        return false;
    }
};
struct Provider {
    inline static thread_local const Provider *current{};
    const void *context;
    bool (*prepare)(const void *, const State &, const Registers &, Transfer &);
    const native_frame_tick::Owner *(*surface_owner)(const void *, const State &, Word *){};
};

template <class Frame> bool submit(Frame &frame, Request args) {
    if constexpr (requires { frame.port.s.selected_observation_pcs; } &&
                  std::is_convertible_v<decltype(&frame.port.s), State *>) {
        const auto *p = Provider::current;
        auto &f = frame.port;
        if (!p || !f.s.selected_observation_pcs || f.trace || !f.publication.remapped.empty() ||
            !f.publication.cursor)
            return false;
        Transfer a{args, *f.publication.cursor};
        if (!p->prepare(p->context, f.s, f.gp, a))
            return false;
        auto &g = f.gp;
        const auto store = [&](Word pc, Word at, Word value) {
            if (!a.put(f.s, pc, at, value))
                f.store(pc, at, 4, value);
        };
        frame.send_query([&](Word pc, Word value) { store(pc, g[4] -= 4, value); });
        store(0x1f6f1a, args.top + 0x1c, args.resume);
        // The slot may alias the writes above. Fetch it after the final
        // PUSH and resume store, before publishing the return address.
        const auto function = f.read(0x1f6f1e, g[0] + 44, 4);
        frame.check_query(args.shape, args.transform, args.extents, args.hits);
        store(0x1f6f1e, g[4] -= 4, 0x1f6f21);
        auto child = [&](auto &s) {
            if (a.valid && function == target) {
                a.refused = nullptr;
                a.enter(s, a);
            } else {
                if (a.valid && a.retarget)
                    ++*a.retarget;
                // 1F262E is the original unit's canonical identifier for
                // the TU1.5 call instruction 1F6F1E.
                frame.children.dispatch(s, function, 0x1f262e);
            }
        };
        genuine_child(f, args.top, "1F6D10", [&] { f.call_child(function, child); });
        return true;
    }
    return false;
}
} // namespace halo2::native_frame_instance_query
