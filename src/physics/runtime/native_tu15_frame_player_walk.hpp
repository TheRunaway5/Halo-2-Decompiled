#pragma once

#include "halo2/physics_world_runtime.hpp"
#include <array>
#include <type_traits>

namespace halo2::physics_world_runtime_detail { struct WorldState; }

namespace halo2::native_frame_player_walk {
using Word = std::uint32_t;
using Services = SourcePhysicsWorldRuntimeServices;
enum class Filter { active, linked };

// The input to both player advances is ESI. The caller keeps its frame
// and the three saved registers. No arguments are fetched from a CALL
// packet. EDX survives as the handle, exhausted scan cursor or array.
struct Request {
    Filter filter;
    Word iterator, top, resume, saved_b, saved_bp, saved_di;
};
struct Result {
    Word record, edx;
};
struct Provider {
    inline static thread_local const Provider *current{};
    const void *context;
    bool (*advance)(const void *, const SourcePhysicsContactMemory &, const Services &,
                    const Word *, Request, Result &);
};

template<class State, class Flags>
bool advance(State &s, std::array<Word, 8> &gp, Flags &flags, const Word *cursor,
             Word site, Word target) {
    if constexpr (std::is_convertible_v<State *, physics_world_runtime_detail::WorldState *>) {
        const auto *provider = Provider::current;
        if (!provider || !cursor || s.observe || s.active_mmx || s.fp.count ||
            s.fp.top > 7 || (s.other_flags & 0x8d5u) ||
            s.image != SourcePhysicsContactImage::TitleUpdate15 || !s.live_instruction_cursor()) return false;
        Filter filter;
        switch (site) {
        case 0x15bf5c: case 0x15bfaa: case 0x15ec12: case 0x15eca5: case 0x1658d1: case 0x165983:
            if (target != 0x1a8e50) return false;
            filter = Filter::active;
            break;
        case 0x15ea6c: case 0x15eb82: case 0x164778: case 0x164862:
        case 0x1a6850: case 0x1a686c: case 0x1a68b8: case 0x1a68e1:
        case 0x1a697e: case 0x1a6a28: case 0x1a6ab1: case 0x1a6b4e:
            if (target != 0x1a8f10) return false;
            filter = Filter::linked;
            break;
        default: return false;
        }
        const Request q{filter, gp[6], gp[4], site + 5, gp[3], gp[5], gp[7]};
        Result out;
        if (!provider->advance(provider->context, s.memory, s.services, cursor, q, out)) return false;
        // Match the status refresh performed by WorldState::save/load.
        s.fp.status = s.fp.word();
        gp[0] = out.record != 0;
        gp[1] = out.record;
        gp[2] = out.edx;
        flags.logic(out.record, 4); // TEST ECX,ECX before SETNZ AL
        // Ports with private registers leave the last returned state
        // visible if the next owner instruction stops before publication.
        if (&gp != &s.gp) {
            s.gp = gp;
            s.flags = flags;
        }
        return true;
    }
    return false;
}

template<class Port>
bool advance(Port &p, Word site, Word target) {
    return !p.trace && advance(p.s, p.gp, p.flags, p.cursor, site, target);
}
} // namespace halo2::native_frame_player_walk
