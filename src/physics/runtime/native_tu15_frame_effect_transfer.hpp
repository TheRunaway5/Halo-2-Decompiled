#pragma once

#include "halo2/physics_world_runtime.hpp"
#include <cstdint>
#include <span>

namespace halo2::native_frame_effect_transfer {
using Word = std::uint32_t;
using Abi = SourcePhysicsWorldRuntimeAbi;
using Services = SourcePhysicsWorldRuntimeServices;
using Memory = SourcePhysicsContactMemory;
using Observer = SourcePhysicsContactRecordObserver;

// 17BA7D follows the node query. All four addresses must be taken from
// the returned state, even if the query replaced its caller's backing.
struct BasisInput {
    Word stack, left, right, output;
    std::span<std::byte, 128> vectors;
};

// The weapon library can run independently of the live World's memory
// bank. Only a bound caller can provide its stack and particle owner.
struct Provider {
    inline static thread_local const Provider *current{};
    const void *context;
    bool (*transfer)(const void *, Memory &, Abi &, const Observer &, const Services &, Word, Word);
    bool (*basis)(const void *, Memory &, const Observer &, const Services &, Word, BasisInput){};
};

template<class Frame>
bool compose_basis(Frame &frame, Word left, Word right, Word output) {
    const auto *provider = Provider::current;
    auto &s = frame.s;
    if (!provider || !provider->basis || frame.trace || frame.watched || !frame.cursor || s.observe ||
        s.image != SourcePhysicsContactImage::TitleUpdate15 || s.active_mmx || s.fp.count) return false;
    const auto *cursor = s.live_instruction_cursor();
    if (!cursor || cursor->position != frame.cursor || !s.has_literal_service_sites(*cursor)) return false;
    auto &g = frame.gp;
    if (!provider->basis(provider->context, s.memory, s.observe, s.services, s.other_flags,
                         {g[4], left, right, output, std::as_writable_bytes(std::span(s.xmm))})) return false;
    // RET 4 consumes both caller words. The next MOVSX can fault before
    // another child, so publish the same completed child snapshot as enter().
    g[0] = output;
    g[1] = left;
    g[2] = right;
    frame.previous = 0x17ba85u;
    s.gp = g;
    s.flags = frame.flags;
    return true;
}

inline bool enter(Memory &memory, Abi &abi, const Observer &observer, const Services &services,
                  Word site, Word caller = 0) {
    const auto *p = Provider::current;
    return p && p->transfer(p->context, memory, abi, observer, services, site, caller);
}

// The event dispatcher owns its ABI packet. A World binding can run the
// authenticated DeathCycle entry with these three ordinary arguments.
struct PartsCall {
    Word handle, scale, location;
    struct Provider {
        inline static thread_local const Provider *current{};
        const void *context;
        bool (*invoke)(const void *, Memory &, Abi &, const Observer &, const Services &, PartsCall);
    };
    bool transfer(Memory &m, Abi &a, const Observer &o, const Services &s) const {
        const auto *p = Provider::current;
        return p && p->invoke(p->context, m, a, o, s, *this);
    }
};

// 17C257 has a separate authority. Its 179CD0 root may also call the
// matrix path through 17BEB0 without masking that owner's scope.
struct EventInput {
    Word effect, entry_sp;
    enum class Step { call, saves, finish };
    struct Provider {
        inline static thread_local const Provider *current{};
        const void *context;
        bool (*invoke)(const void *, Memory &, Abi &, const Observer &, const Services &, const EventInput &, Step);
        bool (*vectors)(const void *, Memory &, Abi &, const Observer &, const Services &){};
    };
    static bool vector_call(Memory &m, Abi &a, const Observer &o, const Services &s) {
        const auto *p = Provider::current;
        return p && p->vectors && p->vectors(p->context, m, a, o, s);
    }
    bool transfer(Step step, Memory &m, Abi &a, const Observer &o, const Services &s) const {
        const auto *p = Provider::current;
        return p && p->invoke(p->context, m, a, o, s, *this, step);
    }
};
} // namespace halo2::native_frame_effect_transfer
