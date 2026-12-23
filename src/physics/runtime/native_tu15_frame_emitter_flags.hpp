#pragma once
#include "halo2/physics_world_runtime.hpp"
#include <array>
#include <cstdint>

namespace halo2::native_frame_emitter_flags {
using Word = std::uint32_t;
using Registers = std::array<Word, 8>;
using Services = SourcePhysicsWorldRuntimeServices;

struct Query {
    Word top, holder, site, target;
};
struct Answer {
    Word value{}, flags{};
};
struct Provider {
    inline static thread_local const Provider *current{};
    const void *context;
    bool (*submit)(const void *, const SourcePhysicsContactMemory &, const Services &,
                   Word *, Query, Answer &);
};

inline bool complete(SourcePhysicsContactMemory &memory, SourcePhysicsWorldRuntimeAbi &abi,
                     const SourcePhysicsContactRecordObserver &observe, const Services &services,
                     Word site, Word target) {
    const auto *p = Provider::current;
    if (!p || (target != 0x22ad50u && target != 0x22ad40u) ||
        observe || abi.active_mmx || abi.x87_depth)
        return false;
    Answer out;
    if (!p->submit(p->context, memory, services, services.instruction_cursor.position,
                   {abi.gp[4], abi.gp[1], site, target}, out))
        return false;
    abi.gp[0] = out.value;
    abi.eflags = (abi.eflags & ~0x8d5u) | out.flags;
    return true;
}
} // namespace halo2::native_frame_emitter_flags
