#pragma once

#include "halo2/physics_world_runtime.hpp"
#include <cstdint>

namespace halo2::physics_world_runtime_detail {struct WorldState;}

namespace halo2::native_frame_sphere_flood {
using Word = std::uint32_t;
using State = physics_world_runtime_detail::WorldState;
using Services = SourcePhysicsWorldRuntimeServices;
enum class Caller { none, combat, machine };

struct Inputs {
    Word cluster, center, radius, capacity, output;
};
static_assert(sizeof(Inputs) == 20);

struct Provider {
    inline static thread_local const Provider *current{};
    Caller caller;
    const void *context;
    bool (*stage)(const void *, const State &, Word *, Word, const Inputs &);
    void (*enter)(const void *, State &, Word, const Inputs &);
};

struct Counts {
    unsigned long long calls{}, machine{}, inputs{}, stores{}, visits{}, policy{}, declined{}, invalidated{}, faults{};
};

// The two generated units have distinct private LiveState types. Only the
// synchronous Shadow invocation for this exact call can claim the packet.
// Recursive visits retain their own real PUSHes and read their own frames.
struct Pending {
    inline static thread_local Pending *current{};
    const SourcePhysicsContactMemory *bank;
    const Services *services;
    Word *cursor;
    Word entry;
    Inputs words;
    Counts *stats;
    const void *context;
    bool (*resume)(const void *, Word, const Inputs &) noexcept;
    bool claimed{};

    template<class S>
    static Pending *claim(S &s, Word *pc) {
        auto *p = current;
        if (!p || p->claimed || pc != p->cursor || s.observe || &s.memory != p->bank ||
            &s.services != p->services || s.gp[4] != p->entry || s.gp[0] != p->words.cluster ||
            s.gp[1] != p->words.output || s.gp[2] != p->words.radius || s.gp[7] != p->words.center)
            return nullptr;
        p->claimed = true;
        return p;
    }
    bool resumed(Word stack, bool observed) const noexcept {
        if (!observed && stack == entry - 20u && resume(context, entry, words)) return true;
        if (stats) ++stats->invalidated;
        return false;
    }
};
} // namespace halo2::native_frame_sphere_flood
