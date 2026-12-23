#pragma once
#include "halo2/physics_world_runtime.hpp"
#include <array>
#include <type_traits>

namespace halo2::physics_world_runtime_detail { struct WorldState; }

namespace halo2::native_frame_slots {
using Word = std::uint32_t;
using Registers = std::array<Word, 8>;
using State = physics_world_runtime_detail::WorldState;
using Services = SourcePhysicsWorldRuntimeServices;

// 16EA60 takes the array and a signed starting slot. The caller can also
// consume the last bitmap word index, scan cursor and condition flags.
struct Query {
    Word array, start, top, saved_b, saved_si, saved_di, resume;
};
struct Answer {
    Word index, word, cursor, flags;
};
struct Provider {
    inline static thread_local const Provider *current{};
    const void *context;
    bool (*scan)(const void *, const SourcePhysicsContactMemory &, const Services &, Word *, Query, Answer &);
};

inline bool request(const SourcePhysicsContactMemory &memory, const Services &services, Word *pc,
                    Registers &g, Word resume, Word &flags) {
    const auto *p = Provider::current;
    Answer out;
    if (!p || !p->scan(p->context, memory, services, pc,
                       {g[1], g[2], g[4], g[3], g[6], g[7], resume}, out)) return false;
    g[0] = out.index;
    g[1] = out.word;
    g[2] = out.cursor;
    flags = out.flags;
    return true;
}

template<class Port>
bool next(Port &port, Word resume) {
    if constexpr (std::is_convertible_v<decltype(&port.s), State *>) {
        auto &s = port.s;
        if (!Provider::current || port.trace || s.observe || s.active_mmx ||
            s.image != SourcePhysicsContactImage::TitleUpdate15) return false;
        Word *cursor = nullptr;
        if constexpr (requires { port.cursor; }) cursor = port.cursor;
        else if constexpr (requires { port.publication.cursor; }) {
            if (!port.publication.remapped.empty()) return false;
            cursor = port.publication.cursor;
        }
        if (!cursor) {
            const auto *pc = s.live_instruction_cursor();
            cursor = pc ? pc->position : nullptr;
        }
        Word flags;
        if (cursor && s.live_instruction_cursor() &&
            request(s.memory, s.services, cursor, port.gp, resume, flags)) {
            port.flags.load(flags);
            s.gp = port.gp;
            s.flags = port.flags;
            return true;
        }
    }
    return false;
}

inline bool next(SourcePhysicsContactMemory &memory, SourcePhysicsWorldRuntimeAbi &abi,
                 const SourcePhysicsContactRecordObserver &observe, const Services &services, Word resume) {
    Word flags;
    if (observe || abi.active_mmx || abi.x87_depth ||
        !request(memory, services, services.instruction_cursor.position, abi.gp, resume, flags)) return false;
    abi.eflags = (abi.eflags & ~0x8d5u) | flags;
    return true;
}
} // namespace halo2::native_frame_slots
