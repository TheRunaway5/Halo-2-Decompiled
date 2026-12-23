#pragma once
#include "halo2/physics_world_runtime.hpp"
#include <array>
#include <type_traits>

namespace halo2::physics_world_runtime_detail { struct WorldState; }

namespace halo2::native_frame_definition {
using Word = std::uint32_t;
using Registers = std::array<Word, 8>;
using State = physics_world_runtime_detail::WorldState;
using Services = SourcePhysicsWorldRuntimeServices;

struct Query {
    Word top, saved, reference, resume;
    bool accessor;
};
struct Answer {
    Word value{}, index{}, table{}, flags{};
};
struct Provider {
    inline static thread_local const Provider *current{};
    const void *context;
    bool (*submit)(const void *, const SourcePhysicsContactMemory &, const Services &,
                   Word *, Query, Answer &);
};

inline bool request(const SourcePhysicsContactMemory &memory, const Services &services, Word *pc,
                    Registers &g, Word target, Word resume, Word &flags) {
    const auto *p = Provider::current;
    if (!p || (target != 0x178070 && target != 0x13a6b0)) return false;
    const bool accessor = target == 0x13a6b0;
    Answer out;
    if (!p->submit(p->context, memory, services, pc,
                   {g[4], g[6], g[accessor ? 2 : 1], resume, accessor}, out)) return false;
    g[0] = out.value;
    g[1] = out.index;
    g[2] = out.table;
    flags = out.flags;
    return true;
}

template<class Port>
bool lookup(Port &port, Word target, Word resume) {
    if constexpr (std::is_convertible_v<decltype(&port.s), State *>) {
        const auto &s = port.s;
        Word flags;
        if (!Provider::current || port.trace || s.observe || s.active_mmx ||
            s.image != SourcePhysicsContactImage::TitleUpdate15 || !s.live_instruction_cursor() ||
            !request(s.memory, s.services, port.cursor, port.gp, target, resume, flags)) return false;
        port.flags.load(flags);
        return true;
    }
    return false;
}

// The effect update already holds a complete ABI for calls that can
// reenter it. Resolve these two leaves using just the caller's arguments.
inline bool lookup(SourcePhysicsContactMemory &memory, SourcePhysicsWorldRuntimeAbi &abi,
                   const SourcePhysicsContactRecordObserver &observe, const Services &services,
                   Word target, Word resume) {
    Word flags;
    if (observe || abi.active_mmx || abi.x87_depth ||
        !request(memory, services, services.instruction_cursor.position,
                 abi.gp, target, resume, flags)) return false;
    abi.eflags = (abi.eflags & ~0x8d5u) | flags;
    return true;
}
} // namespace halo2::native_frame_definition
